//! `#![no_std]` UEFI host loader for freestanding Linux driver modules (`.udrv`).
//!
//! `uefi-drivers` dynamically loads LP64 `x86_64` ELF64 PIE driver modules compiled
//! with the companion C Driver SDK (pure `R_X86_64_RELATIVE` relocations), bridges
//! UEFI `EFI_PCI_IO_PROTOCOL` and `<4 GiB` DMA-safe page allocations across the
//! versioned SysV AMD64 C ABI (`abi/uefi_drivers_abi.h`), and optionally implements
//! [`smoltcp::phy::Device`].

#![no_std]

extern crate alloc;

pub mod elf;
pub mod host;
pub mod pci;

pub use host::{
    DDE_WIFI_SEC_OPEN, DDE_WIFI_SEC_WPA2, DdeModule, DdeNetDevice, DdeWifiBss, DdeWifiStatus,
    FirmwareLoaderFn, LogFn, UEFI_DRIVERS_ABI_VERSION,
};
pub use pci::{PciDeviceInfo, count_snp_handles, find_pci_devices};
