/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Pure-C UEFI Linux filesystem (.udrv) adversarial torture & RW-protection demo.
 *
 * Exercises:
 *   - Skipping corrupt/zero/random/mangled-superblock disks cleanly
 *   - Zero-byte files, 2 MiB unaligned irregular streaming reads + random seeks
 *   - Sparse file holes, 8-level deep paths, 220-entry paginated directory reads
 *   - POSIX symlink loops (-ELOOP), dangling symlinks (-ENOENT), chained symlinks
 *   - UINT64_MAX / past-EOF / zero-len / -EISDIR / NULL-buf / traversal-clamp checks
 *   - Hostile EFI_FILE_PROTOCOL RW attempts (Open WRITE/CREATE, Write, Delete, SetInfo, Flush)
 *   - Hostile UTF-16 surrogates, overlong paths, EFI_BUFFER_TOO_SMALL dir retry
 *   - Open-handle -EBUSY protection against uninstall_sfs/close UAF
 */
#include "uefi_drivers.h"
#include "efi_util.h"
#include "sha256.h"

#ifndef EFI_WARN_DELETE_FAILURE
#define EFI_WARN_DELETE_FAILURE 1ULL
#endif

static const EFI_GUID g_sfs_guid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
static const EFI_GUID g_file_info_guid = EFI_FILE_INFO_GUID;

static const char DEEP_EXPECTED[] = "deep-nested-uefi-torture-payload\n";

static uint8_t big_byte(uint64_t pos)
{
    return (uint8_t)(((pos * 73ULL) ^ (pos >> 5) ^ 0xA5ULL) & 0xFFULL);
}

static void sha256_final_hex(struct udrv_sha256 *ctx, char out_hex[65])
{
    static const char hex[] = "0123456789abcdef";
    uint8_t digest[32];
    udrv_sha256_final(ctx, digest);
    for (size_t i = 0; i < 32u; ++i) {
        out_hex[i * 2u]      = hex[digest[i] >> 4];
        out_hex[i * 2u + 1u] = hex[digest[i] & 0x0Fu];
    }
    out_hex[64] = '\0';
}

static const char *test_sfs_hostile(EFI_BOOT_SERVICES *bs, struct udrv_fs *fs,
                                    uint64_t big_size, int has_many,
                                    char out_sfs_big_sha[65])
{
    EFI_HANDLE sfs_handle = NULL;
    if (udrv_fs_install_sfs(fs, &sfs_handle) != 0 || !sfs_handle) {
        return "udrv_fs_install_sfs failed";
    }
    void *iface = NULL;
    if (EFI_ERROR(bs->HandleProtocol(sfs_handle, &g_sfs_guid, &iface)) || !iface) {
        (void)udrv_fs_uninstall_sfs(fs);
        return "HandleProtocol(SFS) failed";
    }
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *sfs = (EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *)iface;
    EFI_FILE_PROTOCOL *root = NULL;
    if (EFI_ERROR(sfs->OpenVolume(sfs, &root)) || !root) {
        (void)udrv_fs_uninstall_sfs(fs);
        return "OpenVolume failed";
    }

    /* 1. UAF guard: uninstall_sfs and close MUST return -EBUSY (-16) while root is open! */
    if (udrv_fs_uninstall_sfs(fs) != -16) {
        root->Close(root);
        return "uninstall_sfs succeeded while root handle open!";
    }
    if (udrv_fs_close(fs) != -16) {
        root->Close(root);
        return "udrv_fs_close succeeded while root handle open!";
    }

    /* 2. Hostile RW & invalid-arg attempts via EFI_FILE_PROTOCOL */
    EFI_FILE_PROTOCOL *bad = NULL;
    if (root->Open(root, &bad, NULL, EFI_FILE_MODE_READ, 0) != EFI_INVALID_PARAMETER) {
        if (bad) bad->Close(bad);
        root->Close(root);
        return "Open(NULL) did not return EFI_INVALID_PARAMETER";
    }
    if (root->Open(root, &bad, (const CHAR16 *)L"\\big_2m.bin", 0, 0) != EFI_INVALID_PARAMETER) {
        if (bad) bad->Close(bad);
        root->Close(root);
        return "Open(mode=0) did not return EFI_INVALID_PARAMETER";
    }
    if (root->Open(root, &bad, (const CHAR16 *)L"\\big_2m.bin",
                   EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE, 0) != EFI_WRITE_PROTECTED) {
        if (bad) bad->Close(bad);
        root->Close(root);
        return "Open(READ|WRITE) did not return EFI_WRITE_PROTECTED";
    }
    if (root->Open(root, &bad, (const CHAR16 *)L"\\evil_create.bin",
                   EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0) != EFI_WRITE_PROTECTED) {
        if (bad) bad->Close(bad);
        root->Close(root);
        return "Open(CREATE) did not return EFI_WRITE_PROTECTED";
    }
    uint8_t wbuf[16] = { 0xDE, 0xAD, 0xBE, 0xEF };
    UINTN wsz = sizeof(wbuf);
    if (root->Write(root, &wsz, wbuf) != EFI_WRITE_PROTECTED) {
        root->Close(root);
        return "root->Write() did not return EFI_WRITE_PROTECTED";
    }
    if (root->Flush(root) != EFI_WRITE_PROTECTED) {
        root->Close(root);
        return "root->Flush() did not return EFI_WRITE_PROTECTED";
    }
    if (root->SetInfo(root, &g_file_info_guid, sizeof(wbuf), wbuf) != EFI_WRITE_PROTECTED) {
        root->Close(root);
        return "root->SetInfo() did not return EFI_WRITE_PROTECTED";
    }

    /* 3. Hostile UTF-16 paths: unpaired surrogate & overlong 1100-char path */
    CHAR16 bad_surrogate[4] = { (CHAR16)'\\', 0xD800u, (CHAR16)'x', 0 };
    if (root->Open(root, &bad, bad_surrogate, EFI_FILE_MODE_READ, 0) != EFI_INVALID_PARAMETER) {
        if (bad) bad->Close(bad);
        root->Close(root);
        return "unpaired UTF-16 surrogate not rejected";
    }
    static CHAR16 overlong[1100];
    overlong[0] = (CHAR16)'\\';
    for (size_t i = 1; i < 1098; ++i) overlong[i] = (CHAR16)'a';
    overlong[1098] = 0;
    if (root->Open(root, &bad, overlong, EFI_FILE_MODE_READ, 0) != EFI_INVALID_PARAMETER) {
        if (bad) bad->Close(bad);
        root->Close(root);
        return "overlong UTF-16 path not rejected";
    }

    /* 4. Open /big_2m.bin, hammer Write/SetInfo/Flush/Delete */
    EFI_FILE_PROTOCOL *f_del = NULL;
    if (EFI_ERROR(root->Open(root, &f_del, (const CHAR16 *)L"\\big_2m.bin",
                             EFI_FILE_MODE_READ, 0)) || !f_del) {
        root->Close(root);
        return "SFS Open(\\big_2m.bin) for delete test failed";
    }
    wsz = sizeof(wbuf);
    if (f_del->Write(f_del, &wsz, wbuf) != EFI_WRITE_PROTECTED ||
        f_del->SetInfo(f_del, &g_file_info_guid, sizeof(wbuf), wbuf) != EFI_WRITE_PROTECTED ||
        f_del->Flush(f_del) != EFI_WRITE_PROTECTED) {
        f_del->Close(f_del);
        root->Close(root);
        return "file Write/SetInfo/Flush did not return EFI_WRITE_PROTECTED";
    }
    /* Delete() closes handle per UEFI spec and returns EFI_WARN_DELETE_FAILURE */
    if (f_del->Delete(f_del) != EFI_WARN_DELETE_FAILURE) {
        root->Close(root);
        return "file Delete() did not return EFI_WARN_DELETE_FAILURE";
    }

    /* 5. Streaming 2 MiB SHA-256 read via EFI_FILE_PROTOCOL in irregular chunks */
    EFI_FILE_PROTOCOL *fbig = NULL;
    if (EFI_ERROR(root->Open(root, &fbig, (const CHAR16 *)L"\\big_2m.bin",
                             EFI_FILE_MODE_READ, 0)) || !fbig) {
        root->Close(root);
        return "SFS Open(\\big_2m.bin) failed";
    }
    /* Relative Open() on a non-directory regular file MUST be rejected */
    if (fbig->Open(fbig, &bad, (const CHAR16 *)L"empty.bin",
                   EFI_FILE_MODE_READ, 0) != EFI_INVALID_PARAMETER) {
        if (bad) bad->Close(bad);
        fbig->Close(fbig);
        root->Close(root);
        return "relative Open() on regular file did not return EFI_INVALID_PARAMETER";
    }
    static uint8_t sbuf[65537];
    static const UINTN chunk_sizes[] = { 1, 7, 511, 513, 4095, 4097, 32767, 65537 };
    struct udrv_sha256 sha;
    udrv_sha256_init(&sha);
    uint64_t total = 0;
    size_t cidx = 0;
    while (total < big_size) {
        UINTN want = chunk_sizes[cidx++ % (sizeof(chunk_sizes) / sizeof(chunk_sizes[0]))];
        if (want > (UINTN)(big_size - total)) want = (UINTN)(big_size - total);
        if (EFI_ERROR(fbig->Read(fbig, &want, sbuf)) || want == 0) {
            fbig->Close(fbig);
            root->Close(root);
            return "SFS short read on \\big_2m.bin";
        }
        udrv_sha256_update(&sha, sbuf, (size_t)want);
        total += want;
    }
    /* Read at EOF must return 0 bytes with EFI_SUCCESS */
    UINTN eof_sz = 64;
    if (EFI_ERROR(fbig->Read(fbig, &eof_sz, sbuf)) || eof_sz != 0) {
        fbig->Close(fbig);
        root->Close(root);
        return "SFS read at EOF did not return 0";
    }
    sha256_final_hex(&sha, out_sfs_big_sha);
    fbig->Close(fbig);

    /* 6. SFS EFI_BUFFER_TOO_SMALL dir enumeration on \many (220 entries) */
    if (has_many) {
        EFI_FILE_PROTOCOL *dmany = NULL;
        if (EFI_ERROR(root->Open(root, &dmany, (const CHAR16 *)L"\\many",
                                 EFI_FILE_MODE_READ, 0)) || !dmany) {
            root->Close(root);
            return "SFS Open(\\many) failed";
        }
        uint8_t info_buf[512];
        UINTN tiny = 8;
        if (dmany->Read(dmany, &tiny, info_buf) != EFI_BUFFER_TOO_SMALL || tiny <= 8) {
            dmany->Close(dmany);
            root->Close(root);
            return "SFS dir Read(tiny) did not return EFI_BUFFER_TOO_SMALL";
        }
        int seen = 0;
        for (;;) {
            UINTN sz = sizeof(info_buf);
            if (EFI_ERROR(dmany->Read(dmany, &sz, info_buf))) {
                dmany->Close(dmany);
                root->Close(root);
                return "SFS dir Read(\\many) failed";
            }
            if (sz == 0) break;
            seen++;
        }
        dmany->Close(dmany);
        if (seen != 220) {
            log_str("sfs_many_seen="); log_i64(seen); log_str("\n");
            root->Close(root);
            return "SFS \\many count != 220";
        }
    }

    root->Close(root);
    if (udrv_fs_uninstall_sfs(fs) != 0) {
        return "uninstall_sfs failed after all handles closed";
    }
    return NULL;
}

static const char *run_stress(EFI_HANDLE img, EFI_BOOT_SERVICES *bs)
{
    log_line("UDRV_FS_STRESS_START");

    uint8_t *udrv_buf = NULL;
    size_t udrv_len = 0;
    if (read_esp_file(bs, img, (const CHAR16 *)L"\\EFI\\UEFIDRV\\FS.UDRV",
                      &udrv_buf, &udrv_len) != 0) {
        return "failed to read FS.UDRV";
    }

    struct udrv_block_dev devs[32];
    size_t ndevs = udrv_block_find(bs, img, devs, 32u);
    log_str("block_devs="); log_u64(ndevs); log_str("\n");
    if (ndevs < 4u) {
        bs->FreePool(udrv_buf);
        return "expected >=4 block devices (ESP + corrupt disks + valid disk)";
    }

    /* Mount via auto-probe: MUST cleanly skip ESP + zero + random + corrupt-superblock disks! */
    size_t matched = 0;
    struct udrv_fs *fs = udrv_fs_open_auto(bs, udrv_buf, udrv_len, devs, ndevs,
                                           DDE_FS_MOUNT_RDONLY, udrv_com1_logger, NULL, &matched);
    bs->FreePool(udrv_buf);
    if (!fs) {
        return "udrv_fs_open_auto failed after skipping corrupt disks";
    }
    log_str("mounted_fs="); log_str(udrv_fs_name(fs));
    log_str(" dev_idx="); log_u64(matched); log_str("\n");

    /* 1. Zero-byte file + hostile offsets (UINT64_MAX, past-EOF, len=0) */
    struct dde_fs_stat st;
    if (udrv_fs_stat(fs, "/empty.bin", &st) != 0 || st.size != 0) {
        udrv_fs_close(fs);
        return "/empty.bin stat failed or non-zero";
    }
    uint8_t small[64];
    if (udrv_fs_read(fs, "/empty.bin", 0ULL, small, sizeof(small)) != 0 ||
        udrv_fs_read(fs, "/empty.bin", 0xFFFFFFFFFFFFFFFFULL, small, sizeof(small)) != 0) {
        udrv_fs_close(fs);
        return "/empty.bin read returned non-zero";
    }

    /* 2. 2 MiB file irregular streaming SHA-256 + hostile random seeks */
    if (udrv_fs_stat(fs, "/big_2m.bin", &st) != 0 || st.size != 2ULL * 1024ULL * 1024ULL) {
        udrv_fs_close(fs);
        return "/big_2m.bin stat mismatch";
    }
    if (udrv_fs_read(fs, "/big_2m.bin", 0xFFFFFFFFFFFFFFFFULL, small, sizeof(small)) != 0 ||
        udrv_fs_read(fs, "/big_2m.bin", st.size, small, sizeof(small)) != 0 ||
        udrv_fs_read(fs, "/big_2m.bin", st.size + 4096ULL, small, sizeof(small)) != 0 ||
        udrv_fs_read(fs, "/big_2m.bin", 0ULL, small, 0u) != 0 ||
        udrv_fs_read(fs, "/big_2m.bin", 0ULL, NULL, 16u) >= 0) {
        udrv_fs_close(fs);
        return "hostile offset/NULL-buf check failed on /big_2m.bin";
    }
    if (udrv_fs_stat(fs, "/big_2m.bin/", &st) >= 0 ||
        udrv_fs_stat(fs, "/big_2m.bin/.", &st) >= 0 ||
        udrv_fs_stat(fs, "/big_2m.bin/..", &st) >= 0) {
        udrv_fs_close(fs);
        return "non-dir trailing-slash/dot path unexpectedly succeeded";
    }
    if (udrv_fs_stat(fs, "/big_2m.bin", &st) != 0) {
        udrv_fs_close(fs);
        return "/big_2m.bin re-stat failed";
    }

    static uint8_t rbuf[65537];
    static const size_t sizes[] = { 1, 7, 13, 511, 513, 4095, 4097, 16385, 65537 };
    struct udrv_sha256 big_sha;
    udrv_sha256_init(&big_sha);
    uint64_t off = 0;
    size_t sidx = 0;
    while (off < st.size) {
        size_t want = sizes[sidx++ % (sizeof(sizes) / sizeof(sizes[0]))];
        if (want > (size_t)(st.size - off)) want = (size_t)(st.size - off);
        int64_t got = udrv_fs_read(fs, "/big_2m.bin", off, rbuf, want);
        if (got <= 0) {
            udrv_fs_close(fs);
            return "irregular read failed on /big_2m.bin";
        }
        udrv_sha256_update(&big_sha, rbuf, (size_t)got);
        off += (uint64_t)got;
    }
    char big_hex[65];
    sha256_final_hex(&big_sha, big_hex);

    /* Unaligned random seeks spot-check */
    static const uint64_t seek_offs[] = { 0, 1, 511, 512, 4095, 4096, 1048573, 2097135 };
    for (size_t k = 0; k < sizeof(seek_offs) / sizeof(seek_offs[0]); ++k) {
        uint8_t chk[17];
        int64_t got = udrv_fs_read(fs, "/big_2m.bin", seek_offs[k], chk, sizeof(chk));
        if (got != (int64_t)sizeof(chk)) {
            udrv_fs_close(fs);
            return "random seek short read";
        }
        for (size_t j = 0; j < sizeof(chk); ++j) {
            if (chk[j] != big_byte(seek_offs[k] + j)) {
                udrv_fs_close(fs);
                return "random seek byte mismatch";
            }
        }
    }

    /* 3. Sparse file verification (when present) */
    char sparse_hex[65];
    memset(sparse_hex, 0, sizeof(sparse_hex));
    int sparse_ok = 0;
    if (udrv_fs_stat(fs, "/sparse.bin", &st) == 0 && st.size > 0) {
        struct udrv_sha256 ssha;
        udrv_sha256_init(&ssha);
        uint64_t soff = 0;
        while (soff < st.size) {
            size_t want = (size_t)(st.size - soff);
            if (want > 16384u) want = 16384u;
            int64_t got = udrv_fs_read(fs, "/sparse.bin", soff, rbuf, want);
            if (got <= 0) {
                udrv_fs_close(fs);
                return "sparse file read failed";
            }
            udrv_sha256_update(&ssha, rbuf, (size_t)got);
            soff += (uint64_t)got;
        }
        sha256_final_hex(&ssha, sparse_hex);
        sparse_ok = 1;
    }

    /* 4. 8-level deep path + traversal clamp (when /a exists) */
    int deep_ok = 0;
    if (udrv_fs_stat(fs, "/a/b/c/d/e/f/g/h/deep.txt", &st) == 0) {
        char dbuf[64];
        memset(dbuf, 0, sizeof(dbuf));
        int64_t dgot = udrv_fs_read(fs, "/../../../../a/b/../b/./c/d/e/f/g/h/deep.txt",
                                    0ULL, dbuf, sizeof(dbuf) - 1u);
        size_t dexp = sizeof(DEEP_EXPECTED) - 1u;
        if (dgot != (int64_t)dexp || memcmp(dbuf, DEEP_EXPECTED, dexp) != 0) {
            udrv_fs_close(fs);
            return "deep/traversal-clamp read mismatch";
        }
        deep_ok = 1;
    }

    /* 5. Wide 220-entry paginated directory + -EISDIR check (when /many exists) */
    int many_ok = 0;
    if (udrv_fs_stat(fs, "/many", &st) == 0 && st.type == DDE_FS_TYPE_DIR) {
        if (udrv_fs_read(fs, "/many", 0ULL, small, sizeof(small)) != -21) {
            udrv_fs_close(fs);
            return "reading /many dir did not return -EISDIR";
        }
        static struct dde_fs_dirent page[17];
        size_t total_ents = 0;
        for (;;) {
            int32_t n = udrv_fs_readdir(fs, "/many", page, 17u, total_ents);
            if (n < 0) {
                udrv_fs_close(fs);
                return "paginated readdir(/many) failed";
            }
            if (n == 0) break;
            total_ents += (size_t)n;
            if (total_ents > 500u) {
                udrv_fs_close(fs);
                return "paginated readdir(/many) infinite loop";
            }
        }
        if (total_ents != 220u) {
            log_str("many_total="); log_u64(total_ents); log_str("\n");
            udrv_fs_close(fs);
            return "paginated readdir(/many) count != 220";
        }
        /* Read several files in /many to stress inode lookup + eviction paths */
        for (int k = 0; k < 32; ++k) {
            char mpath[32];
            mpath[0] = '/'; mpath[1] = 'm'; mpath[2] = 'a'; mpath[3] = 'n'; mpath[4] = 'y';
            mpath[5] = '/'; mpath[6] = 'f';
            mpath[7] = (char)('0' + (k / 100) % 10);
            mpath[8] = (char)('0' + (k / 10) % 10);
            mpath[9] = (char)('0' + (k % 10));
            mpath[10] = '.'; mpath[11] = 't'; mpath[12] = 'x'; mpath[13] = 't'; mpath[14] = '\0';
            char mbuf[16];
            int64_t mgot = udrv_fs_read(fs, mpath, 0ULL, mbuf, sizeof(mbuf));
            if (mgot != 9 || memcmp(mbuf, "file-", 5) != 0) {
                udrv_fs_close(fs);
                return "/many file read verification failed";
            }
        }
        many_ok = 1;
    }

    /* 5b. Compressed-extent verification (when /compress_test.bin exists) */
    char compress_hex[65];
    memset(compress_hex, 0, sizeof(compress_hex));
    int compress_ok = 0;
    if (udrv_fs_stat(fs, "/compress_test.bin", &st) == 0 && st.size > 0) {
        struct udrv_sha256 csha;
        udrv_sha256_init(&csha);
        uint64_t coff = 0;
        while (coff < st.size) {
            size_t want = (size_t)(st.size - coff);
            if (want > 16384u) want = 16384u;
            int64_t got = udrv_fs_read(fs, "/compress_test.bin", coff, rbuf, want);
            if (got <= 0) {
                udrv_fs_close(fs);
                return "/compress_test.bin read failed";
            }
            udrv_sha256_update(&csha, rbuf, (size_t)got);
            coff += (uint64_t)got;
        }
        sha256_final_hex(&csha, compress_hex);
        compress_ok = 1;
    }

    /* 6. POSIX symlink loop (-ELOOP), dangling (-ENOENT), chained symlinks */
    int symlink_torture_ok = 0;
    char ltarget[128];
    if (udrv_fs_readlink(fs, "/loop_a", ltarget, sizeof(ltarget)) > 0) {
        if (udrv_fs_stat(fs, "/loop_a", &st) >= 0 ||
            udrv_fs_read(fs, "/loop_a", 0ULL, small, sizeof(small)) >= 0) {
            udrv_fs_close(fs);
            return "symlink loop did not fail!";
        }
        if (udrv_fs_stat(fs, "/dangling", &st) >= 0) {
            udrv_fs_close(fs);
            return "dangling symlink unexpectedly succeeded!";
        }
        char cbuf[64];
        memset(cbuf, 0, sizeof(cbuf));
        int64_t cgot = udrv_fs_read(fs, "/chain_3", 0ULL, cbuf, sizeof(cbuf) - 1u);
        size_t dexp = sizeof(DEEP_EXPECTED) - 1u;
        if (cgot != (int64_t)dexp || memcmp(cbuf, DEEP_EXPECTED, dexp) != 0) {
            udrv_fs_close(fs);
            return "chained symlink /chain_3 mismatch";
        }
        symlink_torture_ok = 1;
    }

    /* 7. Hostile EFI_SIMPLE_FILE_SYSTEM_PROTOCOL RW & UAF torture */
    char sfs_big_hex[65];
    memset(sfs_big_hex, 0, sizeof(sfs_big_hex));
    const char *sfs_err = test_sfs_hostile(bs, fs, 2ULL * 1024ULL * 1024ULL, many_ok, sfs_big_hex);
    if (sfs_err) {
        udrv_fs_close(fs);
        return sfs_err;
    }

    log_str("UDRV_FS_STRESS_PASS fs="); log_str(udrv_fs_name(fs));
    log_str(" big_sha256="); log_str(big_hex);
    log_str(" sfs_sha256="); log_str(sfs_big_hex);
    log_str(" sparse_ok="); log_u64((uint64_t)sparse_ok);
    if (sparse_ok) {
        log_str(" sparse_sha256="); log_str(sparse_hex);
    }
    if (compress_ok) {
        log_str(" compress_ok=1 compress_sha256="); log_str(compress_hex);
    }
    log_str(" deep_ok="); log_u64((uint64_t)deep_ok);
    log_str(" many_ok="); log_u64((uint64_t)many_ok);
    log_str(" symlink_torture_ok="); log_u64((uint64_t)symlink_torture_ok);
    log_str("\n");

    if (udrv_fs_close(fs) != 0) {
        return "udrv_fs_close failed after SFS uninstall";
    }
    return NULL;
}

EFI_STATUS EFIAPI efi_main(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable)
{
    EFI_BOOT_SERVICES *bs = SystemTable->BootServices;
    (void)bs->SetWatchdogTimer(0, 0, 0, NULL);

    const char *err = run_stress(ImageHandle, bs);
    if (err) {
        log_str("UDRV_FS_STRESS_FAIL reason=");
        log_line(err);
    }
    bs->Stall(100000);
    SystemTable->RuntimeServices->ResetSystem(EfiResetShutdown, EFI_SUCCESS, 0, NULL);
    return EFI_SUCCESS;
}
