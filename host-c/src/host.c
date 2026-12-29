/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Pure-C UEFI host bridge implementing struct dde_host_ops (<4 GiB DMA pages,
 * aligned AllocatePool/FreePool, calibrated rdtsc clock, PCI cfg/BM, RX ring,
 * firmware loader callback) and the udrv_module_* / udrv_net_* public API.
 */
#include <stddef.h>
#include <stdint.h>

#include "uefi_drivers.h"
#include "elf_internal.h"

extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);

#define UDRV_RX_RING_CAP  256u
#define UDRV_RX_MAX_FRAME 4096u

struct udrv_rx_slot {
    uint16_t len;
    uint16_t reserved;
    uint8_t  data[UDRV_RX_MAX_FRAME];
};

struct udrv_rx_ring {
    uint32_t head;
    uint32_t tail;
    uint32_t count;
    uint32_t reserved;
    struct udrv_rx_slot slots[UDRV_RX_RING_CAP];
};

struct udrv_host_state {
    EFI_BOOT_SERVICES *bs;
    udrv_log_fn        log_fn;
    void              *log_ctx;
    udrv_fw_fn         fw_fn;
    void              *fw_ctx;
    struct udrv_rx_ring *rx_ring;
    size_t             rx_ring_pages;
    uint64_t           tsc_start;
    uint64_t           tsc_per_us;
    uint64_t           rx_count;
    uint64_t           tx_count;
};

struct udrv_module {
    struct udrv_loaded_elf elf;
    struct udrv_host_state state;
    struct dde_host_ops    ops;
    struct dde_driver_api  api;
    int                    active;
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

static const EFI_GUID g_host_snp_guid = EFI_SIMPLE_NETWORK_PROTOCOL_GUID;

static inline uint64_t read_tsc(void)
{
    uint32_t lo = 0, hi = 0;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

static uint64_t calibrate_tsc_per_us(EFI_BOOT_SERVICES *bs)
{
    uint64_t t0 = read_tsc();
    bs->Stall(5000); /* 5 ms */
    uint64_t t1 = read_tsc();
    uint64_t delta = t1 - t0;
    uint64_t per_us = delta / 5000ULL;
    return per_us ? per_us : 1ULL;
}

/* ---- DdeHostOps callbacks (SysV AMD64 ABI, matching abi/uefi_drivers_abi.h) ---- */

static void UDRV_SYSV_ABI host_log(void *ctx, uint32_t level, const char *msg, size_t len)
{
    if (!ctx || !msg || len == 0) {
        return;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (st->log_fn) {
        st->log_fn(st->log_ctx, level, msg, len);
    }
}

static void * UDRV_SYSV_ABI host_alloc_pages(void *ctx, size_t num_pages)
{
    if (!ctx) {
        return NULL;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    size_t pages = num_pages ? num_pages : 1u;

    /* Prefer <4 GiB physical addresses for 32-bit DMA hardware. */
    EFI_PHYSICAL_ADDRESS addr = 0xFFFFFFFFULL;
    EFI_STATUS res = st->bs->AllocatePages(AllocateMaxAddress, EfiBootServicesData,
                                           pages, &addr);
    if (EFI_ERROR(res)) {
        addr = 0;
        res = st->bs->AllocatePages(AllocateAnyPages, EfiBootServicesData,
                                    pages, &addr);
        if (EFI_ERROR(res)) {
            return NULL;
        }
    }
    void *ptr = (void *)(uintptr_t)addr;
    memset(ptr, 0, pages * 4096u);
    return ptr;
}

static void UDRV_SYSV_ABI host_free_pages(void *ctx, void *ptr, size_t num_pages)
{
    if (!ctx || !ptr) {
        return;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    st->bs->FreePages((EFI_PHYSICAL_ADDRESS)(uintptr_t)ptr, num_pages ? num_pages : 1u);
}

static void * UDRV_SYSV_ABI host_alloc_pool(void *ctx, size_t size, size_t align)
{
    if (!ctx) {
        return NULL;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;

    size_t a = 64u;
    while (a < align && a < (1u << 20)) {
        a <<= 1;
    }
    if (size > SIZE_MAX - a - sizeof(void *)) {
        return NULL;
    }
    size_t total = size + a + sizeof(void *);
    void *raw = NULL;
    EFI_STATUS res = st->bs->AllocatePool(EfiBootServicesData, total, &raw);
    if (EFI_ERROR(res) || !raw) {
        return NULL;
    }
    memset(raw, 0, total);
    uintptr_t base = (uintptr_t)raw + sizeof(void *);
    uintptr_t user = (base + (a - 1u)) & ~(uintptr_t)(a - 1u);
    ((void **)user)[-1] = raw;
    return (void *)user;
}

static void UDRV_SYSV_ABI host_free_pool(void *ctx, void *ptr)
{
    if (!ctx || !ptr) {
        return;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    void *raw = ((void **)ptr)[-1];
    st->bs->FreePool(raw);
}

static uint64_t UDRV_SYSV_ABI host_time_us(void *ctx)
{
    if (!ctx) {
        return 0;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    return (read_tsc() - st->tsc_start) / st->tsc_per_us;
}

static void UDRV_SYSV_ABI host_stall_us(void *ctx, uint64_t us)
{
    if (!ctx) {
        return;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    st->bs->Stall(us);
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
    if (!ctx || !data || len == 0 || len > UDRV_RX_MAX_FRAME) {
        return;
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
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
    if (!ctx || !name || !out_data || !out_len) {
        return -22; /* -EINVAL */
    }
    struct udrv_host_state *st = (struct udrv_host_state *)ctx;
    if (!st->fw_fn) {
        return -2; /* -ENOENT */
    }
    uint8_t *raw = NULL;
    size_t len = 0;
    int32_t rc = st->fw_fn(st->fw_ctx, name, &raw, &len);
    if (rc != 0) {
        return rc;
    }
    uint8_t *copy = (uint8_t *)host_alloc_pool(ctx, len ? len : 1u, 64u);
    if (!copy) {
        if (raw) {
            st->bs->FreePool(raw);
        }
        return -12; /* -ENOMEM */
    }
    if (raw && len > 0) {
        memcpy(copy, raw, len);
    }
    if (raw) {
        st->bs->FreePool(raw);
    }
    *out_data = copy;
    *out_len = len;
    return 0;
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
    for (int i = 0; i < 6; ++i) {
        desc->bar_addr[i] = pci->bar_addr[i];
        desc->bar_len[i] = pci->bar_len[i];
        desc->bar_flags[i] = pci->bar_flags[i];
    }
}

typedef int32_t (UDRV_SYSV_ABI *dde_entry_fn)(const struct dde_host_ops *, struct dde_driver_api *);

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
    mod->state.tsc_per_us = calibrate_tsc_per_us(bs);
    mod->state.tsc_start = read_tsc();

    if (alloc_rx_ring) {
        size_t pages = (sizeof(struct udrv_rx_ring) + 4095u) / 4096u;
        EFI_PHYSICAL_ADDRESS addr = 0;
        if (EFI_ERROR(bs->AllocatePages(AllocateAnyPages, EfiBootServicesData, pages, &addr))) {
            udrv_elf_unload(&mod->elf);
            return -1;
        }
        mod->state.rx_ring = (struct udrv_rx_ring *)(uintptr_t)addr;
        mod->state.rx_ring_pages = pages;
        memset(mod->state.rx_ring, 0, pages * 4096u);
    }

    mod->ops.abi_version = UEFI_DRIVERS_ABI_VERSION;
    mod->ops.flags = 0;
    mod->ops.ctx = &mod->state;
    mod->ops.log = host_log;
    mod->ops.alloc_pages = host_alloc_pages;
    mod->ops.free_pages = host_free_pages;
    mod->ops.alloc_pool = host_alloc_pool;
    mod->ops.free_pool = host_free_pool;
    mod->ops.time_us = host_time_us;
    mod->ops.stall_us = host_stall_us;
    mod->ops.pci_read_cfg = host_pci_read_cfg;
    mod->ops.pci_write_cfg = host_pci_write_cfg;
    mod->ops.pci_enable_io_mem_bm = host_pci_enable;
    mod->ops.rx_packet = host_rx_packet;
    mod->ops.read_firmware = host_read_firmware;

    dde_entry_fn entry = (dde_entry_fn)mod->elf.entry_addr;
    int32_t rc = entry(&mod->ops, &mod->api);
    if (rc != 0 || mod->api.abi_version != UEFI_DRIVERS_ABI_VERSION || mod->api.driver_count == 0) {
        if (mod->state.rx_ring) {
            bs->FreePages((EFI_PHYSICAL_ADDRESS)(uintptr_t)mod->state.rx_ring,
                          mod->state.rx_ring_pages);
            mod->state.rx_ring = NULL;
        }
        udrv_elf_unload(&mod->elf);
        return -1;
    }

    mod->active = 1;
    return 0;
}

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
    udrv_elf_unload(&mod->elf);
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
    void *mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, sizeof(struct udrv_module), &mem)) || !mem) {
        return NULL;
    }
    struct udrv_module *mod = (struct udrv_module *)mem;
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

int32_t udrv_module_try_probe(struct udrv_module *mod, const struct udrv_pci_dev *pci)
{
    if (!mod || !pci || !mod->api.probe_pci) {
        return -22;
    }
    struct dde_pci_desc desc;
    make_pci_desc(pci, &desc);
    return mod->api.probe_pci(&desc);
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
    void *mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, sizeof(struct udrv_net), &mem)) || !mem) {
        return NULL;
    }
    struct udrv_net *net = (struct udrv_net *)mem;
    memset(net, 0, sizeof(*net));

    if (init_module_inplace(&net->mod, bs, elf_bytes, elf_len,
                            log_fn, log_ctx, fw_fn, fw_ctx, 1) != 0) {
        bs->FreePool(net);
        return NULL;
    }

    int probed = 0;
    if (net->mod.api.probe_pci) {
        for (size_t i = 0; i < num_devs; ++i) {
            struct dde_pci_desc desc;
            make_pci_desc(&devs[i], &desc);
            if (net->mod.api.probe_pci(&desc) == 0) {
                probed = 1;
                break;
            }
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
    UINTN num_handles = 0;
    EFI_HANDLE *handles = NULL;
    if (EFI_ERROR(bs->LocateHandleBuffer(ByProtocol, &g_host_snp_guid, NULL,
                                         &num_handles, &handles)) ||
        !handles || index >= (size_t)num_handles) {
        if (handles) {
            bs->FreePool(handles);
        }
        return NULL;
    }
    EFI_HANDLE snp_handle = handles[index];
    bs->FreePool(handles);

    /* Open EXCLUSIVE so firmware upper layers (e.g. MnpDxe) detach and stop
     * consuming incoming frames out from under us. */
    void *iface = NULL;
    int exclusive = 1;
    if (EFI_ERROR(bs->OpenProtocol(snp_handle, &g_host_snp_guid, &iface,
                                   image_handle, NULL, EFI_OPEN_PROTOCOL_EXCLUSIVE)) || !iface) {
        exclusive = 0;
        if (EFI_ERROR(bs->HandleProtocol(snp_handle, &g_host_snp_guid, &iface)) || !iface) {
            return NULL;
        }
    }

    EFI_SIMPLE_NETWORK_PROTOCOL *snp = (EFI_SIMPLE_NETWORK_PROTOCOL *)iface;
    if (snp->Mode && snp->Mode->State == 0u) {
        (void)snp->Start(snp);
    }
    if (snp->Mode && snp->Mode->State == 1u) {
        (void)snp->Initialize(snp, 0, 0);
    }
    (void)snp->ReceiveFilters(snp,
                              EFI_SIMPLE_NETWORK_RECEIVE_UNICAST |
                              EFI_SIMPLE_NETWORK_RECEIVE_BROADCAST,
                              0, 0, 0, NULL);

    void *mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, sizeof(struct udrv_net), &mem)) || !mem) {
        if (exclusive && bs->CloseProtocol) {
            (void)bs->CloseProtocol(snp_handle, &g_host_snp_guid, image_handle, NULL);
        }
        return NULL;
    }
    struct udrv_net *net = (struct udrv_net *)mem;
    memset(net, 0, sizeof(*net));
    net->mod.state.bs = bs;
    net->mod.state.tsc_per_us = calibrate_tsc_per_us(bs);
    net->mod.state.tsc_start = read_tsc();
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
    if (!net || !out_mac) {
        return;
    }
    memcpy(out_mac, net->mac, 6);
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
        if (!net->snp) {
            return 0;
        }
        uint32_t irq = 0;
        void *tx_done = NULL;
        (void)net->snp->GetStatus(net->snp, &irq, &tx_done);
        if (!net->snp->Mode || !net->snp->Mode->MediaPresentSupported) {
            return 1;
        }
        return net->snp->Mode->MediaPresent ? 1 : 0;
    }
    if (!net->mod.api.link_up) {
        return 0;
    }
    return net->mod.api.link_up() != 0 ? 1 : 0;
}

int32_t udrv_net_poll(struct udrv_net *net)
{
    if (!net) {
        return -22;
    }
    if (net->is_snp) {
        if (net->snp) {
            void *tx_done = NULL;
            (void)net->snp->GetStatus(net->snp, NULL, &tx_done);
        }
        return 0;
    }
    if (!net->mod.api.poll) {
        return -22;
    }
    return net->mod.api.poll();
}

int udrv_net_send_raw(struct udrv_net *net, const uint8_t *frame, size_t len)
{
    if (!net || !frame || len == 0) {
        return 0;
    }
    if (net->is_snp) {
        if (!net->snp || len > sizeof(net->snp_tx_buf)) {
            return 0;
        }
        size_t wire_len = len < 60u ? 60u : len;
        memcpy(net->snp_tx_buf, frame, len);
        if (wire_len > len) {
            memset(net->snp_tx_buf + len, 0, wire_len - len);
        }
        for (int tries = 0; tries < 200000; ++tries) {
            void *tx_done = NULL;
            (void)net->snp->GetStatus(net->snp, NULL, &tx_done);
            EFI_STATUS st = net->snp->Transmit(net->snp, 0, wire_len, net->snp_tx_buf,
                                               NULL, NULL, NULL);
            if (!EFI_ERROR(st)) {
                for (int r = 0; r < 200000; ++r) {
                    tx_done = NULL;
                    (void)net->snp->GetStatus(net->snp, NULL, &tx_done);
                    if (tx_done == (void *)net->snp_tx_buf) {
                        break;
                    }
                }
                net->mod.state.tx_count++;
                return 1;
            }
        }
        return 0;
    }
    if (!net->mod.api.tx_packet) {
        return 0;
    }
    if (net->mod.api.tx_packet(frame, len) == 0) {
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
        if (!net->snp) {
            return 0;
        }
        UINTN hdr_sz = 0;
        UINTN buf_sz = buf_cap;
        EFI_STATUS st = net->snp->Receive(net->snp, &hdr_sz, &buf_sz, out_buf,
                                          NULL, NULL, NULL);
        if (EFI_ERROR(st)) {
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
        if (ring->count == 0) {
            return 0;
        }
    }
    struct udrv_rx_slot *slot = &ring->slots[ring->head];
    size_t n = slot->len;
    if (n > buf_cap) {
        n = buf_cap;
    }
    memcpy(out_buf, slot->data, n);
    ring->head = (ring->head + 1u) % UDRV_RX_RING_CAP;
    ring->count--;
    return n;
}

uint64_t udrv_net_now_ms(const struct udrv_net *net)
{
    if (!net) {
        return 0;
    }
    uint64_t ticks = read_tsc() - net->mod.state.tsc_start;
    return ticks / (net->mod.state.tsc_per_us * 1000ULL);
}

void udrv_net_stats(const struct udrv_net *net, uint64_t *rx_count, uint64_t *tx_count)
{
    if (!net) {
        return;
    }
    if (rx_count) {
        *rx_count = net->mod.state.rx_count;
    }
    if (tx_count) {
        *tx_count = net->mod.state.tx_count;
    }
}

int32_t udrv_net_wifi_scan(struct udrv_net *net,
                           struct dde_wifi_bss *out_bss, size_t max_bss)
{
    if (!net || !out_bss || max_bss == 0 || !net->mod.api.wifi_scan) {
        return -22;
    }
    return net->mod.api.wifi_scan(out_bss, max_bss);
}

int32_t udrv_net_wifi_connect(struct udrv_net *net,
                              const char *ssid, size_t ssid_len,
                              const char *passphrase, size_t pass_len)
{
    if (!net || !ssid || !net->mod.api.wifi_connect) {
        return -22;
    }
    return net->mod.api.wifi_connect((const uint8_t *)ssid, ssid_len,
                                     (const uint8_t *)passphrase, pass_len);
}

int32_t udrv_net_wifi_disconnect(struct udrv_net *net)
{
    if (!net || !net->mod.api.wifi_disconnect) {
        return -22;
    }
    return net->mod.api.wifi_disconnect();
}

int32_t udrv_net_wifi_status(struct udrv_net *net, struct dde_wifi_status *out_status)
{
    if (!net || !out_status || !net->mod.api.wifi_status) {
        return -22;
    }
    return net->mod.api.wifi_status(out_status);
}

void udrv_net_close(struct udrv_net *net)
{
    if (!net) {
        return;
    }
    EFI_BOOT_SERVICES *bs = net->mod.state.bs;
    if (net->is_snp) {
        if (net->snp_exclusive && bs && bs->CloseProtocol) {
            (void)bs->CloseProtocol(net->snp_handle, &g_host_snp_guid,
                                    net->image_handle, NULL);
        }
    } else {
        teardown_module_inplace(&net->mod);
    }
    if (bs) {
        bs->FreePool(net);
    }
}
