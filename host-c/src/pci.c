/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * UEFI EFI_PCI_IO_PROTOCOL scanner, BAR0..5 prober, bus mastering, and SNP check.
 */
#include <stddef.h>
#include <stdint.h>

#include "uefi_drivers.h"

extern void *memset(void *dst, int c, size_t n);

static const EFI_GUID g_pci_io_guid = EFI_PCI_IO_PROTOCOL_GUID;
static const EFI_GUID g_snp_guid    = EFI_SIMPLE_NETWORK_PROTOCOL_GUID;

uint32_t udrv_pci_read_cfg(EFI_PCI_IO_PROTOCOL *pci, uint32_t offset, uint32_t width)
{
    if (!pci) {
        return 0xFFFFFFFFu;
    }
    EFI_PCI_IO_PROTOCOL_WIDTH efi_w =
        (width == 1u) ? EfiPciIoWidthUint8 :
        (width == 2u) ? EfiPciIoWidthUint16 :
                        EfiPciIoWidthUint32;
    uint32_t val = 0;
    EFI_STATUS st = pci->Pci.Read(pci, efi_w, offset, 1, &val);
    if (EFI_ERROR(st)) {
        return 0xFFFFFFFFu;
    }
    if (width == 1u) {
        return val & 0xFFu;
    }
    if (width == 2u) {
        return val & 0xFFFFu;
    }
    return val;
}

void udrv_pci_write_cfg(EFI_PCI_IO_PROTOCOL *pci, uint32_t offset, uint32_t width, uint32_t val)
{
    if (!pci) {
        return;
    }
    EFI_PCI_IO_PROTOCOL_WIDTH efi_w =
        (width == 1u) ? EfiPciIoWidthUint8 :
        (width == 2u) ? EfiPciIoWidthUint16 :
                        EfiPciIoWidthUint32;
    uint32_t v = val;
    (void)pci->Pci.Write(pci, efi_w, offset, 1, &v);
}

int32_t udrv_pci_enable_io_mem_bm(EFI_PCI_IO_PROTOCOL *pci)
{
    if (!pci) {
        return -19; /* -ENODEV */
    }
    uint64_t supported = 0;
    EFI_STATUS sst = pci->Attributes(pci, EfiPciIoAttributeOperationSupported, 0, &supported);
    if (EFI_ERROR(sst) || supported == 0) {
        supported = ~0ULL;
    }
    uint64_t desired = (EFI_PCI_IO_ATTRIBUTE_IO |
                        EFI_PCI_IO_ATTRIBUTE_MEMORY |
                        EFI_PCI_IO_ATTRIBUTE_BUS_MASTER) & supported;
    EFI_STATUS st = pci->Attributes(pci, EfiPciIoAttributeOperationEnable, desired, NULL);
    if (EFI_ERROR(st)) {
        uint32_t cmd = udrv_pci_read_cfg(pci, 0x04u, 2u);
        udrv_pci_write_cfg(pci, 0x04u, 2u, cmd | 0x0007u);
    }
    return 0;
}

static void probe_bars(EFI_PCI_IO_PROTOCOL *pci,
                       uint64_t out_addr[6],
                       uint64_t out_len[6],
                       uint32_t out_flags[6])
{
    memset(out_addr, 0, 6 * sizeof(uint64_t));
    memset(out_len, 0, 6 * sizeof(uint64_t));
    memset(out_flags, 0, 6 * sizeof(uint32_t));

    uint32_t orig_cmd = udrv_pci_read_cfg(pci, 0x04u, 2u);
    udrv_pci_write_cfg(pci, 0x04u, 2u, orig_cmd & ~0x0003u);

    size_t i = 0;
    while (i < 6) {
        uint32_t reg = 0x10u + (uint32_t)i * 4u;
        uint32_t lo = udrv_pci_read_cfg(pci, reg, 4u);
        if (lo == 0 || lo == 0xFFFFFFFFu) {
            ++i;
            continue;
        }
        if ((lo & 1u) != 0) {
            /* I/O BAR */
            udrv_pci_write_cfg(pci, reg, 4u, 0xFFFFFFFFu);
            uint32_t mask = udrv_pci_read_cfg(pci, reg, 4u);
            udrv_pci_write_cfg(pci, reg, 4u, lo);
            uint32_t masked = mask & ~0x3u;
            uint32_t len = ((~masked) + 1u) & 0xFFFFu;
            out_addr[i] = (uint64_t)(lo & ~0x3u);
            out_len[i] = (uint64_t)len;
            out_flags[i] = UDRV_IORESOURCE_IO;
            ++i;
        } else {
            /* Memory BAR (32-bit or 64-bit) */
            int is_64 = (((lo >> 1) & 0x3u) == 2u) && (i + 1 < 6);
            uint32_t hi = is_64 ? udrv_pci_read_cfg(pci, reg + 4u, 4u) : 0u;

            udrv_pci_write_cfg(pci, reg, 4u, 0xFFFFFFFFu);
            uint32_t mask_lo = udrv_pci_read_cfg(pci, reg, 4u);
            udrv_pci_write_cfg(pci, reg, 4u, lo);

            if (is_64) {
                udrv_pci_write_cfg(pci, reg + 4u, 4u, 0xFFFFFFFFu);
                uint32_t mask_hi = udrv_pci_read_cfg(pci, reg + 4u, 4u);
                udrv_pci_write_cfg(pci, reg + 4u, 4u, hi);
                uint64_t full_mask = ((uint64_t)mask_hi << 32) | (uint64_t)(mask_lo & ~0xFu);
                out_addr[i] = ((uint64_t)hi << 32) | (uint64_t)(lo & ~0xFu);
                out_len[i] = (~full_mask) + 1ULL;
                out_flags[i] = UDRV_IORESOURCE_MEM | UDRV_IORESOURCE_MEM_64;
                i += 2;
            } else {
                uint32_t masked = mask_lo & ~0xFu;
                out_addr[i] = (uint64_t)(lo & ~0xFu);
                out_len[i] = (uint64_t)((~masked) + 1u);
                out_flags[i] = UDRV_IORESOURCE_MEM;
                ++i;
            }
        }
    }

    udrv_pci_write_cfg(pci, 0x04u, 2u, orig_cmd);
}

size_t udrv_pci_find(EFI_BOOT_SERVICES *bs, EFI_HANDLE image_handle,
                     uint16_t vendor, uint16_t device,
                     struct udrv_pci_dev *out_devs, size_t max_devs)
{
    if (!bs || !out_devs || max_devs == 0) {
        return 0;
    }

    UINTN num_handles = 0;
    EFI_HANDLE *handles = NULL;
    EFI_STATUS st = bs->LocateHandleBuffer(ByProtocol, &g_pci_io_guid, NULL,
                                           &num_handles, &handles);
    if (EFI_ERROR(st) || !handles || num_handles == 0) {
        return 0;
    }

    size_t found = 0;
    for (UINTN idx = 0; idx < num_handles && found < max_devs; ++idx) {
        void *iface = NULL;
        st = bs->OpenProtocol(handles[idx], &g_pci_io_guid, &iface,
                              image_handle, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL);
        if (EFI_ERROR(st) || !iface) {
            continue;
        }
        EFI_PCI_IO_PROTOCOL *pci = (EFI_PCI_IO_PROTOCOL *)iface;
        uint32_t vd = udrv_pci_read_cfg(pci, 0x00u, 4u);
        uint16_t v = (uint16_t)(vd & 0xFFFFu);
        uint16_t d = (uint16_t)(vd >> 16);
        if (v == 0xFFFFu) {
            continue;
        }
        if (vendor != UDRV_PCI_ANY_ID && v != vendor) {
            continue;
        }
        if (device != UDRV_PCI_ANY_ID && d != device) {
            continue;
        }

        uint8_t hdr_type = (uint8_t)(udrv_pci_read_cfg(pci, 0x0Eu, 1u) & 0x7Fu);
        uint32_t class_rev = udrv_pci_read_cfg(pci, 0x08u, 4u);
        uint32_t subsys = (hdr_type == 0u) ? udrv_pci_read_cfg(pci, 0x2Cu, 4u) : 0u;

        UINTN seg = 0, bus = 0, dev = 0, func = 0;
        (void)pci->GetLocation(pci, &seg, &bus, &dev, &func);

        struct udrv_pci_dev *info = &out_devs[found];
        memset(info, 0, sizeof(*info));
        info->handle = handles[idx];
        info->pci_io = pci;
        info->vendor = v;
        info->device = d;
        info->subsys_vendor = (uint16_t)(subsys & 0xFFFFu);
        info->subsys_device = (uint16_t)(subsys >> 16);
        info->class_rev = class_rev;
        info->bus = (uint8_t)bus;
        info->devfn = (uint8_t)((((uint8_t)dev & 0x1Fu) << 3) | ((uint8_t)func & 0x7u));
        info->header_type = hdr_type;

        /* Only probe BAR0..5 on Type-0 endpoint devices (never bridges). */
        if (hdr_type == 0u) {
            probe_bars(pci, info->bar_addr, info->bar_len, info->bar_flags);
        }
        ++found;
    }

    bs->FreePool(handles);
    return found;
}

size_t udrv_count_snp(EFI_BOOT_SERVICES *bs)
{
    if (!bs) {
        return 0;
    }
    UINTN num_handles = 0;
    EFI_HANDLE *handles = NULL;
    EFI_STATUS st = bs->LocateHandleBuffer(ByProtocol, &g_snp_guid, NULL,
                                           &num_handles, &handles);
    if (EFI_ERROR(st)) {
        return 0;
    }
    if (handles) {
        bs->FreePool(handles);
    }
    return (size_t)num_handles;
}

size_t udrv_disconnect_snp_on_pci_net(EFI_BOOT_SERVICES *bs, EFI_HANDLE image_handle)
{
    if (!bs || !bs->DisconnectController) {
        return udrv_count_snp(bs);
    }
    /* First disconnect any upper-layer UEFI network drivers (MnpDxe/ArpDxe/etc.)
     * attached to SNP handles so the underlying PCI NIC driver can detach cleanly. */
    UINTN num_snp = 0;
    EFI_HANDLE *snp_handles = NULL;
    if (!EFI_ERROR(bs->LocateHandleBuffer(ByProtocol, &g_snp_guid, NULL,
                                          &num_snp, &snp_handles)) && snp_handles) {
        for (UINTN i = 0; i < num_snp; ++i) {
            (void)bs->DisconnectController(snp_handles[i], NULL, NULL);
        }
        bs->FreePool(snp_handles);
    }
    void *mem = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData,
                                   64u * sizeof(struct udrv_pci_dev), &mem)) || !mem) {
        return udrv_count_snp(bs);
    }
    struct udrv_pci_dev *devs = (struct udrv_pci_dev *)mem;
    size_t n = udrv_pci_find(bs, image_handle, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID, devs, 64);
    for (size_t i = 0; i < n; ++i) {
        if ((devs[i].class_rev >> 24) == 0x02u && devs[i].handle) {
            (void)bs->DisconnectController(devs[i].handle, NULL, NULL);
        }
    }
    bs->FreePool(mem);
    return udrv_count_snp(bs);
}
