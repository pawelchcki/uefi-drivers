# Convenience wrapper over CMake + CTest (every option is overridable).
#
# Examples:
#   make                                           # Build pure-C host + WPA2 tests (+ Rust if clang+cargo found)
#   make LINUX_SRC=/path/to/linux-6.18.39          # Also build all 36 Linux .udrv modules
#   make test LINUX_SRC=/path/to/linux-6.18.39     # Run full symmetric CTest suite in QEMU OVMF
#   make bench LINUX_SRC=/path/to/linux-6.18.39    # Run QEMU OVMF wire-speed & latency benchmarks
#   make DRIVERS=qemu BUILD_RUST=OFF LINUX_SRC=... # Fast pure-C QEMU subset build

BUILD_DIR  ?= build
CMAKE      ?= cmake
CTEST      ?= ctest
LINUX_SRC  ?=
DRIVERS    ?= all
BUILD_RUST ?= AUTO
COFF_CC    ?=
LWIP_SRC   ?=
ACCEL      ?=

CMAKE_ARGS := \
	-DUEFI_DRIVERS_DRIVERS=$(DRIVERS) \
	-DUEFI_DRIVERS_BUILD_RUST=$(BUILD_RUST) \
	$(if $(LINUX_SRC),-DUEFI_DRIVERS_LINUX_SRC=$(LINUX_SRC),) \
	$(if $(COFF_CC),-DUEFI_DRIVERS_COFF_CC=$(COFF_CC),) \
	$(if $(LWIP_SRC),-DLWIP_SRC=$(LWIP_SRC),) \
	$(if $(ACCEL),-DUEFI_DRIVERS_QEMU_ACCEL=$(ACCEL),)

.PHONY: all configure build test test-wpa2 bench clean

all: build

configure:
	$(CMAKE) -S . -B $(BUILD_DIR) $(CMAKE_ARGS)

build: configure
	$(CMAKE) --build $(BUILD_DIR) -j$$(nproc)

test: build
	$(CTEST) --test-dir $(BUILD_DIR) -j4 --output-on-failure

test-wpa2:
	$(MAKE) -C sdk test-wpa2

bench: build
	$(CMAKE) --build $(BUILD_DIR) --target bench

clean:
	rm -rf $(BUILD_DIR)
	$(MAKE) -C sdk clean
