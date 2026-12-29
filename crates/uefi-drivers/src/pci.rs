//! UEFI `EFI_PCI_IO_PROTOCOL` bindings and BAR/config helpers.

use alloc::vec::Vec;
use core::ffi::c_void;
use uefi::{
    Handle, Identify, Status,
    boot::{self, OpenProtocolAttributes, OpenProtocolParams, ScopedProtocol},
    proto::network::snp::SimpleNetwork,
};

pub const IORESOURCE_IO: u32 = 0x0000_0100;
pub const IORESOURCE_MEM: u32 = 0x0000_0200;
pub const IORESOURCE_MEM_64: u32 = 0x0010_0000;

const EFI_PCI_IO_ATTR_IO: u64 = 0x0004;
const EFI_PCI_IO_ATTR_MEMORY: u64 = 0x0002;
const EFI_PCI_IO_ATTR_BUS_MASTER: u64 = 0x0010;
const EFI_PCI_IO_ATTR_OP_ENABLE: u32 = 2;
const EFI_PCI_IO_ATTR_OP_SUPPORTED: u32 = 5;

#[repr(C)]
pub struct PciIoAccess {
    pub read: unsafe extern "efiapi" fn(*mut PciIo, u32, u8, u64, usize, *mut c_void) -> Status,
    pub write: unsafe extern "efiapi" fn(*mut PciIo, u32, u8, u64, usize, *mut c_void) -> Status,
}

#[repr(C)]
pub struct PciConfigAccess {
    pub read: unsafe extern "efiapi" fn(*mut PciIo, u32, u32, usize, *mut c_void) -> Status,
    pub write: unsafe extern "efiapi" fn(*mut PciIo, u32, u32, usize, *mut c_void) -> Status,
}

#[repr(C)]
#[uefi::proto::unsafe_protocol("4cf5b200-68b8-4ca5-9eec-b23e3f50029a")]
pub struct PciIo {
    pub poll_mem: usize,
    pub poll_io: usize,
    pub mem: PciIoAccess,
    pub io: PciIoAccess,
    pub pci: PciConfigAccess,
    pub copy_mem: usize,
    pub map: usize,
    pub unmap: usize,
    pub allocate_buffer: usize,
    pub free_buffer: usize,
    pub flush: usize,
    pub get_location: unsafe extern "efiapi" fn(
        *mut PciIo,
        *mut usize,
        *mut usize,
        *mut usize,
        *mut usize,
    ) -> Status,
    pub attributes: unsafe extern "efiapi" fn(*mut PciIo, u32, u64, *mut u64) -> Status,
    pub get_bar_attributes: usize,
    pub set_bar_attributes: usize,
    pub rom_size: u64,
    pub rom_image: *mut c_void,
}

const _: () = {
    assert!(core::mem::offset_of!(PciIo, pci) == 48);
    assert!(core::mem::offset_of!(PciIo, get_location) == 112);
    assert!(core::mem::offset_of!(PciIo, attributes) == 120);
};

#[derive(Clone, Debug)]
pub struct PciDeviceInfo {
    pub handle: Handle,
    pub pci_io: *mut PciIo,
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
}

fn open_pci_io(handle: Handle) -> uefi::Result<ScopedProtocol<PciIo>> {
    unsafe {
        boot::open_protocol::<PciIo>(
            OpenProtocolParams {
                handle,
                agent: boot::image_handle(),
                controller: None,
            },
            OpenProtocolAttributes::GetProtocol,
        )
    }
}

pub unsafe fn pci_read_cfg(pci: *mut PciIo, offset: u32, width: u32) -> u32 {
    if pci.is_null() {
        return 0xffff_ffff;
    }
    let efi_width = match width {
        1 => 0u32,
        2 => 1u32,
        _ => 2u32,
    };
    let mut val = 0u32;
    let status = unsafe {
        ((*pci).pci.read)(
            pci,
            efi_width,
            offset,
            1,
            (&mut val as *mut u32).cast::<c_void>(),
        )
    };
    if status.is_error() {
        0xffff_ffff
    } else {
        match width {
            1 => val & 0xff,
            2 => val & 0xffff,
            _ => val,
        }
    }
}

pub unsafe fn pci_write_cfg(pci: *mut PciIo, offset: u32, width: u32, val: u32) {
    if pci.is_null() {
        return;
    }
    let efi_width = match width {
        1 => 0u32,
        2 => 1u32,
        _ => 2u32,
    };
    let mut v = val;
    let _ = unsafe {
        ((*pci).pci.write)(
            pci,
            efi_width,
            offset,
            1,
            (&mut v as *mut u32).cast::<c_void>(),
        )
    };
}

pub unsafe fn pci_enable_io_mem_bm(pci: *mut PciIo) -> i32 {
    if pci.is_null() {
        return -19; // -ENODEV
    }
    let mut supported = 0u64;
    let _ = unsafe { ((*pci).attributes)(pci, EFI_PCI_IO_ATTR_OP_SUPPORTED, 0, &mut supported) };
    let desired = (EFI_PCI_IO_ATTR_IO | EFI_PCI_IO_ATTR_MEMORY | EFI_PCI_IO_ATTR_BUS_MASTER)
        & if supported != 0 { supported } else { u64::MAX };
    let st = unsafe {
        ((*pci).attributes)(
            pci,
            EFI_PCI_IO_ATTR_OP_ENABLE,
            desired,
            core::ptr::null_mut(),
        )
    };
    if st.is_error() {
        let cmd = unsafe { pci_read_cfg(pci, 0x04, 2) };
        unsafe { pci_write_cfg(pci, 0x04, 2, cmd | 0x0007) };
    }
    0
}

/// Probe BAR0..BAR5 addresses, lengths, and Linux `IORESOURCE_*` flags.
unsafe fn probe_bars(pci: *mut PciIo) -> ([u64; 6], [u64; 6], [u32; 6]) {
    let mut addrs = [0u64; 6];
    let mut lens = [0u64; 6];
    let mut flags = [0u32; 6];

    let orig_cmd = unsafe { pci_read_cfg(pci, 0x04, 2) };
    unsafe { pci_write_cfg(pci, 0x04, 2, orig_cmd & !0x0003) };

    let mut i = 0usize;
    while i < 6 {
        let reg = 0x10u32 + (i as u32) * 4;
        let lo = unsafe { pci_read_cfg(pci, reg, 4) };
        if lo == 0 || lo == 0xffff_ffff {
            i += 1;
            continue;
        }
        if (lo & 1) != 0 {
            unsafe { pci_write_cfg(pci, reg, 4, 0xffff_ffff) };
            let mask = unsafe { pci_read_cfg(pci, reg, 4) };
            unsafe { pci_write_cfg(pci, reg, 4, lo) };
            let masked = mask & !0x3u32;
            let len = (!masked).wrapping_add(1) & 0xffff;
            addrs[i] = (lo & !0x3u32) as u64;
            lens[i] = len as u64;
            flags[i] = IORESOURCE_IO;
            i += 1;
        } else {
            let is_64 = ((lo >> 1) & 0x3) == 2 && i + 1 < 6;
            let hi = if is_64 {
                unsafe { pci_read_cfg(pci, reg + 4, 4) }
            } else {
                0
            };
            unsafe { pci_write_cfg(pci, reg, 4, 0xffff_ffff) };
            let mask_lo = unsafe { pci_read_cfg(pci, reg, 4) };
            unsafe { pci_write_cfg(pci, reg, 4, lo) };

            let (addr, len, f) = if is_64 {
                unsafe { pci_write_cfg(pci, reg + 4, 4, 0xffff_ffff) };
                let mask_hi = unsafe { pci_read_cfg(pci, reg + 4, 4) };
                unsafe { pci_write_cfg(pci, reg + 4, 4, hi) };
                let full_mask = ((mask_hi as u64) << 32) | ((mask_lo & !0xfu32) as u64);
                let len = (!full_mask).wrapping_add(1);
                let addr = ((hi as u64) << 32) | ((lo & !0xfu32) as u64);
                (addr, len, IORESOURCE_MEM | IORESOURCE_MEM_64)
            } else {
                let masked = mask_lo & !0xfu32;
                let len = (!masked).wrapping_add(1) as u64;
                let addr = (lo & !0xfu32) as u64;
                (addr, len, IORESOURCE_MEM)
            };
            addrs[i] = addr;
            lens[i] = len;
            flags[i] = f;
            i += if is_64 { 2 } else { 1 };
        }
    }

    unsafe { pci_write_cfg(pci, 0x04, 2, orig_cmd) };
    (addrs, lens, flags)
}

/// Enumerate PCI devices exposed via `EFI_PCI_IO_PROTOCOL`, optionally filtered by vendor/device ID.
pub fn find_pci_devices(
    vendor_filter: Option<u16>,
    device_filter: Option<u16>,
) -> Vec<PciDeviceInfo> {
    let mut out = Vec::new();
    let Ok(handles) = boot::locate_handle_buffer(boot::SearchType::ByProtocol(&PciIo::GUID)) else {
        return out;
    };
    for &handle in handles.iter() {
        let Ok(mut proto) = open_pci_io(handle) else {
            continue;
        };
        let pci_ptr: *mut PciIo = &mut *proto;
        let vd = unsafe { pci_read_cfg(pci_ptr, 0x00, 4) };
        let vendor = (vd & 0xffff) as u16;
        let device = (vd >> 16) as u16;
        if vendor == 0xffff {
            continue;
        }
        if let Some(vf) = vendor_filter {
            if vendor != vf {
                continue;
            }
        }
        if let Some(df) = device_filter {
            if device != df {
                continue;
            }
        }
        let class_rev = unsafe { pci_read_cfg(pci_ptr, 0x08, 4) };
        let subsys = unsafe { pci_read_cfg(pci_ptr, 0x2c, 4) };
        let subsys_vendor = (subsys & 0xffff) as u16;
        let subsys_device = (subsys >> 16) as u16;
        let (mut seg, mut bus, mut dev, mut func) = (0usize, 0usize, 0usize, 0usize);
        let _ =
            unsafe { ((*pci_ptr).get_location)(pci_ptr, &mut seg, &mut bus, &mut dev, &mut func) };
        let (bar_addr, bar_len, bar_flags) = unsafe { probe_bars(pci_ptr) };
        out.push(PciDeviceInfo {
            handle,
            pci_io: pci_ptr,
            vendor,
            device,
            subsys_vendor,
            subsys_device,
            class_rev,
            bus: bus as u8,
            devfn: (((dev as u8) & 0x1f) << 3) | ((func as u8) & 0x7),
            bar_addr,
            bar_len,
            bar_flags,
        });
    }
    out
}

/// Count `EFI_SIMPLE_NETWORK_PROTOCOL` handles currently installed by firmware.
pub fn count_snp_handles() -> usize {
    boot::locate_handle_buffer(boot::SearchType::ByProtocol(&SimpleNetwork::GUID))
        .map_or(0, |h| h.len())
}
