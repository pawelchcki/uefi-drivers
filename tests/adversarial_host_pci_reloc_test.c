/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Host-runnable adversarial regression tests (ASan + UBSan clean) for:
 *   - host-c/src/host.c (pool/page allocator hardening, IOMMU isolation, SNP/FW/Wi-Fi guards)
 *   - host-c/src/pci.c  (ACPI 0x8A bounds & AddrTranslationOffset, BAR5 64-bit, PCI cmd 0xFFFF)
 *   - host-c/src/reloc_efi_x86_64.c (NULL dyn, DT_RELAENT validation, safe memcpy reads)
 */
#define _GNU_SOURCE
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "uefi_drivers.h"
#include "elf_internal.h"

/* Stubs for host-c external symbols not exercised directly in this test binary. */
int udrv_elf_load(EFI_BOOT_SERVICES *bs, const void *bytes, size_t len,
                  struct udrv_loaded_elf *out)
{
    (void)bs; (void)bytes; (void)len; (void)out;
    return -1;
}

void udrv_elf_unload(struct udrv_loaded_elf *elf)
{
    (void)elf;
}

int32_t udrv_block_read(EFI_BOOT_SERVICES *bs, const struct udrv_block_dev *dev,
                        uint64_t byte_offset, void *buf, size_t len)
{
    (void)bs; (void)dev; (void)byte_offset; (void)buf; (void)len;
    return -19;
}

int32_t udrv_sfs_install_internal(EFI_BOOT_SERVICES *bs, struct udrv_fs *fs,
                                  EFI_HANDLE *inout_handle, void **out_instance)
{
    (void)bs; (void)fs; (void)inout_handle; (void)out_instance;
    return -38;
}

int32_t udrv_sfs_uninstall_internal(void *instance)
{
    (void)instance;
    return 0;
}

/* Include implementations directly so static helpers (host_alloc_pool, host_free_pool,
 * host_alloc_pages, host_free_pages, host_dma_addr, host_read_firmware, snp_send_frame)
 * are tested without modifying production visibility.
 */
#include "../host-c/src/pci.c"
#include "../host-c/src/host.c"
#include "../host-c/src/reloc_efi_x86_64.c"

#define FAIL(fmt, ...) do { \
    fprintf(stderr, "FAIL [%s:%d]: " fmt "\n", __FILE__, __LINE__, ##__VA_ARGS__); \
    return 1; \
} while (0)

#define CHECK(cond, fmt, ...) do { \
    if (!(cond)) { FAIL(fmt, ##__VA_ARGS__); } \
} while (0)

/* ==========================================================================
 * Mock UEFI Boot Services & PCI I/O Protocol
 * ========================================================================== */

struct mock_alloc_rec {
    void  *ptr;
    size_t pages;
    int    active;
};

#define MAX_MOCK_ALLOCS 256
static struct mock_alloc_rec g_page_allocs[MAX_MOCK_ALLOCS];
static size_t g_free_pages_calls = 0;
static int    g_force_zero_alloc_pages = 0;

static EFI_STATUS EFIAPI mock_alloc_pages(EFI_ALLOCATE_TYPE type, EFI_MEMORY_TYPE mtype,
                                          UINTN pages, EFI_PHYSICAL_ADDRESS *memory)
{
    (void)type; (void)mtype;
    if (!memory || pages == 0) {
        return EFI_INVALID_PARAMETER;
    }
    if (g_force_zero_alloc_pages) {
        *memory = 0;
        return EFI_SUCCESS;
    }
    void *p = NULL;
    if (posix_memalign(&p, 4096u, (size_t)pages * 4096u) != 0 || !p) {
        return EFI_OUT_OF_RESOURCES;
    }
    memset(p, 0, (size_t)pages * 4096u);
    for (size_t i = 0; i < MAX_MOCK_ALLOCS; ++i) {
        if (!g_page_allocs[i].active) {
            g_page_allocs[i].ptr = p;
            g_page_allocs[i].pages = (size_t)pages;
            g_page_allocs[i].active = 1;
            break;
        }
    }
    *memory = (EFI_PHYSICAL_ADDRESS)(uintptr_t)p;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_free_pages(EFI_PHYSICAL_ADDRESS memory, UINTN pages)
{
    (void)pages;
    g_free_pages_calls++;
    void *p = (void *)(uintptr_t)memory;
    for (size_t i = 0; i < MAX_MOCK_ALLOCS; ++i) {
        if (g_page_allocs[i].active && g_page_allocs[i].ptr == p) {
            g_page_allocs[i].active = 0;
            free(p);
            return EFI_SUCCESS;
        }
    }
    return EFI_NOT_FOUND;
}

static EFI_STATUS EFIAPI mock_alloc_pool(EFI_MEMORY_TYPE pool_type, UINTN size, void **buf)
{
    (void)pool_type;
    if (!buf) return EFI_INVALID_PARAMETER;
    *buf = malloc(size ? (size_t)size : 1u);
    return *buf ? EFI_SUCCESS : EFI_OUT_OF_RESOURCES;
}

static EFI_STATUS EFIAPI mock_free_pool(void *buf)
{
    free(buf);
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_stall(UINTN us)
{
    (void)us;
    return EFI_SUCCESS;
}

static void reset_mock_page_allocs(void)
{
    for (size_t i = 0; i < MAX_MOCK_ALLOCS; ++i) {
        if (g_page_allocs[i].active) {
            free(g_page_allocs[i].ptr);
            g_page_allocs[i].active = 0;
        }
    }
    g_free_pages_calls = 0;
    g_force_zero_alloc_pages = 0;
}

/* Mock PCI I/O for IOMMU DMA allocation & mapping */
static const uint64_t MOCK_IOMMU_BASE = 0x00000000D0000000ULL;
static uint64_t g_mock_iommu_next = 0;
static size_t   g_pci_alloc_count = 0;
static size_t   g_pci_map_count = 0;
static size_t   g_pci_unmap_count = 0;
static size_t   g_pci_free_count = 0;

static EFI_STATUS EFIAPI mock_pci_alloc_buf(EFI_PCI_IO_PROTOCOL *This, EFI_ALLOCATE_TYPE type,
                                            EFI_MEMORY_TYPE mtype, UINTN pages,
                                            void **host_addr, uint64_t attrs)
{
    (void)This; (void)type; (void)mtype; (void)attrs;
    void *p = NULL;
    if (posix_memalign(&p, 4096u, (size_t)pages * 4096u) != 0 || !p) {
        return EFI_OUT_OF_RESOURCES;
    }
    memset(p, 0, (size_t)pages * 4096u);
    *host_addr = p;
    g_pci_alloc_count++;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_free_buf(EFI_PCI_IO_PROTOCOL *This, UINTN pages, void *host_addr)
{
    (void)This; (void)pages;
    free(host_addr);
    g_pci_free_count++;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_map(EFI_PCI_IO_PROTOCOL *This, EFI_PCI_IO_PROTOCOL_OPERATION op,
                                      void *host_addr, UINTN *num_bytes,
                                      EFI_PHYSICAL_ADDRESS *dev_addr, void **mapping)
{
    (void)This; (void)op; (void)host_addr;
    *dev_addr = MOCK_IOMMU_BASE + g_mock_iommu_next;
    g_mock_iommu_next += (*num_bytes + 4095u) & ~(UINTN)4095u;
    *mapping = (void *)(uintptr_t)(0x1000u + g_pci_map_count);
    g_pci_map_count++;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_unmap(EFI_PCI_IO_PROTOCOL *This, void *mapping)
{
    (void)This; (void)mapping;
    g_pci_unmap_count++;
    return EFI_SUCCESS;
}

static void init_mock_bs(EFI_BOOT_SERVICES *bs)
{
    memset(bs, 0, sizeof(*bs));
    bs->AllocatePages = mock_alloc_pages;
    bs->FreePages = mock_free_pages;
    bs->AllocatePool = mock_alloc_pool;
    bs->FreePool = mock_free_pool;
    bs->Stall = mock_stall;
}

static void teardown_host_state(struct udrv_host_state *st)
{
    for (size_t i = 0; i < UDRV_MAX_DMA_MAPS; ++i) {
        if (st->dma_maps[i].used && st->dma_maps[i].host) {
            free_dma_pages_raw(st, st->dma_maps[i].host);
        }
    }
    st->pool_slab_count = 0;
    for (size_t b = 0; b < UDRV_POOL_BUCKETS; ++b) {
        st->pool_free[b] = NULL;
    }
    st->page1_chunk_count = 0;
    st->page1_free = NULL;
    st->freelist_pci_io = NULL;
}

/* ==========================================================================
 * Test 1: host_free_pool hardening (guard page, no pre-ptr corruption, forged hdr)
 * ========================================================================== */
static int test_host_free_pool_hardening(void)
{
    reset_mock_page_allocs();
    EFI_BOOT_SERVICES bs;
    init_mock_bs(&bs);

    struct udrv_host_state st;
    memset(&st, 0, sizeof(st));
    st.bs = &bs;

    /* 1a. Pointer immediately after a PROT_NONE guard page: must NOT read hdr before ptr. */
    long page_sz = sysconf(_SC_PAGESIZE);
    CHECK(page_sz >= 4096, "unexpected page size %ld", page_sz);
    uint8_t *region = (uint8_t *)mmap(NULL, (size_t)page_sz * 2u,
                                      PROT_READ | PROT_WRITE,
                                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(region != MAP_FAILED, "mmap failed");
    CHECK(mprotect(region, (size_t)page_sz, PROT_NONE) == 0, "mprotect guard page failed");

    uint8_t *after_guard = region + page_sz;
    memset(after_guard, 0x5Au, 64u);
    host_free_pool(&st, after_guard);
    for (size_t i = 0; i < 64u; ++i) {
        CHECK(after_guard[i] == 0x5Au, "after_guard[%zu] modified", i);
    }
    munmap(region, (size_t)page_sz * 2u);

    /* 1b. Non-pool pointer inside a tracked dma_map: must NOT corrupt bytes before ptr. */
    uint8_t *tracked = (uint8_t *)host_alloc_pages(&st, 2u);
    CHECK(tracked != NULL, "host_alloc_pages(2) failed");
    memset(tracked, 0xA5, 8192u);
    host_free_pool(&st, tracked + 64u);
    for (size_t i = 0; i < 128u; ++i) {
        CHECK(tracked[i] == 0xA5, "tracked[%zu] corrupted (got 0x%02x)", i, tracked[i]);
    }

    /* 1c. Unaligned pointer inside tracked dma_map: must safely ignore (no UBSan). */
    host_free_pool(&st, tracked + 65u);
    for (size_t i = 0; i < 128u; ++i) {
        CHECK(tracked[i] == 0xA5, "tracked[%zu] corrupted on unaligned free", i);
    }

    /* 1d. Forged slab header with raw outside tracked dma_map: must reject without touching magic. */
    struct udrv_pool_hdr *forged = ((struct udrv_pool_hdr *)(tracked + 128u)) - 1;
    uint8_t external_buf[128];
    memset(external_buf, 0x77, sizeof(external_buf));
    forged->magic = UDRV_POOL_SLAB_MAGIC;
    forged->meta = 0;
    forged->raw = external_buf;
    host_free_pool(&st, tracked + 128u);
    CHECK(forged->magic == UDRV_POOL_SLAB_MAGIC, "forged header magic should not be cleared on reject");
    CHECK(st.pool_free[0] == NULL, "forged external raw leaked into pool_free[0]");

    /* 1e. Forged pages header with misaligned raw: must reject without touching magic. */
    forged->magic = UDRV_POOL_PAGES_MAGIC;
    forged->meta = 2;
    forged->raw = tracked + 16u;
    host_free_pool(&st, tracked + 128u);
    CHECK(forged->magic == UDRV_POOL_PAGES_MAGIC, "forged pages header should not be cleared on reject");

    host_free_pages(&st, tracked, 2u);

    /* 1f. Alignment > 1 MiB rejected cleanly. */
    CHECK(host_alloc_pool(&st, 64u, (1u << 20) + 1u) == NULL, "align > 1 MiB should return NULL");
    CHECK(host_alloc_pool(&st, 64u, (1u << 20)) != NULL, "align == 1 MiB should succeed");

    /* 1g. Valid slab & page-backed pool alloc/free + double-free safety. */
    void *s1 = host_alloc_pool(&st, 100u, 64u);
    void *s2 = host_alloc_pool(&st, 100u, 64u);
    CHECK(s1 && s2 && s1 != s2, "slab alloc failed");
    host_free_pool(&st, s1);
    host_free_pool(&st, s1); /* double-free must be ignored */
    void *s3 = host_alloc_pool(&st, 100u, 64u);
    void *s4 = host_alloc_pool(&st, 100u, 64u);
    CHECK(s3 && s4 && s3 != s4, "slab double-free caused aliasing (%p == %p)", s3, s4);

    void *big = host_alloc_pool(&st, 8192u, 4096u);
    CHECK(big != NULL && (((uintptr_t)big & 4095u) == 0u), "aligned 8 KiB pool alloc failed");
    host_free_pool(&st, big);
    host_free_pool(&st, big); /* double-free must be ignored */

    teardown_host_state(&st);
    reset_mock_page_allocs();
    return 0;
}

/* ==========================================================================
 * Test 2: host_free_pages bitmap, double-free, unaligned, multi-page, untracked
 * ========================================================================== */
static int test_host_free_pages_hardening(void)
{
    reset_mock_page_allocs();
    EFI_BOOT_SERVICES bs;
    init_mock_bs(&bs);

    struct udrv_host_state st;
    memset(&st, 0, sizeof(st));
    st.bs = &bs;

    /* 2a. Double-free of 1-page chunk allocation must NOT alias next 2 allocs. */
    void *p1 = host_alloc_pages(&st, 1u);
    void *p2 = host_alloc_pages(&st, 1u);
    CHECK(p1 && p2 && p1 != p2, "1-page alloc failed");
    memset(p2, 0xCC, 4096u);

    host_free_pages(&st, p1, 1u);
    host_free_pages(&st, p1, 1u); /* double-free must be rejected by bitmap */

    void *q1 = host_alloc_pages(&st, 1u);
    void *q2 = host_alloc_pages(&st, 1u);
    CHECK(q1 && q2 && q1 != q2, "page1 double-free caused aliasing (%p == %p)", q1, q2);

    /* 2b. Unaligned interior pointer inside chunk must be rejected. */
    void *prev_free = st.page1_free;
    host_free_pages(&st, (uint8_t *)p2 + 128u, 1u);
    CHECK(st.page1_free == prev_free, "unaligned interior ptr entered page1_free");
    for (size_t i = 0; i < 4096u; ++i) {
        CHECK(((uint8_t *)p2)[i] == 0xCC, "p2 byte %zu corrupted", i);
    }

    /* 2c. Multi-page free on chunk base must NOT free chunk or harm sibling pages. */
    CHECK(st.page1_chunk_count == 1u, "expected 1 page1 chunk");
    void *chunk_base = st.page1_chunks[0].base;
    size_t frees_before = g_free_pages_calls;
    host_free_pages(&st, chunk_base, 2u);
    host_free_pages(&st, chunk_base, UDRV_PAGE1_CHUNK_PGS);
    host_free_pages(&st, chunk_base, 0u);
    CHECK(g_free_pages_calls == frees_before,
          "multi-page free on page1 chunk base called bs->FreePages!");
    for (size_t i = 0; i < 4096u; ++i) {
        CHECK(((uint8_t *)p2)[i] == 0xCC, "sibling page p2 corrupted after multi-page free on chunk");
    }

    /* 2d. Untracked pointer free and double-free of multi-page allocation. */
    uint8_t stack_buf[8192];
    frees_before = g_free_pages_calls;
    host_free_pages(&st, stack_buf, 2u);
    CHECK(g_free_pages_calls == frees_before, "untracked ptr called bs->FreePages");

    void *m = host_alloc_pages(&st, 4u);
    CHECK(m != NULL, "4-page alloc failed");
    frees_before = g_free_pages_calls;
    host_free_pages(&st, m, 4u);
    CHECK(g_free_pages_calls == frees_before + 1u, "tracked 4-page free did not call bs->FreePages");
    host_free_pages(&st, m, 4u);
    CHECK(g_free_pages_calls == frees_before + 1u, "double-free of 4-page alloc called bs->FreePages");

    teardown_host_state(&st);
    reset_mock_page_allocs();
    return 0;
}

/* ==========================================================================
 * Test 3: IOMMU isolation across pci_io == NULL -> non-NULL transition
 * ========================================================================== */
static int test_iommu_isolation(void)
{
    reset_mock_page_allocs();
    g_mock_iommu_next = 0;
    g_pci_alloc_count = 0;
    g_pci_map_count = 0;
    g_pci_unmap_count = 0;
    g_pci_free_count = 0;

    EFI_BOOT_SERVICES bs;
    init_mock_bs(&bs);

    EFI_PCI_IO_PROTOCOL mock_pci;
    memset(&mock_pci, 0, sizeof(mock_pci));
    mock_pci.AllocateBuffer = mock_pci_alloc_buf;
    mock_pci.FreeBuffer = mock_pci_free_buf;
    mock_pci.Map = mock_pci_map;
    mock_pci.Unmap = mock_pci_unmap;

    struct udrv_host_state st;
    memset(&st, 0, sizeof(st));
    st.bs = &bs;
    st.pci_io = NULL;

    /* Pre-probe allocations (unmapped, pci_io == NULL). */
    void *p_pre = host_alloc_pages(&st, 1u);
    void *s_pre = host_alloc_pool(&st, 64u, 64u);
    CHECK(p_pre && s_pre, "pre-probe allocs failed");
    CHECK(g_pci_map_count == 0, "pre-probe alloc should not map via pci_io");

    /* Transition to active PCI device. */
    st.pci_io = &mock_pci;

    /* Free pre-probe blocks AFTER pci_io is set: must NOT recycle into PCI DMA pools! */
    host_free_pages(&st, p_pre, 1u);
    host_free_pool(&st, s_pre);

    /* Next allocations MUST come from pci_io-mapped memory, NOT p_pre / s_pre. */
    void *p_post = host_alloc_pages(&st, 1u);
    void *s_post = host_alloc_pool(&st, 64u, 64u);
    CHECK(p_post && s_post, "post-probe allocs failed");
    CHECK(p_post != p_pre, "pre-probe unmapped page recycled into PCI DMA!");
    CHECK(s_post != s_pre, "pre-probe unmapped slab recycled into PCI DMA!");
    CHECK(g_pci_alloc_count >= 2 && g_pci_map_count >= 2,
          "post-probe allocs did not allocate/map via pci_io (alloc=%zu map=%zu)",
          g_pci_alloc_count, g_pci_map_count);

    uint64_t dma_p = host_dma_addr(&st, p_post);
    uint64_t dma_s = host_dma_addr(&st, s_post);
    CHECK(dma_p >= MOCK_IOMMU_BASE && dma_p < MOCK_IOMMU_BASE + g_mock_iommu_next,
          "p_post not IOMMU-mapped (dma=0x%llx)", (unsigned long long)dma_p);
    CHECK(dma_s >= MOCK_IOMMU_BASE && dma_s < MOCK_IOMMU_BASE + g_mock_iommu_next,
          "s_post not IOMMU-mapped (dma=0x%llx)", (unsigned long long)dma_s);

    /* Verify host_dma_addr does not wrap on extreme high address. */
    const void *near_max = (const void *)(uintptr_t)(UINTPTR_MAX - 16u);
    CHECK(host_dma_addr(&st, near_max) == (uint64_t)(uintptr_t)near_max,
          "near-UINTPTR_MAX wrapped in host_dma_addr");

    teardown_host_state(&st);
    CHECK(g_pci_unmap_count == g_pci_map_count && g_pci_free_count == g_pci_alloc_count,
          "PCI DMA teardown mismatch (unmap=%zu/%zu free=%zu/%zu)",
          g_pci_unmap_count, g_pci_map_count, g_pci_free_count, g_pci_alloc_count);
    reset_mock_page_allocs();
    return 0;
}

/* ==========================================================================
 * Test 4: Extra host.c checks (addr==0, firmware NULL+len>0, SNP TX/RX/Open, Wi-Fi)
 * ========================================================================== */

static int32_t mock_fw_bad_null(void *ctx, const char *name, uint8_t **out_data, size_t *out_len)
{
    (void)ctx; (void)name;
    *out_data = NULL;
    *out_len = 32u;
    return 0;
}

static int g_snp_getstatus_calls = 0;
static int g_snp_transmit_calls = 0;
static int g_snp_post_tx_polls = 0;
static void *g_snp_expected_tx_buf = NULL;
static UINTN g_snp_recv_report_len = 0;
static EFI_STATUS g_snp_start_rc = EFI_SUCCESS;
static EFI_STATUS g_snp_init_rc = EFI_SUCCESS;
static int g_close_proto_calls = 0;

static EFI_STATUS EFIAPI mock_snp_start(EFI_SIMPLE_NETWORK_PROTOCOL *This)
{
    if (!EFI_ERROR(g_snp_start_rc) && This->Mode) {
        This->Mode->State = 1u;
    }
    return g_snp_start_rc;
}

static EFI_STATUS EFIAPI mock_snp_init(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                       UINTN rx, UINTN tx)
{
    (void)rx; (void)tx;
    if (!EFI_ERROR(g_snp_init_rc) && This->Mode) {
        This->Mode->State = 2u;
    }
    return g_snp_init_rc;
}

static EFI_STATUS EFIAPI mock_snp_rx_filters(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                             uint32_t en, uint32_t dis,
                                             BOOLEAN reset_mc, UINTN cnt,
                                             EFI_MAC_ADDRESS *mc)
{
    (void)This; (void)en; (void)dis; (void)reset_mc; (void)cnt; (void)mc;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_snp_get_status(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                             uint32_t *irq, void **tx_buf)
{
    (void)This;
    if (irq) *irq = 0;
    g_snp_getstatus_calls++;
    if (g_snp_transmit_calls == 0) {
        /* First call returns stale tx_buf; subsequent pre-TX drain calls return NULL. */
        if (tx_buf) {
            *tx_buf = (g_snp_getstatus_calls == 1) ? g_snp_expected_tx_buf : NULL;
        }
        return EFI_SUCCESS;
    }
    /* Post-Transmit: return NULL twice, then return tx_buf on 3rd poll. */
    g_snp_post_tx_polls++;
    if (tx_buf) {
        *tx_buf = (g_snp_post_tx_polls >= 3) ? g_snp_expected_tx_buf : NULL;
    }
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_snp_transmit(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                           UINTN hdr_sz, UINTN buf_sz, void *buf,
                                           EFI_MAC_ADDRESS *src, EFI_MAC_ADDRESS *dst,
                                           uint16_t *proto)
{
    (void)This; (void)hdr_sz; (void)buf_sz; (void)buf; (void)src; (void)dst; (void)proto;
    g_snp_transmit_calls++;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_snp_receive(EFI_SIMPLE_NETWORK_PROTOCOL *This,
                                          UINTN *hdr_sz, UINTN *buf_sz, void *buf,
                                          EFI_MAC_ADDRESS *src, EFI_MAC_ADDRESS *dst,
                                          uint16_t *proto)
{
    (void)This; (void)buf; (void)src; (void)dst; (void)proto;
    if (hdr_sz) *hdr_sz = 14u;
    if (buf_sz) *buf_sz = g_snp_recv_report_len;
    return EFI_SUCCESS;
}

static EFI_SIMPLE_NETWORK_PROTOCOL *g_mock_snp_proto = NULL;

static EFI_STATUS EFIAPI mock_snp_locate_handle_buf(EFI_LOCATE_SEARCH_TYPE type,
                                                    const EFI_GUID *proto,
                                                    void *key, UINTN *no_handles,
                                                    EFI_HANDLE **buf)
{
    (void)type; (void)proto; (void)key;
    EFI_HANDLE *arr = (EFI_HANDLE *)malloc(sizeof(EFI_HANDLE));
    if (!arr) return EFI_OUT_OF_RESOURCES;
    arr[0] = (EFI_HANDLE)(uintptr_t)0xCAFE0001ULL;
    *no_handles = 1u;
    *buf = arr;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_snp_open_proto(EFI_HANDLE h, const EFI_GUID *proto,
                                             void **iface, EFI_HANDLE agent,
                                             EFI_HANDLE ctrl, uint32_t attrs)
{
    (void)h; (void)proto; (void)agent; (void)ctrl; (void)attrs;
    *iface = g_mock_snp_proto;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_snp_close_proto(EFI_HANDLE h, const EFI_GUID *proto,
                                              EFI_HANDLE agent, EFI_HANDLE ctrl)
{
    (void)h; (void)proto; (void)agent; (void)ctrl;
    g_close_proto_calls++;
    return EFI_SUCCESS;
}

static int32_t UDRV_SYSV_ABI dummy_wifi_connect(const uint8_t *ssid, size_t ssid_len,
                                                const uint8_t *pass, size_t pass_len)
{
    (void)ssid; (void)ssid_len; (void)pass; (void)pass_len;
    return 0;
}

static int test_host_misc_hardening(void)
{
    reset_mock_page_allocs();
    EFI_BOOT_SERVICES bs;
    init_mock_bs(&bs);

    struct udrv_host_state st;
    memset(&st, 0, sizeof(st));
    st.bs = &bs;

    /* 4a. Reject addr == 0 from AllocatePages without memset(NULL, ...). */
    g_force_zero_alloc_pages = 1;
    CHECK(alloc_dma_pages_raw(&st, 1u) == NULL, "addr==0 must be rejected");
    g_force_zero_alloc_pages = 0;

    /* 4b. host_read_firmware rejects raw == NULL && len > 0. */
    st.fw_fn = mock_fw_bad_null;
    uint8_t *fw_data = NULL;
    size_t fw_len = 0;
    CHECK(host_read_firmware(&st, "test.bin", &fw_data, &fw_len) == -22,
          "host_read_firmware must reject raw==NULL && len>0");

    /* 4c. snp_send_frame drains stale tx_done and waits for NEW completion after Transmit. */
    EFI_SIMPLE_NETWORK_MODE mode;
    memset(&mode, 0, sizeof(mode));
    mode.State = 2u;

    EFI_SIMPLE_NETWORK_PROTOCOL snp;
    memset(&snp, 0, sizeof(snp));
    snp.Start = mock_snp_start;
    snp.Initialize = mock_snp_init;
    snp.ReceiveFilters = mock_snp_rx_filters;
    snp.GetStatus = mock_snp_get_status;
    snp.Transmit = mock_snp_transmit;
    snp.Receive = mock_snp_receive;
    snp.Mode = &mode;

    struct udrv_net net;
    memset(&net, 0, sizeof(net));
    net.is_snp = 1;
    net.snp = &snp;
    g_snp_getstatus_calls = 0;
    g_snp_transmit_calls = 0;
    g_snp_post_tx_polls = 0;
    g_snp_expected_tx_buf = net.snp_tx_buf;

    uint8_t frame[64];
    memset(frame, 0x33, sizeof(frame));
    CHECK(snp_send_frame(&net, frame, sizeof(frame)) == 1, "snp_send_frame failed");
    CHECK(g_snp_transmit_calls == 1, "expected 1 Transmit call");
    CHECK(g_snp_post_tx_polls == 3,
          "snp_send_frame did not wait for post-Transmit completion (polls=%d)",
          g_snp_post_tx_polls);

    /* 4d. udrv_net_recv_raw clamps buf_sz > buf_cap and buf_sz == 0. */
    uint8_t rx_buf[64];
    g_snp_recv_report_len = 128u;
    CHECK(udrv_net_recv_raw(&net, rx_buf, sizeof(rx_buf)) == 0u,
          "udrv_net_recv_raw must reject buf_sz > buf_cap");
    g_snp_recv_report_len = 0u;
    CHECK(udrv_net_recv_raw(&net, rx_buf, sizeof(rx_buf)) == 0u,
          "udrv_net_recv_raw must reject buf_sz == 0");
    g_snp_recv_report_len = 60u;
    CHECK(udrv_net_recv_raw(&net, rx_buf, sizeof(rx_buf)) == 60u,
          "udrv_net_recv_raw valid 60B receive failed");

    /* 4e. udrv_net_open_snp checks Start() & Initialize() errors, allows EFI_ALREADY_STARTED. */
    bs.LocateHandleBuffer = mock_snp_locate_handle_buf;
    bs.OpenProtocol = mock_snp_open_proto;
    bs.CloseProtocol = mock_snp_close_proto;
    g_mock_snp_proto = &snp;

    mode.State = 0u;
    g_snp_start_rc = EFI_DEVICE_ERROR;
    g_snp_init_rc = EFI_SUCCESS;
    g_close_proto_calls = 0;
    CHECK(udrv_net_open_snp(&bs, NULL, 0) == NULL,
          "udrv_net_open_snp must fail when Start() returns EFI_DEVICE_ERROR");
    CHECK(g_close_proto_calls == 1, "CloseProtocol not called on Start() error");

    mode.State = 0u;
    g_snp_start_rc = EFI_ALREADY_STARTED;
    g_snp_init_rc = EFI_ALREADY_STARTED;
    struct udrv_net *opened = udrv_net_open_snp(&bs, NULL, 0);
    CHECK(opened != NULL, "udrv_net_open_snp should allow EFI_ALREADY_STARTED");
    udrv_net_close(opened);

    mode.State = 1u;
    g_snp_init_rc = EFI_DEVICE_ERROR;
    g_close_proto_calls = 0;
    CHECK(udrv_net_open_snp(&bs, NULL, 0) == NULL,
          "udrv_net_open_snp must fail when Initialize() returns EFI_DEVICE_ERROR");
    CHECK(g_close_proto_calls == 1, "CloseProtocol not called on Initialize() error");

    /* 4f. udrv_net_wifi_connect rejects NULL passphrase with pass_len > 0. */
    struct udrv_net wifi_net;
    memset(&wifi_net, 0, sizeof(wifi_net));
    wifi_net.mod.api.wifi_connect = dummy_wifi_connect;
    CHECK(udrv_net_wifi_connect(&wifi_net, "TestSSID", 8u, NULL, 8u) == -22,
          "wifi_connect must reject passphrase==NULL && pass_len>0");
    CHECK(udrv_net_wifi_connect(&wifi_net, "TestSSID", 8u, NULL, 0u) == 0,
          "wifi_connect open network (NULL, 0) should be allowed");

    reset_mock_page_allocs();
    return 0;
}

/* ==========================================================================
 * Test 5: pci.c (truncated ACPI 0x8A before guard page, AddrTranslationOffset,
 *         BAR5 64-bit clamp, 0xFFFF/0xFFFFFFFF PCI Command guard)
 * ========================================================================== */

static uint8_t *g_pci_bar_desc[6];
static int      g_pci_bar_desc_is_mmap[6];
static uint32_t g_pci_cfg_regs[64];
static int      g_pci_cfg_write_calls = 0;
static int      g_pci_cfg_read_fail = 0;
static int      g_pci_attr_enable_fail = 0;

static EFI_STATUS EFIAPI mock_pci_cfg_read(EFI_PCI_IO_PROTOCOL *This,
                                           EFI_PCI_IO_PROTOCOL_WIDTH width,
                                           uint32_t offset, UINTN count, void *buf)
{
    (void)This; (void)count;
    if (g_pci_cfg_read_fail) {
        return EFI_DEVICE_ERROR;
    }
    uint32_t val = (offset / 4u < 64u) ? g_pci_cfg_regs[offset / 4u] : 0u;
    unsigned shift = (offset & 3u) * 8u;
    val >>= shift;
    if (width == EfiPciIoWidthUint8) {
        *(uint8_t *)buf = (uint8_t)(val & 0xFFu);
    } else if (width == EfiPciIoWidthUint16) {
        *(uint16_t *)buf = (uint16_t)(val & 0xFFFFu);
    } else {
        *(uint32_t *)buf = val;
    }
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_cfg_write(EFI_PCI_IO_PROTOCOL *This,
                                            EFI_PCI_IO_PROTOCOL_WIDTH width,
                                            uint32_t offset, UINTN count, void *buf)
{
    (void)This; (void)width; (void)offset; (void)count; (void)buf;
    g_pci_cfg_write_calls++;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_get_loc(EFI_PCI_IO_PROTOCOL *This,
                                          UINTN *seg, UINTN *bus, UINTN *dev, UINTN *func)
{
    (void)This;
    *seg = 0; *bus = 1; *dev = 2; *func = 0;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_attrs(EFI_PCI_IO_PROTOCOL *This,
                                        EFI_PCI_IO_PROTOCOL_ATTRIBUTE_OPERATION op,
                                        uint64_t attrs, uint64_t *result)
{
    (void)This; (void)attrs;
    if (op == EfiPciIoAttributeOperationSupported && result) {
        *result = EFI_PCI_IO_ATTRIBUTE_IO | EFI_PCI_IO_ATTRIBUTE_MEMORY |
                  EFI_PCI_IO_ATTRIBUTE_BUS_MASTER;
        return EFI_SUCCESS;
    }
    if (op == EfiPciIoAttributeOperationEnable && g_pci_attr_enable_fail) {
        return EFI_UNSUPPORTED;
    }
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_get_bar_attrs(EFI_PCI_IO_PROTOCOL *This,
                                                uint8_t bar_idx,
                                                uint64_t *supports,
                                                void **resources)
{
    (void)This;
    if (supports) *supports = 0;
    if (bar_idx >= 6u || !g_pci_bar_desc[bar_idx]) {
        return EFI_UNSUPPORTED;
    }
    *resources = g_pci_bar_desc[bar_idx];
    return EFI_SUCCESS;
}

static EFI_PCI_IO_PROTOCOL *g_test_pci_proto = NULL;

static EFI_STATUS EFIAPI mock_pci_locate_handle_buf(EFI_LOCATE_SEARCH_TYPE type,
                                                    const EFI_GUID *proto,
                                                    void *key, UINTN *no_handles,
                                                    EFI_HANDLE **buf)
{
    (void)type; (void)proto; (void)key;
    EFI_HANDLE *arr = (EFI_HANDLE *)malloc(sizeof(EFI_HANDLE));
    if (!arr) return EFI_OUT_OF_RESOURCES;
    arr[0] = (EFI_HANDLE)(uintptr_t)0xBEEF0001ULL;
    *no_handles = 1u;
    *buf = arr;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_open_proto(EFI_HANDLE h, const EFI_GUID *proto,
                                             void **iface, EFI_HANDLE agent,
                                             EFI_HANDLE ctrl, uint32_t attrs)
{
    (void)h; (void)proto; (void)agent; (void)ctrl; (void)attrs;
    *iface = g_test_pci_proto;
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_pci_free_pool(void *buf)
{
    /* Do not free() the mmap-backed guard-page descriptor; main test unmaps it. */
    for (size_t i = 0; i < 6u; ++i) {
        if (g_pci_bar_desc_is_mmap[i] && buf == g_pci_bar_desc[i]) {
            return EFI_SUCCESS;
        }
    }
    free(buf);
    return EFI_SUCCESS;
}

static uint8_t *make_acpi_qword_desc(uint8_t res_type, uint64_t addr_min,
                                     uint64_t trans_off, uint64_t addr_len)
{
    uint8_t *d = (uint8_t *)calloc(1u, 46u);
    if (!d) return NULL;
    d[0] = 0x8Au;
    d[1] = 43u;
    d[2] = 0u;
    d[3] = res_type;
    memcpy(d + 14, &addr_min, sizeof(addr_min));
    memcpy(d + 30, &trans_off, sizeof(trans_off));
    memcpy(d + 38, &addr_len, sizeof(addr_len));
    return d;
}

static int test_pci_hardening(void)
{
    EFI_BOOT_SERVICES bs;
    init_mock_bs(&bs);
    bs.LocateHandleBuffer = mock_pci_locate_handle_buf;
    bs.OpenProtocol = mock_pci_open_proto;
    bs.FreePool = mock_pci_free_pool;

    EFI_PCI_IO_PROTOCOL pci;
    memset(&pci, 0, sizeof(pci));
    pci.Pci.Read = mock_pci_cfg_read;
    pci.Pci.Write = mock_pci_cfg_write;
    pci.GetLocation = mock_pci_get_loc;
    pci.Attributes = mock_pci_attrs;
    pci.GetBarAttributes = mock_pci_get_bar_attrs;
    g_test_pci_proto = &pci;

    memset(g_pci_cfg_regs, 0, sizeof(g_pci_cfg_regs));
    memset(g_pci_bar_desc, 0, sizeof(g_pci_bar_desc));
    memset(g_pci_bar_desc_is_mmap, 0, sizeof(g_pci_bar_desc_is_mmap));
    g_pci_cfg_read_fail = 0;

    /* Vendor 0x8086, Device 0x100E, HeaderType 0, Class 0x02000000 */
    g_pci_cfg_regs[0x00 / 4] = (0x100Eu << 16) | 0x8086u;
    g_pci_cfg_regs[0x08 / 4] = 0x02000000u;
    g_pci_cfg_regs[0x0C / 4] = 0x00000000u;
    /* BAR0 = 32-bit MEM (type bits 2:1 = 0), BAR5 = bogus 64-bit MEM (type bits 2:1 = 2) */
    g_pci_cfg_regs[(0x10 + 0 * 4) / 4] = 0x00000000u;
    g_pci_cfg_regs[(0x10 + 5 * 4) / 4] = 0x00000004u;

    /* BAR0: valid ACPI 0x8A with non-zero AddrTranslationOffset */
    g_pci_bar_desc[0] = make_acpi_qword_desc(0u, 0x10000000ULL, 0x400000000ULL, 0x20000ULL);
    CHECK(g_pci_bar_desc[0] != NULL, "calloc failed");

    /* BAR1: truncated ACPI 0x8A (desc_len = 10 < 43) placed 3 bytes before PROT_NONE guard page! */
    long page_sz = sysconf(_SC_PAGESIZE);
    uint8_t *guard_pair = (uint8_t *)mmap(NULL, (size_t)page_sz * 2u,
                                          PROT_READ | PROT_WRITE,
                                          MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    CHECK(guard_pair != MAP_FAILED, "mmap failed");
    CHECK(mprotect(guard_pair + page_sz, (size_t)page_sz, PROT_NONE) == 0,
          "mprotect trailing guard page failed");
    uint8_t *trunc_desc = guard_pair + page_sz - 3u;
    trunc_desc[0] = 0x8Au;
    trunc_desc[1] = 10u; /* < 43 */
    trunc_desc[2] = 0u;
    g_pci_bar_desc[1] = trunc_desc;
    g_pci_bar_desc_is_mmap[1] = 1;

    /* BAR5: MEM BAR whose low dword claims 64-bit (bits 2:1 == 2), MUST NOT set MEM_64! */
    g_pci_bar_desc[5] = make_acpi_qword_desc(0u, 0xFE000000ULL, 0ULL, 0x1000ULL);
    CHECK(g_pci_bar_desc[5] != NULL, "calloc failed");

    struct udrv_pci_dev dev;
    memset(&dev, 0, sizeof(dev));
    size_t n = udrv_pci_find(&bs, NULL, 0x8086u, 0x100Eu, &dev, 1u);
    CHECK(n == 1u, "udrv_pci_find expected 1 dev, got %zu", n);
    CHECK(dev.bar_addr[0] == 0x410000000ULL,
          "BAR0 AddrTranslationOffset not applied (got 0x%llx)",
          (unsigned long long)dev.bar_addr[0]);
    CHECK(dev.bar_len[0] == 0x20000ULL, "BAR0 len mismatch");
    CHECK(dev.bar_flags[0] == UDRV_IORESOURCE_MEM, "BAR0 flags mismatch: 0x%x", dev.bar_flags[0]);
    CHECK(dev.bar_len[1] == 0ULL && dev.bar_flags[1] == 0u,
          "truncated BAR1 should be ignored");
    CHECK(dev.bar_addr[5] == 0xFE000000ULL && dev.bar_len[5] == 0x1000ULL,
          "BAR5 addr/len mismatch");
    CHECK(dev.bar_flags[5] == UDRV_IORESOURCE_MEM,
          "BAR5 must NOT have UDRV_IORESOURCE_MEM_64 (got 0x%x)", dev.bar_flags[5]);

    munmap(guard_pair, (size_t)page_sz * 2u);

    /* PCI Command fallback must reject 0xFFFF and 0xFFFFFFFF without writing back. */
    g_pci_attr_enable_fail = 1;
    g_pci_cfg_write_calls = 0;
    g_pci_cfg_regs[0x04 / 4] = 0xFFFFFFFFu;
    CHECK(udrv_pci_enable_io_mem_bm(&pci) < 0, "0xFFFF PCI command must be rejected");
    CHECK(g_pci_cfg_write_calls == 0, "must not write PCI command when read is 0xFFFF");

    g_pci_cfg_read_fail = 1;
    CHECK(udrv_pci_enable_io_mem_bm(&pci) < 0, "failed PCI command read must be rejected");
    CHECK(g_pci_cfg_write_calls == 0, "must not write PCI command when read fails");

    /* Normal fallback write works when command register is valid. */
    g_pci_cfg_read_fail = 0;
    g_pci_cfg_regs[0x04 / 4] = 0x00000000u;
    CHECK(udrv_pci_enable_io_mem_bm(&pci) == 0, "valid PCI command fallback failed");
    CHECK(g_pci_cfg_write_calls == 1, "expected 1 PCI command write");

    return 0;
}

/* ==========================================================================
 * Test 6: reloc_efi_x86_64.c (_relocate NULL dyn, DT_RELAENT=16, DT_RELAENT=24)
 * ========================================================================== */
static int test_reloc_hardening(void)
{
    /* 6a. dyn == NULL must return an EFI error. */
    CHECK(EFI_ERROR(_relocate(0x100000ULL, NULL)), "_relocate(NULL) must fail");

    /* Allocate a fake image buffer for ldbase. */
    uint8_t img[4096];
    memset(img, 0, sizeof(img));
    uint64_t ldbase = (uint64_t)(uintptr_t)img;

    /* 6b. DT_RELAENT == 16 (!= sizeof(Elf64_Rela) == 24) must return EFI_LOAD_ERROR. */
    Elf64_Dyn dyn_bad[4] = {
        { DT_RELA,    256u },
        { DT_RELASZ,  32u  },
        { DT_RELAENT, 16u  },
        { DT_NULL,    0u   },
    };
    CHECK(_relocate(ldbase, dyn_bad) == EFI_LOAD_ERROR,
          "_relocate with DT_RELAENT==16 must return EFI_LOAD_ERROR");

    /* 6c. Valid DT_RELAENT == 24 at an unaligned offset (tests safe memcpy read). */
    size_t rela_off = 257u; /* intentionally misaligned */
    size_t target_off = 512u;
    Elf64_Rela rela;
    rela.r_offset = target_off;
    rela.r_info = R_X86_64_RELATIVE;
    rela.r_addend = 0x1234;
    memcpy(img + rela_off, &rela, sizeof(rela));

    Elf64_Dyn dyn_ok[4] = {
        { DT_RELA,    rela_off },
        { DT_RELASZ,  sizeof(Elf64_Rela) },
        { DT_RELAENT, sizeof(Elf64_Rela) },
        { DT_NULL,    0u },
    };
    CHECK(_relocate(ldbase, dyn_ok) == EFI_SUCCESS,
          "_relocate with DT_RELAENT==24 failed");
    uint64_t relocated = 0;
    memcpy(&relocated, img + target_off, sizeof(relocated));
    CHECK(relocated == ldbase + 0x1234ULL,
          "relocated value mismatch (got 0x%llx, expected 0x%llx)",
          (unsigned long long)relocated, (unsigned long long)(ldbase + 0x1234ULL));

    return 0;
}

int main(void)
{
    if (test_host_free_pool_hardening() != 0) return 1;
    printf("[PASS] test_host_free_pool_hardening\n");

    if (test_host_free_pages_hardening() != 0) return 1;
    printf("[PASS] test_host_free_pages_hardening\n");

    if (test_iommu_isolation() != 0) return 1;
    printf("[PASS] test_iommu_isolation\n");

    if (test_host_misc_hardening() != 0) return 1;
    printf("[PASS] test_host_misc_hardening\n");

    if (test_pci_hardening() != 0) return 1;
    printf("[PASS] test_pci_hardening\n");

    if (test_reloc_hardening() != 0) return 1;
    printf("[PASS] test_reloc_hardening\n");

    printf("ALL adversarial_host_pci_reloc_test CHECKS PASSED!\n");
    return 0;
}
