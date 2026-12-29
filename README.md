# uefi-drivers

**Load and run unmodified upstream Linux PCI Ethernet and Wi-Fi drivers inside UEFI — from pure libc-less C or `#![no_std]` Rust.**

`uefi-drivers` compiles unmodified upstream Linux 6.18.x kernel C drivers (**36 drivers**: 14 PCI Ethernet + 21 PCI Wi-Fi + `sim80211` virtual 802.11i lab radio) into tiny, freestanding `x86_64` LP64 ELF64 PIE modules (`.udrv`) with **100% pure `R_X86_64_RELATIVE` relocations**, and loads them dynamically inside UEFI over a minimal, versioned SysV AMD64 C ABI.

No PXE ROM, no vendor `EFI_SIMPLE_NETWORK_PROTOCOL`, no `EFI_WI_FI2_PROTOCOL`, no libc, and no GNU-EFI required.

## Architecture

```text
+-----------------------------------------------------------------------+
| Pure-C UEFI Examples (lwIP 2.2.1)   |  Thin #![no_std] Rust Wrapper   |
|  DHCPv4, DNS, ICMP ping, TCP/HTTP   |  (crates/uefi-drivers + smoltcp)|
+-------------------+-----------------+----------------+----------------+
                    |  host-c/include/uefi_drivers.h   |
                    v                                  v
+-----------------------------------------------------------------------+
| Pure Libc-less C UEFI Host (host-c/) — Single Source of Truth         |
|  - Self-relocating PE32+ CRT0 (crt0_efi_x86_64.S, zero GNU-EFI)       |
|  - Strict ELF64 ET_DYN loader into EfiLoaderCode (RELATIVE-only)      |
|  - EFI_PCI_IO_PROTOCOL scanner, BAR0..5 prober, SNP disconnect        |
|  - <4 GiB DMA-safe page allocator + request_firmware() bridge         |
+---------------------------+-------------------------------------------+
                            |  abi/uefi_drivers_abi.h (SysV AMD64 ABI)
                            v
+-----------------------------------------------------------------------+
| Freestanding .udrv Module (sdk/, built with GCC or Clang via CMake)   |
|  - dde_core.c + dde_fiber.S: PCI/DMA/MMIO/PIO, timers, workqueues,    |
|    NAPI, polled IRQs, tasklets, scatterlist, VirtIO, kthread fibers   |
|  - dde_mac80211.c + dde_wpa2.c: 802.11 STA MLME + WPA2-PSK 4-way      |
|    handshake + AES-CCMP-128 (PBKDF2-4096, PRF-384, RFC 3394 Key Wrap) |
|  - Unmodified upstream Linux 6.18.x C driver sources                  |
+-----------------------------------------------------------------------+
```

See [ARCHITECTURE.md](ARCHITECTURE.md) for details on LP64↔LLP64 ABI bridging, pure-`R_X86_64_RELATIVE` linking, cooperative fibers, and how `crates/uefi-drivers` compiles `host-c/` to COFF via `build.rs`.

## Verified Driver Matrix (36 Drivers, Linux 6.18.39)

Every driver below compiles from **unmodified** upstream Linux 6.18.39 sources with `-Wl,--no-undefined` and **100% pure `R_X86_64_RELATIVE` relocations**, and is verified in QEMU OVMF KVM with **both** the pure-C (`lwIP 2.2.1`) and Rust (`smoltcp`) UEFI examples:

### Live QEMU End-to-End Tested (9 Drivers — DHCPv4 + DNS + 3/3 ICMP + SHA-256 TCP/HTTP, `snp_handles=0`)

| Module | QEMU Device | Upstream Linux 6.18.39 Driver | Size (GCC `-O2`) | Relocations |
|---|---|---|---:|---:|
| `e1000.udrv` | `e1000` | Intel PRO/1000 Gigabit Ethernet | ~101 KiB | 27/27 `R_X86_64_RELATIVE` |
| `e1000e.udrv` | `e1000e` | Intel PRO/1000 PCIe Gigabit (82571/82574L/I219) | ~182 KiB | 268/268 `R_X86_64_RELATIVE` |
| `igb.udrv` | `igb` | Intel Gigabit Ethernet (82576/I210/I211/I350) | ~161 KiB | 59/59 `R_X86_64_RELATIVE` |
| `8139cp.udrv` | `rtl8139` | Realtek RTL-8139C+ Fast Ethernet | ~54 KiB | 37/37 `R_X86_64_RELATIVE` |
| `pcnet32.udrv` | `pcnet` | AMD PCnet32 / PCnetPCI II | ~62 KiB | 45/45 `R_X86_64_RELATIVE` |
| `ne2k_pci.udrv` | `ne2k_pci` | Realtek RTL-8029 / NE2000 PCI | ~53 KiB | 37/37 `R_X86_64_RELATIVE` |
| `vmxnet3.udrv` | `vmxnet3` | VMware VMXNET3 10GbE | ~70 KiB | 23/23 `R_X86_64_RELATIVE` |
| `virtio_net.udrv` | `virtio-net-pci` | VirtIO 1.0 Modern PCI + `virtio_ring` + `virtio_net` | ~137 KiB | 95/95 `R_X86_64_RELATIVE` |
| `sim80211.udrv` | `e1000` air | Virtual 802.11i WPA2-PSK + AES-CCMP + DNS/DHCP/ICMP/HTTP | ~120 KiB | 37/37 `R_X86_64_RELATIVE` |

### Hardware PCI Ethernet & Wi-Fi Drivers (27 Drivers — Compiled, Pure `R_X86_64_RELATIVE`, QEMU OVMF Load + `-ENODEV` Verified)

- **PCI Ethernet (6)**: `r8169` (Realtek RTL8168/8125/8126), `igc` (Intel I225/I226 2.5G), `forcedeth` (NVIDIA nForce), `sky2` (Marvell Yukon 2), `alx` (Atheros AR816x/Killer), `atl1c` (Atheros AR813x/AR815x).
- **Intel Wi-Fi (1)**: `iwlwifi` (+ `iwlmvm`, 578 KiB, 1180/1180 `R_X86_64_RELATIVE`).
- **MediaTek `mt76` Wi-Fi (7)**: `mt7921e`, `mt7925e` (Wi-Fi 7), `mt7915e`, `mt7615e`, `mt7603e`, `mt76x2e`, `mt76x0e`.
- **Qualcomm Atheros Wi-Fi (2)**: `ath9k`, `ath10k_pci`.
- **Realtek `rtw88` Wi-Fi (5)**: `rtw88_8822ce`, `rtw88_8821ce`, `rtw88_8822be`, `rtw88_8723de`, `rtw88_8814ae`.
- **Realtek `rtw89` Wi-Fi 6/6E/7 (6)**: `rtw89_8852be`, `rtw89_8852ae`, `rtw89_8852ce`, `rtw89_8851be`, `rtw89_8852bte`, `rtw89_8922ae`.

See [`sdk/drivers.json`](sdk/drivers.json) for the full declarative manifest and PCI IDs.

## Repository Layout

- [`CMakeLists.txt`](CMakeLists.txt) — Unified top-level CMake + CTest build covering the Driver SDK, pure-C UEFI host & lwIP examples, thin Rust FFI crate & smoltcp examples, and symmetric QEMU OVMF tests.
- [`abi/uefi_drivers_abi.h`](abi/uefi_drivers_abi.h) — Versioned binary ABI (`UEFI_DRIVERS_ABI_VERSION = 1`) with `UDRV_SYSV_ABI` annotations shared across C, Rust, and `.udrv` modules.
- [`host-c/`](host-c/) — Pure libc-less, zero-GNU-EFI C11 UEFI host library (`libuefi_drivers_host.a`) + freestanding upstream **lwIP 2.2.1** (`NO_SYS=1`) UEFI network examples (`c-net-demo.efi`, `c-wifi-wpa2-demo.efi`, `c-driver-load-demo.efi`).
- [`crates/uefi-drivers/`](crates/uefi-drivers/) — Thin `#![no_std]` safe Rust FFI wrapper around `host-c/` (compiled to COFF via `build.rs`) with optional `smoltcp::phy::Device` adapter.
- [`examples/`](examples/) — Standalone Cargo `#![no_std]` Rust + `smoltcp` UEFI apps (`e1000-demo`, `wifi-wpa2-demo`, `mt7921e-load-demo`) performing DHCPv4, DNS, ICMP ping, and SHA-256 verified HTTP downloads.
- [`sdk/`](sdk/) — Freestanding C Linux Driver SDK, declarative `drivers.json`, and WPA2/AES-CCMP unit test vectors.
- [`scripts/build_drivers.py`](scripts/build_drivers.py) — Parallel multi-driver builder, `readelf -r` purity auditor, and Markdown matrix generator.
- [`tests/qemu/`](tests/qemu/) — Zero-dependency Python QEMU OVMF test harnesses (including a pure-Python Virtual WPA2-PSK 802.11i AP with DHCP, DNS, ICMP, and HTTP).

## Quick Start (CMake + CTest)

```bash
# 1. Configure (builds pure-C host + lwIP 2.2.1 examples, thin Rust wrapper + smoltcp examples, and all 36 .udrv modules)
cmake -S . -B build \
  -DUEFI_DRIVERS_LINUX_SRC=/path/to/linux-6.18.39

# 2. Build everything in parallel
cmake --build build -j"$(nproc)"

# 3. Run the entire symmetric CTest suite (WPA2 unit vectors + C lwIP & Rust smoltcp QEMU OVMF tests)
ctest --test-dir build -j4 --output-on-failure
```

Useful CMake / CTest options:
- `-DUEFI_DRIVERS_BUILD_RUST=OFF` — Pure-C-only build (no Rust toolchain needed).
- `-DUEFI_DRIVERS_DRIVERS=e1000,virtio_net,sim80211` — Build only a subset of `.udrv` modules.
- `-DLWIP_SRC=/path/to/lwip-2.2.1` — Use a local lwIP 2.2.1 tree instead of `FetchContent`.
- `-DUEFI_DRIVERS_COFF_CC=/path/to/clang` — Explicit COFF C compiler for `crates/uefi-drivers/build.rs`.
- `ctest --test-dir build -L c-lwip` / `-L rust-smoltcp` / `-L live` / `-L wifi` — Run filtered subsets.

### Build & Audit Drivers Directly

```bash
python3 scripts/build_drivers.py \
  --linux-src /path/to/linux-6.18.39 \
  --out sdk/build \
  --all \
  --scan-linux-tree \
  --report sdk/build/matrix.md
```

## Embedding in Pure C or Rust

**Pure C (`host-c/include/uefi_drivers.h`, zero libc, zero lwIP dependency):**
```c
struct udrv_pci_dev devs[32];
size_t n = udrv_pci_find(bs, img, UDRV_PCI_ANY_ID, UDRV_PCI_ANY_ID, devs, 32);
struct udrv_net *net = udrv_net_open(bs, udrv_buf, udrv_len, devs, n, NULL, NULL);
/* Feed raw Ethernet frames to lwIP, uIP, or your own stack via udrv_net_send_raw / udrv_net_recv_raw. */
```

**Rust (`crates/uefi-drivers`, `#![no_std]` thin wrapper over `host-c/`):**
```rust
use uefi_drivers::{DdeNetDevice, find_pci_devices};

let pci = find_pci_devices(Some(0x8086), Some(0x100e)).remove(0);
let mut dev = DdeNetDevice::load_and_probe(&udrv_bytes, &pci, None)?;
// Use dev directly with smoltcp::iface::Interface, or dev.send_raw() / dev.recv_raw().
```

## Licensing

This repository (`abi/`, `host-c/`, `crates/uefi-drivers/`, `sdk/`, `examples/`, `scripts/`, `tests/`) is dual-licensed under **MIT OR Apache-2.0** ([LICENSE-MIT](LICENSE-MIT), [LICENSE-APACHE](LICENSE-APACHE)).

- **Pure-C network examples** link upstream **lwIP 2.2.1** (BSD-3-Clause), fetched via CMake `FetchContent`; the core `libuefi_drivers_host.a` library has **zero** third-party dependencies.
- **Compiled `.udrv` modules** link against unmodified upstream Linux kernel driver sources supplied at build time (`UEFI_DRIVERS_LINUX_SRC`) and are subject to each upstream driver's license (e.g. GPL-2.0 for Ethernet drivers, ISC / Dual BSD/GPL for `mt76`, `ath9k`, `ath10k`, `rtw88`, `rtw89`, `iwlwifi`). See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
