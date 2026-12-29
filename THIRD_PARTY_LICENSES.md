# Third-Party Licenses & Driver Module Boundary

## 1. Code in This Repository

All source files committed to this repository (`abi/`, `host-c/`,
`crates/uefi-drivers/`, `sdk/`, `examples/`, `scripts/`, `tests/`) are original
works dual-licensed under **MIT OR Apache-2.0**.

This repository does **not** vendor or redistribute Linux kernel source code,
lwIP source code, or binary driver/firmware blobs.

## 2. Optional Third-Party Networking Stacks (Examples Only)

- **lwIP 2.2.1** (**BSD-3-Clause**, https://savannah.nongnu.org/projects/lwip/):
  Fetched at CMake configure time via `FetchContent` (or provided via
  `-DLWIP_SRC=...`) solely for the pure-C UEFI network examples
  (`c-net-demo.efi`, `c-wifi-wpa2-demo.efi`). The core pure-C host library
  (`libuefi_drivers_host.a`) has **zero** lwIP or third-party dependencies.
- **smoltcp 0.13** (**0BSD**, https://github.com/smoltcp-rs/smoltcp):
  Optional Cargo dependency behind the `smoltcp` feature of `uefi-drivers` and
  used by the Rust UEFI examples (`e1000-demo`, `wifi-wpa2-demo`).

## 3. Compiled `.udrv` Driver Modules

When built with `UEFI_DRIVERS_LINUX_SRC=/path/to/linux-6.18.x`, the SDK
compiles and links unmodified upstream Linux kernel driver sources and headers
from your local Linux tree into standalone `.udrv` ELF64 modules:

- **PCI Ethernet drivers** (`e1000`, `e1000e`, `igb`, `igc`, `8139cp`, `r8169`,
  `pcnet32`, `ne2k_pci`, `vmxnet3`, `virtio_net`, `forcedeth`, `sky2`, `alx`,
  `atl1c`): Link unmodified upstream Linux drivers (**GPL-2.0**).
- **Virtual lab Wi-Fi driver** (`sim80211`): Links Linux `e1000` (**GPL-2.0**)
  as its virtual air-medium transport.
- **PCI Wi-Fi drivers** (`iwlwifi`, `mt7921e`, `mt7925e`, `mt7915e`, `mt7615e`,
  `mt7603e`, `mt76x2e`, `mt76x0e`, `ath9k`, `ath10k_pci`, `rtw88_*`,
  `rtw89_*`): Link unmodified upstream Linux drivers (**ISC** / **Dual BSD/GPL**
  / **GPL-2.0**, see `sdk/drivers.json`) and Linux spec headers (`bitfield.h`,
  `ieee80211*.h`, `ieee80211_radiotap.h`, `uapi/linux/nl80211.h`).

Any distribution of compiled `.udrv` modules must comply with the applicable
upstream Linux driver licenses. Because `.udrv` modules are loaded dynamically
at runtime over `abi/uefi_drivers_abi.h`, the UEFI host (`host-c/` and
`crates/uefi-drivers/`) remains cleanly MIT OR Apache-2.0.

## 4. Device Firmware Blobs

Real hardware Wi-Fi drivers (e.g. `iwlwifi`, `mt7921e`, `rtw89_*`, `ath10k_pci`)
and some Ethernet controllers (e.g. `r8169`) require vendor firmware blobs from
`linux-firmware` at runtime via `request_firmware()`. Those blobs are not
included in this repository and are governed by their respective vendor
redistributable firmware licenses.
