#![no_main]
#![no_std]

extern crate alloc;

#[path = "../../common.rs"]
mod common;

use alloc::format;
use uefi::{Status, prelude::*};
use uefi_drivers::count_snp_handles;

use common::{log_line, read_esp_file, run_and_shutdown, verify_load_only};

fn run_demo() -> Result<(), &'static str> {
    log_line("UDRV_MT7921E_START");
    if count_snp_handles() != 0 {
        return Err("expected 0 OVMF SNP handles");
    }

    let udrv = read_esp_file(cstr16!("\\EFI\\UEFIDRV\\MT7921E.UDRV"))?;
    log_line(&format!("loaded_mt7921e_bytes={}", udrv.len()));

    let (drivers, is_wifi, rc) = verify_load_only(&udrv, true)?;
    log_line(&format!(
        "UDRV_MT7921E_PASS bytes={} drivers={drivers} is_wifi={} non_mtk_rc={rc}",
        udrv.len(),
        is_wifi as u8
    ));
    Ok(())
}

#[entry]
fn main() -> Status {
    run_and_shutdown("UDRV_MT7921E_FAIL", run_demo)
}
