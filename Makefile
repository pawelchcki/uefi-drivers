# Top-level Makefile for uefi-drivers
#
# Quick targets:
#   make test-wpa2                                 # C WPA2/AES-CCMP vector tests (no Linux src needed)
#   make drivers LINUX_SRC=/path/to/linux-6.18.x   # Build e1000, sim80211, mt7921e .udrv modules
#   make uefi-examples                             # Build Rust #![no_std] UEFI demo EFI binaries
#   make test-qemu LINUX_SRC=/path/to/linux-6.18.x # End-to-end QEMU OVMF tests (e1000, WPA2 Wi-Fi, mt7921e)

LINUX_SRC ?=
ACCEL     ?= kvm

.PHONY: all drivers drivers-all uefi-examples test-wpa2 test-qemu test-wifi-load clean

all: test-wpa2 uefi-examples

drivers:
	$(MAKE) -C sdk LINUX_SRC="$(LINUX_SRC)" all

drivers-all:
	python3 scripts/build_drivers.py --linux-src "$(LINUX_SRC)" --out sdk/build --all

test-wpa2:
	$(MAKE) -C sdk test-wpa2

uefi-examples:
	cargo build --release --target x86_64-unknown-uefi --workspace

test-wifi-load: drivers-all uefi-examples
	QEMU_ACCEL=$(ACCEL) python3 tests/qemu/test_wifi_load.py \
		target/x86_64-unknown-uefi/release/mt7921e-load-demo.efi \
		--manifest sdk/drivers.json \
		--build-dir sdk/build

test-qemu: drivers uefi-examples
	QEMU_ACCEL=$(ACCEL) python3 tests/qemu/test_mt7921e_load.py \
		target/x86_64-unknown-uefi/release/mt7921e-load-demo.efi \
		sdk/build/mt7921e.udrv
	QEMU_ACCEL=$(ACCEL) python3 tests/qemu/test_e1000.py \
		target/x86_64-unknown-uefi/release/e1000-demo.efi \
		sdk/build/e1000.udrv
	QEMU_ACCEL=$(ACCEL) python3 tests/qemu/test_wifi_wpa2.py \
		target/x86_64-unknown-uefi/release/wifi-wpa2-demo.efi \
		sdk/build/sim80211.udrv

clean:
	$(MAKE) -C sdk clean
	cargo clean
