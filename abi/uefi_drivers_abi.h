/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * uefi-drivers binary ABI v1.
 *
 * Shared contract between any UEFI host implementation (Rust crate today,
 * pure-C UEFI host in progress) and freestanding x86_64 LP64 ELF64 PIE
 * driver modules (.udrv).
 *
 * Calling convention: every function pointer in this header uses the
 * System V AMD64 ABI (extern "sysv64" in Rust, __attribute__((sysv_abi)) in
 * Microsoft-ABI UEFI C toolchains).
 */
#ifndef UEFI_DRIVERS_ABI_H
#define UEFI_DRIVERS_ABI_H

#include <stddef.h>
#include <stdint.h>

#define UEFI_DRIVERS_ABI_VERSION 1u

#define DDE_LOG_ERR   0u
#define DDE_LOG_WARN  1u
#define DDE_LOG_INFO  2u
#define DDE_LOG_DEBUG 3u

#define DDE_WIFI_SEC_OPEN 0u
#define DDE_WIFI_SEC_WPA2 1u

struct dde_wifi_bss {
    uint8_t  bssid[6];
    uint8_t  ssid_len;
    uint8_t  channel;
    int8_t   rssi;
    uint8_t  security; /* DDE_WIFI_SEC_* */
    uint16_t reserved;
    uint8_t  ssid[32];
};

struct dde_wifi_status {
    uint32_t connected;
    uint8_t  bssid[6];
    uint8_t  channel;
    uint8_t  hw_crypto;
    uint64_t tx_frames;
    uint64_t rx_frames;
};

struct dde_pci_desc {
    void     *pci_handle;
    uint16_t  vendor;
    uint16_t  device;
    uint16_t  subsys_vendor;
    uint16_t  subsys_device;
    uint32_t  class_rev;
    uint8_t   bus;
    uint8_t   devfn;
    uint16_t  reserved;
    uint64_t  bar_addr[6];
    uint64_t  bar_len[6];
    uint32_t  bar_flags[6];
};

struct dde_host_ops {
    uint32_t abi_version;
    uint32_t flags;
    void    *ctx;

    void    (*log)(void *ctx, uint32_t level, const char *msg, size_t len);
    void   *(*alloc_pages)(void *ctx, size_t num_pages);
    void    (*free_pages)(void *ctx, void *ptr, size_t num_pages);
    void   *(*alloc_pool)(void *ctx, size_t size, size_t align);
    void    (*free_pool)(void *ctx, void *ptr);

    uint64_t (*time_us)(void *ctx);
    void     (*stall_us)(void *ctx, uint64_t us);

    uint32_t (*pci_read_cfg)(void *pci_handle, uint32_t offset, uint32_t width);
    void     (*pci_write_cfg)(void *pci_handle, uint32_t offset, uint32_t width, uint32_t val);
    int32_t  (*pci_enable_io_mem_bm)(void *pci_handle);

    void     (*rx_packet)(void *ctx, const uint8_t *data, size_t len);
    int32_t  (*read_firmware)(void *ctx, const char *name, uint8_t **out_data, size_t *out_len);
};

struct dde_driver_api {
    uint32_t abi_version;
    uint32_t driver_count;

    int32_t (*probe_pci)(const struct dde_pci_desc *desc);
    int32_t (*poll)(void);
    int32_t (*tx_packet)(const uint8_t *data, size_t len);
    int32_t (*get_mac)(uint8_t out_mac[6]);
    int32_t (*link_up)(void);
    void    (*shutdown)(void);

    /* Optional Wi-Fi (mac80211) extensions (populated when is_wifi != 0). */
    uint32_t is_wifi;
    uint32_t reserved_wifi;
    int32_t (*wifi_scan)(struct dde_wifi_bss *out_bss, size_t max_bss);
    int32_t (*wifi_connect)(const uint8_t *ssid, size_t ssid_len,
                            const uint8_t *pass, size_t pass_len);
    int32_t (*wifi_disconnect)(void);
    int32_t (*wifi_status)(struct dde_wifi_status *out_status);
};

/* Entry point of every .udrv ELF64 PIE module (SysV AMD64 ABI). */
int32_t dde_module_entry(const struct dde_host_ops *ops, struct dde_driver_api *api);

#endif /* UEFI_DRIVERS_ABI_H */
