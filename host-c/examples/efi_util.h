/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Minimal zero-libc UEFI example helpers: COM1 serial logging, integer/MAC/IP
 * formatting, and EFI System Partition file reader.
 */
#ifndef UDRV_EFI_UTIL_H
#define UDRV_EFI_UTIL_H

#include <stddef.h>
#include <stdint.h>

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
    for (uint32_t i = 0; i < 10000u; ++i) {
        if ((udrv_inb(0x3FDu) & 0x20u) != 0) {
            break;
        }
    }
    udrv_outb(0x3F8u, b);
}

static inline void log_bytes(const char *s, size_t len)
{
    for (size_t i = 0; i < len; ++i) {
        if (s[i] == '\n') {
            com1_write_byte('\r');
        }
        com1_write_byte((uint8_t)s[i]);
    }
}

static inline void log_str(const char *s)
{
    if (!s) {
        return;
    }
    while (*s) {
        if (*s == '\n') {
            com1_write_byte('\r');
        }
        com1_write_byte((uint8_t)*s++);
    }
}

static inline void log_line(const char *s)
{
    log_str(s);
    log_str("\n");
}

static inline void log_u64(uint64_t v)
{
    char buf[24];
    size_t n = 0;
    if (v == 0) {
        com1_write_byte('0');
        return;
    }
    while (v > 0) {
        buf[n++] = (char)('0' + (v % 10ULL));
        v /= 10ULL;
    }
    while (n > 0) {
        com1_write_byte((uint8_t)buf[--n]);
    }
}

static inline void log_i64(int64_t v)
{
    if (v < 0) {
        com1_write_byte('-');
        uint64_t u = (uint64_t)(-(v + 1)) + 1ULL;
        log_u64(u);
    } else {
        log_u64((uint64_t)v);
    }
}

static inline void log_hex2(uint8_t v)
{
    static const char hex[] = "0123456789abcdef";
    com1_write_byte((uint8_t)hex[(v >> 4) & 0xFu]);
    com1_write_byte((uint8_t)hex[v & 0xFu]);
}

static inline void log_mac(const uint8_t mac[6])
{
    for (int i = 0; i < 6; ++i) {
        if (i > 0) {
            com1_write_byte(':');
        }
        log_hex2(mac[i]);
    }
}

static inline void log_ip(uint32_t ip)
{
    log_u64((ip >> 24) & 0xFFu);
    com1_write_byte('.');
    log_u64((ip >> 16) & 0xFFu);
    com1_write_byte('.');
    log_u64((ip >> 8) & 0xFFu);
    com1_write_byte('.');
    log_u64(ip & 0xFFu);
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
    static const EFI_GUID loaded_img_guid = EFI_LOADED_IMAGE_PROTOCOL_GUID;
    static const EFI_GUID sfs_guid = EFI_SIMPLE_FILE_SYSTEM_PROTOCOL_GUID;
    static const EFI_GUID file_info_guid = EFI_FILE_INFO_GUID;

    if (!bs || !path || !out_buf || !out_len) {
        return -1;
    }
    *out_buf = NULL;
    *out_len = 0;

    void *li_iface = NULL;
    if (EFI_ERROR(bs->HandleProtocol(image_handle, &loaded_img_guid, &li_iface)) || !li_iface) {
        return -2;
    }
    EFI_LOADED_IMAGE_PROTOCOL *li = (EFI_LOADED_IMAGE_PROTOCOL *)li_iface;

    void *sfs_iface = NULL;
    if (EFI_ERROR(bs->HandleProtocol(li->DeviceHandle, &sfs_guid, &sfs_iface)) || !sfs_iface) {
        return -3;
    }
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *sfs = (EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *)sfs_iface;

    EFI_FILE_PROTOCOL *root = NULL;
    if (EFI_ERROR(sfs->OpenVolume(sfs, &root)) || !root) {
        return -4;
    }

    EFI_FILE_PROTOCOL *file = NULL;
    EFI_STATUS st = root->Open(root, &file, path, EFI_FILE_MODE_READ, 0);
    if (EFI_ERROR(st) || !file) {
        root->Close(root);
        return -5;
    }

    uint8_t info_buf[512];
    UINTN info_sz = sizeof(info_buf);
    st = file->GetInfo(file, &file_info_guid, &info_sz, info_buf);
    if (EFI_ERROR(st)) {
        file->Close(file);
        root->Close(root);
        return -6;
    }
    EFI_FILE_INFO *fi = (EFI_FILE_INFO *)info_buf;
    size_t file_size = (size_t)fi->FileSize;

    void *buf = NULL;
    st = bs->AllocatePool(EfiBootServicesData, file_size ? file_size : 1u, &buf);
    if (EFI_ERROR(st) || !buf) {
        file->Close(file);
        root->Close(root);
        return -7;
    }

    size_t off = 0;
    while (off < file_size) {
        UINTN chunk = file_size - off;
        st = file->Read(file, &chunk, (uint8_t *)buf + off);
        if (EFI_ERROR(st) || chunk == 0) {
            break;
        }
        off += (size_t)chunk;
    }

    file->Close(file);
    root->Close(root);

    if (off != file_size) {
        bs->FreePool(buf);
        return -8;
    }

    *out_buf = (uint8_t *)buf;
    *out_len = file_size;
    return 0;
}

#endif /* UDRV_EFI_UTIL_H */
