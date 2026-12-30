# SPDX-License-Identifier: MIT OR Apache-2.0
cmake_minimum_required(VERSION 3.20)
project(uefi_drivers LANGUAGES C ASM)

include(CTest)

# ---------------------------------------------------------------------------
# Elastic build configuration (every component gracefully optional)
# ---------------------------------------------------------------------------
set(_default_linux_src "")
if(DEFINED ENV{LINUX_SRC} AND NOT "$ENV{LINUX_SRC}" STREQUAL "")
    set(_default_linux_src "$ENV{LINUX_SRC}")
endif()

set(UEFI_DRIVERS_LINUX_SRC "${_default_linux_src}" CACHE PATH
    "Path to upstream Linux 6.18.x source tree for building .udrv modules (optional)")
set(UEFI_DRIVERS_DRIVERS "all" CACHE STRING
    "Drivers to build: 'all', 'qemu', 'ethernet', 'wifi', 'filesystem', or comma-separated names")
option(UEFI_DRIVERS_BUILD_C_HOST "Build pure libc-less C UEFI host library (host-c/)" ON)
option(UEFI_DRIVERS_BUILD_C_EXAMPLES "Build pure-C UEFI example apps" ON)
option(UEFI_DRIVERS_BUILD_LWIP_EXAMPLES "Build lwIP 2.2.1 pure-C UEFI network examples" ON)
option(UEFI_DRIVERS_BUILD_BENCHMARKS "Build QEMU L2/SNP/TCP benchmark tools" ON)
set(UEFI_DRIVERS_BUILD_RUST "AUTO" CACHE STRING
    "Build thin no_std Rust FFI wrapper & smoltcp examples: AUTO, ON, or OFF")
set_property(CACHE UEFI_DRIVERS_BUILD_RUST PROPERTY STRINGS AUTO ON OFF)
set(UEFI_DRIVERS_COFF_CC "" CACHE STRING
    "Optional COFF C compiler name or path (clang or x86_64-w64-mingw32-gcc) for Rust build.rs")
set(UEFI_DRIVERS_QEMU_ACCEL "" CACHE STRING
    "Optional QEMU accelerator override ('kvm' or 'tcg'; auto-detected if empty)")

# Helper: check whether a given driver name is included in UEFI_DRIVERS_DRIVERS
function(udrv_driver_enabled DRV_NAME CAT_NAME IS_QEMU OUT_VAR)
    set(_sel "${UEFI_DRIVERS_DRIVERS}")
    if(_sel STREQUAL "all")
        set(${OUT_VAR} TRUE PARENT_SCOPE)
    elseif(_sel STREQUAL "qemu")
        if(IS_QEMU)
            set(${OUT_VAR} TRUE PARENT_SCOPE)
        else()
            set(${OUT_VAR} FALSE PARENT_SCOPE)
        endif()
    elseif(_sel STREQUAL "ethernet" OR _sel STREQUAL "wifi" OR _sel STREQUAL "filesystem")
        if(_sel STREQUAL "${CAT_NAME}")
            set(${OUT_VAR} TRUE PARENT_SCOPE)
        else()
            set(${OUT_VAR} FALSE PARENT_SCOPE)
        endif()
    else()
        string(REPLACE "," ";" _list "${_sel}")
        list(FIND _list "${DRV_NAME}" _idx)
        if(_idx GREATER_EQUAL 0)
            set(${OUT_VAR} TRUE PARENT_SCOPE)
        else()
            set(${OUT_VAR} FALSE PARENT_SCOPE)
        endif()
    endif()
endfunction()

# ---------------------------------------------------------------------------
# 1. Freestanding Linux Driver SDK & WPA2 unit tests
# ---------------------------------------------------------------------------
add_subdirectory(sdk)

# ---------------------------------------------------------------------------
# 2. Pure libc-less C UEFI host library + optional lwIP examples + c-bench.efi
# ---------------------------------------------------------------------------
if(UEFI_DRIVERS_BUILD_C_HOST)
    add_subdirectory(host-c)
    set(C_NET_DEMO_EFI "${CMAKE_BINARY_DIR}/host-c/c-net-demo.efi")
    set(C_WIFI_DEMO_EFI "${CMAKE_BINARY_DIR}/host-c/c-wifi-wpa2-demo.efi")
    set(C_LOAD_DEMO_EFI "${CMAKE_BINARY_DIR}/host-c/c-driver-load-demo.efi")
    set(C_FS_DEMO_EFI "${CMAKE_BINARY_DIR}/host-c/c-fs-demo.efi")
    set(C_FS_STRESS_EFI "${CMAKE_BINARY_DIR}/host-c/c-fs-stress-demo.efi")
    set(C_NET_STRESS_EFI "${CMAKE_BINARY_DIR}/host-c/c-net-stress-demo.efi")
    set(C_WIFI_STRESS_EFI "${CMAKE_BINARY_DIR}/host-c/c-wifi-stress-demo.efi")
    set(C_BENCH_EFI "${CMAKE_BINARY_DIR}/host-c/c-bench.efi")
endif()

# ---------------------------------------------------------------------------
# 3. Host-side native benchmark peer & optional `bench` target
# ---------------------------------------------------------------------------
if(UEFI_DRIVERS_BUILD_BENCHMARKS AND EXISTS "${CMAKE_SOURCE_DIR}/benchmarks/bench_peer.c")
    find_package(Threads REQUIRED)
    add_executable(udrv_bench_peer benchmarks/bench_peer.c)
    target_compile_options(udrv_bench_peer PRIVATE -std=gnu11 -O2 -Wall -Wextra)
    target_link_libraries(udrv_bench_peer PRIVATE Threads::Threads)

    find_package(Python3 COMPONENTS Interpreter)
    if(Python3_FOUND AND UEFI_DRIVERS_BUILD_C_HOST AND UEFI_DRIVERS_LINUX_SRC AND EXISTS "${UEFI_DRIVERS_LINUX_SRC}/drivers/net")
        add_custom_target(bench
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/benchmarks/run_benchmarks.py"
                --build-dir "${CMAKE_BINARY_DIR}"
            DEPENDS udrv_bench_peer c_bench udrv_modules
            COMMENT "Running QEMU OVMF wire-speed & latency benchmarks"
            VERBATIM
        )
    endif()
endif()

# ---------------------------------------------------------------------------
# 4. Thin #![no_std] Rust FFI wrapper around host-c + smoltcp examples
# ---------------------------------------------------------------------------
set(_rust_enabled FALSE)
string(TOUPPER "${UEFI_DRIVERS_BUILD_RUST}" _rust_mode)
if(_rust_mode STREQUAL "ON" OR _rust_mode STREQUAL "TRUE" OR _rust_mode STREQUAL "1")
    find_program(CARGO_EXECUTABLE NAMES cargo REQUIRED)
    set(_rust_enabled TRUE)
elseif(_rust_mode STREQUAL "AUTO")
    find_program(CARGO_EXECUTABLE NAMES cargo)
    set(_coff_cc "${UEFI_DRIVERS_COFF_CC}")
    if(NOT _coff_cc AND DEFINED ENV{CC_x86_64_unknown_uefi})
        set(_coff_cc "$ENV{CC_x86_64_unknown_uefi}")
    endif()
    if(NOT _coff_cc)
        find_program(_coff_cc NAMES clang x86_64-w64-mingw32-gcc zig)
    endif()
    if(CARGO_EXECUTABLE AND _coff_cc)
        set(_rust_enabled TRUE)
    else()
        message(STATUS "UEFI_DRIVERS_BUILD_RUST=AUTO: skipping Rust (need cargo + COFF C compiler such as clang; set -DUEFI_DRIVERS_COFF_CC=/path/to/clang to enable)")
    endif()
endif()

if(_rust_enabled)
    set(RUST_TARGET_DIR "${CMAKE_BINARY_DIR}/rust-target")
    set(RUST_RELEASE_DIR "${RUST_TARGET_DIR}/x86_64-unknown-uefi/release")
    set(RUST_NET_DEMO_EFI "${RUST_RELEASE_DIR}/e1000-demo.efi")
    set(RUST_WIFI_DEMO_EFI "${RUST_RELEASE_DIR}/wifi-wpa2-demo.efi")
    set(RUST_LOAD_DEMO_EFI "${RUST_RELEASE_DIR}/mt7921e-load-demo.efi")
    set(RUST_FS_DEMO_EFI "${RUST_RELEASE_DIR}/fs-demo.efi")

    set(_cargo_env "CARGO_TARGET_DIR=${RUST_TARGET_DIR}")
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
# 5. Elastic & symmetric QEMU OVMF CTest suite (C lwIP + Rust smoltcp)
# ---------------------------------------------------------------------------
find_package(Python3 COMPONENTS Interpreter)
find_program(QEMU_EXECUTABLE NAMES qemu-system-x86_64)

set(_have_c_lwip FALSE)
if(UEFI_DRIVERS_BUILD_C_HOST AND UEFI_DRIVERS_BUILD_C_EXAMPLES AND UEFI_DRIVERS_BUILD_LWIP_EXAMPLES)
    set(_have_c_lwip TRUE)
endif()
set(_have_c_load FALSE)
if(UEFI_DRIVERS_BUILD_C_HOST AND UEFI_DRIVERS_BUILD_C_EXAMPLES)
    set(_have_c_load TRUE)
endif()

if(BUILD_TESTING AND Python3_FOUND AND QEMU_EXECUTABLE)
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

    # Native firmware UEFI SNP tests (OVMF VirtioNetDxe, zero .udrv / zero Linux source needed!)
    if(_have_c_lwip)
        udrv_add_qemu_test("qemu_c_eth_native_snp" "qemu;c-lwip;eth;live;native-snp"
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
            --efi "${C_NET_DEMO_EFI}" --native-snp --device virtio-net-pci)
    endif()
    if(_rust_enabled)
        udrv_add_qemu_test("qemu_rust_eth_native_snp" "qemu;rust-smoltcp;eth;live;native-snp"
            "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
            --efi "${RUST_NET_DEMO_EFI}" --native-snp --device virtio-net-pci)
    endif()
endif()

if(BUILD_TESTING AND Python3_FOUND AND QEMU_EXECUTABLE AND UEFI_DRIVERS_LINUX_SRC AND EXISTS "${UEFI_DRIVERS_LINUX_SRC}/drivers/net")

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
        udrv_driver_enabled("${_drv}" "ethernet" TRUE _en)
        if(NOT _en)
            continue()
        endif()
        set(_udrv "${UEFI_DRIVERS_UDRV_DIR}/${_drv}.udrv")

        if(_have_c_lwip)
            udrv_add_qemu_test("qemu_c_eth_${_drv}" "qemu;c-lwip;eth;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${C_NET_DEMO_EFI}" --udrv "${_udrv}" --device "${_dev}")
        endif()
        if(_rust_enabled)
            udrv_add_qemu_test("qemu_rust_eth_${_drv}" "qemu;rust-smoltcp;eth;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${RUST_NET_DEMO_EFI}" --udrv "${_udrv}" --device "${_dev}")
        endif()
    endforeach()

    # Live QEMU WPA2-PSK 802.11i AES-CCMP Wi-Fi lab
    udrv_driver_enabled("sim80211" "wifi" TRUE _sim_en)
    if(_sim_en)
        if(_have_c_lwip)
            udrv_add_qemu_test("qemu_c_wifi_wpa2" "qemu;c-lwip;wifi;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_wpa2.py"
                "${C_WIFI_DEMO_EFI}" "${UEFI_DRIVERS_UDRV_DIR}/sim80211.udrv")
            udrv_add_qemu_test("qemu_c_wifi_stress_rw" "qemu;c-lwip;wifi;live;stress"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_stress.py"
                "${C_WIFI_STRESS_EFI}" "${UEFI_DRIVERS_UDRV_DIR}/sim80211.udrv")
            set_tests_properties(qemu_c_wifi_stress_rw PROPERTIES TIMEOUT 240)
        endif()
        if(_rust_enabled)
            udrv_add_qemu_test("qemu_rust_wifi_wpa2" "qemu;rust-smoltcp;wifi;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_wpa2.py"
                "${RUST_WIFI_DEMO_EFI}" "${UEFI_DRIVERS_UDRV_DIR}/sim80211.udrv")
        endif()
    endif()

    # Live QEMU adversarial Ethernet bidirectional RW + hostile storm stress tests
    if(_have_c_lwip)
        foreach(_stress_spec IN ITEMS "virtio_net:virtio-net-pci" "e1000:e1000")
            string(REPLACE ":" ";" _sparts "${_stress_spec}")
            list(GET _sparts 0 _sdrv)
            list(GET _sparts 1 _sdev)
            udrv_driver_enabled("${_sdrv}" "ethernet" TRUE _sen)
            if(_sen)
                udrv_add_qemu_test("qemu_c_eth_stress_rw_${_sdrv}" "qemu;c-lwip;eth;live;stress"
                    "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_stress.py"
                    --efi "${C_NET_STRESS_EFI}"
                    --udrv "${UEFI_DRIVERS_UDRV_DIR}/${_sdrv}.udrv"
                    --device "${_sdev}")
                set_tests_properties("qemu_c_eth_stress_rw_${_sdrv}" PROPERTIES TIMEOUT 240)
            endif()
        endforeach()
    endif()

    # Live QEMU Linux filesystem drivers (udrv_fs_* + EFI_SIMPLE_FILE_SYSTEM_PROTOCOL)
    set(LIVE_FS_DRIVERS exfat squashfs ntfs3 ext4 btrfs xfs)
    foreach(_drv IN LISTS LIVE_FS_DRIVERS)
        udrv_driver_enabled("${_drv}" "filesystem" TRUE _fs_en)
        if(NOT _fs_en)
            continue()
        endif()
        set(_udrv "${UEFI_DRIVERS_UDRV_DIR}/${_drv}.udrv")
        if(_have_c_load)
            udrv_add_qemu_test("qemu_c_fs_${_drv}" "qemu;c-fs;filesystem;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_fs.py"
                "${_drv}" "${C_FS_DEMO_EFI}" "${_udrv}")
            udrv_add_qemu_test("qemu_c_fs_stress_${_drv}" "qemu;c-fs;filesystem;live;stress"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_fs_stress.py"
                "${_drv}" "${C_FS_STRESS_EFI}" "${_udrv}")
            set_tests_properties("qemu_c_fs_stress_${_drv}" PROPERTIES TIMEOUT 240)
        endif()
        if(_rust_enabled)
            udrv_add_qemu_test("qemu_rust_fs_${_drv}" "qemu;rust-fs;filesystem;live"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_fs.py"
                "${_drv}" "${RUST_FS_DEMO_EFI}" "${_udrv}")
        endif()
    endforeach()

    # 6 hardware-only PCI Ethernet drivers (ELF load + drivers>=1 + is_wifi=0 + -ENODEV)
    set(HW_ETH_DRIVERS r8169 igc forcedeth sky2 alx atl1c)
    foreach(_drv IN LISTS HW_ETH_DRIVERS)
        udrv_driver_enabled("${_drv}" "ethernet" FALSE _en)
        if(NOT _en)
            continue()
        endif()
        set(_udrv "${UEFI_DRIVERS_UDRV_DIR}/${_drv}.udrv")
        if(_have_c_lwip)
            udrv_add_qemu_test("qemu_c_eth_load_${_drv}" "qemu;c-lwip;eth;load"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${C_NET_DEMO_EFI}" --udrv "${_udrv}" --load-only)
        endif()
        if(_rust_enabled)
            udrv_add_qemu_test("qemu_rust_eth_load_${_drv}" "qemu;rust-smoltcp;eth;load"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_eth_driver.py"
                --efi "${RUST_NET_DEMO_EFI}" --udrv "${_udrv}" --load-only)
        endif()
    endforeach()

    # All 21 real PCI Wi-Fi drivers (ELF load + drivers>=1 + is_wifi=1 + -ENODEV)
    if(UEFI_DRIVERS_DRIVERS STREQUAL "all" OR UEFI_DRIVERS_DRIVERS STREQUAL "wifi")
        if(_have_c_load)
            udrv_add_qemu_test("qemu_c_wifi_load_all21" "qemu;c-lwip;wifi;load"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_load.py"
                "${C_LOAD_DEMO_EFI}"
                --manifest "${CMAKE_SOURCE_DIR}/sdk/drivers.json"
                --build-dir "${UEFI_DRIVERS_UDRV_DIR}"
                --jobs 4)
            set_tests_properties(qemu_c_wifi_load_all21 PROPERTIES TIMEOUT 300)
        endif()
        if(_rust_enabled)
            udrv_add_qemu_test("qemu_rust_wifi_load_all21" "qemu;rust-smoltcp;wifi;load"
                "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/tests/qemu/test_wifi_load.py"
                "${RUST_LOAD_DEMO_EFI}"
                --manifest "${CMAKE_SOURCE_DIR}/sdk/drivers.json"
                --build-dir "${UEFI_DRIVERS_UDRV_DIR}"
                --jobs 4)
            set_tests_properties(qemu_rust_wifi_load_all21 PROPERTIES TIMEOUT 300)
        endif()
    endif()
endif()
