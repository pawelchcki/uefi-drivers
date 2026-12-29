#![allow(dead_code)]

use alloc::{format, string::String, vec, vec::Vec};
use core::time::Duration;
use uefi::{
    CStr16, Status, boot,
    proto::media::file::{File, FileAttribute, FileInfo, FileMode},
    runtime::{self, ResetType},
};
use uefi_drivers::{DdeModule, find_pci_devices};

fn com1_write_byte(b: u8) {
    unsafe {
        for _ in 0..10_000 {
            let lsr: u8;
            core::arch::asm!("in al, dx", in("dx") 0x3fdu16, out("al") lsr, options(nomem, nostack));
            if (lsr & 0x20) != 0 {
                break;
            }
        }
        core::arch::asm!("out dx, al", in("dx") 0x3f8u16, in("al") b, options(nomem, nostack));
    }
}

pub fn log_str(s: &str) {
    for b in s.bytes() {
        if b == b'\n' {
            com1_write_byte(b'\r');
        }
        com1_write_byte(b);
    }
}

pub fn log_line(s: &str) {
    log_str(s);
    if !s.ends_with('\n') {
        log_str("\n");
    }
}

pub fn fmt_mac(m: [u8; 6]) -> String {
    format!(
        "{:02x}:{:02x}:{:02x}:{:02x}:{:02x}:{:02x}",
        m[0], m[1], m[2], m[3], m[4], m[5]
    )
}

pub fn read_esp_file(path: &CStr16) -> Result<Vec<u8>, &'static str> {
    let mut fs = boot::get_image_file_system(boot::image_handle())
        .map_err(|_| "open SimpleFileSystem failed")?;
    let mut root = fs.open_volume().map_err(|_| "open_volume failed")?;
    let handle = root
        .open(path, FileMode::Read, FileAttribute::empty())
        .map_err(|_| "open file failed")?;
    let mut file = handle.into_regular_file().ok_or("not a regular file")?;
    let mut info_buf = vec![0u8; 512];
    let size = file
        .get_info::<FileInfo>(&mut info_buf)
        .map_err(|_| "get_info failed")?
        .file_size() as usize;
    let mut data = vec![0u8; size];
    let mut off = 0;
    while off < size {
        let n = file.read(&mut data[off..]).map_err(|_| "file read failed")?;
        if n == 0 {
            break;
        }
        off += n;
    }
    data.truncate(off);
    Ok(data)
}

/// Load a `.udrv`, assert it registers >= 1 PCI driver (and optionally Wi-Fi),
/// and verify its ID table rejects QEMU's `8086:100e` with `-ENODEV` (`-19`).
pub fn verify_load_only(udrv: &[u8], require_wifi: bool) -> Result<(u32, bool, i32), &'static str> {
    let mut module = DdeModule::load(udrv, Some(log_str), None)?;
    let drivers = module.driver_count();
    let is_wifi = module.is_wifi();
    if drivers == 0 {
        return Err("expected driver_count >= 1");
    }
    if require_wifi && !is_wifi {
        return Err("module did not advertise is_wifi=1");
    }
    let devs = find_pci_devices(Some(0x8086), Some(0x100e));
    let non_match = devs.first().ok_or("expected QEMU 8086:100e PCI device")?;
    let rc = module.try_probe_pci(non_match);
    if rc != -19 {
        log_line(&format!("unexpected_probe_rc={rc}"));
        return Err("expected -ENODEV (-19) for non-matching PCI device");
    }
    module.shutdown();
    Ok((drivers, is_wifi, rc))
}

pub fn run_and_shutdown(fail_tag: &str, run: impl FnOnce() -> Result<(), &'static str>) -> Status {
    let _ = uefi::helpers::init();
    if let Err(msg) = run() {
        log_line(&format!("{fail_tag} reason={msg}"));
    }
    boot::stall(Duration::from_millis(100));
    runtime::reset(ResetType::SHUTDOWN, Status::SUCCESS, None);
    Status::SUCCESS
}
