/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C libc-less UEFI driver load verification demo.
 */
#include "uefi_drivers.h"
#include "efi_util.h"

static const char *run_demo(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_MT7921E_START");
    if (udrv_count_snp(bs) != 0) return "expected 0 OVMF SNP handles";

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\DRIVER.UDRV", &udrv_buf, &udrv_len) != 0 &&
        read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\MT7921E.UDRV", &udrv_buf, &udrv_len) != 0) {
        return "failed to read DRIVER.UDRV or MT7921E.UDRV";
    }
    log_str("loaded_mt7921e_bytes="); log_u64(udrv_len); log_str("\n");

    struct udrv_module *mod = udrv_module_load(bs, udrv_buf, udrv_len,
                                               udrv_com1_logger, NULL, NULL, NULL);
    bs->FreePool(udrv_buf);
    if (!mod) return "udrv_module_load failed";

    uint32_t drivers = udrv_module_driver_count(mod);
    int is_wifi = udrv_module_is_wifi(mod);
    struct udrv_pci_dev pci;
    const char *err = NULL;

    if (drivers == 0u) {
        err = "expected driver_count >= 1";
    } else if (!is_wifi) {
        err = "expected is_wifi == 1";
    } else if (udrv_pci_find(bs, img, 0x8086u, 0x100eu, &pci, 1) != 1u) {
        err = "expected QEMU 8086:100e PCI device";
    } else {
        int32_t rc = udrv_module_try_probe(mod, &pci);
        if (rc != -19) {
            err = "expected -ENODEV (-19) for non-MediaTek PCI device";
        } else {
            log_str("UDRV_MT7921E_PASS bytes="); log_u64(udrv_len);
            log_str(" drivers="); log_u64(drivers);
            log_str(" is_wifi="); log_u64((uint64_t)is_wifi);
            log_str(" non_mtk_rc="); log_i64(rc); log_str("\n");
        }
    }
    udrv_module_shutdown(mod);
    return err;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    (void)bs->SetWatchdogTimer(0, 0, 0, NULL);

    const char *err = run_demo(ImageHandle, bs);
    if (err) {
        log_str("UDRV_MT7921E_FAIL reason=");
        log_line(err);
    }
    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
