#![no_main]
#![no_std]

extern crate alloc;

use alloc::{format, vec, vec::Vec};
use core::time::Duration;
use uefi::{
    CStr16, Status, boot,
    prelude::*,
    proto::media::file::{File, FileAttribute, FileInfo, FileMode},
    runtime::{self, ResetType},
};
use uefi_drivers::{DdeModule, count_snp_handles, find_pci_devices};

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

fn log_str(s: &str) {
    for b in s.bytes() {
        if b == b'\n' {
            com1_write_byte(b'\r');
        }
        com1_write_byte(b);
    }
}

fn log_line(s: &str) {
    log_str(s);
    if !s.ends_with('\n') {
        log_str("\n");
    }
}

fn read_esp_file(path: &CStr16) -> Result<Vec<u8>, &'static str> {
    let mut fs = boot::get_image_file_system(boot::image_handle())
        .map_err(|_| "open SimpleFileSystem failed")?;
    let mut root = fs.open_volume().map_err(|_| "open_volume failed")?;
    let handle = root
        .open(path, FileMode::Read, FileAttribute::empty())
        .map_err(|_| "open file failed")?;
    let mut file = handle.into_regular_file().ok_or("not a regular file")?;
    let mut info_buf = vec![0u8; 512];
    let info = file
        .get_info::<FileInfo>(&mut info_buf)
        .map_err(|_| "get_info failed")?;
    let size = info.file_size() as usize;
    let mut data = vec![0u8; size];
    let mut off = 0usize;
    while off < size {
        let n = file
            .read(&mut data[off..])
            .map_err(|_| "file read failed")?;
        if n == 0 {
            break;
        }
        off += n;
    }
    data.truncate(off);
    Ok(data)
}

fn run_demo() -> Result<(), &'static str> {
    log_line("UDRV_MT7921E_START");

    let snp_count = count_snp_handles();
    if snp_count != 0 {
        return Err("expected 0 OVMF SNP handles");
    }

    let udrv = read_esp_file(cstr16!("\\EFI\\UEFIDRV\\MT7921E.UDRV"))?;
    log_line(&format!("loaded_mt7921e_bytes={}", udrv.len()));

    let mut module = DdeModule::load(&udrv, Some(log_str), None)?;
    let driver_count = module.driver_count();
    let is_wifi = module.is_wifi();
    if driver_count != 1 {
        return Err("expected mt7921_pci_driver to register 1 PCI driver");
    }
    if !is_wifi {
        return Err("mt7921e module did not advertise is_wifi=1");
    }

    // Verify upstream mt7921_pci_driver ID table cleanly rejects non-MediaTek PCI devices (-ENODEV = -19).
    let devs = find_pci_devices(Some(0x8086), Some(0x100e));
    let non_mtk = devs.first().ok_or("expected QEMU 8086:100e PCI device")?;
    let probe_rc = module.try_probe_pci(non_mtk);
    if probe_rc != -19 {
        log_line(&format!("unexpected_probe_rc={probe_rc}"));
        return Err("expected -ENODEV (-19) for non-MediaTek PCI device");
    }

    module.shutdown();
    log_line(&format!(
        "UDRV_MT7921E_PASS bytes={} drivers={} is_wifi={} non_mtk_rc={}",
        udrv.len(),
        driver_count,
        is_wifi as u8,
        probe_rc
    ));
    Ok(())
}

#[entry]
fn main() -> Status {
    let _ = uefi::helpers::init();
    if let Err(msg) = run_demo() {
        log_line(&format!("UDRV_MT7921E_FAIL reason={msg}"));
    }
    boot::stall(Duration::from_millis(100));
    runtime::reset(ResetType::SHUTDOWN, Status::SUCCESS, None);
}
