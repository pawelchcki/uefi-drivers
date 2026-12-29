//! Rust UEFI host bridge (`DdeHostOps` <-> `DdeDriverApi`) and optional `smoltcp::phy::Device` adapter.

use alloc::{
    alloc::{Layout, alloc, dealloc},
    boxed::Box,
    collections::VecDeque,
    vec::Vec,
};
use core::{
    ffi::c_void,
    ptr::{self, NonNull},
    time::Duration,
};
#[cfg(feature = "smoltcp")]
use smoltcp::{
    phy::{Device, DeviceCapabilities, Medium, RxToken, TxToken},
    time::Instant,
};
use uefi::boot::{self, AllocateType, MemoryType};

use crate::{
    elf::LoadedElf,
    pci::{PciDeviceInfo, PciIo, pci_enable_io_mem_bm, pci_read_cfg, pci_write_cfg},
};

pub const UEFI_DRIVERS_ABI_VERSION: u32 = 1;
pub const DDE_WIFI_SEC_OPEN: u8 = 0;
pub const DDE_WIFI_SEC_WPA2: u8 = 1;

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct DdeWifiBss {
    pub bssid: [u8; 6],
    pub ssid_len: u8,
    pub channel: u8,
    pub rssi: i8,
    pub security: u8,
    pub reserved: u16,
    pub ssid: [u8; 32],
}

#[repr(C)]
#[derive(Clone, Copy, Default)]
pub struct DdeWifiStatus {
    pub connected: u32,
    pub bssid: [u8; 6],
    pub channel: u8,
    pub hw_crypto: u8,
    pub tx_frames: u64,
    pub rx_frames: u64,
}

#[repr(C)]
pub struct DdePciDesc {
    pub pci_handle: *mut c_void,
    pub vendor: u16,
    pub device: u16,
    pub subsys_vendor: u16,
    pub subsys_device: u16,
    pub class_rev: u32,
    pub bus: u8,
    pub devfn: u8,
    pub reserved: u16,
    pub bar_addr: [u64; 6],
    pub bar_len: [u64; 6],
    pub bar_flags: [u32; 6],
}

#[repr(C)]
pub struct DdeHostOps {
    pub abi_version: u32,
    pub flags: u32,
    pub ctx: *mut c_void,
    pub log: extern "sysv64" fn(*mut c_void, u32, *const u8, usize),
    pub alloc_pages: extern "sysv64" fn(*mut c_void, usize) -> *mut c_void,
    pub free_pages: extern "sysv64" fn(*mut c_void, *mut c_void, usize),
    pub alloc_pool: extern "sysv64" fn(*mut c_void, usize, usize) -> *mut c_void,
    pub free_pool: extern "sysv64" fn(*mut c_void, *mut c_void),
    pub time_us: extern "sysv64" fn(*mut c_void) -> u64,
    pub stall_us: extern "sysv64" fn(*mut c_void, u64),
    pub pci_read_cfg: extern "sysv64" fn(*mut c_void, u32, u32) -> u32,
    pub pci_write_cfg: extern "sysv64" fn(*mut c_void, u32, u32, u32),
    pub pci_enable_io_mem_bm: extern "sysv64" fn(*mut c_void) -> i32,
    pub rx_packet: extern "sysv64" fn(*mut c_void, *const u8, usize),
    pub read_firmware: extern "sysv64" fn(*mut c_void, *const u8, *mut *mut u8, *mut usize) -> i32,
}

#[repr(C)]
pub struct DdeDriverApi {
    pub abi_version: u32,
    pub driver_count: u32,
    pub probe_pci: Option<extern "sysv64" fn(*const DdePciDesc) -> i32>,
    pub poll: Option<extern "sysv64" fn() -> i32>,
    pub tx_packet: Option<extern "sysv64" fn(*const u8, usize) -> i32>,
    pub get_mac: Option<extern "sysv64" fn(*mut u8) -> i32>,
    pub link_up: Option<extern "sysv64" fn() -> i32>,
    pub shutdown: Option<extern "sysv64" fn()>,
    pub is_wifi: u32,
    pub reserved_wifi: u32,
    pub wifi_scan: Option<extern "sysv64" fn(*mut DdeWifiBss, usize) -> i32>,
    pub wifi_connect: Option<extern "sysv64" fn(*const u8, usize, *const u8, usize) -> i32>,
    pub wifi_disconnect: Option<extern "sysv64" fn() -> i32>,
    pub wifi_status: Option<extern "sysv64" fn(*mut DdeWifiStatus) -> i32>,
}

impl Default for DdeDriverApi {
    fn default() -> Self {
        Self {
            abi_version: 0,
            driver_count: 0,
            probe_pci: None,
            poll: None,
            tx_packet: None,
            get_mac: None,
            link_up: None,
            shutdown: None,
            is_wifi: 0,
            reserved_wifi: 0,
            wifi_scan: None,
            wifi_connect: None,
            wifi_disconnect: None,
            wifi_status: None,
        }
    }
}

type DdeModuleEntryFn = extern "sysv64" fn(*const DdeHostOps, *mut DdeDriverApi) -> i32;

pub type LogFn = fn(&str);
pub type FirmwareLoaderFn = fn(&str) -> Option<Vec<u8>>;

struct HostState {
    logger: Option<LogFn>,
    fw_loader: Option<FirmwareLoaderFn>,
    rx_queue: VecDeque<Vec<u8>>,
    tsc_start: u64,
    tsc_per_us: u64,
    rx_count: u64,
    tx_count: u64,
}

#[inline]
fn rdtsc() -> u64 {
    let lo: u32;
    let hi: u32;
    unsafe {
        core::arch::asm!(
            "rdtsc",
            out("eax") lo,
            out("edx") hi,
            options(nomem, nostack, preserves_flags),
        );
    }
    ((hi as u64) << 32) | (lo as u64)
}

fn calibrate_tsc_per_us() -> u64 {
    let t0 = rdtsc();
    boot::stall(Duration::from_millis(5));
    let t1 = rdtsc();
    let delta = t1.wrapping_sub(t0);
    (delta / 5_000).max(1)
}

#[repr(C)]
struct PoolHeader {
    size: usize,
    align: usize,
}

extern "sysv64" fn host_log(ctx: *mut c_void, _level: u32, msg: *const u8, len: usize) {
    if ctx.is_null() || msg.is_null() || len == 0 {
        return;
    }
    let state = unsafe { &*(ctx as *const HostState) };
    if let Some(logger) = state.logger {
        let slice = unsafe { core::slice::from_raw_parts(msg, len) };
        if let Ok(s) = core::str::from_utf8(slice) {
            logger(s);
        }
    }
}

extern "sysv64" fn host_alloc_pages(_ctx: *mut c_void, num_pages: usize) -> *mut c_void {
    let pages = num_pages.max(1);
    // Prefer below 4 GiB so 32-bit DMA devices (e.g. MediaTek MT7922) always get valid DMA addresses.
    let res = boot::allocate_pages(
        AllocateType::MaxAddress(0xffff_ffff),
        MemoryType::BOOT_SERVICES_DATA,
        pages,
    )
    .or_else(|_| {
        boot::allocate_pages(
            AllocateType::AnyPages,
            MemoryType::BOOT_SERVICES_DATA,
            pages,
        )
    });
    match res {
        Ok(ptr) => {
            unsafe { ptr::write_bytes(ptr.as_ptr(), 0, pages * 4096) };
            ptr.as_ptr().cast::<c_void>()
        }
        Err(_) => ptr::null_mut(),
    }
}

extern "sysv64" fn host_free_pages(_ctx: *mut c_void, ptr: *mut c_void, num_pages: usize) {
    if let Some(nn) = NonNull::new(ptr.cast::<u8>()) {
        unsafe {
            let _ = boot::free_pages(nn, num_pages.max(1));
        }
    }
}

extern "sysv64" fn host_alloc_pool(_ctx: *mut c_void, size: usize, align: usize) -> *mut c_void {
    let align = align.max(64).next_power_of_two();
    let total = match size.checked_add(align) {
        Some(v) => v,
        None => return ptr::null_mut(),
    };
    let Ok(layout) = Layout::from_size_align(total, align) else {
        return ptr::null_mut();
    };
    let raw = unsafe { alloc(layout) };
    if raw.is_null() {
        return ptr::null_mut();
    }
    unsafe {
        ptr::write_bytes(raw, 0, total);
        let user = raw.add(align);
        let hdr = user
            .sub(core::mem::size_of::<PoolHeader>())
            .cast::<PoolHeader>();
        ptr::write(hdr, PoolHeader { size: total, align });
        user.cast::<c_void>()
    }
}

extern "sysv64" fn host_free_pool(_ctx: *mut c_void, ptr: *mut c_void) {
    if ptr.is_null() {
        return;
    }
    unsafe {
        let user = ptr.cast::<u8>();
        let hdr = ptr::read(
            user.sub(core::mem::size_of::<PoolHeader>())
                .cast::<PoolHeader>(),
        );
        if let Ok(layout) = Layout::from_size_align(hdr.size, hdr.align) {
            dealloc(user.sub(hdr.align), layout);
        }
    }
}

extern "sysv64" fn host_time_us(ctx: *mut c_void) -> u64 {
    if ctx.is_null() {
        return 0;
    }
    let state = unsafe { &*(ctx as *const HostState) };
    rdtsc().wrapping_sub(state.tsc_start) / state.tsc_per_us
}

extern "sysv64" fn host_stall_us(_ctx: *mut c_void, us: u64) {
    boot::stall(Duration::from_micros(us));
}

extern "sysv64" fn host_pci_read_cfg(handle: *mut c_void, offset: u32, width: u32) -> u32 {
    unsafe { pci_read_cfg(handle.cast::<PciIo>(), offset, width) }
}

extern "sysv64" fn host_pci_write_cfg(handle: *mut c_void, offset: u32, width: u32, val: u32) {
    unsafe { pci_write_cfg(handle.cast::<PciIo>(), offset, width, val) }
}

extern "sysv64" fn host_pci_enable(handle: *mut c_void) -> i32 {
    unsafe { pci_enable_io_mem_bm(handle.cast::<PciIo>()) }
}

extern "sysv64" fn host_rx_packet(ctx: *mut c_void, data: *const u8, len: usize) {
    if ctx.is_null() || data.is_null() || len == 0 || len > 4096 {
        return;
    }
    let state = unsafe { &mut *(ctx as *mut HostState) };
    if state.rx_queue.len() < 256 {
        let slice = unsafe { core::slice::from_raw_parts(data, len) };
        state.rx_queue.push_back(slice.to_vec());
        state.rx_count += 1;
    }
}

extern "sysv64" fn host_read_firmware(
    ctx: *mut c_void,
    name: *const u8,
    out_data: *mut *mut u8,
    out_len: *mut usize,
) -> i32 {
    if ctx.is_null() || name.is_null() || out_data.is_null() || out_len.is_null() {
        return -22; // -EINVAL
    }
    let state = unsafe { &*(ctx as *const HostState) };
    let Some(loader) = state.fw_loader else {
        return -2; // -ENOENT
    };
    let mut len = 0usize;
    unsafe {
        while len < 256 && *name.add(len) != 0 {
            len += 1;
        }
    }
    let Ok(name_str) = core::str::from_utf8(unsafe { core::slice::from_raw_parts(name, len) })
    else {
        return -22;
    };
    let Some(bytes) = loader(name_str) else {
        return -2;
    };
    let buf = host_alloc_pool(ctx, bytes.len().max(1), 64).cast::<u8>();
    if buf.is_null() {
        return -12; // -ENOMEM
    }
    unsafe {
        ptr::copy_nonoverlapping(bytes.as_ptr(), buf, bytes.len());
        *out_data = buf;
        *out_len = bytes.len();
    }
    0
}

fn make_pci_desc(pci: &PciDeviceInfo) -> DdePciDesc {
    DdePciDesc {
        pci_handle: pci.pci_io.cast::<c_void>(),
        vendor: pci.vendor,
        device: pci.device,
        subsys_vendor: pci.subsys_vendor,
        subsys_device: pci.subsys_device,
        class_rev: pci.class_rev,
        bus: pci.bus,
        devfn: pci.devfn,
        reserved: 0,
        bar_addr: pci.bar_addr,
        bar_len: pci.bar_len,
        bar_flags: pci.bar_flags,
    }
}

/// A loaded `.udrv` driver module prior to (or independent of) binding a PCI device.
pub struct DdeModule {
    _elf: LoadedElf,
    _ops: Box<DdeHostOps>,
    _state: Box<HostState>,
    api: DdeDriverApi,
    active: bool,
}

impl DdeModule {
    /// Load an ELF64 PIE `.udrv` module and invoke its `dde_module_entry` initcall.
    pub fn load(
        elf_bytes: &[u8],
        logger: Option<LogFn>,
        fw_loader: Option<FirmwareLoaderFn>,
    ) -> Result<Self, &'static str> {
        let elf = LoadedElf::load(elf_bytes)?;
        let tsc_per_us = calibrate_tsc_per_us();
        let mut state = Box::new(HostState {
            logger,
            fw_loader,
            rx_queue: VecDeque::with_capacity(64),
            tsc_start: rdtsc(),
            tsc_per_us,
            rx_count: 0,
            tx_count: 0,
        });
        let ctx_ptr = (&mut *state as *mut HostState).cast::<c_void>();
        let ops = Box::new(DdeHostOps {
            abi_version: UEFI_DRIVERS_ABI_VERSION,
            flags: 0,
            ctx: ctx_ptr,
            log: host_log,
            alloc_pages: host_alloc_pages,
            free_pages: host_free_pages,
            alloc_pool: host_alloc_pool,
            free_pool: host_free_pool,
            time_us: host_time_us,
            stall_us: host_stall_us,
            pci_read_cfg: host_pci_read_cfg,
            pci_write_cfg: host_pci_write_cfg,
            pci_enable_io_mem_bm: host_pci_enable,
            rx_packet: host_rx_packet,
            read_firmware: host_read_firmware,
        });

        let mut api = DdeDriverApi::default();
        let entry: DdeModuleEntryFn = unsafe { core::mem::transmute(elf.entry_addr()) };
        let rc = entry(&*ops, &mut api);
        if rc != 0 || api.abi_version != UEFI_DRIVERS_ABI_VERSION || api.driver_count == 0 {
            return Err("dde_module_entry failed");
        }

        Ok(Self {
            _elf: elf,
            _ops: ops,
            _state: state,
            api,
            active: true,
        })
    }

    pub fn driver_count(&self) -> u32 {
        self.api.driver_count
    }

    pub fn is_wifi(&self) -> bool {
        self.api.is_wifi != 0
    }

    /// Attempt to probe `pci` against the module's registered PCI drivers.
    /// Returns `0` on success or a negative Linux errno (e.g. `-19` for `-ENODEV`).
    pub fn try_probe_pci(&mut self, pci: &PciDeviceInfo) -> i32 {
        let Some(probe_fn) = self.api.probe_pci else {
            return -22;
        };
        let desc = make_pci_desc(pci);
        probe_fn(&desc)
    }

    pub fn shutdown(&mut self) {
        if self.active {
            self.active = false;
            if let Some(shutdown_fn) = self.api.shutdown {
                shutdown_fn();
            }
        }
    }
}

impl Drop for DdeModule {
    fn drop(&mut self) {
        self.shutdown();
    }
}

/// An active PCI network or Wi-Fi device driven by a loaded `.udrv` module.
pub struct DdeNetDevice {
    _elf: LoadedElf,
    _ops: Box<DdeHostOps>,
    state: Box<HostState>,
    api: DdeDriverApi,
    mac: [u8; 6],
    active: bool,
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
        let elf = LoadedElf::load(elf_bytes)?;
        let tsc_per_us = calibrate_tsc_per_us();
        let mut state = Box::new(HostState {
            logger,
            fw_loader,
            rx_queue: VecDeque::with_capacity(64),
            tsc_start: rdtsc(),
            tsc_per_us,
            rx_count: 0,
            tx_count: 0,
        });
        let ctx_ptr = (&mut *state as *mut HostState).cast::<c_void>();
        let ops = Box::new(DdeHostOps {
            abi_version: UEFI_DRIVERS_ABI_VERSION,
            flags: 0,
            ctx: ctx_ptr,
            log: host_log,
            alloc_pages: host_alloc_pages,
            free_pages: host_free_pages,
            alloc_pool: host_alloc_pool,
            free_pool: host_free_pool,
            time_us: host_time_us,
            stall_us: host_stall_us,
            pci_read_cfg: host_pci_read_cfg,
            pci_write_cfg: host_pci_write_cfg,
            pci_enable_io_mem_bm: host_pci_enable,
            rx_packet: host_rx_packet,
            read_firmware: host_read_firmware,
        });

        let mut api = DdeDriverApi::default();
        let entry: DdeModuleEntryFn = unsafe { core::mem::transmute(elf.entry_addr()) };
        let rc = entry(&*ops, &mut api);
        if rc != 0 || api.abi_version != UEFI_DRIVERS_ABI_VERSION || api.driver_count == 0 {
            return Err("dde_module_entry failed");
        }

        let desc = make_pci_desc(pci);
        let probe_fn = api.probe_pci.ok_or("missing probe_pci")?;
        let prc = probe_fn(&desc);
        if prc != 0 {
            if let Some(shutdown_fn) = api.shutdown {
                shutdown_fn();
            }
            return Err("dde probe_pci failed");
        }

        let mut mac = [0u8; 6];
        if let Some(get_mac) = api.get_mac {
            let _ = get_mac(mac.as_mut_ptr());
        }

        Ok(Self {
            _elf: elf,
            _ops: ops,
            state,
            api,
            mac,
            active: true,
        })
    }

    pub fn mac(&self) -> [u8; 6] {
        self.mac
    }

    pub fn is_wifi(&self) -> bool {
        self.api.is_wifi != 0
    }

    pub fn wifi_scan(&mut self) -> Result<Vec<DdeWifiBss>, &'static str> {
        let scan_fn = self.api.wifi_scan.ok_or("not a wifi driver")?;
        let mut buf = [DdeWifiBss::default(); 16];
        let n = scan_fn(buf.as_mut_ptr(), buf.len());
        if n < 0 {
            return Err("wifi_scan failed");
        }
        Ok(buf[..(n as usize).min(buf.len())].to_vec())
    }

    pub fn wifi_connect(&mut self, ssid: &str, passphrase: &str) -> Result<(), &'static str> {
        let conn_fn = self.api.wifi_connect.ok_or("not a wifi driver")?;
        let rc = conn_fn(
            ssid.as_ptr(),
            ssid.len(),
            passphrase.as_ptr(),
            passphrase.len(),
        );
        if rc != 0 {
            return Err("wifi_connect failed");
        }
        Ok(())
    }

    pub fn wifi_disconnect(&mut self) -> Result<(), &'static str> {
        let disc_fn = self.api.wifi_disconnect.ok_or("not a wifi driver")?;
        if disc_fn() != 0 {
            return Err("wifi_disconnect failed");
        }
        Ok(())
    }

    pub fn wifi_status(&self) -> Option<DdeWifiStatus> {
        let f = self.api.wifi_status?;
        let mut st = DdeWifiStatus::default();
        if f(&mut st) == 0 { Some(st) } else { None }
    }

    pub fn link_up(&self) -> bool {
        self.api.link_up.is_some_and(|f| f() != 0)
    }

    pub fn poll_driver(&mut self) {
        if let Some(poll_fn) = self.api.poll {
            let _ = poll_fn();
        }
    }

    pub fn now_ms(&self) -> i64 {
        (rdtsc().wrapping_sub(self.state.tsc_start) / (self.state.tsc_per_us * 1_000)) as i64
    }

    pub fn stats(&self) -> (u64, u64) {
        (self.state.rx_count, self.state.tx_count)
    }

    pub fn send_raw(&mut self, frame: &[u8]) -> bool {
        let Some(tx_fn) = self.api.tx_packet else {
            return false;
        };
        if tx_fn(frame.as_ptr(), frame.len()) == 0 {
            self.state.tx_count += 1;
            true
        } else {
            false
        }
    }

    pub fn recv_raw(&mut self) -> Option<Vec<u8>> {
        self.poll_driver();
        self.state.rx_queue.pop_front()
    }

    pub fn shutdown(&mut self) {
        if self.active {
            self.active = false;
            if let Some(shutdown_fn) = self.api.shutdown {
                shutdown_fn();
            }
        }
    }
}

impl Drop for DdeNetDevice {
    fn drop(&mut self) {
        self.shutdown();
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
pub struct DdeTxToken<'a> {
    tx_fn: extern "sysv64" fn(*const u8, usize) -> i32,
    tx_count: &'a mut u64,
}

#[cfg(feature = "smoltcp")]
impl TxToken for DdeTxToken<'_> {
    fn consume<R, F>(self, len: usize, f: F) -> R
    where
        F: FnOnce(&mut [u8]) -> R,
    {
        let mut buf = alloc::vec![0u8; len];
        let result = f(&mut buf);
        if (self.tx_fn)(buf.as_ptr(), buf.len()) == 0 {
            *self.tx_count += 1;
        }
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
        self.poll_driver();
        let pkt = self.state.rx_queue.pop_front()?;
        let tx_fn = self.api.tx_packet?;
        Some((
            DdeRxToken(pkt),
            DdeTxToken {
                tx_fn,
                tx_count: &mut self.state.tx_count,
            },
        ))
    }

    fn transmit(&mut self, _timestamp: Instant) -> Option<Self::TxToken<'_>> {
        let tx_fn = self.api.tx_packet?;
        Some(DdeTxToken {
            tx_fn,
            tx_count: &mut self.state.tx_count,
        })
    }

    fn capabilities(&self) -> DeviceCapabilities {
        let mut caps = DeviceCapabilities::default();
        caps.medium = Medium::Ethernet;
        caps.max_transmission_unit = 1514;
        caps.max_burst_size = Some(16);
        caps
    }
}
