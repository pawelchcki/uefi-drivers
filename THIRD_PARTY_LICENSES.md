# Third-Party Licenses & Driver Module Boundary

## 1. Code in This Repository

All source files committed to this repository (`abi/`, `crates/uefi-drivers/`,
`sdk/`, `examples/`, `tests/`) are original works dual-licensed under
**MIT OR Apache-2.0**.

This repository does **not** vendor or redistribute Linux kernel source code or
binary driver blobs.

## 2. Compiled `.udrv` Driver Modules

When you run `make drivers LINUX_SRC=/path/to/linux-6.18.x`, the SDK compiles
and links unmodified upstream Linux kernel driver sources and headers from your
`LINUX_SRC` tree into standalone `.udrv` ELF64 modules:

- **`e1000.udrv`**: Links Linux `drivers/net/ethernet/intel/e1000/`
  (**GPL-2.0-only**). Any distribution of `e1000.udrv` must comply with GPLv2.
- **`sim80211.udrv`**: Links Linux `e1000` (**GPL-2.0-only**) as its virtual
  air-medium transport.
- **`mt7921e.udrv`**: Links Linux `drivers/net/wireless/mediatek/mt76/`
  (**Dual BSD/GPL** / **ISC**) and Linux kernel spec headers (`bitfield.h`,
  `ieee80211*.h`, `ieee80211_radiotap.h`, `uapi/linux/nl80211.h`). Any
  distribution of `mt7921e.udrv` must comply with the applicable Linux kernel
  licenses (GPL-2.0 / ISC).

Because `.udrv` modules are loaded dynamically at runtime from separate files
over the documented binary ABI in `abi/uefi_drivers_abi.h`, the UEFI host
(`crates/uefi-drivers`) remains cleanly MIT OR Apache-2.0.

## 3. Device Firmware Blobs

Hardware Wi-Fi drivers such as `mt7921e` require vendor firmware blobs (e.g.,
`mediatek/WIFI_MT7922_patch_mcu_1_1_hdr.bin` and
`mediatek/WIFI_RAM_CODE_MT7922_1.bin`) from `linux-firmware`. Those blobs are
not included in this repository and are governed by their respective vendor
redistributable firmware licenses in `linux-firmware`.
