/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C UEFI host bridge implementing struct dde_host_ops (<4 GiB DMA pages,
 * aligned pool allocator, calibrated rdtsc clock, PCI cfg/BM, RX ring, firmware
 * hook) plus the unified udrv_module_* / udrv_net_* (Linux .udrv + native SNP) API.
 */
#include "uefi_drivers.h"
#include "elf_internal.h"

#define UDRV_RX_RING_CAP      512u
#define UDRV_RX_MAX_FRAME     4096u
#define UDRV_POOL_SLAB_MAGIC  0x5544534C55445256ULL
#define UDRV_POOL_PAGES_MAGIC 0x5544504755445256ULL
#define UDRV_POOL_BUCKETS     6u
#define UDRV_POOL_SLAB_PAGES  64u
#define UDRV_POOL_MAX_SLABS   128u
#define UDRV_PAGE1_CHUNK_PGS  256u
#define UDRV_PAGE1_MAX_CHUNKS 32u
#define UDRV_MAX_DMA_MAPS     512u

#ifndef EFI_ALREADY_STARTED
#define EFI_ALREADY_STARTED   EFI_ERR(20)
#endif

struct udrv_pool_hdr {
    uint64_t magic;
    uint64_t meta;
    void    *raw;
};

struct udrv_page1_chunk {
    void    *base;
    /* 256-bit free bitmap for the 256 4 KiB pages in this 1 MiB chunk:
     * bit = 1 means free, bit = 0 means allocated.
     */
    uint64_t free_bits[4];
};

struct udrv_dma_map {
    void                *host;
    EFI_PHYSICAL_ADDRESS dev;
    size_t               pages;
    void                *mapping;
    EFI_PCI_IO_PROTOCOL *pci_io;
    uint8_t              used;
    uint8_t              via_pci;
    uint8_t              mapped;
};

struct udrv_rx_slot {
    uint16_t len;
    uint16_t reserved;
    uint8_t  data[UDRV_RX_MAX_FRAME];
};

struct udrv_rx_ring {
    uint32_t head, tail, count, reserved;
    struct udrv_rx_slot slots[UDRV_RX_RING_CAP];
};

struct udrv_host_state {
    EFI_BOOT_SERVICES   *bs;
    EFI_PCI_IO_PROTOCOL *pci_io;
    const struct udrv_block_dev *block_dev;
    udrv_log_fn          log_fn;
    void                *log_ctx;
    udrv_fw_fn           fw_fn;
    void                *fw_ctx;
    struct udrv_rx_ring *rx_ring;
    size_t               rx_ring_pages;
    void                *pool_free[UDRV_POOL_BUCKETS];
    void                *pool_slabs[UDRV_POOL_MAX_SLABS];
    size_t               pool_slab_count;
    void                *page1_free;
    struct udrv_page1_chunk page1_chunks[UDRV_PAGE1_MAX_CHUNKS];
    size_t               page1_chunk_count;
    EFI_PCI_IO_PROTOCOL *freelist_pci_io;
    struct udrv_dma_map  dma_maps[UDRV_MAX_DMA_MAPS];
    size_t               dma_map_high_water;
    int                  dma_logged;
    uint64_t             tsc_start;
    uint64_t             tsc_per_us;
    uint64_t             rx_count;
    uint64_t             tx_count;
};

struct udrv_module {
    struct udrv_loaded_elf elf;
    struct udrv_host_state state;
    struct dde_host_ops    ops;
    struct dde_driver_api  api;
    int                    active;
    int                    probed;
};

struct udrv_net {
    struct udrv_module           mod;
    uint8_t                      mac[6];
    int                          is_snp;
    int                          snp_exclusive;
    EFI_HANDLE                   snp_handle;
    EFI_HANDLE                   image_handle;
    EFI_SIMPLE_NETWORK_PROTOCOL *snp;
    uint8_t                      snp_tx_buf[2048];
};

struct udrv_fs {
    struct udrv_module    mod;
    struct udrv_block_dev dev;
    int                   mounted;
    void                 *sfs_instance;
};

extern int32_t udrv_sfs_install_internal(EFI_BOOT_SERVICES *bs, struct udrv_fs *fs,
                                         EFI_HANDLE *inout_handle, void **out_instance);
extern int32_t udrv_sfs_uninstall_internal(void *instance);

static const EFI_GUID g_host_snp_guid = EFI_SIMPLE_NETWORK_PROTOCOL_GUID;

static inline uint64_t read_tsc(void)
{
    uint32_t lo = 0, hi = 0;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static void init_clock(struct udrv_host_state *st, EFI_BOOT_SERVICES *bs)
{
    uint64_t t0 = read_tsc();
    bs->Stall(5000);
    uint64_t per_us = (read_tsc() - t0) / 5000ULL;
    st->tsc_per_us = per_us ? per_us : 1ULL;
    st->tsc_start = read_tsc();
}

static void *alloc_zeroed(EFI_BOOT_SERVICES *bs, size_t size)
{
    void *mem = NULL;
    if (!bs || EFI_ERROR(bs->AllocatePool(EfiBootServicesData, size, &mem)) || !mem) {
        return NULL;
    }
    memset(mem, 0, size);
    return mem;
}

/* ---- DdeHostOps callbacks (SysV AMD64 ABI) ---- */

static void UDRV_SYSV_ABI host_log(void *ctx, uint32_t level, const char *msg, size_t len)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (st && st->log_fn && msg && len) {
        st->log_fn(st->log_ctx, level, msg, len);
    }
}

static void log_dma_hex(struct udrv_host_state *st, const char *prefix,
                        uint64_t a, uint64_t b, uint64_t c)
{
    if (!st || !st->log_fn) {
        return;
    }
    static const char hex[] = "0123456789abcdef";
    char buf[128];
    size_t pos = 0;
    while (prefix[pos] && pos < 48u) {
        buf[pos] = prefix[pos];
        pos++;
    }
    uint64_t vals[3] = { a, b, c };
    for (int v = 0; v < 3; ++v) {
        buf[pos++] = ' ';
        buf[pos++] = '0';
        buf[pos++] = 'x';
        for (int s = 60; s >= 0; s -= 4) {
            buf[pos++] = hex[(vals[v] >> s) & 0xFu];
        }
    }
    buf[pos++] = '\n';
    st->log_fn(st->log_ctx, 2u, buf, pos);
}

static void *alloc_dma_pages_raw(struct udrv_host_state *st, size_t pages)
{
    if (!st || !st->bs || pages == 0 || pages > SIZE_MAX / 4096u) {
        return NULL;
    }
    size_t slot = UDRV_MAX_DMA_MAPS;
    for (size_t i = 0; i < UDRV_MAX_DMA_MAPS; ++i) {
        if (!st->dma_maps[i].used) {
            slot = i;
            break;
        }
    }
    if (slot == UDRV_MAX_DMA_MAPS) {
        return NULL;
    }
    void *ptr = NULL;
    void *mapping = NULL;
    EFI_PHYSICAL_ADDRESS dev_addr = 0;
    uint8_t via_pci = 0;
    uint8_t mapped = 0;

    if (st->pci_io && st->pci_io->AllocateBuffer && st->pci_io->Map) {
        EFI_STATUS arc = st->pci_io->AllocateBuffer(
            st->pci_io, AllocateAnyPages, EfiBootServicesData,
            (UINTN)pages, &ptr, 0ULL);
        if (EFI_ERROR(arc) || !ptr) {
            return NULL;
        }
        via_pci = 1;
        UINTN req_bytes = (UINTN)(pages * 4096u);
        UINTN nbytes = req_bytes;
        EFI_STATUS mrc = st->pci_io->Map(
            st->pci_io, EfiPciIoOperationBusMasterCommonBuffer,
            ptr, &nbytes, &dev_addr, &mapping);
        if (EFI_ERROR(mrc) || nbytes < req_bytes) {
            if (!EFI_ERROR(mrc) && mapping && st->pci_io->Unmap) {
                (void)st->pci_io->Unmap(st->pci_io, mapping);
            }
            if (st->pci_io->FreeBuffer) {
                (void)st->pci_io->FreeBuffer(st->pci_io, (UINTN)pages, ptr);
            }
            if (!st->dma_logged) {
                st->dma_logged = 1;
                log_dma_hex(st, "host: pci dma map err",
                            (uint64_t)mrc, (uint64_t)(uintptr_t)ptr,
                            (uint64_t)pages);
            }
            return NULL;
        }
        mapped = 1;
        if (!st->dma_logged) {
            st->dma_logged = 1;
            log_dma_hex(st, "host: pci dma map ok",
                        (uint64_t)(uintptr_t)ptr, (uint64_t)dev_addr,
                        (uint64_t)pages);
        }
    }

    if (!ptr) {
        EFI_PHYSICAL_ADDRESS addr = 0xFFFFFFFFULL;
        if (EFI_ERROR(st->bs->AllocatePages(AllocateMaxAddress, EfiBootServicesData,
                                            (UINTN)pages, &addr)) || addr == 0) {
            addr = 0;
            if (EFI_ERROR(st->bs->AllocatePages(AllocateAnyPages, EfiBootServicesData,
                                                (UINTN)pages, &addr)) || addr == 0) {
                return NULL;
            }
        }
        ptr = (void *)(uintptr_t)addr;
    }
    if (!mapped) {
        dev_addr = (EFI_PHYSICAL_ADDRESS)(uintptr_t)ptr;
    }

    st->dma_maps[slot].host = ptr;
    st->dma_maps[slot].dev = dev_addr;
    st->dma_maps[slot].pages = pages;
    st->dma_maps[slot].mapping = mapping;
    st->dma_maps[slot].pci_io = st->pci_io;
    st->dma_maps[slot].used = 1;
    st->dma_maps[slot].via_pci = via_pci;
    st->dma_maps[slot].mapped = mapped;
    if (slot + 1u > st->dma_map_high_water) {
        st->dma_map_high_water = slot + 1u;
    }

    memset(ptr, 0, pages * 4096u);
    return ptr;
}

static struct udrv_dma_map *find_dma_map_by_base(struct udrv_host_state *st, const void *base)
{
    if (!st || !base) {
        return NULL;
    }
    size_t limit = st->dma_map_high_water;
    if (limit > UDRV_MAX_DMA_MAPS) {
        limit = UDRV_MAX_DMA_MAPS;
    }
    for (size_t i = 0; i < limit; ++i) {
        if (st->dma_maps[i].used && st->dma_maps[i].host == base) {
            return &st->dma_maps[i];
        }
    }
    return NULL;
}

static void sync_freelist_pci_io(struct udrv_host_state *st)
{
    if (st->freelist_pci_io != st->pci_io) {
        for (size_t b = 0; b < UDRV_POOL_BUCKETS; ++b) {
            st->pool_free[b] = NULL;
        }
        st->page1_free = NULL;
        st->freelist_pci_io = st->pci_io;
    }
}

static void free_dma_pages_raw(struct udrv_host_state *st, void *ptr)
{
    if (!st || !st->bs || !ptr) {
        return;
    }
    for (size_t i = 0; i < UDRV_MAX_DMA_MAPS; ++i) {
        if (st->dma_maps[i].used && st->dma_maps[i].host == ptr) {
            size_t pgs = st->dma_maps[i].pages;
            void *mapping = st->dma_maps[i].mapping;
            EFI_PCI_IO_PROTOCOL *owner = st->dma_maps[i].pci_io;
            uint8_t via_pci = st->dma_maps[i].via_pci;
            uint8_t mapped = st->dma_maps[i].mapped;
            st->dma_maps[i].used = 0;
            st->dma_maps[i].host = NULL;
            st->dma_maps[i].mapping = NULL;
            st->dma_maps[i].pci_io = NULL;
            while (st->dma_map_high_water > 0 &&
                   !st->dma_maps[st->dma_map_high_water - 1u].used) {
                st->dma_map_high_water--;
            }
            if (mapped && mapping && owner && owner->Unmap) {
                (void)owner->Unmap(owner, mapping);
            }
            if (via_pci && owner && owner->FreeBuffer) {
                (void)owner->FreeBuffer(owner, (UINTN)pgs, ptr);
            } else {
                (void)st->bs->FreePages((EFI_PHYSICAL_ADDRESS)(uintptr_t)ptr, (UINTN)pgs);
            }
            return;
        }
    }
    /* Safely ignore untracked / already-freed pointers instead of corrupting UEFI FreePages. */
}

static void forget_tracked_ptr(void **arr, size_t *count, void *ptr)
{
    for (size_t i = 0; i < *count; ++i) {
        if (arr[i] == ptr) {
            arr[i] = arr[*count - 1u];
            arr[*count - 1u] = NULL;
            (*count)--;
            return;
        }
    }
}

static void forget_page1_chunk(struct udrv_page1_chunk *arr, size_t *count, void *base)
{
    for (size_t i = 0; i < *count; ++i) {
        if (arr[i].base == base) {
            arr[i] = arr[*count - 1u];
            memset(&arr[*count - 1u], 0, sizeof(arr[0]));
            (*count)--;
            return;
        }
    }
}

static void reset_pci_alloc_state(struct udrv_host_state *st, EFI_PCI_IO_PROTOCOL *pci_io)
{
    if (!st) {
        return;
    }
    for (size_t b = 0; b < UDRV_POOL_BUCKETS; ++b) {
        st->pool_free[b] = NULL;
    }
    st->page1_free = NULL;
    st->freelist_pci_io = st->pci_io;
    if (!pci_io) {
        return;
    }
    for (size_t i = 0; i < UDRV_MAX_DMA_MAPS; ++i) {
        if (st->dma_maps[i].used && st->dma_maps[i].pci_io == pci_io) {
            void *host = st->dma_maps[i].host;
            forget_tracked_ptr(st->pool_slabs, &st->pool_slab_count, host);
            forget_page1_chunk(st->page1_chunks, &st->page1_chunk_count, host);
            free_dma_pages_raw(st, host);
        }
    }
}

static void * UDRV_SYSV_ABI host_alloc_pages(void *ctx, size_t num_pages)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st) {
        return NULL;
    }
    sync_freelist_pci_io(st);
    size_t pages = num_pages ? num_pages : 1u;
    /* Carve single 4 KiB pages (e.g. RX page_pool buffers) from 1 MiB
     * pre-mapped IOMMU chunks so we use ~8 PciIo->Map() calls instead of 2048.
     */
    if (pages == 1u) {
        if (!st->page1_free) {
            if (st->page1_chunk_count >= UDRV_PAGE1_MAX_CHUNKS) {
                return alloc_dma_pages_raw(st, 1u);
            }
            uint8_t *chunk = (uint8_t *)alloc_dma_pages_raw(st, UDRV_PAGE1_CHUNK_PGS);
            if (!chunk) {
                return NULL;
            }
            struct udrv_page1_chunk *c = &st->page1_chunks[st->page1_chunk_count++];
            c->base = chunk;
            for (size_t w = 0; w < 4u; ++w) {
                c->free_bits[w] = ~0ULL;
            }
            for (size_t i = 0; i < UDRV_PAGE1_CHUNK_PGS; ++i) {
                void *pg = chunk + i * 4096u;
                *(void **)pg = st->page1_free;
                st->page1_free = pg;
            }
        }
        void *pg = st->page1_free;
        st->page1_free = *(void **)pg;
        uintptr_t p = (uintptr_t)pg;
        size_t chunk_bytes = UDRV_PAGE1_CHUNK_PGS * 4096u;
        for (size_t i = 0; i < st->page1_chunk_count; ++i) {
            uintptr_t base = (uintptr_t)st->page1_chunks[i].base;
            if (p >= base && (size_t)(p - base) < chunk_bytes) {
                size_t idx = (size_t)(p - base) / 4096u;
                st->page1_chunks[i].free_bits[idx >> 6] &= ~(1ULL << (idx & 63u));
                break;
            }
        }
        memset(pg, 0, 4096u);
        return pg;
    }
    return alloc_dma_pages_raw(st, pages);
}

static void UDRV_SYSV_ABI host_free_pages(void *ctx, void *ptr, size_t num_pages)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st || !ptr) {
        return;
    }
    sync_freelist_pci_io(st);
    uintptr_t p = (uintptr_t)ptr;
    size_t chunk_bytes = UDRV_PAGE1_CHUNK_PGS * 4096u;
    for (size_t i = 0; i < st->page1_chunk_count; ++i) {
        uintptr_t base = (uintptr_t)st->page1_chunks[i].base;
        if (p >= base && (size_t)(p - base) < chunk_bytes) {
            /* Address falls inside a 1 MiB page1 chunk: NEVER fall through to
             * free_dma_pages_raw. Only allow freeing a single page-aligned
             * currently-allocated page.
             */
            size_t off = (size_t)(p - base);
            if (num_pages != 1u || (off & 4095u) != 0u) {
                return;
            }
            size_t idx = off / 4096u;
            uint64_t mask = 1ULL << (idx & 63u);
            if ((st->page1_chunks[i].free_bits[idx >> 6] & mask) != 0ULL) {
                return;
            }
            st->page1_chunks[i].free_bits[idx >> 6] |= mask;
            struct udrv_dma_map *dm = find_dma_map_by_base(st, st->page1_chunks[i].base);
            if (dm && dm->pci_io == st->pci_io) {
                *(void **)ptr = st->page1_free;
                st->page1_free = ptr;
            }
            return;
        }
    }
    free_dma_pages_raw(st, ptr);
}

static void * UDRV_SYSV_ABI host_alloc_pool(void *ctx, size_t size, size_t align)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st || align > (1u << 20)) {
        return NULL;
    }
    sync_freelist_pci_io(st);
    size_t a = 64u;
    while (a < align) {
        a <<= 1;
    }
    /* Allocate all driver pool memory (skbs, RX frags, DMA structs) below 4 GiB
     * so 32-bit DMA controllers (e.g. MediaTek MT7921/MT7922 WFDMA) work on
     * systems with >4 GiB RAM where UEFI AllocatePool returns high addresses.
     */
    if (a == 64u && size <= (4096u - 64u)) {
        size_t b = 0;
        size_t slot_sz = 128u;
        while (b + 1u < UDRV_POOL_BUCKETS && size > (slot_sz - 64u)) {
            b++;
            slot_sz <<= 1;
        }
        if (!st->pool_free[b]) {
            if (st->pool_slab_count >= UDRV_POOL_MAX_SLABS) {
                return NULL;
            }
            uint8_t *slab = (uint8_t *)host_alloc_pages(ctx, UDRV_POOL_SLAB_PAGES);
            if (!slab) {
                return NULL;
            }
            st->pool_slabs[st->pool_slab_count++] = slab;
            size_t slab_bytes = UDRV_POOL_SLAB_PAGES * 4096u;
            for (size_t off = 0; off + slot_sz <= slab_bytes; off += slot_sz) {
                void *slot = slab + off;
                *(void **)slot = st->pool_free[b];
                st->pool_free[b] = slot;
            }
        }
        uint8_t *slot = (uint8_t *)st->pool_free[b];
        st->pool_free[b] = *(void **)slot;
        uint8_t *user = slot + 64u;
        memset(user, 0, slot_sz - 64u);
        struct udrv_pool_hdr *hdr = ((struct udrv_pool_hdr *)user) - 1;
        hdr->magic = UDRV_POOL_SLAB_MAGIC;
        hdr->meta = b;
        hdr->raw = slot;
        return user;
    }

    if (size > SIZE_MAX - a - sizeof(struct udrv_pool_hdr) - 4095u) {
        return NULL;
    }
    size_t pages = (size + a + sizeof(struct udrv_pool_hdr) + 4095u) / 4096u;
    void *raw = host_alloc_pages(ctx, pages);
    if (!raw) {
        return NULL;
    }
    uintptr_t user = ((uintptr_t)raw + sizeof(struct udrv_pool_hdr) + (a - 1u)) & ~(uintptr_t)(a - 1u);
    struct udrv_pool_hdr *hdr = ((struct udrv_pool_hdr *)user) - 1;
    hdr->magic = UDRV_POOL_PAGES_MAGIC;
    hdr->meta = pages;
    hdr->raw = raw;
    return (void *)user;
}

static void UDRV_SYSV_ABI host_free_pool(void *ctx, void *ptr)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st || !ptr) {
        return;
    }
    sync_freelist_pci_io(st);
    uintptr_t p = (uintptr_t)ptr;
    if ((p & (_Alignof(struct udrv_pool_hdr) - 1u)) != 0u) {
        return;
    }
    size_t limit = st->dma_map_high_water;
    if (limit > UDRV_MAX_DMA_MAPS) {
        limit = UDRV_MAX_DMA_MAPS;
    }
    size_t map_idx = UDRV_MAX_DMA_MAPS;
    uintptr_t base = 0;
    size_t len = 0;
    for (size_t i = 0; i < limit; ++i) {
        if (!st->dma_maps[i].used || !st->dma_maps[i].host) {
            continue;
        }
        uintptr_t b = (uintptr_t)st->dma_maps[i].host;
        size_t l = st->dma_maps[i].pages * 4096u;
        if (p >= b && (size_t)(p - b) >= sizeof(struct udrv_pool_hdr) &&
            (size_t)(p - b) <= l) {
            map_idx = i;
            base = b;
            len = l;
            break;
        }
    }
    if (map_idx == UDRV_MAX_DMA_MAPS) {
        return;
    }
    struct udrv_pool_hdr *hdr = ((struct udrv_pool_hdr *)ptr) - 1;
    uint64_t magic = hdr->magic;
    uint64_t meta = hdr->meta;
    void *raw = hdr->raw;
    if (!raw) {
        return;
    }
    uintptr_t r = (uintptr_t)raw;
    if (magic == UDRV_POOL_SLAB_MAGIC && meta < UDRV_POOL_BUCKETS) {
        size_t slot_sz = (size_t)128u << meta;
        if (r < base || (size_t)(r - base) >= len ||
            len - (size_t)(r - base) < slot_sz ||
            ((size_t)(r - base) % slot_sz) != 0u ||
            (size_t)(p - base) < 64u || r + 64u != p) {
            return;
        }
        hdr->magic = 0;
        if (st->dma_maps[map_idx].pci_io == st->pci_io) {
            *(void **)raw = st->pool_free[meta];
            st->pool_free[meta] = raw;
        }
    } else if (magic == UDRV_POOL_PAGES_MAGIC && meta > 0 &&
               meta <= st->dma_maps[map_idx].pages) {
        size_t meta_pages = (size_t)meta;
        if (r < base || r >= p || ((size_t)(r - base) & 4095u) != 0u) {
            return;
        }
        size_t r_page_off = (size_t)(r - base) / 4096u;
        if (r_page_off > st->dma_maps[map_idx].pages - meta_pages) {
            return;
        }
        if (meta_pages > 1u && (r != base || meta_pages != st->dma_maps[map_idx].pages)) {
            return;
        }
        if ((size_t)(p - r) > meta_pages * 4096u) {
            return;
        }
        hdr->magic = 0;
        host_free_pages(ctx, raw, meta_pages);
    }
}

static uint64_t UDRV_SYSV_ABI host_dma_addr(void *ctx, const void *cpu_addr)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    uintptr_t p = (uintptr_t)cpu_addr;
    if (!st || !cpu_addr) {
        return (uint64_t)p;
    }
    size_t limit = st->dma_map_high_water;
    if (limit > UDRV_MAX_DMA_MAPS) {
        limit = UDRV_MAX_DMA_MAPS;
    }
    for (size_t i = 0; i < limit; ++i) {
        if (!st->dma_maps[i].used) {
            continue;
        }
        if (st->dma_maps[i].mapped && st->dma_maps[i].pci_io != st->pci_io) {
            continue;
        }
        uintptr_t base = (uintptr_t)st->dma_maps[i].host;
        size_t len = st->dma_maps[i].pages * 4096u;
        if (p >= base && (size_t)(p - base) < len) {
            return (uint64_t)(st->dma_maps[i].dev + (EFI_PHYSICAL_ADDRESS)(p - base));
        }
    }
    return (uint64_t)p;
}

static uint64_t UDRV_SYSV_ABI host_time_us(void *ctx)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    return st ? (read_tsc() - st->tsc_start) / st->tsc_per_us : 0;
}

static void UDRV_SYSV_ABI host_stall_us(void *ctx, uint64_t us)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (st) {
        st->bs->Stall(us);
    }
}

static uint32_t UDRV_SYSV_ABI host_pci_read_cfg(void *pci_handle, uint32_t offset, uint32_t width)
{
    return udrv_pci_read_cfg((EFI_PCI_IO_PROTOCOL *)pci_handle, offset, width);
}

static void UDRV_SYSV_ABI host_pci_write_cfg(void *pci_handle, uint32_t offset, uint32_t width, uint32_t val)
{
    udrv_pci_write_cfg((EFI_PCI_IO_PROTOCOL *)pci_handle, offset, width, val);
}

static int32_t UDRV_SYSV_ABI host_pci_enable(void *pci_handle)
{
    return udrv_pci_enable_io_mem_bm((EFI_PCI_IO_PROTOCOL *)pci_handle);
}

static void UDRV_SYSV_ABI host_rx_packet(void *ctx, const uint8_t *data, size_t len)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st || !data || len == 0 || len > UDRV_RX_MAX_FRAME) {
        return;
    }
    struct udrv_rx_ring *ring = st->rx_ring;
    if (!ring || ring->count >= UDRV_RX_RING_CAP) {
        return;
    }
    struct udrv_rx_slot *slot = &ring->slots[ring->tail];
    slot->len = (uint16_t)len;
    memcpy(slot->data, data, len);
    ring->tail = (ring->tail + 1u) % UDRV_RX_RING_CAP;
    ring->count++;
    st->rx_count++;
}

static int32_t UDRV_SYSV_ABI host_read_firmware(void *ctx, const char *name,
                                                uint8_t **out_data, size_t *out_len)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st || !name || !out_data || !out_len) {
        return -22;
    }
    if (!st->fw_fn) {
        return -2;
    }
    uint8_t *raw = NULL;
    size_t len = 0;
    int32_t rc = st->fw_fn(st->fw_ctx, name, &raw, &len);
    if (rc != 0) {
        return rc;
    }
    if ((!raw && len > 0) || len > (SIZE_MAX / 2u) ||
        len > SIZE_MAX - 64u - sizeof(struct udrv_pool_hdr) - 4095u) {
        if (raw && st->bs && st->bs->FreePool) {
            st->bs->FreePool(raw);
        }
        return -22;
    }
    uint8_t *copy = (uint8_t *)host_alloc_pool(ctx, len ? len : 1u, 64u);
    if (copy && raw && len > 0) {
        memcpy(copy, raw, len);
    }
    if (raw && st->bs && st->bs->FreePool) {
        st->bs->FreePool(raw);
    }
    if (!copy) {
        return -12;
    }
    *out_data = copy;
    *out_len = len;
    return 0;
}

static int32_t UDRV_SYSV_ABI host_block_info(void *ctx, uint64_t *out_byte_size,
                                             uint32_t *out_block_size)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st || !st->block_dev) {
        return -19; /* -ENODEV */
    }
    if (out_byte_size) {
        *out_byte_size = st->block_dev->byte_size;
    }
    if (out_block_size) {
        *out_block_size = st->block_dev->block_size;
    }
    return 0;
}

static int32_t UDRV_SYSV_ABI host_block_read(void *ctx, uint64_t byte_offset,
                                             void *buf, size_t len)
{
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st || !st->block_dev) {
        return -19;
    }
    return udrv_block_read(st->bs, st->block_dev, byte_offset, buf, len);
}

static int32_t UDRV_SYSV_ABI host_block_write(void *ctx, uint64_t byte_offset,
                                              const void *buf, size_t len)
{
    (void)ctx; (void)byte_offset; (void)buf; (void)len;
    return -30; /* -EROFS (read-only milestone) */
}

static void make_pci_desc(const struct udrv_pci_dev *pci, struct dde_pci_desc *desc)
{
    memset(desc, 0, sizeof(*desc));
    desc->pci_handle = (void *)pci->pci_io;
    desc->vendor = pci->vendor;
    desc->device = pci->device;
    desc->subsys_vendor = pci->subsys_vendor;
    desc->subsys_device = pci->subsys_device;
    desc->class_rev = pci->class_rev;
    desc->bus = pci->bus;
    desc->devfn = pci->devfn;
    memcpy(desc->bar_addr, pci->bar_addr, sizeof(desc->bar_addr));
    memcpy(desc->bar_len, pci->bar_len, sizeof(desc->bar_len));
    memcpy(desc->bar_flags, pci->bar_flags, sizeof(desc->bar_flags));
}

typedef int32_t (UDRV_SYSV_ABI *dde_entry_fn)(const struct dde_host_ops *, struct dde_driver_api *);

static void teardown_module_inplace(struct udrv_module *mod)
{
    if (!mod) {
        return;
    }
    if (mod->active) {
        mod->active = 0;
        if (mod->api.shutdown) {
            mod->api.shutdown();
        }
    }
    if (mod->state.rx_ring && mod->state.bs) {
        mod->state.bs->FreePages((EFI_PHYSICAL_ADDRESS)(uintptr_t)mod->state.rx_ring,
                                 mod->state.rx_ring_pages);
        mod->state.rx_ring = NULL;
    }
    if (mod->state.bs) {
        for (size_t i = 0; i < UDRV_MAX_DMA_MAPS; ++i) {
            if (mod->state.dma_maps[i].used && mod->state.dma_maps[i].host) {
                free_dma_pages_raw(&mod->state, mod->state.dma_maps[i].host);
            }
        }
        mod->state.pool_slab_count = 0;
        for (size_t b = 0; b < UDRV_POOL_BUCKETS; ++b) {
            mod->state.pool_free[b] = NULL;
        }
        mod->state.page1_chunk_count = 0;
        mod->state.page1_free = NULL;
        mod->state.freelist_pci_io = NULL;
    }
    udrv_elf_unload(&mod->elf);
}

static int init_module_inplace(struct udrv_module *mod,
                               EFI_BOOT_SERVICES *bs,
                               const void *elf_bytes, size_t elf_len,
                               udrv_log_fn log_fn, void *log_ctx,
                               udrv_fw_fn fw_fn, void *fw_ctx,
                               int alloc_rx_ring)
{
    memset(mod, 0, sizeof(*mod));
    if (udrv_elf_load(bs, elf_bytes, elf_len, &mod->elf) != 0) {
        return -1;
    }
    mod->state.bs = bs;
    mod->state.log_fn = log_fn;
    mod->state.log_ctx = log_ctx;
    mod->state.fw_fn = fw_fn;
    mod->state.fw_ctx = fw_ctx;
    init_clock(&mod->state, bs);

    if (alloc_rx_ring) {
        size_t pages = (sizeof(struct udrv_rx_ring) + 4095u) / 4096u;
        EFI_PHYSICAL_ADDRESS addr = 0;
        if (EFI_ERROR(bs->AllocatePages(AllocateAnyPages, EfiBootServicesData, pages, &addr)) ||
            addr == 0) {
            goto fail;
        }
        mod->state.rx_ring = (struct udrv_rx_ring *)(uintptr_t)addr;
        mod->state.rx_ring_pages = pages;
        memset(mod->state.rx_ring, 0, pages * 4096u);
    }

    mod->ops = (struct dde_host_ops){
        .abi_version = UEFI_DRIVERS_ABI_VERSION,
        .flags = DDE_HOST_FLAG_DMA_ADDR | DDE_HOST_FLAG_BLOCK_IO,
        .ctx = &mod->state,
        .log = host_log,
        .alloc_pages = host_alloc_pages,
        .free_pages = host_free_pages,
        .alloc_pool = host_alloc_pool,
        .free_pool = host_free_pool,
        .time_us = host_time_us,
        .stall_us = host_stall_us,
        .pci_read_cfg = host_pci_read_cfg,
        .pci_write_cfg = host_pci_write_cfg,
        .pci_enable_io_mem_bm = host_pci_enable,
        .rx_packet = host_rx_packet,
        .read_firmware = host_read_firmware,
        .dma_addr = host_dma_addr,
        .block_info = host_block_info,
        .block_read = host_block_read,
        .block_write = host_block_write,
    };

    dde_entry_fn entry = (dde_entry_fn)mod->elf.entry_addr;
    if (entry(&mod->ops, &mod->api) != 0 ||
        mod->api.abi_version != UEFI_DRIVERS_ABI_VERSION ||
        (mod->api.driver_count == 0 && mod->api.is_fs == 0)) {
        goto fail;
    }
    mod->active = 1;
    return 0;

fail:
    teardown_module_inplace(mod);
    return -1;
}

/* ---- Public module API ---- */

struct udrv_module *udrv_module_load(EFI_BOOT_SERVICES *bs,
                                     const void *elf_bytes, size_t elf_len,
                                     udrv_log_fn log_fn, void *log_ctx,
                                     udrv_fw_fn fw_fn, void *fw_ctx)
{
    if (!bs || !elf_bytes || elf_len == 0) {
        return NULL;
    }
    struct udrv_module *mod = (struct udrv_module *)alloc_zeroed(bs, sizeof(*mod));
    if (!mod) {
        return NULL;
    }
    if (init_module_inplace(mod, bs, elf_bytes, elf_len, log_fn, log_ctx, fw_fn, fw_ctx, 0) != 0) {
        bs->FreePool(mod);
        return NULL;
    }
    return mod;
}

uint32_t udrv_module_driver_count(const struct udrv_module *mod)
{
    return mod ? mod->api.driver_count : 0u;
}

int udrv_module_is_wifi(const struct udrv_module *mod)
{
    return (mod && mod->api.is_wifi != 0u) ? 1 : 0;
}

static int32_t try_probe_pci_device(struct udrv_module *mod, const struct udrv_pci_dev *pci)
{
    if (!mod || !pci || !mod->api.probe_pci) {
        return -22;
    }
    if (mod->probed) {
        return -16; /* -EBUSY: module already bound to an active device */
    }
    reset_pci_alloc_state(&mod->state, mod->state.pci_io);
    mod->state.pci_io = pci->pci_io;
    mod->state.freelist_pci_io = pci->pci_io;
    struct dde_pci_desc desc;
    make_pci_desc(pci, &desc);
    int32_t rc = mod->api.probe_pci(&desc);
    if (rc == 0) {
        mod->probed = 1;
    } else {
        reset_pci_alloc_state(&mod->state, pci->pci_io);
        mod->state.pci_io = NULL;
        mod->state.freelist_pci_io = NULL;
    }
    return rc;
}

int32_t udrv_module_try_probe(struct udrv_module *mod, const struct udrv_pci_dev *pci)
{
    return try_probe_pci_device(mod, pci);
}

void udrv_module_shutdown(struct udrv_module *mod)
{
    if (!mod) {
        return;
    }
    EFI_BOOT_SERVICES *bs = mod->state.bs;
    teardown_module_inplace(mod);
    if (bs) {
        bs->FreePool(mod);
    }
}

/* ---- Native UEFI SNP helpers ---- */

static EFI_SIMPLE_NETWORK_PROTOCOL *open_snp_protocol(EFI_BOOT_SERVICES *bs,
                                                      EFI_HANDLE image_handle,
                                                      size_t index,
                                                      EFI_HANDLE *out_handle,
                                                      int *out_exclusive)
{
    UINTN num_handles = 0;
    EFI_HANDLE *handles = NULL;
    if (EFI_ERROR(bs->LocateHandleBuffer(ByProtocol, &g_host_snp_guid, NULL,
                                         &num_handles, &handles)) || !handles) {
        return NULL;
    }
    EFI_HANDLE h = (index < (size_t)num_handles) ? handles[index] : NULL;
    bs->FreePool(handles);
    if (!h) {
        return NULL;
    }

    void *iface = NULL;
    int excl = 1;
    if (EFI_ERROR(bs->OpenProtocol(h, &g_host_snp_guid, &iface, image_handle, NULL,
                                   EFI_OPEN_PROTOCOL_EXCLUSIVE)) || !iface) {
        excl = 0;
        if (EFI_ERROR(bs->HandleProtocol(h, &g_host_snp_guid, &iface)) || !iface) {
            return NULL;
        }
    }
    *out_handle = h;
    *out_exclusive = excl;
    return (EFI_SIMPLE_NETWORK_PROTOCOL *)iface;
}

static int snp_send_frame(struct udrv_net *net, const uint8_t *frame, size_t len)
{
    if (!net->snp || len > sizeof(net->snp_tx_buf)) {
        return 0;
    }
    /* Drain any stale TX completion before touching snp_tx_buf. */
    for (int d = 0; d < 64; ++d) {
        void *stale = NULL;
        if (EFI_ERROR(net->snp->GetStatus(net->snp, NULL, &stale)) || !stale) {
            break;
        }
    }
    size_t wire_len = len < 60u ? 60u : len;
    memcpy(net->snp_tx_buf, frame, len);
    if (wire_len > len) {
        memset(net->snp_tx_buf + len, 0, wire_len - len);
    }
    for (int tries = 0; tries < 200000; ++tries) {
        void *tx_done = NULL;
        (void)net->snp->GetStatus(net->snp, NULL, &tx_done);
        if (!EFI_ERROR(net->snp->Transmit(net->snp, 0, wire_len, net->snp_tx_buf,
                                          NULL, NULL, NULL))) {
            tx_done = NULL;
            for (int r = 0; r < 200000 && tx_done != (void *)net->snp_tx_buf; ++r) {
                tx_done = NULL;
                (void)net->snp->GetStatus(net->snp, NULL, &tx_done);
            }
            net->mod.state.tx_count++;
            return 1;
        }
    }
    return 0;
}

/* ---- Public network / Wi-Fi API ---- */

struct udrv_net *udrv_net_open_with_fw(EFI_BOOT_SERVICES *bs,
                                       const void *elf_bytes, size_t elf_len,
                                       const struct udrv_pci_dev *devs, size_t num_devs,
                                       udrv_log_fn log_fn, void *log_ctx,
                                       udrv_fw_fn fw_fn, void *fw_ctx)
{
    if (!bs || !elf_bytes || elf_len == 0 || !devs || num_devs == 0) {
        return NULL;
    }
    struct udrv_net *net = (struct udrv_net *)alloc_zeroed(bs, sizeof(*net));
    if (!net) {
        return NULL;
    }
    if (init_module_inplace(&net->mod, bs, elf_bytes, elf_len,
                            log_fn, log_ctx, fw_fn, fw_ctx, 1) != 0) {
        bs->FreePool(net);
        return NULL;
    }

    int probed = 0;
    for (size_t i = 0; i < num_devs && net->mod.api.probe_pci; ++i) {
        if (try_probe_pci_device(&net->mod, &devs[i]) == 0) {
            probed = 1;
            break;
        }
    }
    if (!probed) {
        teardown_module_inplace(&net->mod);
        bs->FreePool(net);
        return NULL;
    }
    if (net->mod.api.get_mac) {
        (void)net->mod.api.get_mac(net->mac);
    }
    return net;
}

struct udrv_net *udrv_net_open(EFI_BOOT_SERVICES *bs,
                               const void *elf_bytes, size_t elf_len,
                               const struct udrv_pci_dev *devs, size_t num_devs,
                               udrv_log_fn log_fn, void *log_ctx)
{
    return udrv_net_open_with_fw(bs, elf_bytes, elf_len, devs, num_devs,
                                 log_fn, log_ctx, NULL, NULL);
}

struct udrv_net *udrv_net_open_snp(EFI_BOOT_SERVICES *bs,
                                   EFI_HANDLE image_handle,
                                   size_t index)
{
    if (!bs) {
        return NULL;
    }
    EFI_HANDLE snp_handle = NULL;
    int exclusive = 0;
    EFI_SIMPLE_NETWORK_PROTOCOL *snp = open_snp_protocol(bs, image_handle, index,
                                                         &snp_handle, &exclusive);
    if (!snp) {
        return NULL;
    }
    if (snp->Mode && snp->Mode->State == 0u) {
        EFI_STATUS st = snp->Start ? snp->Start(snp) : EFI_UNSUPPORTED;
        if (EFI_ERROR(st) && st != EFI_ALREADY_STARTED) {
            if (exclusive && bs->CloseProtocol) {
                (void)bs->CloseProtocol(snp_handle, &g_host_snp_guid, image_handle, NULL);
            }
            return NULL;
        }
    }
    if (snp->Mode && snp->Mode->State == 1u) {
        EFI_STATUS st = snp->Initialize ? snp->Initialize(snp, 0, 0) : EFI_UNSUPPORTED;
        if (EFI_ERROR(st) && st != EFI_ALREADY_STARTED) {
            if (exclusive && bs->CloseProtocol) {
                (void)bs->CloseProtocol(snp_handle, &g_host_snp_guid, image_handle, NULL);
            }
            return NULL;
        }
    }
    (void)snp->ReceiveFilters(snp,
                              EFI_SIMPLE_NETWORK_RECEIVE_UNICAST |
                              EFI_SIMPLE_NETWORK_RECEIVE_BROADCAST,
                              0, 0, 0, NULL);

    struct udrv_net *net = (struct udrv_net *)alloc_zeroed(bs, sizeof(*net));
    if (!net) {
        if (exclusive && bs->CloseProtocol) {
            (void)bs->CloseProtocol(snp_handle, &g_host_snp_guid, image_handle, NULL);
        }
        return NULL;
    }
    net->mod.state.bs = bs;
    init_clock(&net->mod.state, bs);
    net->is_snp = 1;
    net->snp_exclusive = exclusive;
    net->snp_handle = snp_handle;
    net->image_handle = image_handle;
    net->snp = snp;
    if (snp->Mode) {
        memcpy(net->mac, snp->Mode->CurrentAddress.Addr, 6);
    }
    return net;
}

void udrv_net_mac(const struct udrv_net *net, uint8_t out_mac[6])
{
    if (net && out_mac) {
        memcpy(out_mac, net->mac, 6);
    }
}

int udrv_net_is_wifi(const struct udrv_net *net)
{
    return (net && !net->is_snp && net->mod.api.is_wifi != 0u) ? 1 : 0;
}

int udrv_net_is_native_snp(const struct udrv_net *net)
{
    return (net && net->is_snp != 0) ? 1 : 0;
}

int udrv_net_link_up(struct udrv_net *net)
{
    if (!net) {
        return 0;
    }
    if (net->is_snp) {
        if (!net->snp) return 0;
        uint32_t irq = 0;
        void *tx_done = NULL;
        (void)net->snp->GetStatus(net->snp, &irq, &tx_done);
        return (!net->snp->Mode || !net->snp->Mode->MediaPresentSupported ||
                net->snp->Mode->MediaPresent) ? 1 : 0;
    }
    return (net->mod.api.link_up && net->mod.api.link_up() != 0) ? 1 : 0;
}

int32_t udrv_net_poll(struct udrv_net *net)
{
    if (!net) {
        return -22;
    }
    if (net->is_snp) {
        void *tx_done = NULL;
        if (net->snp) (void)net->snp->GetStatus(net->snp, NULL, &tx_done);
        return 0;
    }
    return net->mod.api.poll ? net->mod.api.poll() : -22;
}

int udrv_net_send_raw(struct udrv_net *net, const uint8_t *frame, size_t len)
{
    if (!net || !frame || len == 0) {
        return 0;
    }
    if (net->is_snp) {
        return snp_send_frame(net, frame, len);
    }
    if (net->mod.api.tx_packet && net->mod.api.tx_packet(frame, len) == 0) {
        net->mod.state.tx_count++;
        return 1;
    }
    return 0;
}

size_t udrv_net_recv_raw(struct udrv_net *net, uint8_t *out_buf, size_t buf_cap)
{
    if (!net || !out_buf || buf_cap == 0) {
        return 0;
    }
    if (net->is_snp) {
        UINTN hdr_sz = 0, buf_sz = buf_cap;
        if (!net->snp || EFI_ERROR(net->snp->Receive(net->snp, &hdr_sz, &buf_sz, out_buf,
                                                     NULL, NULL, NULL))) {
            return 0;
        }
        if (buf_sz == 0 || buf_sz > buf_cap) {
            return 0;
        }
        net->mod.state.rx_count++;
        return (size_t)buf_sz;
    }
    struct udrv_rx_ring *ring = net->mod.state.rx_ring;
    if (!ring) {
        return 0;
    }
    if (ring->count == 0) {
        udrv_net_poll(net);
        if (ring->count == 0) return 0;
    }
    struct udrv_rx_slot *slot = &ring->slots[ring->head];
    size_t n = slot->len < buf_cap ? slot->len : buf_cap;
    memcpy(out_buf, slot->data, n);
    ring->head = (ring->head + 1u) % UDRV_RX_RING_CAP;
    ring->count--;
    return n;
}

uint64_t udrv_net_now_ms(const struct udrv_net *net)
{
    if (!net) return 0;
    return (read_tsc() - net->mod.state.tsc_start) / (net->mod.state.tsc_per_us * 1000ULL);
}

void udrv_net_stats(const struct udrv_net *net, uint64_t *rx_count, uint64_t *tx_count)
{
    if (!net) return;
    if (rx_count) *rx_count = net->mod.state.rx_count;
    if (tx_count) *tx_count = net->mod.state.tx_count;
}

int32_t udrv_net_wifi_scan(struct udrv_net *net, struct dde_wifi_bss *out_bss, size_t max_bss)
{
    if (!net || !out_bss || max_bss == 0 || !net->mod.api.wifi_scan) return -22;
    return net->mod.api.wifi_scan(out_bss, max_bss);
}

int32_t udrv_net_wifi_connect(struct udrv_net *net,
                              const char *ssid, size_t ssid_len,
                              const char *passphrase, size_t pass_len)
{
    if (!net || !ssid || (!passphrase && pass_len > 0) || !net->mod.api.wifi_connect) return -22;
    return net->mod.api.wifi_connect((const uint8_t *)ssid, ssid_len,
                                     (const uint8_t *)passphrase, pass_len);
}

int32_t udrv_net_wifi_disconnect(struct udrv_net *net)
{
    return (net && net->mod.api.wifi_disconnect) ? net->mod.api.wifi_disconnect() : -22;
}

int32_t udrv_net_wifi_status(struct udrv_net *net, struct dde_wifi_status *out_status)
{
    return (net && out_status && net->mod.api.wifi_status) ? net->mod.api.wifi_status(out_status) : -22;
}

void udrv_net_close(struct udrv_net *net)
{
    if (!net) return;
    EFI_BOOT_SERVICES *bs = net->mod.state.bs;
    if (net->is_snp) {
        if (net->snp_exclusive && bs && bs->CloseProtocol) {
            (void)bs->CloseProtocol(net->snp_handle, &g_host_snp_guid, net->image_handle, NULL);
        }
    } else {
        teardown_module_inplace(&net->mod);
    }
    if (bs) bs->FreePool(net);
}

/* ---- Public Linux filesystem (.udrv) API ---- */

struct udrv_fs *udrv_fs_open(EFI_BOOT_SERVICES *bs,
                             const void *elf_bytes, size_t elf_len,
                             const struct udrv_block_dev *dev,
                             uint32_t mount_flags,
                             udrv_log_fn log_fn, void *log_ctx)
{
    if (!bs || !elf_bytes || elf_len == 0 || !dev || !dev->block_io) {
        return NULL;
    }
    struct udrv_fs *fs = (struct udrv_fs *)alloc_zeroed(bs, sizeof(*fs));
    if (!fs) {
        return NULL;
    }
    fs->dev = *dev;
    if (init_module_inplace(&fs->mod, bs, elf_bytes, elf_len,
                            log_fn, log_ctx, NULL, NULL, 0) != 0) {
        bs->FreePool(fs);
        return NULL;
    }
    if (fs->mod.api.is_fs == 0u || !fs->mod.api.fs_mount) {
        teardown_module_inplace(&fs->mod);
        bs->FreePool(fs);
        return NULL;
    }
    fs->mod.state.block_dev = &fs->dev;
    if (fs->mod.api.fs_mount(mount_flags | DDE_FS_MOUNT_RDONLY) != 0) {
        teardown_module_inplace(&fs->mod);
        bs->FreePool(fs);
        return NULL;
    }
    fs->mounted = 1;
    return fs;
}

struct udrv_fs *udrv_fs_open_auto(EFI_BOOT_SERVICES *bs,
                                  const void *elf_bytes, size_t elf_len,
                                  const struct udrv_block_dev *devs, size_t num_devs,
                                  uint32_t mount_flags,
                                  udrv_log_fn log_fn, void *log_ctx,
                                  size_t *out_matched_idx)
{
    if (!bs || !elf_bytes || elf_len == 0 || !devs || num_devs == 0) {
        return NULL;
    }
    struct udrv_fs *fs = (struct udrv_fs *)alloc_zeroed(bs, sizeof(*fs));
    if (!fs) {
        return NULL;
    }
    if (init_module_inplace(&fs->mod, bs, elf_bytes, elf_len,
                            log_fn, log_ctx, NULL, NULL, 0) != 0) {
        bs->FreePool(fs);
        return NULL;
    }
    if (fs->mod.api.is_fs == 0u || !fs->mod.api.fs_mount) {
        teardown_module_inplace(&fs->mod);
        bs->FreePool(fs);
        return NULL;
    }
    for (size_t i = 0; i < num_devs; ++i) {
        if (!devs[i].block_io) {
            continue;
        }
        fs->dev = devs[i];
        fs->mod.state.block_dev = &fs->dev;
        if (fs->mod.api.fs_mount(mount_flags | DDE_FS_MOUNT_RDONLY) == 0) {
            fs->mounted = 1;
            if (out_matched_idx) {
                *out_matched_idx = i;
            }
            return fs;
        }
    }
    teardown_module_inplace(&fs->mod);
    bs->FreePool(fs);
    return NULL;
}

const char *udrv_fs_name(const struct udrv_fs *fs)
{
    return (fs && fs->mod.api.fs_name) ? fs->mod.api.fs_name : "";
}

uint64_t udrv_fs_byte_size(const struct udrv_fs *fs)
{
    return fs ? fs->dev.byte_size : 0ULL;
}

uint32_t udrv_fs_block_size(const struct udrv_fs *fs)
{
    return fs ? fs->dev.block_size : 0u;
}

int32_t udrv_fs_stat(struct udrv_fs *fs, const char *path, struct dde_fs_stat *out_stat)
{
    if (!fs || !fs->mounted || !path || !out_stat || !fs->mod.api.fs_stat) {
        return -22;
    }
    return fs->mod.api.fs_stat(path, out_stat);
}

int32_t udrv_fs_readdir(struct udrv_fs *fs, const char *path,
                        struct dde_fs_dirent *out_entries,
                        size_t max_entries, size_t offset)
{
    if (!fs || !fs->mounted || !path || !out_entries || max_entries == 0 ||
        !fs->mod.api.fs_readdir) {
        return -22;
    }
    return fs->mod.api.fs_readdir(path, out_entries, max_entries, offset);
}

int64_t udrv_fs_read(struct udrv_fs *fs, const char *path,
                     uint64_t offset, void *buf, size_t len)
{
    if (!fs || !fs->mounted || !path || (!buf && len > 0) || !fs->mod.api.fs_read) {
        return -22;
    }
    return fs->mod.api.fs_read(path, offset, buf, len);
}

int32_t udrv_fs_readlink(struct udrv_fs *fs, const char *path,
                         char *out_buf, size_t buf_cap)
{
    if (!fs || !fs->mounted || !path || !out_buf || buf_cap == 0 ||
        !fs->mod.api.fs_readlink) {
        return -22;
    }
    return fs->mod.api.fs_readlink(path, out_buf, buf_cap);
}

int32_t udrv_fs_install_sfs(struct udrv_fs *fs, EFI_HANDLE *inout_handle)
{
    if (!fs || !fs->mounted || !inout_handle) {
        return -22;
    }
    if (fs->sfs_instance) {
        return -16; /* -EBUSY */
    }
    return udrv_sfs_install_internal(fs->mod.state.bs, fs, inout_handle, &fs->sfs_instance);
}

int32_t udrv_fs_uninstall_sfs(struct udrv_fs *fs)
{
    if (!fs || !fs->sfs_instance) {
        return 0;
    }
    int32_t rc = udrv_sfs_uninstall_internal(fs->sfs_instance);
    if (rc != 0) {
        return rc;
    }
    fs->sfs_instance = NULL;
    return 0;
}

int32_t udrv_fs_close(struct udrv_fs *fs)
{
    if (!fs) {
        return 0;
    }
    int32_t rc = udrv_fs_uninstall_sfs(fs);
    if (rc != 0) {
        /* Keep mounted filesystem & SFS instance alive while protocol is busy. */
        return rc;
    }
    if (fs->mounted) {
        fs->mounted = 0;
        if (fs->mod.api.fs_unmount) {
            fs->mod.api.fs_unmount();
        }
    }
    EFI_BOOT_SERVICES *bs = fs->mod.state.bs;
    teardown_module_inplace(&fs->mod);
    if (bs) {
        bs->FreePool(fs);
    }
    return 0;
}
