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

#ifndef UDRV_SYSV_ABI
#  if defined(__GNUC__) || defined(__clang__)
#    define UDRV_SYSV_ABI __attribute__((sysv_abi))
#  else
#    define UDRV_SYSV_ABI
#  endif
#endif

#define DDE_LOG_ERR   0u
#define DDE_LOG_WARN  1u
#define DDE_LOG_INFO  2u
#define DDE_LOG_DEBUG 3u

#define DDE_WIFI_SEC_OPEN 0u
#define DDE_WIFI_SEC_WPA2 1u

#define DDE_FS_TYPE_UNKNOWN 0u
#define DDE_FS_TYPE_REG     1u
#define DDE_FS_TYPE_DIR     2u
#define DDE_FS_TYPE_LNK     3u

#define DDE_FS_MOUNT_RDONLY (1u << 0)

struct dde_fs_stat {
    uint64_t ino;
    uint64_t size;
    uint64_t mtime_sec;
    uint32_t mode;
    uint32_t type; /* DDE_FS_TYPE_* */
};

struct dde_fs_dirent {
    uint64_t ino;
    uint64_t size;
    uint32_t type; /* DDE_FS_TYPE_* */
    uint16_t name_len;
    uint16_t reserved;
    char     name[768];
};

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

#define DDE_HOST_FLAG_DMA_ADDR (1u << 0)
#define DDE_HOST_FLAG_BLOCK_IO (1u << 1)

struct dde_host_ops {
    uint32_t abi_version;
    uint32_t flags;
    void    *ctx;

    void     (UDRV_SYSV_ABI *log)(void *ctx, uint32_t level, const char *msg, size_t len);
    void    *(UDRV_SYSV_ABI *alloc_pages)(void *ctx, size_t num_pages);
    void     (UDRV_SYSV_ABI *free_pages)(void *ctx, void *ptr, size_t num_pages);
    void    *(UDRV_SYSV_ABI *alloc_pool)(void *ctx, size_t size, size_t align);
    void     (UDRV_SYSV_ABI *free_pool)(void *ctx, void *ptr);

    uint64_t (UDRV_SYSV_ABI *time_us)(void *ctx);
    void     (UDRV_SYSV_ABI *stall_us)(void *ctx, uint64_t us);

    uint32_t (UDRV_SYSV_ABI *pci_read_cfg)(void *pci_handle, uint32_t offset, uint32_t width);
    void     (UDRV_SYSV_ABI *pci_write_cfg)(void *pci_handle, uint32_t offset, uint32_t width, uint32_t val);
    int32_t  (UDRV_SYSV_ABI *pci_enable_io_mem_bm)(void *pci_handle);

    void     (UDRV_SYSV_ABI *rx_packet)(void *ctx, const uint8_t *data, size_t len);
    int32_t  (UDRV_SYSV_ABI *read_firmware)(void *ctx, const char *name, uint8_t **out_data, size_t *out_len);

    /* Optional (valid when flags & DDE_HOST_FLAG_DMA_ADDR): translate a host
     * CPU pointer from alloc_pages/alloc_pool to the PCIe IOMMU DeviceAddress
     * returned by EFI_PCI_IO_PROTOCOL.Map().
     */
    uint64_t (UDRV_SYSV_ABI *dma_addr)(void *ctx, const void *cpu_addr);

    /* Optional (valid when flags & DDE_HOST_FLAG_BLOCK_IO): byte-addressed
     * synchronous block device I/O backed by UEFI EFI_BLOCK_IO_PROTOCOL /
     * EFI_DISK_IO_PROTOCOL for Linux filesystem (.udrv) drivers.
     */
    int32_t  (UDRV_SYSV_ABI *block_info)(void *ctx, uint64_t *out_byte_size, uint32_t *out_block_size);
    int32_t  (UDRV_SYSV_ABI *block_read)(void *ctx, uint64_t byte_offset, void *buf, size_t len);
    int32_t  (UDRV_SYSV_ABI *block_write)(void *ctx, uint64_t byte_offset, const void *buf, size_t len);
};

struct dde_driver_api {
    uint32_t abi_version;
    uint32_t driver_count;

    int32_t (UDRV_SYSV_ABI *probe_pci)(const struct dde_pci_desc *desc);
    int32_t (UDRV_SYSV_ABI *poll)(void);
    int32_t (UDRV_SYSV_ABI *tx_packet)(const uint8_t *data, size_t len);
    int32_t (UDRV_SYSV_ABI *get_mac)(uint8_t out_mac[6]);
    int32_t (UDRV_SYSV_ABI *link_up)(void);
    void    (UDRV_SYSV_ABI *shutdown)(void);

    /* Optional Wi-Fi (mac80211) extensions (populated when is_wifi != 0). */
    uint32_t is_wifi;
    uint32_t reserved_wifi;
    int32_t (UDRV_SYSV_ABI *wifi_scan)(struct dde_wifi_bss *out_bss, size_t max_bss);
    int32_t (UDRV_SYSV_ABI *wifi_connect)(const uint8_t *ssid, size_t ssid_len,
                                          const uint8_t *pass, size_t pass_len);
    int32_t (UDRV_SYSV_ABI *wifi_disconnect)(void);
    int32_t (UDRV_SYSV_ABI *wifi_status)(struct dde_wifi_status *out_status);

    /* Optional Filesystem (VFS) extensions (populated when is_fs != 0). */
    uint32_t    is_fs;
    uint32_t    fs_flags;
    const char *fs_name;
    int32_t (UDRV_SYSV_ABI *fs_mount)(uint32_t flags);
    void    (UDRV_SYSV_ABI *fs_unmount)(void);
    int32_t (UDRV_SYSV_ABI *fs_stat)(const char *path, struct dde_fs_stat *out_stat);
    int32_t (UDRV_SYSV_ABI *fs_readdir)(const char *path,
                                        struct dde_fs_dirent *out_entries,
                                        size_t max_entries,
                                        size_t offset);
    int64_t (UDRV_SYSV_ABI *fs_read)(const char *path,
                                     uint64_t offset,
                                     void *buf,
                                     size_t len);
    int32_t (UDRV_SYSV_ABI *fs_readlink)(const char *path,
                                         char *out_buf,
                                         size_t buf_cap);
};

/* Entry point of every .udrv ELF64 PIE module (SysV AMD64 ABI). */
int32_t UDRV_SYSV_ABI dde_module_entry(const struct dde_host_ops *ops, struct dde_driver_api *api);

#endif /* UEFI_DRIVERS_ABI_H */
