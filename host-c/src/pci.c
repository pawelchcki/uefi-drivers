/* SPDX-License-Identifier: MIT OR Apache-2.0
 * UEFI EFI_PCI_IO_PROTOCOL scanner, BAR0..5 prober, bus mastering, and SNP helpers.
 */
#include "uefi_drivers.h"

static const EFI_GUID g_pci_io_guid = EFI_PCI_IO_PROTOCOL_GUID;
static const EFI_GUID g_snp_guid    = EFI_SIMPLE_NETWORK_PROTOCOL_GUID;

static EFI_PCI_IO_PROTOCOL_WIDTH pci_cfg_width(uint32_t width)
{
    if (width == 1u) return EfiPciIoWidthUint8;
    if (width == 2u) return EfiPciIoWidthUint16;
    return EfiPciIoWidthUint32;
}

uint32_t udrv_pci_read_cfg(EFI_PCI_IO_PROTOCOL *pci, uint32_t offset, uint32_t width)
{
    if (!pci) {
        return 0xFFFFFFFFu;
    }
    uint32_t val = 0;
    if (EFI_ERROR(pci->Pci.Read(pci, pci_cfg_width(width), offset, 1, &val))) {
        return 0xFFFFFFFFu;
    }
    if (width == 1u) return val & 0xFFu;
    if (width == 2u) return val & 0xFFFFu;
    return val;
}

void udrv_pci_write_cfg(EFI_PCI_IO_PROTOCOL *pci, uint32_t offset, uint32_t width, uint32_t val)
{
    if (pci) {
        (void)pci->Pci.Write(pci, pci_cfg_width(width), offset, 1, &val);
    }
}

int32_t udrv_pci_enable_io_mem_bm(EFI_PCI_IO_PROTOCOL *pci)
{
    if (!pci) {
        return -19;
    }
    uint64_t supported = 0;
    if (EFI_ERROR(pci->Attributes(pci, EfiPciIoAttributeOperationSupported, 0, &supported)) ||
        supported == 0) {
        supported = ~0ULL;
    }
    uint64_t desired = (EFI_PCI_IO_ATTRIBUTE_IO | EFI_PCI_IO_ATTRIBUTE_MEMORY |
                        EFI_PCI_IO_ATTRIBUTE_BUS_MASTER) & supported;
    if (EFI_ERROR(pci->Attributes(pci, EfiPciIoAttributeOperationEnable, desired, NULL))) {
        uint32_t cmd = udrv_pci_read_cfg(pci, 0x04u, 2u);
        if (cmd == 0xFFFFFFFFu || (cmd & 0xFFFFu) == 0xFFFFu) {
            return -19;
        }
        udrv_pci_write_cfg(pci, 0x04u, 2u, cmd | 0x0007u);
    }
    return 0;
}

static void read_bars_readonly(EFI_BOOT_SERVICES *bs, EFI_PCI_IO_PROTOCOL *pci,
                               struct udrv_pci_dev *info)
{
    for (size_t i = 0; i < 6; ++i) {
        void *resources = NULL;
        if (EFI_ERROR(pci->GetBarAttributes(pci, (uint8_t)i, NULL, &resources)) || !resources) {
            continue;
        }
        const uint8_t *desc = (const uint8_t *)resources;
        /* ACPI 2.0 QWord Address Space Descriptor (EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR). */
        if (desc[0] == 0x8Au) {
            uint16_t desc_len = (uint16_t)desc[1] | (uint16_t)((uint16_t)desc[2] << 8);
            if (desc_len >= 43u) {
                uint8_t res_type = desc[3];
                uint64_t addr_min = 0;
                uint64_t trans_off = 0;
                uint64_t len = 0;
                memcpy(&addr_min, desc + 14, sizeof(addr_min));
                memcpy(&trans_off, desc + 30, sizeof(trans_off));
                memcpy(&len, desc + 38, sizeof(len));
                uint64_t addr = addr_min + trans_off;
                if (len > 0) {
                    if (res_type == 1u) {
                        info->bar_addr[i] = addr;
                        info->bar_len[i] = len;
                        info->bar_flags[i] = UDRV_IORESOURCE_IO;
                    } else if (res_type == 0u) {
                        uint32_t lo = udrv_pci_read_cfg(pci, 0x10u + (uint32_t)i * 4u, 4u);
                        int is_64 = (i + 1 < 6) && (((lo >> 1) & 0x3u) == 2u);
                        info->bar_addr[i] = addr;
                        info->bar_len[i] = len;
                        info->bar_flags[i] = is_64
                            ? (UDRV_IORESOURCE_MEM | UDRV_IORESOURCE_MEM_64)
                            : UDRV_IORESOURCE_MEM;
                        if (is_64) {
                            ++i;
                        }
                    }
                }
            }
        }
        bs->FreePool(resources);
    }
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
    if (EFI_ERROR(bs->LocateHandleBuffer(ByProtocol, &g_pci_io_guid, NULL,
                                         &num_handles, &handles)) || !handles) {
        return 0;
    }

    size_t found = 0;
    for (UINTN idx = 0; idx < num_handles && found < max_devs; ++idx) {
        void *iface = NULL;
        if (EFI_ERROR(bs->OpenProtocol(handles[idx], &g_pci_io_guid, &iface,
                                       image_handle, NULL, EFI_OPEN_PROTOCOL_GET_PROTOCOL)) || !iface) {
            continue;
        }
        EFI_PCI_IO_PROTOCOL *pci = (EFI_PCI_IO_PROTOCOL *)iface;
        uint32_t vd = udrv_pci_read_cfg(pci, 0x00u, 4u);
        uint16_t v = (uint16_t)(vd & 0xFFFFu);
        uint16_t d = (uint16_t)(vd >> 16);
        if (v == 0xFFFFu ||
            (vendor != UDRV_PCI_ANY_ID && v != vendor) ||
            (device != UDRV_PCI_ANY_ID && d != device)) {
            continue;
        }

        uint8_t hdr_type = (uint8_t)(udrv_pci_read_cfg(pci, 0x0Eu, 1u) & 0x7Fu);
        uint32_t subsys = (hdr_type == 0u) ? udrv_pci_read_cfg(pci, 0x2Cu, 4u) : 0u;
        UINTN seg = 0, bus = 0, dev = 0, func = 0;
        (void)pci->GetLocation(pci, &seg, &bus, &dev, &func);

        struct udrv_pci_dev *info = &out_devs[found++];
        memset(info, 0, sizeof(*info));
        info->handle = handles[idx];
        info->pci_io = pci;
        info->vendor = v;
        info->device = d;
        info->subsys_vendor = (uint16_t)(subsys & 0xFFFFu);
        info->subsys_device = (uint16_t)(subsys >> 16);
        info->class_rev = udrv_pci_read_cfg(pci, 0x08u, 4u);
        info->bus = (uint8_t)bus;
        info->devfn = (uint8_t)((((uint8_t)dev & 0x1Fu) << 3) | ((uint8_t)func & 0x7u));
        info->header_type = hdr_type;
        if (hdr_type == 0u) {
            read_bars_readonly(bs, pci, info);
        }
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
    if (EFI_ERROR(bs->LocateHandleBuffer(ByProtocol, &g_snp_guid, NULL,
                                         &num_handles, &handles))) {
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
