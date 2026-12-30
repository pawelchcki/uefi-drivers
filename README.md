# uefi-drivers

Run unmodified upstream Linux PCI Ethernet, Wi-Fi, and Filesystem drivers inside UEFI — from pure libc-less C or `#![no_std]` Rust — with **no PXE ROM, no vendor SNP/Wi-Fi protocols, no libc, and no GNU-EFI**.

```text
  Pure-C Examples (lwIP 2.2.1)   |   Thin #![no_std] Rust Wrapper (smoltcp 0.14)
               \                 |                 /
                v                v                v
        Pure Libc-less C UEFI Host (host-c/) — Single Source of Truth
          |-- Native UEFI EFI_SIMPLE_NETWORK_PROTOCOL (zero .udrv needed)
          +-- abi/uefi_drivers_abi.h (SysV AMD64 ABI) -> Linux .udrv modules
```

See [ARCHITECTURE.md](ARCHITECTURE.md) for LP64↔LLP64 bridging, cooperative fibers, and `mac80211`/WPA2-PSK internals.

## Drivers (Native UEFI SNP + 42 Unmodified Linux 6.18.39 Modules)

- **Native UEFI SNP (`EFI_SIMPLE_NETWORK_PROTOCOL`)** — built into `host-c/` & `uefi-drivers` (`udrv_net_open_snp` / `DdeNetDevice::open_native_snp`); examples auto-fallback to firmware SNP (e.g. OVMF `VirtioNetDxe`, vendor PXE/UNDI) when no `.udrv` is present.
- **Live QEMU-verified `.udrv` (15)** — tested end-to-end with **both** C and Rust:
  - **Ethernet (8)**: `virtio_net`, `vmxnet3`, `e1000e`, `e1000`, `igb`, `8139cp`, `pcnet32`, `ne2k_pci` (DHCPv4, DNS, 3/3 ICMP ping, SHA-256 HTTP with `snp_handles=0`)
  - **Wi-Fi (1)**: `sim80211` (active scan, Open Auth/Assoc, WPA2-PSK 4-way handshake, AES-CCMP-128 encrypted DHCP/DNS/ICMP/HTTP)
  - **Filesystems (6, read-only)**: `exfat`, `squashfs` (zlib), `ntfs3` (LZNT/LZX/XPRESS), `ext4` (ext2/3/4), `btrfs` (zlib/lzo/zstd), `xfs` — mounted over UEFI `EFI_BLOCK_IO_PROTOCOL` / `EFI_DISK_IO_PROTOCOL` and exposed via both `udrv_fs_*` / `DdeFs` and optional `EFI_SIMPLE_FILE_SYSTEM_PROTOCOL` (`udrv_fs_install_sfs`)!
- **Hardware-verified load + `-ENODEV` in QEMU OVMF (27)**:
  - **Ethernet (6)**: `r8169`, `igc`, `forcedeth`, `sky2`, `alx`, `atl1c`
  - **Wi-Fi (21)**: `iwlwifi` (`+iwlmvm`), MediaTek `mt76` (`mt7921e`, `mt7925e`, `mt7915e`, `mt7615e`, `mt7603e`, `mt76x2e`, `mt76x0e`), Atheros (`ath9k`, `ath10k_pci`), Realtek `rtw88` (`8822ce`, `8821ce`, `8822be`, `8723de`, `8814ae`), Realtek `rtw89` (`8852be`, `8852ae`, `8852ce`, `8851be`, `8852bte`, `8922ae`)

Full manifest & PCI IDs: [`sdk/drivers.json`](sdk/drivers.json).

## QEMU OVMF KVM Benchmarks

Measured head-to-head against OVMF's own native firmware `VirtioNetDxe` (`EFI_SIMPLE_NETWORK_PROTOCOL`) over `-netdev socket` (16,384 × 1500 B = 24.6 MB bulk TX/RX, 1,000 × 64 B L2 RTT, zero SLIRP overhead; reproduce via `cmake --build build --target bench`):

| Target | Init | RTT p50 | RTT p99 | TX (MB/s) | RX (MB/s) | RX Gbps | vs OVMF SNP (TX / RX) |
|---|---:|---:|---:|---:|---:|---:|---:|
| OVMF native `VirtioNetDxe` (SNP) | 1 ms | 32 µs | 45 µs | 48.8 | 283.8 | 2.27 | 1.00× / 1.00× |
| Linux `virtio_net.udrv` (`virtio-net-pci`) | 10 ms | 42 µs | 69 µs | 173.1 | 269.3 | 2.15 | **3.55×** / **0.95×** |
| Linux `vmxnet3.udrv` (`vmxnet3`) | 11 ms | 49 µs | 58 µs | 63.0 | 303.2 | 2.43 | **1.29×** / **1.07×** |
| Linux `e1000e.udrv` (`e1000e`) | 257 ms | 52 µs | 70 µs | 57.9 | 243.3 | 1.95 | **1.19×** / **0.86×** |
| Linux `igb.udrv` (`igb`) | 1072 ms | 67 µs | 83 µs | 62.8 | 220.9 | 1.77 | **1.29×** / **0.78×** |
| Linux `e1000.udrv` (`e1000`) | 833 ms | 54 µs | 74 µs | 61.7 | 209.2 | 1.67 | **1.26×** / **0.74×** |
| Linux `8139cp.udrv` (`rtl8139`) | 10 ms | 74 µs | 84 µs | 63.6 | 206.4 | 1.65 | **1.30×** / **0.73×** |
| Linux `pcnet32.udrv` (`pcnet`) | 7 ms | 171 µs | 245 µs | 39.9 | 148.9 | 1.19 | **0.82×** / **0.52×** |

`virtio_net.udrv` reaches **95% of native OVMF firmware RX speed (2.15 Gbps)**, **3.55× faster TX** (multi-descriptor ring vs. synchronous SNP TX), and is within **10 µs** of native L2 RTT; `vmxnet3.udrv` reaches **2.43 Gbps (1.07× OVMF SNP)**.

## Quick Start

Every component in [`CMakeLists.txt`](CMakeLists.txt) is optional — build only what you have installed:

```bash
# Minimal offline C-only build (libuefi_drivers_host.a + WPA2 unit tests, no Linux src / lwIP / Rust)
cmake -S . -B build -DUEFI_DRIVERS_BUILD_C_EXAMPLES=OFF -DUEFI_DRIVERS_BUILD_RUST=OFF
cmake --build build -j"$(nproc)" && ctest --test-dir build --output-on-failure

# Full build (36 Linux drivers + pure-C lwIP examples + thin Rust smoltcp examples if cargo+clang exist)
cmake -S . -B build -DUEFI_DRIVERS_LINUX_SRC=/path/to/linux-6.18.39
cmake --build build -j"$(nproc)"

# Run symmetric QEMU OVMF tests (C lwIP + Rust smoltcp) & wire-speed benchmarks
ctest --test-dir build -j4 --output-on-failure
cmake --build build --target bench
```

Elastic CMake options:
- `-DUEFI_DRIVERS_DRIVERS=all|qemu|ethernet|wifi|filesystem|e1000,ext4` — select drivers (and matching CTest targets).
- `-DUEFI_DRIVERS_BUILD_RUST=AUTO|ON|OFF` — auto-detects `cargo` + COFF compiler (`-DUEFI_DRIVERS_COFF_CC=clang`).
- `-DUEFI_DRIVERS_BUILD_LWIP_EXAMPLES=OFF` or `-DLWIP_SRC=/path/to/lwip-2.2.1` — skip or pin lwIP offline.
- `ctest -L c-lwip` / `-L rust-smoltcp` / `-L live` / `-L wifi` — run filtered test subsets.

## Embedding

**Pure C (`host-c/include/uefi_drivers.h`, zero libc / zero lwIP dep):**
```c
struct udrv_net *net = udrv_net_open(bs, udrv_buf, udrv_len, devs, n, NULL, NULL);
if (!net) net = udrv_net_open_snp(bs, img, 0); /* fallback to firmware UEFI SNP */
/* Exchange raw Ethernet frames via udrv_net_send_raw() / udrv_net_recv_raw(). */

struct udrv_fs *fs = udrv_fs_open_auto(bs, fs_udrv, fs_len, bdevs, nb, DDE_FS_MOUNT_RDONLY, NULL, NULL, NULL);
EFI_HANDLE sfs_handle = NULL;
udrv_fs_install_sfs(fs, &sfs_handle); /* also expose via standard UEFI EFI_SIMPLE_FILE_SYSTEM_PROTOCOL */
```

**Rust (`crates/uefi-drivers`, thin `#![no_std]` FFI wrapper over `host-c/`):**
```rust
use uefi_drivers::{DdeFs, DdeNetDevice, discover_block_devices, find_pci_devices};
let mut dev = DdeNetDevice::load_and_probe(&udrv_bytes, &pci, None)
    .or_else(|_| DdeNetDevice::open_native_snp(0))?;
// Plug `dev` directly into `smoltcp::iface::Interface`, or mount a Linux filesystem:
let (mut fs, _) = DdeFs::open_auto(&ext4_udrv, &discover_block_devices(), None)?;
let sfs_handle = fs.install_sfs(None)?;
```

## Licensing

This repository (`abi/`, `host-c/`, `crates/uefi-drivers/`, `sdk/`, `examples/`, `scripts/`, `benchmarks/`, `tests/`) is dual-licensed under **MIT OR Apache-2.0**. Pure-C network examples optionally fetch **lwIP 2.2.1** (BSD-3-Clause); compiled `.udrv` modules link user-supplied upstream Linux drivers under their respective licenses (GPL-2.0 / ISC / Dual BSD-GPL). See [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).
