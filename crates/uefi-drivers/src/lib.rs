//! Thin `#![no_std]` safe Rust wrapper around the pure-C UEFI host (`host-c/`).
//!
//! All ELF64 PIE loading (`R_X86_64_RELATIVE`), `EFI_PCI_IO_PROTOCOL` scanning and
//! BAR probing, `<4 GiB` DMA-safe page allocation, TSC clock calibration, and
//! `dde_host_ops` / `dde_driver_api` bridging live in `host-c/` as the single
//! source of truth. This crate provides ergonomic Rust types (`DdeModule`,
//! `DdeNetDevice`, `PciDeviceInfo`) and an optional [`smoltcp::phy::Device`]
//! adapter over those C APIs.

#![no_std]

extern crate alloc;

use alloc::{boxed::Box, vec::Vec};
use core::{
    ffi::{CStr, c_char, c_int, c_void},
    ptr, slice, str,
};
#[cfg(feature = "smoltcp")]
use smoltcp::{
    phy::{Device, DeviceCapabilities, Medium, RxToken, TxToken},
    time::Instant,
};
use uefi::{
    Handle,
    boot::{self, MemoryType},
};

pub const UEFI_DRIVERS_ABI_VERSION: u32 = 1;
pub const DDE_WIFI_SEC_OPEN: u8 = 0;
pub const DDE_WIFI_SEC_WPA2: u8 = 1;

pub const DDE_FS_TYPE_UNKNOWN: u32 = 0;
pub const DDE_FS_TYPE_REG: u32 = 1;
pub const DDE_FS_TYPE_DIR: u32 = 2;
pub const DDE_FS_TYPE_LNK: u32 = 3;
pub const DDE_FS_MOUNT_RDONLY: u32 = 1 << 0;

pub const IORESOURCE_IO: u32 = 0x0000_0100;
pub const IORESOURCE_MEM: u32 = 0x0000_0200;
pub const IORESOURCE_MEM_64: u32 = 0x0010_0000;

const UDRV_PCI_ANY_ID: u16 = 0xFFFF;
const MAX_PCI_DEVS: usize = 64;
const MAX_RX_FRAME: usize = 4096;
const MAX_SCAN_BSS: usize = 64;

/// Logger callback receiving driver `printk` lines.
pub type LogFn = fn(&str);
/// Optional firmware loader callback (`name -> Ok(bytes)` for `request_firmware()`).
pub type FirmwareLoaderFn = fn(&str) -> Result<Vec<u8>, i32>;

/// Wi-Fi BSS entry returned by [`DdeNetDevice::wifi_scan`].
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct DdeWifiBss {
    pub bssid: [u8; 6],
    pub ssid_len: u8,
    pub channel: u8,
    pub rssi: i8,
    pub security: u8,
    pub reserved: u16,
    pub ssid: [u8; 32],
}

/// Wi-Fi connection status returned by [`DdeNetDevice::wifi_status`].
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct DdeWifiStatus {
    pub connected: u32,
    pub bssid: [u8; 6],
    pub channel: u8,
    pub hw_crypto: u8,
    pub tx_frames: u64,
    pub rx_frames: u64,
}

#[repr(C)]
#[derive(Clone, Copy, Debug)]
struct RawUdrvPciDev {
    handle: *mut c_void,
    pci_io: *mut c_void,
    vendor: u16,
    device: u16,
    subsys_vendor: u16,
    subsys_device: u16,
    class_rev: u32,
    bus: u8,
    devfn: u8,
    header_type: u8,
    reserved: u8,
    bar_addr: [u64; 6],
    bar_len: [u64; 6],
    bar_flags: [u32; 6],
}

impl Default for RawUdrvPciDev {
    fn default() -> Self {
        Self {
            handle: ptr::null_mut(),
            pci_io: ptr::null_mut(),
            vendor: 0,
            device: 0,
            subsys_vendor: 0,
            subsys_device: 0,
            class_rev: 0,
            bus: 0,
            devfn: 0,
            header_type: 0,
            reserved: 0,
            bar_addr: [0; 6],
            bar_len: [0; 6],
            bar_flags: [0; 6],
        }
    }
}

/// PCI device descriptor discovered via UEFI `EFI_PCI_IO_PROTOCOL`.
#[derive(Clone, Debug)]
pub struct PciDeviceInfo {
    pub handle: Handle,
    pub pci_io: *mut c_void,
    pub vendor: u16,
    pub device: u16,
    pub subsys_vendor: u16,
    pub subsys_device: u16,
    pub class_rev: u32,
    pub bus: u8,
    pub devfn: u8,
    pub bar_addr: [u64; 6],
    pub bar_len: [u64; 6],
    pub bar_flags: [u32; 6],
    raw: RawUdrvPciDev,
}

/// Metadata returned by [`DdeFs::stat`].
#[repr(C)]
#[derive(Clone, Copy, Default, Debug)]
pub struct DdeFsStat {
    pub ino: u64,
    pub size: u64,
    pub mtime_sec: u64,
    pub mode: u32,
    pub file_type: u32,
}

/// Directory entry returned by [`DdeFs::readdir`].
#[repr(C)]
#[derive(Clone, Copy, Debug)]
pub struct DdeFsDirent {
    pub ino: u64,
    pub size: u64,
    pub file_type: u32,
    pub name_len: u16,
    pub reserved: u16,
    pub name: [u8; 768],
}

impl Default for DdeFsDirent {
    fn default() -> Self {
        Self {
            ino: 0,
            size: 0,
            file_type: 0,
            name_len: 0,
            reserved: 0,
            name: [0; 768],
        }
    }
}

impl DdeFsDirent {
    pub fn name_str(&self) -> &str {
        let len = (self.name_len as usize).min(self.name.len());
        str::from_utf8(&self.name[..len]).unwrap_or("")
    }
}

#[repr(C)]
#[derive(Clone, Copy, Debug)]
struct RawUdrvBlockDev {
    handle: *mut c_void,
    block_io: *mut c_void,
    disk_io: *mut c_void,
    media_id: u32,
    block_size: u32,
    io_align: u32,
    is_partition: u8,
    read_only: u8,
    removable: u8,
    reserved: u8,
    last_block: u64,
    byte_size: u64,
}

impl Default for RawUdrvBlockDev {
    fn default() -> Self {
        Self {
            handle: ptr::null_mut(),
            block_io: ptr::null_mut(),
            disk_io: ptr::null_mut(),
            media_id: 0,
            block_size: 0,
            io_align: 0,
            is_partition: 0,
            read_only: 0,
            removable: 0,
            reserved: 0,
            last_block: 0,
            byte_size: 0,
        }
    }
}

/// Block device or partition discovered via UEFI `EFI_BLOCK_IO_PROTOCOL`.
#[derive(Clone, Debug)]
pub struct BlockDeviceInfo {
    pub handle: Handle,
    pub media_id: u32,
    pub block_size: u32,
    pub is_partition: bool,
    pub read_only: bool,
    pub byte_size: u64,
    raw: RawUdrvBlockDev,
}

#[repr(C)]
struct UdrvFs {
    _private: [u8; 0],
}

#[repr(C)]
struct UdrvModule {
    _private: [u8; 0],
}

#[repr(C)]
struct UdrvNet {
    _private: [u8; 0],
}

type RawLogFn = extern "C" fn(*mut c_void, u32, *const c_char, usize);
type RawFwFn = extern "C" fn(*mut c_void, *const c_char, *mut *mut u8, *mut usize) -> i32;

unsafe extern "C" {
    fn udrv_pci_find(
        bs: *mut c_void,
        image_handle: *mut c_void,
        vendor: u16,
        device: u16,
        out_devs: *mut RawUdrvPciDev,
        max_devs: usize,
    ) -> usize;
    fn udrv_count_snp(bs: *mut c_void) -> usize;
    fn udrv_disconnect_snp_on_pci_net(bs: *mut c_void, image_handle: *mut c_void) -> usize;

    fn udrv_module_load(
        bs: *mut c_void,
        elf_bytes: *const c_void,
        elf_len: usize,
        log_fn: Option<RawLogFn>,
        log_ctx: *mut c_void,
        fw_fn: Option<RawFwFn>,
        fw_ctx: *mut c_void,
    ) -> *mut UdrvModule;
    fn udrv_module_driver_count(module: *const UdrvModule) -> u32;
    fn udrv_module_is_wifi(module: *const UdrvModule) -> c_int;
    fn udrv_module_try_probe(module: *mut UdrvModule, pci: *const RawUdrvPciDev) -> i32;
    fn udrv_module_shutdown(module: *mut UdrvModule);

    fn udrv_net_open_with_fw(
        bs: *mut c_void,
        elf_bytes: *const c_void,
        elf_len: usize,
        devs: *const RawUdrvPciDev,
        num_devs: usize,
        log_fn: Option<RawLogFn>,
        log_ctx: *mut c_void,
        fw_fn: Option<RawFwFn>,
        fw_ctx: *mut c_void,
    ) -> *mut UdrvNet;
    fn udrv_net_open_snp(bs: *mut c_void, image_handle: *mut c_void, index: usize) -> *mut UdrvNet;
    fn udrv_net_mac(net: *const UdrvNet, out_mac: *mut u8);
    fn udrv_net_is_wifi(net: *const UdrvNet) -> c_int;
    fn udrv_net_is_native_snp(net: *const UdrvNet) -> c_int;
    fn udrv_net_link_up(net: *mut UdrvNet) -> c_int;
    fn udrv_net_poll(net: *mut UdrvNet) -> i32;
    fn udrv_net_send_raw(net: *mut UdrvNet, frame: *const u8, len: usize) -> c_int;
    fn udrv_net_recv_raw(net: *mut UdrvNet, out_buf: *mut u8, buf_cap: usize) -> usize;
    fn udrv_net_now_ms(net: *const UdrvNet) -> u64;
    fn udrv_net_stats(net: *const UdrvNet, rx_count: *mut u64, tx_count: *mut u64);
    fn udrv_net_wifi_scan(
        net: *mut UdrvNet,
        out_bss: *mut DdeWifiBss,
        max_bss: usize,
    ) -> i32;
    fn udrv_net_wifi_connect(
        net: *mut UdrvNet,
        ssid: *const c_char,
        ssid_len: usize,
        passphrase: *const c_char,
        pass_len: usize,
    ) -> i32;
    fn udrv_net_wifi_disconnect(net: *mut UdrvNet) -> i32;
    fn udrv_net_wifi_status(net: *mut UdrvNet, out_status: *mut DdeWifiStatus) -> i32;
    fn udrv_net_close(net: *mut UdrvNet);

    fn udrv_block_find(
        bs: *mut c_void,
        image_handle: *mut c_void,
        out_devs: *mut RawUdrvBlockDev,
        max_devs: usize,
    ) -> usize;
    fn udrv_fs_open(
        bs: *mut c_void,
        elf_bytes: *const c_void,
        elf_len: usize,
        dev: *const RawUdrvBlockDev,
        mount_flags: u32,
        log_fn: Option<RawLogFn>,
        log_ctx: *mut c_void,
    ) -> *mut UdrvFs;
    fn udrv_fs_open_auto(
        bs: *mut c_void,
        elf_bytes: *const c_void,
        elf_len: usize,
        devs: *const RawUdrvBlockDev,
        num_devs: usize,
        mount_flags: u32,
        log_fn: Option<RawLogFn>,
        log_ctx: *mut c_void,
        out_matched_idx: *mut usize,
    ) -> *mut UdrvFs;
    fn udrv_fs_name(fs: *const UdrvFs) -> *const c_char;
    fn udrv_fs_byte_size(fs: *const UdrvFs) -> u64;
    fn udrv_fs_block_size(fs: *const UdrvFs) -> u32;
    fn udrv_fs_stat(fs: *mut UdrvFs, path: *const c_char, out_stat: *mut DdeFsStat) -> i32;
    fn udrv_fs_readdir(
        fs: *mut UdrvFs,
        path: *const c_char,
        out_entries: *mut DdeFsDirent,
        max_entries: usize,
        offset: usize,
    ) -> i32;
    fn udrv_fs_read(
        fs: *mut UdrvFs,
        path: *const c_char,
        offset: u64,
        buf: *mut c_void,
        len: usize,
    ) -> i64;
    fn udrv_fs_readlink(
        fs: *mut UdrvFs,
        path: *const c_char,
        out_buf: *mut c_char,
        buf_cap: usize,
    ) -> i32;
    fn udrv_fs_install_sfs(fs: *mut UdrvFs, inout_handle: *mut *mut c_void) -> i32;
    fn udrv_fs_uninstall_sfs(fs: *mut UdrvFs) -> i32;
    fn udrv_fs_close(fs: *mut UdrvFs) -> i32;
}

fn boot_services_ptr() -> *mut c_void {
    let st = uefi::table::system_table_raw().expect("UEFI system table not initialized");
    unsafe { (*st.as_ptr()).boot_services.cast::<c_void>() }
}

fn image_handle_ptr() -> *mut c_void {
    boot::image_handle().as_ptr()
}

struct CallbackBox {
    logger: Option<LogFn>,
    fw_loader: Option<FirmwareLoaderFn>,
}

extern "C" fn log_trampoline(ctx: *mut c_void, _level: u32, msg: *const c_char, len: usize) {
    if ctx.is_null() || msg.is_null() || len == 0 || len > isize::MAX as usize {
        return;
    }
    let cb = unsafe { &*(ctx as *const CallbackBox) };
    if let Some(f) = cb.logger {
        let bytes = unsafe { slice::from_raw_parts(msg.cast::<u8>(), len) };
        if let Ok(s) = str::from_utf8(bytes) {
            f(s);
        }
    }
}

extern "C" fn fw_trampoline(
    ctx: *mut c_void,
    name: *const c_char,
    out_data: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if ctx.is_null() || name.is_null() || out_data.is_null() || out_len.is_null() {
        return -22; // -EINVAL
    }
    let cb = unsafe { &*(ctx as *const CallbackBox) };
    let Some(loader) = cb.fw_loader else {
        return -2; // -ENOENT
    };
    let Ok(name_str) = unsafe { CStr::from_ptr(name) }.to_str() else {
        return -22;
    };
    match loader(name_str) {
        Ok(bytes) => {
            // host-c frees the returned pointer via bs->FreePool() after copying.
            let alloc_size = bytes.len().max(1);
            let Ok(ptr) = boot::allocate_pool(MemoryType::BOOT_SERVICES_DATA, alloc_size) else {
                return -12; // -ENOMEM
            };
            unsafe {
                if !bytes.is_empty() {
                    ptr::copy_nonoverlapping(bytes.as_ptr(), ptr.as_ptr(), bytes.len());
                }
                *out_data = ptr.as_ptr();
                *out_len = bytes.len();
            }
            0
        }
        Err(0) => -1,
        Err(e) => {
            if e < 0 { e } else { e.checked_neg().unwrap_or(-1) }
        }
    }
}

/// Enumerate PCI devices matching optional `vendor` / `device` IDs via `host-c`.
pub fn find_pci_devices(vendor: Option<u16>, device: Option<u16>) -> Vec<PciDeviceInfo> {
    let mut raw_buf = [RawUdrvPciDev::default(); MAX_PCI_DEVS];
    let n = unsafe {
        udrv_pci_find(
            boot_services_ptr(),
            image_handle_ptr(),
            vendor.unwrap_or(UDRV_PCI_ANY_ID),
            device.unwrap_or(UDRV_PCI_ANY_ID),
            raw_buf.as_mut_ptr(),
            raw_buf.len(),
        )
    };
    let mut out = Vec::with_capacity(n);
    for raw in &raw_buf[..n.min(raw_buf.len())] {
        let Some(handle) = (unsafe { Handle::from_ptr(raw.handle) }) else {
            continue;
        };
        out.push(PciDeviceInfo {
            handle,
            pci_io: raw.pci_io,
            vendor: raw.vendor,
            device: raw.device,
            subsys_vendor: raw.subsys_vendor,
            subsys_device: raw.subsys_device,
            class_rev: raw.class_rev,
            bus: raw.bus,
            devfn: raw.devfn,
            bar_addr: raw.bar_addr,
            bar_len: raw.bar_len,
            bar_flags: raw.bar_flags,
            raw: *raw,
        });
    }
    out
}

/// Count active UEFI `EFI_SIMPLE_NETWORK_PROTOCOL` handles.
pub fn count_snp_handles() -> usize {
    unsafe { udrv_count_snp(boot_services_ptr()) }
}

/// Disconnect firmware drivers (such as OVMF's `VirtioNetDxe`) from PCI network
/// controllers (`class == 0x02`) and return the remaining SNP handle count.
pub fn disconnect_snp_on_pci_net() -> usize {
    unsafe { udrv_disconnect_snp_on_pci_net(boot_services_ptr(), image_handle_ptr()) }
}

/// A loaded `.udrv` module prior to (or independent of) PCI device binding.
pub struct DdeModule {
    raw: *mut UdrvModule,
    cb: *mut CallbackBox,
}

impl DdeModule {
    pub fn load(
        elf_bytes: &[u8],
        logger: Option<LogFn>,
        fw_loader: Option<FirmwareLoaderFn>,
    ) -> Result<Self, &'static str> {
        let cb = Box::into_raw(Box::new(CallbackBox { logger, fw_loader }));
        let cb_ptr = cb.cast::<c_void>();
        let raw = unsafe {
            udrv_module_load(
                boot_services_ptr(),
                elf_bytes.as_ptr().cast::<c_void>(),
                elf_bytes.len(),
                logger.map(|_| log_trampoline as RawLogFn),
                cb_ptr,
                fw_loader.map(|_| fw_trampoline as RawFwFn),
                cb_ptr,
            )
        };
        if raw.is_null() {
            unsafe { drop(Box::from_raw(cb)) };
            return Err("udrv_module_load failed");
        }
        Ok(Self { raw, cb })
    }

    pub fn driver_count(&self) -> u32 {
        unsafe { udrv_module_driver_count(self.raw) }
    }

    pub fn is_wifi(&self) -> bool {
        unsafe { udrv_module_is_wifi(self.raw) != 0 }
    }

    pub fn try_probe_pci(&mut self, pci: &PciDeviceInfo) -> i32 {
        unsafe { udrv_module_try_probe(self.raw, &pci.raw) }
    }

    pub fn shutdown(&mut self) {
        if !self.raw.is_null() {
            unsafe { udrv_module_shutdown(self.raw) };
            self.raw = ptr::null_mut();
        }
        if !self.cb.is_null() {
            unsafe { drop(Box::from_raw(self.cb)) };
            self.cb = ptr::null_mut();
        }
    }
}

impl Drop for DdeModule {
    fn drop(&mut self) {
        self.shutdown();
    }
}

/// Loaded and probed Ethernet or Wi-Fi `.udrv` device backed by `host-c/`.
pub struct DdeNetDevice {
    raw: *mut UdrvNet,
    cb: *mut CallbackBox,
}

impl DdeNetDevice {
    pub fn load_and_probe(
        elf_bytes: &[u8],
        pci: &PciDeviceInfo,
        logger: Option<LogFn>,
    ) -> Result<Self, &'static str> {
        Self::load_and_probe_with_fw(elf_bytes, pci, logger, None)
    }

    pub fn load_and_probe_with_fw(
        elf_bytes: &[u8],
        pci: &PciDeviceInfo,
        logger: Option<LogFn>,
        fw_loader: Option<FirmwareLoaderFn>,
    ) -> Result<Self, &'static str> {
        let cb = Box::into_raw(Box::new(CallbackBox { logger, fw_loader }));
        let cb_ptr = cb.cast::<c_void>();
        let raw = unsafe {
            udrv_net_open_with_fw(
                boot_services_ptr(),
                elf_bytes.as_ptr().cast::<c_void>(),
                elf_bytes.len(),
                &pci.raw,
                1,
                logger.map(|_| log_trampoline as RawLogFn),
                cb_ptr,
                fw_loader.map(|_| fw_trampoline as RawFwFn),
                cb_ptr,
            )
        };
        if raw.is_null() {
            unsafe { drop(Box::from_raw(cb)) };
            return Err("udrv_net_open failed");
        }
        Ok(Self { raw, cb })
    }

    /// Open a firmware-provided native UEFI `EFI_SIMPLE_NETWORK_PROTOCOL` adapter
    /// (e.g. OVMF `VirtioNetDxe` or a built-in vendor PXE/UNDI driver) via `host-c/`.
    pub fn open_native_snp(index: usize) -> Result<Self, &'static str> {
        let raw = unsafe { udrv_net_open_snp(boot_services_ptr(), image_handle_ptr(), index) };
        if raw.is_null() {
            return Err("udrv_net_open_snp failed");
        }
        Ok(Self {
            raw,
            cb: ptr::null_mut(),
        })
    }

    pub fn mac(&self) -> [u8; 6] {
        let mut mac = [0u8; 6];
        unsafe { udrv_net_mac(self.raw, mac.as_mut_ptr()) };
        mac
    }

    pub fn is_wifi(&self) -> bool {
        unsafe { udrv_net_is_wifi(self.raw) != 0 }
    }

    pub fn is_native_snp(&self) -> bool {
        unsafe { udrv_net_is_native_snp(self.raw) != 0 }
    }

    pub fn link_up(&self) -> bool {
        unsafe { udrv_net_link_up(self.raw) != 0 }
    }

    pub fn poll_driver(&mut self) {
        let _ = unsafe { udrv_net_poll(self.raw) };
    }

    pub fn now_ms(&self) -> i64 {
        unsafe { udrv_net_now_ms(self.raw) as i64 }
    }

    pub fn stats(&self) -> (u64, u64) {
        let mut rx = 0u64;
        let mut tx = 0u64;
        unsafe { udrv_net_stats(self.raw, &mut rx, &mut tx) };
        (rx, tx)
    }

    pub fn send_raw(&mut self, frame: &[u8]) -> bool {
        unsafe { udrv_net_send_raw(self.raw, frame.as_ptr(), frame.len()) != 0 }
    }

    pub fn recv_raw(&mut self) -> Option<Vec<u8>> {
        let mut buf = alloc::vec![0u8; MAX_RX_FRAME];
        let n = unsafe { udrv_net_recv_raw(self.raw, buf.as_mut_ptr(), buf.len()) };
        if n == 0 {
            None
        } else {
            buf.truncate(n);
            Some(buf)
        }
    }

    pub fn wifi_scan(&mut self) -> Result<Vec<DdeWifiBss>, &'static str> {
        let mut buf = [DdeWifiBss::default(); MAX_SCAN_BSS];
        let n = unsafe { udrv_net_wifi_scan(self.raw, buf.as_mut_ptr(), buf.len()) };
        if n < 0 {
            return Err("wifi_scan failed");
        }
        Ok(buf[..(n as usize).min(buf.len())].to_vec())
    }

    pub fn wifi_connect(&mut self, ssid: &str, passphrase: &str) -> Result<(), &'static str> {
        let rc = unsafe {
            udrv_net_wifi_connect(
                self.raw,
                ssid.as_ptr().cast::<c_char>(),
                ssid.len(),
                passphrase.as_ptr().cast::<c_char>(),
                passphrase.len(),
            )
        };
        if rc != 0 {
            return Err("wifi_connect failed");
        }
        Ok(())
    }

    pub fn wifi_disconnect(&mut self) -> Result<(), &'static str> {
        if unsafe { udrv_net_wifi_disconnect(self.raw) } != 0 {
            return Err("wifi_disconnect failed");
        }
        Ok(())
    }

    pub fn wifi_status(&self) -> Option<DdeWifiStatus> {
        let mut st = DdeWifiStatus::default();
        if unsafe { udrv_net_wifi_status(self.raw, &mut st) } == 0 {
            Some(st)
        } else {
            None
        }
    }

    pub fn shutdown(&mut self) {
        if !self.raw.is_null() {
            unsafe { udrv_net_close(self.raw) };
            self.raw = ptr::null_mut();
        }
        if !self.cb.is_null() {
            unsafe { drop(Box::from_raw(self.cb)) };
            self.cb = ptr::null_mut();
        }
    }
}

impl Drop for DdeNetDevice {
    fn drop(&mut self) {
        self.shutdown();
    }
}

/// Enumerate present UEFI `EFI_BLOCK_IO_PROTOCOL` disks and partitions.
pub fn discover_block_devices() -> Vec<BlockDeviceInfo> {
    let mut raw = [RawUdrvBlockDev::default(); 64];
    let n = unsafe { udrv_block_find(boot_services_ptr(), image_handle_ptr(), raw.as_mut_ptr(), raw.len()) };
    let mut out = Vec::with_capacity(n);
    for item in &raw[..n] {
        let Some(handle) = (unsafe { Handle::from_ptr(item.handle) }) else {
            continue;
        };
        out.push(BlockDeviceInfo {
            handle,
            media_id: item.media_id,
            block_size: item.block_size,
            is_partition: item.is_partition != 0,
            read_only: item.read_only != 0,
            byte_size: item.byte_size,
            raw: *item,
        });
    }
    out
}

/// Mounted read-only Linux filesystem `.udrv` instance.
pub struct DdeFs {
    raw: *mut UdrvFs,
    cb: *mut CallbackBox,
}

impl DdeFs {
    pub fn open(
        elf_bytes: &[u8],
        dev: &BlockDeviceInfo,
        logger: Option<LogFn>,
    ) -> Result<Self, &'static str> {
        let cb = Box::into_raw(Box::new(CallbackBox {
            logger,
            fw_loader: None,
        }));
        let cb_ptr = cb.cast::<c_void>();
        let raw = unsafe {
            udrv_fs_open(
                boot_services_ptr(),
                elf_bytes.as_ptr().cast::<c_void>(),
                elf_bytes.len(),
                &dev.raw,
                DDE_FS_MOUNT_RDONLY,
                logger.map(|_| log_trampoline as RawLogFn),
                cb_ptr,
            )
        };
        if raw.is_null() {
            unsafe { drop(Box::from_raw(cb)) };
            return Err("failed to mount Linux filesystem driver on block device");
        }
        Ok(Self { raw, cb })
    }

    pub fn open_auto(
        elf_bytes: &[u8],
        devs: &[BlockDeviceInfo],
        logger: Option<LogFn>,
    ) -> Result<(Self, usize), &'static str> {
        let raw_devs: Vec<RawUdrvBlockDev> = devs.iter().map(|d| d.raw).collect();
        let cb = Box::into_raw(Box::new(CallbackBox {
            logger,
            fw_loader: None,
        }));
        let cb_ptr = cb.cast::<c_void>();
        let mut matched: usize = 0;
        let raw = unsafe {
            udrv_fs_open_auto(
                boot_services_ptr(),
                elf_bytes.as_ptr().cast::<c_void>(),
                elf_bytes.len(),
                raw_devs.as_ptr(),
                raw_devs.len(),
                DDE_FS_MOUNT_RDONLY,
                logger.map(|_| log_trampoline as RawLogFn),
                cb_ptr,
                &mut matched,
            )
        };
        if raw.is_null() {
            unsafe { drop(Box::from_raw(cb)) };
            return Err("no matching block device mounted by Linux filesystem driver");
        }
        Ok((Self { raw, cb }, matched))
    }

    pub fn fs_name(&self) -> &str {
        let ptr = unsafe { udrv_fs_name(self.raw) };
        if ptr.is_null() {
            return "";
        }
        unsafe { CStr::from_ptr(ptr) }.to_str().unwrap_or("")
    }

    pub fn byte_size(&self) -> u64 {
        unsafe { udrv_fs_byte_size(self.raw) }
    }

    pub fn block_size(&self) -> u32 {
        unsafe { udrv_fs_block_size(self.raw) }
    }

    fn path_cstr(path: &str) -> Result<Vec<u8>, i32> {
        if path.as_bytes().contains(&0) {
            return Err(-22);
        }
        let mut v = Vec::with_capacity(path.len() + 1);
        v.extend_from_slice(path.as_bytes());
        v.push(0);
        Ok(v)
    }

    pub fn stat(&mut self, path: &str) -> Result<DdeFsStat, i32> {
        let cpath = Self::path_cstr(path)?;
        let mut st = DdeFsStat::default();
        let rc = unsafe { udrv_fs_stat(self.raw, cpath.as_ptr().cast::<c_char>(), &mut st) };
        if rc == 0 { Ok(st) } else { Err(rc) }
    }

    pub fn readdir(&mut self, path: &str, max_entries: usize, offset: usize) -> Result<Vec<DdeFsDirent>, i32> {
        if max_entries == 0 {
            return Ok(Vec::new());
        }
        let cpath = Self::path_cstr(path)?;
        let mut entries = Vec::new();
        entries.try_reserve_exact(max_entries).map_err(|_| -12)?;
        entries.resize(max_entries, DdeFsDirent::default());
        let n = unsafe {
            udrv_fs_readdir(
                self.raw,
                cpath.as_ptr().cast::<c_char>(),
                entries.as_mut_ptr(),
                entries.len(),
                offset,
            )
        };
        if n < 0 {
            return Err(n);
        }
        entries.truncate(n as usize);
        Ok(entries)
    }

    pub fn read(&mut self, path: &str, offset: u64, buf: &mut [u8]) -> Result<usize, i32> {
        let cpath = Self::path_cstr(path)?;
        let n = unsafe {
            udrv_fs_read(
                self.raw,
                cpath.as_ptr().cast::<c_char>(),
                offset,
                buf.as_mut_ptr().cast::<c_void>(),
                buf.len(),
            )
        };
        if n < 0 {
            Err(n as i32)
        } else {
            Ok((n as usize).min(buf.len()))
        }
    }

    pub fn read_to_vec(&mut self, path: &str) -> Result<Vec<u8>, i32> {
        let st = self.stat(path)?;
        let total = usize::try_from(st.size).map_err(|_| -27)?;
        let mut out = Vec::new();
        out.try_reserve_exact(total).map_err(|_| -12)?;
        out.resize(total, 0u8);
        let mut pos = 0usize;
        while pos < total {
            let got = self.read(path, pos as u64, &mut out[pos..])?;
            if got == 0 {
                break;
            }
            pos += got;
        }
        out.truncate(pos);
        Ok(out)
    }

    pub fn readlink(&mut self, path: &str) -> Result<alloc::string::String, i32> {
        let cpath = Self::path_cstr(path)?;
        let mut cap = 512usize;
        loop {
            let mut buf = alloc::vec![0u8; cap];
            let n = unsafe {
                udrv_fs_readlink(
                    self.raw,
                    cpath.as_ptr().cast::<c_char>(),
                    buf.as_mut_ptr().cast::<c_char>(),
                    buf.len(),
                )
            };
            if n == -36 && cap < 4096 {
                cap *= 2;
                continue;
            }
            if n < 0 {
                return Err(n);
            }
            let len = (n as usize).min(cap.saturating_sub(1));
            if len + 1 >= cap && cap < 4096 {
                cap *= 2;
                continue;
            }
            return Ok(alloc::string::String::from_utf8_lossy(&buf[..len]).into_owned());
        }
    }

    /// Install a read-only `EFI_SIMPLE_FILE_SYSTEM_PROTOCOL` for this mounted
    /// filesystem onto `target_handle` (or a freshly created UEFI handle if `None`).
    pub fn install_sfs(&mut self, target_handle: Option<Handle>) -> Result<Handle, i32> {
        let mut h: *mut c_void = target_handle.map_or(ptr::null_mut(), |x| x.as_ptr());
        let rc = unsafe { udrv_fs_install_sfs(self.raw, &mut h) };
        if rc != 0 {
            return Err(rc);
        }
        unsafe { Handle::from_ptr(h) }.ok_or(-5)
    }

    pub fn uninstall_sfs(&mut self) -> Result<(), i32> {
        if self.raw.is_null() {
            return Ok(());
        }
        let rc = unsafe { udrv_fs_uninstall_sfs(self.raw) };
        if rc == 0 { Ok(()) } else { Err(rc) }
    }

    pub fn close(&mut self) -> Result<(), i32> {
        if self.raw.is_null() {
            return Ok(());
        }
        let rc = unsafe { udrv_fs_close(self.raw) };
        if rc != 0 {
            return Err(rc);
        }
        self.raw = ptr::null_mut();
        if !self.cb.is_null() {
            unsafe { drop(Box::from_raw(self.cb)) };
            self.cb = ptr::null_mut();
        }
        Ok(())
    }

    pub fn try_close(mut self) -> Result<(), (Self, i32)> {
        match self.close() {
            Ok(()) => Ok(()),
            Err(rc) => Err((self, rc)),
        }
    }
}

impl Drop for DdeFs {
    fn drop(&mut self) {
        if self.close().is_err() {
            // Keep both C state and CallbackBox alive if UEFI still holds an active SFS handle.
            self.raw = ptr::null_mut();
            self.cb = ptr::null_mut();
        }
    }
}

#[cfg(feature = "smoltcp")]
pub struct DdeRxToken(Vec<u8>);

#[cfg(feature = "smoltcp")]
impl RxToken for DdeRxToken {
    fn consume<R, F>(mut self, f: F) -> R
    where
        F: FnOnce(&[u8]) -> R,
    {
        f(&mut self.0)
    }
}

#[cfg(feature = "smoltcp")]
pub struct DdeTxToken<'a>(&'a mut DdeNetDevice);

#[cfg(feature = "smoltcp")]
impl TxToken for DdeTxToken<'_> {
    fn consume<R, F>(self, len: usize, f: F) -> R
    where
        F: FnOnce(&mut [u8]) -> R,
    {
        let mut buf = alloc::vec![0u8; len];
        let result = f(&mut buf);
        let _ = self.0.send_raw(&buf);
        result
    }
}

#[cfg(feature = "smoltcp")]
impl Device for DdeNetDevice {
    type RxToken<'a>
        = DdeRxToken
    where
        Self: 'a;
    type TxToken<'a>
        = DdeTxToken<'a>
    where
        Self: 'a;

    fn receive(&mut self, _timestamp: Instant) -> Option<(Self::RxToken<'_>, Self::TxToken<'_>)> {
        let pkt = self.recv_raw()?;
        Some((DdeRxToken(pkt), DdeTxToken(self)))
    }

    fn transmit(&mut self, _timestamp: Instant) -> Option<Self::TxToken<'_>> {
        Some(DdeTxToken(self))
    }

    fn capabilities(&self) -> DeviceCapabilities {
        let mut caps = DeviceCapabilities::default();
        caps.medium = Medium::Ethernet;
        caps.max_transmission_unit = 1514;
        caps.max_burst_size = Some(16);
        caps
    }
}
