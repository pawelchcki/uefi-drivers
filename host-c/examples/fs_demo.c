/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C libc-less UEFI Linux filesystem (.udrv) verification demo.
 *
 * Mounts \EFI\UEFIDRV\FS.UDRV onto the first matching UEFI EFI_BLOCK_IO_PROTOCOL
 * disk/partition, verifies /hello.txt, /subdir/payload.bin, directory listing,
 * optional /link.txt symlink, and installs EFI_SIMPLE_FILE_SYSTEM_PROTOCOL to
 * re-read \subdir\payload.bin via standard UEFI EFI_FILE_PROTOCOL.
 */
#include "uefi_drivers.h"
#include "efi_util.h"
#include "sha256.h"

static const EFI_GUID g_demo_sfs_guid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
static const EFI_GUID g_demo_file_info_guid = EFI_FILE_INFO_GUID;

static const char EXPECTED_HELLO[] = "hello from linux fs inside uefi\n";

static int verify_via_sfs(EFI_BOOT_SERVICES *bs, EFI_HANDLE sfs_handle,
                          uint64_t expected_size, char out_hex[65])
{
    void *iface = NULL;
    if (EFI_ERROR(bs->HandleProtocol(sfs_handle, &g_demo_sfs_guid, &iface)) || !iface) {
        return -1;
    }
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *sfs = (EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *)iface;
    EFI_FILE_PROTOCOL *root = NULL;
    if (EFI_ERROR(sfs->OpenVolume(sfs, &root)) || !root) {
        return -2;
    }

    /* Iterate root directory entries via standard UEFI Read(dir) */
    uint8_t info_buf[512];
    int dir_entries = 0;
    for (;;) {
        UINTN sz = sizeof(info_buf);
        if (EFI_ERROR(root->Read(root, &sz, info_buf))) {
            root->Close(root);
            return -3;
        }
        if (sz == 0) break;
        dir_entries++;
    }
    if (dir_entries < 2) {
        root->Close(root);
        return -4;
    }

    EFI_FILE_PROTOCOL *file = NULL;
    if ((EFI_ERROR(root->Open(root, &file, (const CHAR16 *)L"\\subdir\\payload.bin",
                              EFI_FILE_MODE_READ, 0)) || !file) &&
        (EFI_ERROR(root->Open(root, &file, (const CHAR16 *)L"\\payload.bin",
                              EFI_FILE_MODE_READ, 0)) || !file)) {
        root->Close(root);
        return -5;
    }

    UINTN isz = sizeof(info_buf);
    if (EFI_ERROR(file->GetInfo(file, &g_demo_file_info_guid, &isz, info_buf))) {
        file->Close(file);
        root->Close(root);
        return -6;
    }
    EFI_FILE_INFO *fi = (EFI_FILE_INFO *)info_buf;
    if (fi->FileSize != expected_size) {
        file->Close(file);
        root->Close(root);
        return -7;
    }

    /* Exercise SetPosition(EOF) + GetPosition + SetPosition(0) */
    uint64_t pos = 0;
    if (EFI_ERROR(file->SetPosition(file, 0xFFFFFFFFFFFFFFFFULL)) ||
        EFI_ERROR(file->GetPosition(file, &pos)) || pos != expected_size ||
        EFI_ERROR(file->SetPosition(file, 0ULL))) {
        file->Close(file);
        root->Close(root);
        return -8;
    }

    uint8_t *buf = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, (UINTN)expected_size, (void **)&buf)) || !buf) {
        file->Close(file);
        root->Close(root);
        return -9;
    }

    uint64_t total = 0;
    while (total < expected_size) {
        UINTN chunk = (UINTN)(expected_size - total);
        if (chunk > 8192u) chunk = 8192u;
        if (EFI_ERROR(file->Read(file, &chunk, buf + total)) || chunk == 0) {
            break;
        }
        total += chunk;
    }
    file->Close(file);
    root->Close(root);

    if (total != expected_size) {
        bs->FreePool(buf);
        return -10;
    }
    udrv_sha256_hex(buf, (size_t)expected_size, out_hex);
    bs->FreePool(buf);
    return 0;
}

static const char *run_demo(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_FS_START");

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\FS.UDRV", &udrv_buf, &udrv_len) != 0) {
        return "failed to read FS.UDRV";
    }
    log_str("loaded_fs_udrv_bytes="); log_u64(udrv_len); log_str("\n");

    struct udrv_block_dev devs[32];
    size_t ndevs = udrv_block_find(bs, img, devs, 32u);
    log_str("block_devs="); log_u64(ndevs); log_str("\n");
    if (ndevs == 0) {
        bs->FreePool(udrv_buf);
        return "no UEFI BlockIo devices found";
    }

    size_t matched = 0;
    struct udrv_fs *fs = udrv_fs_open_auto(bs, udrv_buf, udrv_len, devs, ndevs,
                                           DDE_FS_MOUNT_RDONLY, udrv_com1_logger, NULL, &matched);
    bs->FreePool(udrv_buf);
    if (!fs) {
        return "udrv_fs_open_auto failed to mount any block device";
    }
    log_str("mounted_fs="); log_str(udrv_fs_name(fs));
    log_str(" dev_idx="); log_u64(matched); log_str("\n");

    static struct dde_fs_dirent ents[16];
    int32_t nents = udrv_fs_readdir(fs, "/", ents, 16u, 0u);
    if (nents < 2) {
        udrv_fs_close(fs);
        return "readdir(/) returned fewer than 2 entries";
    }
    for (int32_t i = 0; i < nents; ++i) {
        log_str("dirent /"); log_str(ents[i].name);
        log_str(" type="); log_u64(ents[i].type);
        log_str(" size="); log_u64(ents[i].size); log_str("\n");
    }

    /* Verify /hello.txt */
    char hello_buf[64];
    memset(hello_buf, 0, sizeof(hello_buf));
    int64_t hgot = udrv_fs_read(fs, "/hello.txt", 0ULL, hello_buf, sizeof(hello_buf) - 1u);
    size_t hexp = sizeof(EXPECTED_HELLO) - 1u;
    int hello_ok = (hgot == (int64_t)hexp && memcmp(hello_buf, EXPECTED_HELLO, hexp) == 0);
    if (!hello_ok) {
        udrv_fs_close(fs);
        return "/hello.txt content mismatch";
    }

    /* Verify /subdir/payload.bin (or /payload.bin on flat root images) */
    const char *payload_path = "/subdir/payload.bin";
    struct dde_fs_stat pst;
    if (udrv_fs_stat(fs, payload_path, &pst) != 0) {
        payload_path = "/payload.bin";
        if (udrv_fs_stat(fs, payload_path, &pst) != 0) {
            udrv_fs_close(fs);
            return "stat(payload.bin) failed";
        }
    }
    if (pst.type != DDE_FS_TYPE_REG || pst.size == 0) {
        udrv_fs_close(fs);
        return "payload.bin invalid type or empty";
    }
    uint8_t *pbuf = NULL;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, (UINTN)pst.size, (void **)&pbuf)) || !pbuf) {
        udrv_fs_close(fs);
        return "AllocatePool for payload failed";
    }
    int64_t pgot = udrv_fs_read(fs, payload_path, 0ULL, pbuf, (size_t)pst.size);
    if (pgot != (int64_t)pst.size) {
        bs->FreePool(pbuf);
        udrv_fs_close(fs);
        return "read(/subdir/payload.bin) short read";
    }
    char sha_hex[65];
    udrv_sha256_hex(pbuf, (size_t)pst.size, sha_hex);

    /* Optional symlink check (/link.txt -> subdir/payload.bin) */
    char link_target[128];
    int symlink_ok = 0;
    if (udrv_fs_readlink(fs, "/link.txt", link_target, sizeof(link_target)) > 0) {
        log_str("readlink /link.txt -> "); log_line(link_target);
        uint8_t *lbuf = NULL;
        if (!EFI_ERROR(bs->AllocatePool(EfiBootServicesData, (UINTN)pst.size, (void **)&lbuf)) && lbuf) {
            int64_t lgot = udrv_fs_read(fs, "/link.txt", 0ULL, lbuf, (size_t)pst.size);
            if (lgot == (int64_t)pst.size && memcmp(lbuf, pbuf, (size_t)pst.size) == 0) {
                symlink_ok = 1;
            }
            bs->FreePool(lbuf);
        }
    }
    bs->FreePool(pbuf);

    /* Install EFI_SIMPLE_FILE_SYSTEM_PROTOCOL and verify payload through UEFI itself! */
    EFI_HANDLE sfs_handle = NULL;
    if (udrv_fs_install_sfs(fs, &sfs_handle) != 0 || !sfs_handle) {
        udrv_fs_close(fs);
        return "udrv_fs_install_sfs failed";
    }
    char sfs_hex[65];
    memset(sfs_hex, 0, sizeof(sfs_hex));
    int sfs_rc = verify_via_sfs(bs, sfs_handle, pst.size, sfs_hex);
    udrv_fs_uninstall_sfs(fs);
    if (sfs_rc != 0) {
        log_str("verify_via_sfs rc="); log_i64(sfs_rc); log_str("\n");
        udrv_fs_close(fs);
        return "EFI_SIMPLE_FILE_SYSTEM_PROTOCOL verification failed";
    }

    log_str("UDRV_FS_PASS fs="); log_str(udrv_fs_name(fs));
    log_str(" hello_ok="); log_u64((uint64_t)hello_ok);
    log_str(" payload_bytes="); log_u64(pst.size);
    log_str(" sha256="); log_str(sha_hex);
    log_str(" sfs_sha256="); log_str(sfs_hex);
    log_str(" symlink_ok="); log_u64((uint64_t)symlink_ok);
    log_str("\n");

    udrv_fs_close(fs);
    return NULL;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    (void)bs->SetWatchdogTimer(0, 0, 0, NULL);

    const char *err = run_demo(ImageHandle, bs);
    if (err) {
        log_str("UDRV_FS_FAIL reason=");
        log_line(err);
    }
    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
