/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Minimal zero-libc UEFI example helpers: COM1 serial logging and ESP file reader.
 */
#ifndef UDRV_EFI_UTIL_H
#define UDRV_EFI_UTIL_H

#include "uefi_min.h"

static inline uint8_t udrv_inb(uint16_t port)
{
    uint8_t val = 0;
    __asm__ __volatile__("inb %1, %0" : "=a"(val) : "Nd"(port));
    return val;
}

static inline void udrv_outb(uint16_t port, uint8_t val)
{
    __asm__ __volatile__("outb %0, %1" : : "a"(val), "Nd"(port));
}

static inline void com1_write_byte(uint8_t b)
{
    for (uint32_t i = 0; i < 10000u && (udrv_inb(0x3FDu) & 0x20u) == 0; ++i) {}
    udrv_outb(0x3F8u, b);
}

static inline void log_bytes(const char *s, size_t len)
{
    for (size_t i = 0; i < len; ++i) {
        if (s[i] == '\n') com1_write_byte('\r');
        com1_write_byte((uint8_t)s[i]);
    }
}

static inline void log_str(const char *s)
{
    if (!s) return;
    while (*s) {
        if (*s == '\n') com1_write_byte('\r');
        com1_write_byte((uint8_t)*s++);
    }
}

static inline void log_line(const char *s)
{
    log_str(s);
    com1_write_byte('\r');
    com1_write_byte('\n');
}

static inline void log_u64(uint64_t v)
{
    char buf[24];
    size_t n = 0;
    do {
        buf[n++] = (char)('0' + (v % 10ULL));
        v /= 10ULL;
    } while (v > 0);
    while (n > 0) com1_write_byte((uint8_t)buf[--n]);
}

static inline void log_i64(int64_t v)
{
    if (v < 0) {
        com1_write_byte('-');
        log_u64((uint64_t)(-(v + 1)) + 1ULL);
    } else {
        log_u64((uint64_t)v);
    }
}

static inline void log_hex2(uint8_t v)
{
    static const char hex[] = "0123456789abcdef";
    com1_write_byte((uint8_t)hex[v >> 4]);
    com1_write_byte((uint8_t)hex[v & 0xFu]);
}

static inline void log_mac(const uint8_t mac[6])
{
    for (int i = 0; i < 6; ++i) {
        if (i > 0) com1_write_byte(':');
        log_hex2(mac[i]);
    }
}

static inline void log_ip(uint32_t ip)
{
    for (int s = 24; s >= 0; s -= 8) {
        if (s < 24) com1_write_byte('.');
        log_u64((ip >> s) & 0xFFu);
    }
}

static inline void udrv_com1_logger(void *ctx, uint32_t level, const char *msg, size_t len)
{
    (void)ctx;
    (void)level;
    log_bytes(msg, len);
}

static inline int read_esp_file(EFI_BOOT_SERVICES *bs, EFI_HANDLE image_handle,
                                const CHAR16 *path, uint8_t **out_buf, size_t *out_len)
{
    static const EFI_GUID li_guid = EFI_LOADED_IMAGE_PROTOCOL_GUID;
    static const EFI_GUID sfs_guid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
    static const EFI_GUID fi_guid = EFI_FILE_INFO_GUID;

    if (!bs || !path || !out_buf || !out_len) return -1;
    *out_buf = NULL;
    *out_len = 0;

    void *li_p = NULL, *sfs_p = NULL;
    EFI_FILE_PROTOCOL *root = NULL, *file = NULL;
    void *buf = NULL;
    int rc = -2;

    if (EFI_ERROR(bs->HandleProtocol(image_handle, &li_guid, &li_p)) || !li_p) return -2;
    EFI_LOADED_IMAGE_PROTOCOL *li = (EFI_LOADED_IMAGE_PROTOCOL *)li_p;
    if (EFI_ERROR(bs->HandleProtocol(li->DeviceHandle, &sfs_guid, &sfs_p)) || !sfs_p) return -3;
    if (EFI_ERROR(((EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *)sfs_p)->OpenVolume(
                      (EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *)sfs_p, &root)) || !root) return -4;

    if (EFI_ERROR(root->Open(root, &file, path, EFI_FILE_MODE_READ, 0)) || !file) {
        rc = -5;
        goto cleanup;
    }

    uint8_t info_buf[512];
    UINTN info_sz = sizeof(info_buf);
    if (EFI_ERROR(file->GetInfo(file, &fi_guid, &info_sz, info_buf))) {
        rc = -6;
        goto cleanup;
    }
    size_t file_size = (size_t)((EFI_FILE_INFO *)info_buf)->FileSize;
    if (EFI_ERROR(bs->AllocatePool(EfiBootServicesData, file_size ? file_size : 1u, &buf)) || !buf) {
        rc = -7;
        goto cleanup;
    }

    size_t off = 0;
    while (off < file_size) {
        UINTN chunk = file_size - off;
        if (EFI_ERROR(file->Read(file, &chunk, (uint8_t *)buf + off)) || chunk == 0) break;
        off += (size_t)chunk;
    }
    if (off != file_size) {
        bs->FreePool(buf);
        rc = -8;
        goto cleanup;
    }

    *out_buf = (uint8_t *)buf;
    *out_len = file_size;
    rc = 0;

cleanup:
    if (file) file->Close(file);
    if (root) root->Close(root);
    return rc;
}

#endif /* UDRV_EFI_UTIL_H */
