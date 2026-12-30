/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Pure libc-less C UEFI host library for loading and driving .udrv
 * (freestanding x86_64 LP64 ELF64 PIE Linux driver) modules.
 */
#ifndef UEFI_DRIVERS_H
#define UEFI_DRIVERS_H

#include <stddef.h>
#include <stdint.h>

#include "uefi_min.h"
#include "uefi_drivers_abi.h"

#define UDRV_PCI_ANY_ID 0xFFFFu

#define UDRV_IORESOURCE_IO     0x00000100u
#define UDRV_IORESOURCE_MEM    0x00000200u
#define UDRV_IORESOURCE_MEM_64 0x00100000u

struct udrv_pci_dev {
    EFI_HANDLE           handle;
    EFI_PCI_IO_PROTOCOL *pci_io;
    uint16_t             vendor;
    uint16_t             device;
    uint16_t             subsys_vendor;
    uint16_t             subsys_device;
    uint32_t             class_rev;
    uint8_t              bus;
    uint8_t              devfn;
    uint8_t              header_type;
    uint8_t              reserved;
    uint64_t             bar_addr[6];
    uint64_t             bar_len[6];
    uint32_t             bar_flags[6];
};

typedef void (*udrv_log_fn)(void *ctx, uint32_t level, const char *msg, size_t len);
typedef int32_t (*udrv_fw_fn)(void *ctx, const char *name,
                              uint8_t **out_data, size_t *out_len);

struct udrv_block_dev {
    EFI_HANDLE             handle;
    EFI_BLOCK_IO_PROTOCOL *block_io;
    EFI_DISK_IO_PROTOCOL  *disk_io;
    uint32_t               media_id;
    uint32_t               block_size;
    uint32_t               io_align;
    uint8_t                is_partition;
    uint8_t                read_only;
    uint8_t                removable;
    uint8_t                reserved;
    uint64_t               last_block;
    uint64_t               byte_size;
};

struct udrv_module;
struct udrv_net;
struct udrv_fs;

/* PCI enumeration & OVMF SNP check */
size_t udrv_pci_find(EFI_BOOT_SERVICES *bs, EFI_HANDLE image_handle,
                     uint16_t vendor, uint16_t device,
                     struct udrv_pci_dev *out_devs, size_t max_devs);
size_t udrv_count_snp(EFI_BOOT_SERVICES *bs);
size_t udrv_disconnect_snp_on_pci_net(EFI_BOOT_SERVICES *bs, EFI_HANDLE image_handle);

/* Low-level module lifecycle */
struct udrv_module *udrv_module_load(EFI_BOOT_SERVICES *bs,
                                     const void *elf_bytes, size_t elf_len,
                                     udrv_log_fn log_fn, void *log_ctx,
                                     udrv_fw_fn fw_fn, void *fw_ctx);
uint32_t udrv_module_driver_count(const struct udrv_module *mod);
int      udrv_module_is_wifi(const struct udrv_module *mod);
int32_t  udrv_module_try_probe(struct udrv_module *mod, const struct udrv_pci_dev *pci);
void     udrv_module_shutdown(struct udrv_module *mod);

/* High-level network / Wi-Fi device API */
struct udrv_net *udrv_net_open(EFI_BOOT_SERVICES *bs,
                               const void *elf_bytes, size_t elf_len,
                               const struct udrv_pci_dev *devs, size_t num_devs,
                               udrv_log_fn log_fn, void *log_ctx);
struct udrv_net *udrv_net_open_with_fw(EFI_BOOT_SERVICES *bs,
                                       const void *elf_bytes, size_t elf_len,
                                       const struct udrv_pci_dev *devs, size_t num_devs,
                                       udrv_log_fn log_fn, void *log_ctx,
                                       udrv_fw_fn fw_fn, void *fw_ctx);
struct udrv_net *udrv_net_open_snp(EFI_BOOT_SERVICES *bs,
                                   EFI_HANDLE image_handle,
                                   size_t index);

void     udrv_net_mac(const struct udrv_net *net, uint8_t out_mac[6]);
int      udrv_net_is_wifi(const struct udrv_net *net);
int      udrv_net_is_native_snp(const struct udrv_net *net);
int      udrv_net_link_up(struct udrv_net *net);
int32_t  udrv_net_poll(struct udrv_net *net);
int      udrv_net_send_raw(struct udrv_net *net, const uint8_t *frame, size_t len);
size_t   udrv_net_recv_raw(struct udrv_net *net, uint8_t *out_buf, size_t buf_cap);
uint64_t udrv_net_now_ms(const struct udrv_net *net);
void     udrv_net_stats(const struct udrv_net *net, uint64_t *rx_count, uint64_t *tx_count);

int32_t  udrv_net_wifi_scan(struct udrv_net *net,
                            struct dde_wifi_bss *out_bss, size_t max_bss);
int32_t  udrv_net_wifi_connect(struct udrv_net *net,
                               const char *ssid, size_t ssid_len,
                               const char *passphrase, size_t pass_len);
int32_t  udrv_net_wifi_disconnect(struct udrv_net *net);
int32_t  udrv_net_wifi_status(struct udrv_net *net, struct dde_wifi_status *out_status);

void     udrv_net_close(struct udrv_net *net);

/* Block device enumeration & byte-addressed I/O */
size_t   udrv_block_find(EFI_BOOT_SERVICES *bs, EFI_HANDLE image_handle,
                         struct udrv_block_dev *out_devs, size_t max_devs);
int32_t  udrv_block_read(EFI_BOOT_SERVICES *bs, const struct udrv_block_dev *dev,
                         uint64_t byte_offset, void *buf, size_t len);

/* High-level Linux filesystem (.udrv) API */
struct udrv_fs *udrv_fs_open(EFI_BOOT_SERVICES *bs,
                             const void *elf_bytes, size_t elf_len,
                             const struct udrv_block_dev *dev,
                             uint32_t mount_flags,
                             udrv_log_fn log_fn, void *log_ctx);
struct udrv_fs *udrv_fs_open_auto(EFI_BOOT_SERVICES *bs,
                                  const void *elf_bytes, size_t elf_len,
                                  const struct udrv_block_dev *devs, size_t num_devs,
                                  uint32_t mount_flags,
                                  udrv_log_fn log_fn, void *log_ctx,
                                  size_t *out_matched_idx);
const char *udrv_fs_name(const struct udrv_fs *fs);
uint64_t udrv_fs_byte_size(const struct udrv_fs *fs);
uint32_t udrv_fs_block_size(const struct udrv_fs *fs);
int32_t  udrv_fs_stat(struct udrv_fs *fs, const char *path, struct dde_fs_stat *out_stat);
int32_t  udrv_fs_readdir(struct udrv_fs *fs, const char *path,
                         struct dde_fs_dirent *out_entries,
                         size_t max_entries, size_t offset);
int64_t  udrv_fs_read(struct udrv_fs *fs, const char *path,
                      uint64_t offset, void *buf, size_t len);
int32_t  udrv_fs_readlink(struct udrv_fs *fs, const char *path,
                          char *out_buf, size_t buf_cap);
int32_t  udrv_fs_install_sfs(struct udrv_fs *fs, EFI_HANDLE *inout_handle);
int32_t  udrv_fs_uninstall_sfs(struct udrv_fs *fs);
int32_t  udrv_fs_close(struct udrv_fs *fs);

/* Internal PCI helpers (used by host.c) */
uint32_t udrv_pci_read_cfg(EFI_PCI_IO_PROTOCOL *pci, uint32_t offset, uint32_t width);
void     udrv_pci_write_cfg(EFI_PCI_IO_PROTOCOL *pci, uint32_t offset, uint32_t width,
                            uint32_t val);
int32_t  udrv_pci_enable_io_mem_bm(EFI_PCI_IO_PROTOCOL *pci);

#endif /* UEFI_DRIVERS_H */
