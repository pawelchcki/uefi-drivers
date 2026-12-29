# uefi-drivers

**Load and run unmodified upstream Linux PCI Ethernet and Wi-Fi drivers inside UEFI.**

`uefi-drivers` compiles unmodified upstream Linux kernel C drivers (such as `e1000` and MediaTek `mt76`/`mt7921e`) into tiny, freestanding `x86_64` LP64 ELF64 PIE modules (`.udrv`) with **100% pure `R_X86_64_RELATIVE` relocations**, and loads them dynamically inside UEFI over a minimal, versioned SysV AMD64 C ABI.

No PXE ROM, no vendor `EFI_SIMPLE_NETWORK_PROTOCOL`, and no `EFI_WI_FI2_PROTOCOL` required.

## Architecture

```text
+-----------------------------------------------------------------------+
| UEFI Host (crates/uefi-drivers today; pure-C UEFI host on roadmap)    |
|  - ELF64 ET_DYN loader into LOADER_CODE (R_X86_64_RELATIVE only)      |
|  - EFI_PCI_IO_PROTOCOL enumeration, BAR0..5 probing, bus mastering    |
|  - <4 GiB DMA-safe page allocator + request_firmware() ESP loader     |
|  - Optional smoltcp::phy::Device adapter                              |
+---------------------------+-------------------------------------------+
                            |  abi/uefi_drivers_abi.h (SysV AMD64 ABI)
                            v
+-----------------------------------------------------------------------+
| Freestanding .udrv Module (compiled with sdk/Makefile via GCC/Clang)  |
|  - dde_core.c + dde_fiber.S: PCI/DMA/MMIO, timers, workqueues, NAPI,  |
|    polled IRQs, tasklets, page_pool, idr, cooperative kthreads        |
|  - dde_mac80211.c + dde_wpa2.c: 802.11 STA MLME + WPA2-PSK 4-way      |
|    handshake + AES-CCMP-128 (PBKDF2-4096, PRF-384, RFC 3394 Key Wrap) |
|  - Unmodified upstream Linux 6.18.x C driver sources                  |
+-----------------------------------------------------------------------+
```

See [ARCHITECTURE.md](ARCHITECTURE.md) for the full design (LP64↔LLP64 bridging, pure-RELATIVE linking, cooperative fibers, and the pure-C UEFI host roadmap).

## Verified Driver Modules

| Module | Upstream Linux 6.18.x Sources | Size (GCC `-O2`) | Relocations | Verification |
|---|---|---:|---|---|
| `e1000.udrv` | `drivers/net/ethernet/intel/e1000/` (11.7k LOC, unmodified) | ~94 KiB | 28/28 `R_X86_64_RELATIVE` | QEMU OVMF KVM (`snp_handles=0`): DHCPv4, 3/3 ICMP, 64 KiB SHA-256 HTTP download |
| `sim80211.udrv` | Virtual 802.11 radio over unmodified `e1000` | ~118 KiB | 38/38 `R_X86_64_RELATIVE` | QEMU OVMF KVM (`snp_handles=0`): Active scan, Open Auth/Assoc, **WPA2-PSK 4-way handshake**, **AES-CCMP encrypted** DHCPv4 + ICMP + 32 KiB SHA-256 HTTP |
| `mt7921e.udrv` | 24 unmodified `mt76` + `mt76-connac` + `mt792x` + `mt7921e` files (18.1k LOC) | ~198 KiB | 105/105 `R_X86_64_RELATIVE` | Compiles & links `-Wl,--no-undefined`; QEMU OVMF dynamic load, `mt7921_pci_driver` initcall, PCI ID table check, clean shutdown |

## Repository Layout

- [`abi/uefi_drivers_abi.h`](abi/uefi_drivers_abi.h) — Versioned binary ABI (`UEFI_DRIVERS_ABI_VERSION = 1`) shared by the Rust host, future pure-C UEFI host, and `.udrv` modules.
- [`crates/uefi-drivers/`](crates/uefi-drivers/) — Standalone `#![no_std]` Rust UEFI crate (zero C toolchain required to depend on it; `smoltcp` is feature-gated).
- [`sdk/`](sdk/) — Freestanding C Linux Driver SDK + standalone `Makefile` (works with GCC or Clang) + WPA2/AES-CCMP crypto unit test vectors.
- [`examples/`](examples/) — Standalone Cargo UEFI apps (`e1000-demo`, `wifi-wpa2-demo`, `mt7921e-load-demo`).
- [`tests/qemu/`](tests/qemu/) — Zero-dependency Python QEMU OVMF end-to-end test runners (including a pure-Python Virtual WPA2-PSK 802.11 AP).

## Quick Start

### 1. Run WPA2/AES-CCMP crypto unit vectors (no Linux source needed)

```bash
make test-wpa2
```

### 2. Build the Rust `#![no_std]` UEFI crate & demo `.efi` binaries

```bash
rustup target add x86_64-unknown-uefi
make uefi-examples
```

### 3. Build `.udrv` driver modules against an upstream Linux 6.18.x source tree

```bash
# Point LINUX_SRC at any extracted Linux 6.18.x source tarball
make drivers LINUX_SRC=/path/to/linux-6.18.39
```

Both `CC=gcc` (default) and `CC=clang` are supported, and `make drivers` automatically verifies via `readelf -r` that every `.udrv` contains **only** `R_X86_64_RELATIVE` relocations.

### 4. Run the full QEMU OVMF test suite

```bash
# Uses KVM automatically when /dev/kvm is available; set ACCEL=tcg otherwise
make test-qemu LINUX_SRC=/path/to/linux-6.18.39
```

## Using the Rust Crate

```toml
[dependencies]
uefi-drivers = { version = "0.1", default-features = true } # disable default features to drop smoltcp
```

```rust
use uefi_drivers::{DdeNetDevice, find_pci_devices};

let pci = find_pci_devices(Some(0x8086), Some(0x100e)).remove(0);
let mut dev = DdeNetDevice::load_and_probe(&udrv_bytes, &pci, None)?;
// Use dev directly with smoltcp::iface::Interface, or dev.send_raw() / dev.recv_raw().
```

## Roadmap

- **Pure-C UEFI Host (`host-c/`)**: Implement the UEFI loader + `EFI_PCI_IO_PROTOCOL` bridge in pure C against `abi/uefi_drivers_abi.h` so `uefi-drivers` can be embedded directly in EDK2/GNU-EFI/bare-C firmware projects without a Rust toolchain, while keeping the Rust crate supported.
- **Real-hardware Wi-Fi bring-up**: Live MediaTek MT7922 (`14c3:0616`) probe/firmware-load/scan/connect verification.
- **Additional drivers**: `virtio_net`, `r8169`, `igc`/`e1000e`, Intel `iwlwifi`, and WPA3-SAE.

## Licensing

This repository (the `abi/` header, `crates/uefi-drivers` Rust host, `sdk/` C runtime/mac80211/WPA2 shim, examples, and tests) is dual-licensed under **MIT OR Apache-2.0** ([LICENSE-MIT](LICENSE-MIT), [LICENSE-APACHE](LICENSE-APACHE)).

Compiled `.udrv` modules link against unmodified upstream Linux kernel driver sources supplied at build time (`LINUX_SRC`) and are therefore subject to each upstream driver's license (e.g. GPL-2.0-only for `e1000`, Dual BSD/GPL for `mt76`/`mt7921e`). See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md) for details.
