# Architecture

## 1. Solving the UEFI LLP64 vs. Linux LP64 ABI Mismatch

UEFI `x86_64` binaries use the Microsoft PE/COFF **LLP64** ABI (`sizeof(long) == 4`, `ms_abi` calling convention), whereas Linux kernel drivers assume **LP64** (`sizeof(long) == 8`, System V AMD64 calling convention, `BITS_PER_LONG == 64`).

Instead of patching thousands of lines of upstream Linux drivers to survive LLP64:

1. Each Linux driver + `sdk/` compatibility layer is compiled with GCC or Clang targeting freestanding `x86_64` Linux **LP64** (`-ffreestanding -fPIC -fno-plt -fvisibility=hidden -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -nostdlib -Wl,-shared -Wl,-Bsymbolic -Wl,--no-undefined -Wl,-e,dde_module_entry`).
2. Because every symbol is hidden and bound symbolically (`-Bsymbolic`), the resulting ELF64 `ET_DYN` binary (`.udrv`) has **zero GOT/PLT/external relocations** — only `R_X86_64_RELATIVE` entries.
3. The pure-C UEFI host (`host-c/`) loads the `.udrv` into `EfiLoaderCode` pages, applies `R_X86_64_RELATIVE` relocations (`*(u64*)(base + r_offset) = load_bias + r_addend`), and calls `dde_module_entry` and every `dde_driver_api` callback via `UDRV_SYSV_ABI` (`__attribute__((sysv_abi))`).

This clean binary boundary decouples **licensing** (the UEFI host and C SDK are MIT/Apache-2.0, while compiled `.udrv` modules are loaded dynamically at runtime) and **language** (pure-C firmware apps and Rust crates share the exact same C host implementation and `.udrv` binaries).

## 2. Pure Libc-less C UEFI Host (`host-c/`) as Single Source of Truth

`host-c/` is a zero-libc, zero-GNU-EFI C11 library implementing the entire UEFI host side:

- **`src/crt0_efi_x86_64.S` + `src/reloc_efi_x86_64.c` + `src/efi_x86_64.lds`**: Minimal PE32+ EFI stub and self-relocator enabling plain Linux `gcc` + `ld` + `objcopy --target=efi-app-x86_64` to produce bootable `.efi` binaries without GNU-EFI or EDK2.
- **`src/elf.c`**: Strict ELF64 `ET_DYN` loader enforcing 100% pure `R_X86_64_RELATIVE` relocations and allocating `EfiLoaderCode` pages.
- **`src/pci.c`**: `EFI_PCI_IO_PROTOCOL` enumeration, Type-0 BAR0..5 sizing (32-bit/64-bit MMIO and PIO), bus mastering enablement, and `DisconnectController` helper for reclaiming NICs from firmware SNP drivers (e.g. OVMF's `VirtioNetDxe`).
- **`src/host.c`**: Implements `struct dde_host_ops` (`<4 GiB` DMA-safe `AllocateMaxAddress` pages, 64B-aligned pool allocations, calibrated `rdtsc` clock, 256-slot RX ring, `request_firmware()` bridge) and exposes the clean `udrv_module_*` / `udrv_net_*` C API.

### Dual-Target Compilation (Linux ELF→PE32+ & COFF for Rust)

Because `host-c/include/uefi_min.h` annotates every UEFI Boot/Runtime Service call with `EFIAPI` (`__attribute__((ms_abi))`) and `abi/uefi_drivers_abi.h` annotates every `.udrv` boundary call with `UDRV_SYSV_ABI` (`__attribute__((sysv_abi))`), `host-c/src/{elf,pci,host}.c` compile cleanly under **both**:

1. **Linux GCC** (SysV default) -> `libuefi_drivers_host.a` -> pure-C `.efi` apps (e.g. `c-net-demo.efi` with upstream **lwIP 2.2.1**).
2. **Clang `--target=x86_64-unknown-windows-msvc` / MinGW** (MS x64 default) -> COFF `.obj` archive linked directly by **`crates/uefi-drivers/build.rs`** into the thin `#![no_std]` Rust wrapper and `smoltcp` examples!

## 3. Cooperative Single-Core Kernel Emulation (`sdk/`)

UEFI Boot Services execute on a single core without preemptive kernel threads or arbitrary hardware IRQ delivery. `sdk/src/dde_core.c` and `sdk/src/dde_fiber.S` bridge Linux's driver concurrency model cooperatively:

- **Polled IRQs, Tasklets & NAPI**: `dde_poll_impl()` fires expired `timer_list` callbacks, flushes `work_struct` queues, polls registered `request_irq` handlers, runs scheduled `tasklet_struct` callbacks (used by `mt792x_irq_tasklet`), polls enabled `napi_struct` instances, and steps runnable cooperative `kthread`s.
- **Cooperative `wait_event_timeout` / `completion`**: Waiting loops call `dde_core_poll_once()` + `udelay(200)` so MCU command responses (e.g. `mt76`/`rtw88`/`rtw89`/`iwlwifi` firmware mailbox commands) arrive synchronously.
- **Stackful Cooperative `kthread`s**: `sdk/src/dde_fiber.S` implements a 36-line SysV AMD64 callee-saved context switch (`dde_fiber_switch`) backing `kthread_run`, `wake_up_process`, `kthread_park`, `kthread_stop`, and `schedule`.
- **MMIO + PIO + VirtIO + Scatterlist**: PIO-tagged `pci_iomap`/`ioport_map` routes `ioread*`/`iowrite*` to x86 `in`/`out` for legacy PCI NICs (`8139cp`, `pcnet32`, `ne2k_pci`), while `dde_virtio_bus.c` + real `page_link` `scatterlist` support unmodified upstream `virtio_pci` + `virtio_ring` + `virtio_net`.
- **Multi-initcall Linker Section**: `module_init()` places entries into a custom `dde_initcalls` section so composite drivers (`iwlwifi` + `iwlmvm`, `mt7915e`) initialize all sub-drivers in order.

## 4. Compact `mac80211` STA MLME & WPA2-PSK / AES-CCMP

- `sdk/src/dde_wpa2.c` implements freestanding FIPS 180-4 SHA-1, HMAC-SHA1, PBKDF2-HMAC-SHA1 (4096 rounds), IEEE 802.11i PRF-384, FIPS 197 AES-128, RFC 3394 AES Key Wrap/Unwrap, and IEEE 802.11i AES-CCMP-128 encrypt/decrypt (verified against standard test vectors in `sdk/tests/dde_wpa2_test.c`).
- `sdk/src/dde_mac80211.c` implements the `ieee80211_alloc_hw` / `ieee80211_register_hw` / `ieee80211_rx_napi` / `ieee80211_rx_list` driver boundary, active multi-channel scanning, Open Authentication, Association with RSN IE, `sta_add` & modern `sta_state` lifecycle hooks, WPA2-PSK 4-way handshake (M1→M2→M3+GTK unwrap→M4), `set_key` with automatic software CCMP fallback, and 802.11 Data+LLC/SNAP ↔ 802.3 Ethernet framing.
