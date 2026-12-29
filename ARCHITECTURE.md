# Architecture

## 1. Solving the UEFI LLP64 vs. Linux LP64 ABI Mismatch

UEFI `x86_64` binaries use the Microsoft PE/COFF **LLP64** ABI (`sizeof(long) == 4`, `ms_abi` calling convention), whereas Linux kernel drivers assume **LP64** (`sizeof(long) == 8`, System V AMD64 calling convention, `BITS_PER_LONG == 64`).

Instead of patching thousands of lines of upstream Linux drivers to survive LLP64:

1. Each Linux driver + `sdk/` compatibility layer is compiled with GCC or Clang targeting freestanding `x86_64` Linux **LP64** (`-ffreestanding -fPIC -fno-plt -fvisibility=hidden -mno-red-zone -mno-mmx -mno-sse -mno-sse2 -nostdlib -Wl,-shared -Wl,-Bsymbolic -Wl,--no-undefined -Wl,-e,dde_module_entry`).
2. Because every symbol is hidden and bound symbolically (`-Bsymbolic`), the resulting ELF64 `ET_DYN` binary (`.udrv`) has **zero GOT/PLT/external relocations** — only `R_X86_64_RELATIVE` entries.
3. The UEFI host (`crates/uefi-drivers`, or a future pure-C UEFI host) loads the `.udrv` from the ESP into `EFI_LOADER_CODE` pages, applies `R_X86_64_RELATIVE` relocations (`*(u64*)(base + r_offset) = load_bias + r_addend`), and calls `dde_module_entry` using the **System V AMD64** calling convention (`extern "sysv64"` in Rust, `__attribute__((sysv_abi))` in C).

This clean binary boundary also decouples **licensing** (the UEFI host and C SDK are MIT/Apache-2.0, while compiled `.udrv` modules are loaded dynamically at runtime) and **language** (any UEFI host implementing `abi/uefi_drivers_abi.h` can load the exact same `.udrv` files).

## 2. Cooperative Single-Core Kernel Emulation

UEFI Boot Services execute on a single core without preemptive kernel threads or arbitrary hardware IRQ delivery. `sdk/src/dde_core.c` and `sdk/src/dde_fiber.S` bridge Linux's driver concurrency model cooperatively:

- **Polled IRQs, Tasklets & NAPI**: `dde_poll_impl()` fires expired `timer_list` callbacks, flushes `work_struct` queues, polls registered `request_irq` handlers, runs scheduled `tasklet_struct` callbacks (used by `mt792x_irq_tasklet`), polls enabled `napi_struct` instances, and steps runnable cooperative `kthread`s.
- **Cooperative `wait_event_timeout` / `completion`**: Rather than spinning blindly, waiting loops call `dde_core_poll_once()` + `udelay(200)` so MCU command responses (e.g. `mt76` firmware download & mailbox commands) arrive synchronously.
- **Stackful Cooperative `kthread`s**: `sdk/src/dde_fiber.S` implements a 36-line SysV AMD64 callee-saved context switch (`dde_fiber_switch`) backing `kthread_run`, `wake_up_process`, `kthread_park`, `kthread_stop`, and `schedule` (required by `mt76_worker`).
- **32-bit DMA Safety**: UEFI `x86_64` is identity-mapped (`virt == phys`), and `host_alloc_pages` prefers `AllocateType::MaxAddress(0xffff_ffff)` so 32-bit DMA hardware (such as MediaTek MT7922) always receives `<4 GiB` physical addresses.
- **Firmware Loading**: Linux `request_firmware()` invokes `DdeHostOps::read_firmware`, allowing the UEFI host to read firmware blobs straight from the EFI System Partition (`\EFI\...\firmware\...`).

## 3. Compact `mac80211` STA MLME & WPA2-PSK / AES-CCMP

- `sdk/src/dde_wpa2.c` implements freestanding FIPS 180-4 SHA-1, HMAC-SHA1, PBKDF2-HMAC-SHA1 (4096 rounds), IEEE 802.11i PRF-384, FIPS 197 AES-128, RFC 3394 AES Key Wrap/Unwrap, and IEEE 802.11i AES-CCMP-128 encrypt/decrypt (verified against standard test vectors in `sdk/tests/dde_wpa2_test.c`).
- `sdk/src/dde_mac80211.c` implements the `ieee80211_alloc_hw` / `ieee80211_register_hw` / `ieee80211_rx_napi` / `ieee80211_rx_list` driver boundary, active multi-channel scanning, Open Authentication, Association with RSN IE, `sta_add` & modern `sta_state` lifecycle hooks, WPA2-PSK 4-way handshake (M1→M2→M3+GTK unwrap→M4), `set_key` with automatic software CCMP fallback, and 802.11 Data+LLC/SNAP ↔ 802.3 Ethernet framing.

## 4. Path to a Pure-C UEFI Host

Because `abi/uefi_drivers_abi.h` is already plain C11 and the entire driver SDK (`sdk/`) is already pure C + 36 lines of gas assembly, replacing or supplementing `crates/uefi-drivers` with a pure-C UEFI host (`host-c/`) only requires porting the ~1,200 lines in `crates/uefi-drivers/src/`:

1. `elf.c` (~250 LOC): ELF64 `ET_DYN` `R_X86_64_RELATIVE` loader calling `BS->AllocatePages(AllocateAnyPages, EfiLoaderCode, ...)`.
2. `pci.c` (~250 LOC): `EFI_PCI_IO_PROTOCOL` enumeration & BAR probing.
3. `host.c` (~350 LOC): `__attribute__((sysv_abi))` implementations of `struct dde_host_ops`.

All `.udrv` modules remain 100% binary-compatible across both Rust and pure-C UEFI hosts.
