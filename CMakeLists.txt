# SPDX-License-Identifier: MIT OR Apache-2.0
cmake_minimum_required(VERSION 3.20)
project(uefi_drivers LANGUAGES C ASM)

include(CTest)

# ---------------------------------------------------------------------------
# Configuration options
# ---------------------------------------------------------------------------
set(_default_linux_src "")
if(DEFINED ENV{LINUX_SRC} AND NOT "$ENV{LINUX_SRC}" STREQUAL "")
    set(_default_linux_src "$ENV{LINUX_SRC}")
endif()

set(UEFI_DRIVERS_LINUX_SRC "${_default_linux_src}" CACHE PATH
    "Path to upstream Linux 6.18.x source tree for building .udrv modules")
set(UEFI_DRIVERS_DRIVERS "all" CACHE STRING
    "Drivers to build via scripts/build_drivers.py ('all' or comma-separated names)")
option(UEFI_DRIVERS_BUILD_C_HOST "Build pure libc-less C UEFI host library and lwIP examples" ON)
option(UEFI_DRIVERS_BUILD_RUST "Build thin no_std Rust FFI wrapper and smoltcp UEFI examples" ON)
set(UEFI_DRIVERS_COFF_CC "" CACHE FILEPATH
    "Optional COFF-capable C compiler (clang or x86_64-w64-mingw32-gcc) passed to Rust build.rs")
set(UEFI_DRIVERS_QEMU_ACCEL "" CACHE STRING
    "Optional QEMU accelerator override ('kvm' or 'tcg'; auto-detected if empty)")

# ---------------------------------------------------------------------------
# 1. Freestanding Linux Driver SDK & WPA2 unit tests
# ---------------------------------------------------------------------------
add_subdirectory(sdk)

# ---------------------------------------------------------------------------
# 2. Pure libc-less C UEFI host library + upstream lwIP 2.2.1 examples
# ---------------------------------------------------------------------------
if(UEFI_DRIVERS_BUILD_C_HOST)
    add_subdirectory(host-c)
    set(C_NET_DEMO_EFI "${CMAKE_BINARY_DIR}/host-c/c-net-demo.efi")
    set(C_WIFI_DEMO_EFI "${CMAKE_BINARY_DIR}/host-c/c-wifi-wpa2-demo.efi")
    set(C_LOAD_DEMO_EFI "${CMAKE_BINARY_DIR}/host-c/c-driver-load-demo.efi")
endif()

# ---------------------------------------------------------------------------
# 3. Thin #![no_std] Rust FFI wrapper around host-c + smoltcp UEFI examples
# ---------------------------------------------------------------------------
if(UEFI_DRIVERS_BUILD_RUST)
    find_program(CARGO_EXECUTABLE NAMES cargo REQUIRED)
    set(RUST_TARGET_DIR "${CMAKE_BINARY_DIR}/rust-target")
    set(RUST_RELEASE_DIR "${RUST_TARGET_DIR}/x86_64-unknown-uefi/release")
    set(RUST_NET_DEMO_EFI "${RUST_RELEASE_DIR}/e1000-demo.efi")
    set(RUST_WIFI_DEMO_EFI "${RUST_RELEASE_DIR}/wifi-wpa2-demo.efi")
    set(RUST_LOAD_DEMO_EFI "${RUST_RELEASE_DIR}/mt7921e-load-demo.efi")

    set(_cargo_env
        "CARGO_TARGET_DIR=${RUST_TARGET_DIR}"
    )
    if(UEFI_DRIVERS_COFF_CC)
        list(APPEND _cargo_env "CC_x86_64_unknown_uefi=${UEFI_DRIVERS_COFF_CC}")
    endif()

    add_custom_target(rust_uefi_examples ALL
        COMMAND "${CMAKE_COMMAND}" -E env ${_cargo_env}
            "${CARGO_EXECUTABLE}" build --release --target x86_64-unknown-uefi --workspace
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
        COMMENT "Building thin Rust FFI wrapper and smoltcp UEFI examples"
        VERBATIM
    )
endif()

# ---------------------------------------------------------------------------
# 4. Symmetric QEMU OVMF CTest suite (C lwIP + Rust smoltcp tested equally)
# ---------------------------------------------------------------------------
find_package(Python3 COMPONENTS Interpreter)
find_program(QEMU_EXECUTABLE NAMES qemu-system-x86_64)

if(BUILD_TESTING AND Python3_FOUND AND QEMU_EXECUTABLE AND UEFI_DRIVERS_LINUX_SRC AND EXISTS "${UEFI_DRIVERS_LINUX_SRC}/drivers/net")
    set(_qemu_env)
    if(UEFI_DRIVERS_QEMU_ACCEL)
        list(APPEND _qemu_env "QEMU_ACCEL=${UEFI_DRIVERS_QEMU_ACCEL}")
    endif()

    macro(udrv_add_qemu_test TEST_NAME LABELS)
        add_test(NAME "${TEST_NAME}" COMMAND ${ARGN})
        set_tests_properties("${TEST_NAME}" PROPERTIES
            LABELS "${LABELS}"
            TIMEOUT 180
        )
        if(_qemu_env)
            set_tests_properties("${TEST_NAME}" PROPERTIES ENVIRONMENT "${_qemu_env}")
        endif()
    endmacro()

    # 8 live QEMU-emulated PCI Ethernet drivers (DHCP + DNS + 3/3 ICMP + 64 KiB SHA-256 HTTP)
    set(LIVE_ETH_SPECS
        "e1000:e1000"
        "e1000e:e1000e"
        "igb:igb"
        "8139cp:rtl8139"
        "pcnet32:pcnet"
        "ne2k_pci:ne2k_pci"
        "vmxnet3:vmxnet3"
        "virtio_net:virtio-net-pci"
    )

    foreach(_spec IN LISTS LIVE_ETH_SPECS)
        string(REPLACE ":" ";" _parts "${_spec}")
        list(GET _parts 0 _drv)
        list(GET _parts 1 _dev)
        set(_udrv "${UEFI_DRIVERS_UDRV_DIR}/${_drv}.udrv")

        if(UEFI_DRIVERS_BUILD_C_HOST)
            udrv_add_qemu_test("qemu_c_eth_${_drv}" "qemu;c-lwip;eth;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${C_NET_DEMO_EFI}" --udrv "${_udrv}" --device "${_dev}")
        endif()
        if(UEFI_DRIVERS_BUILD_RUST)
            udrv_add_qemu_test("qemu_rust_eth_${_drv}" "qemu;rust-smoltcp;eth;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${RUST_NET_DEMO_EFI}" --udrv "${_udrv}" --device "${_dev}")
        endif()
    endforeach()

    # Live QEMU WPA2-PSK 802.11i AES-CCMP Wi-Fi lab (Scan + 4-Way + DHCP + DNS + 3/3 ICMP + 32 KiB HTTP)
    if(UEFI_DRIVERS_BUILD_C_HOST)
        udrv_add_qemu_test("qemu_c_wifi_wpa2" "qemu;c-lwip;wifi;live"
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_wpa2.py"
            "${C_WIFI_DEMO_EFI}" "${UEFI_DRIVERS_UDRV_DIR}/sim80211.udrv")
    endif()
    if(UEFI_DRIVERS_BUILD_RUST)
        udrv_add_qemu_test("qemu_rust_wifi_wpa2" "qemu;rust-smoltcp;wifi;live"
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_wpa2.py"
            "${RUST_WIFI_DEMO_EFI}" "${UEFI_DRIVERS_UDRV_DIR}/sim80211.udrv")
    endif()

    # 6 hardware-only PCI Ethernet drivers (ELF load + drivers>=1 + is_wifi=0 + -ENODEV)
    set(HW_ETH_DRIVERS r8169 igc forcedeth sky2 alx atl1c)
    foreach(_drv IN LISTS HW_ETH_DRIVERS)
        set(_udrv "${UEFI_DRIVERS_UDRV_DIR}/${_drv}.udrv")
        if(UEFI_DRIVERS_BUILD_C_HOST)
            udrv_add_qemu_test("qemu_c_eth_load_${_drv}" "qemu;c-lwip;eth;load"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${C_NET_DEMO_EFI}" --udrv "${_udrv}" --load-only)
        endif()
        if(UEFI_DRIVERS_BUILD_RUST)
            udrv_add_qemu_test("qemu_rust_eth_load_${_drv}" "qemu;rust-smoltcp;eth;load"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${RUST_NET_DEMO_EFI}" --udrv "${_udrv}" --load-only)
        endif()
    endforeach()

    # All 21 real PCI Wi-Fi drivers (ELF load + drivers>=1 + is_wifi=1 + -ENODEV)
    if(UEFI_DRIVERS_BUILD_C_HOST)
        udrv_add_qemu_test("qemu_c_wifi_load_all21" "qemu;c-lwip;wifi;load"
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_load.py"
            "${C_LOAD_DEMO_EFI}"
            --manifest "${CMAKE_SOURCE_DIR}/sdk/drivers.json"
            --build-dir "${UEFI_DRIVERS_UDRV_DIR}"
            --jobs 4)
        set_tests_properties(qemu_c_wifi_load_all21 PROPERTIES TIMEOUT 300)
    endif()
    if(UEFI_DRIVERS_BUILD_RUST)
        udrv_add_qemu_test("qemu_rust_wifi_load_all21" "qemu;rust-smoltcp;wifi;load"
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_load.py"
            "${RUST_LOAD_DEMO_EFI}"
            --manifest "${CMAKE_SOURCE_DIR}/sdk/drivers.json"
            --build-dir "${UEFI_DRIVERS_UDRV_DIR}"
            --jobs 4)
        set_tests_properties(qemu_rust_wifi_load_all21 PROPERTIES TIMEOUT 300)
    endif()
endif()
