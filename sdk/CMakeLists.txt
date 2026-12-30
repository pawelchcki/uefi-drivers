# SPDX-License-Identifier: MIT OR Apache-2.0
cmake_minimum_required(VERSION 3.20)

# Native host unit test for WPA2-PSK (PBKDF2-HMAC-SHA1, PRF-384, RFC 3394 AES-KW, AES-CCMP-128)
add_executable(dde_wpa2_test
    src/dde_wpa2.c
    tests/dde_wpa2_test.c
)
target_include_directories(dde_wpa2_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_options(dde_wpa2_test PRIVATE
    -std=gnu11 -O2 -Wall -Wextra
)

add_test(NAME wpa2_crypto_vectors COMMAND dde_wpa2_test)
set_tests_properties(wpa2_crypto_vectors PROPERTIES LABELS "unit;crypto;wifi")

# Native adversarial fuzz & boundary torture tests (WPA2/CCMP/AES-KW + ELF64 loader with guard pages)
add_executable(dde_torture_test
    src/dde_wpa2.c
    ../host-c/src/elf.c
    tests/dde_torture_test.c
)
target_include_directories(dde_torture_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../host-c/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../host-c/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../abi"
)
target_compile_options(dde_torture_test PRIVATE
    -std=gnu11 -O2 -Wall -Wextra
)
add_test(NAME adversarial_crypto_elf_torture COMMAND dde_torture_test)
set_tests_properties(adversarial_crypto_elf_torture PROPERTIES LABELS "unit;stress;security")

# Native guard-page torture test for host-c allocator/IOMMU, PCI BARs, and PE/ELF self-relocator
add_executable(host_pci_reloc_torture_test
    ../tests/adversarial_host_pci_reloc_test.c
)
target_include_directories(host_pci_reloc_torture_test PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../host-c/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../host-c/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/../abi"
)
target_compile_options(host_pci_reloc_torture_test PRIVATE
    -std=gnu11 -O2 -Wall -Wextra
)
add_test(NAME adversarial_host_pci_reloc COMMAND host_pci_reloc_torture_test)
set_tests_properties(adversarial_host_pci_reloc PROPERTIES LABELS "unit;stress;security")

# Native guard-page torture test for dde_core.c (requires upstream Linux bitfield.h staged by udrv_modules)
set(_have_dde_core_torture FALSE)

# Build freestanding Linux .udrv modules via scripts/build_drivers.py
set(UEFI_DRIVERS_UDRV_DIR "${CMAKE_CURRENT_BINARY_DIR}/udrv")
set(UEFI_DRIVERS_UDRV_DIR "${UEFI_DRIVERS_UDRV_DIR}" PARENT_SCOPE)

if(UEFI_DRIVERS_LINUX_SRC AND EXISTS "${UEFI_DRIVERS_LINUX_SRC}/drivers/net")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)

    set(_udrv_args
        "${CMAKE_SOURCE_DIR}/scripts/build_drivers.py"
        --manifest "${CMAKE_CURRENT_SOURCE_DIR}/drivers.json"
        --linux-src "${UEFI_DRIVERS_LINUX_SRC}"
        --out "${UEFI_DRIVERS_UDRV_DIR}"
        --cc "${CMAKE_C_COMPILER}"
        --report "${CMAKE_CURRENT_BINARY_DIR}/driver-matrix.md"
    )
    if(UEFI_DRIVERS_DRIVERS STREQUAL "all")
        list(APPEND _udrv_args --all)
    elseif(UEFI_DRIVERS_DRIVERS STREQUAL "ethernet" OR UEFI_DRIVERS_DRIVERS STREQUAL "wifi" OR UEFI_DRIVERS_DRIVERS STREQUAL "filesystem")
        list(APPEND _udrv_args --category "${UEFI_DRIVERS_DRIVERS}")
    elseif(UEFI_DRIVERS_DRIVERS STREQUAL "qemu")
        list(APPEND _udrv_args --driver "e1000,e1000e,igb,8139cp,pcnet32,ne2k_pci,vmxnet3,virtio_net,sim80211,exfat,squashfs,ntfs3,ext4,btrfs,xfs")
    else()
        list(APPEND _udrv_args --driver "${UEFI_DRIVERS_DRIVERS}")
    endif()

    set(_udrv_stamp "${UEFI_DRIVERS_UDRV_DIR}/.udrv_built.stamp")
    file(GLOB_RECURSE _sdk_deps CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/include/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/*.S"
        "${CMAKE_CURRENT_SOURCE_DIR}/drivers.json"
        "${CMAKE_SOURCE_DIR}/abi/*.h"
        "${CMAKE_SOURCE_DIR}/scripts/build_drivers.py"
    )

    add_custom_command(
        OUTPUT "${_udrv_stamp}"
        COMMAND "${CMAKE_COMMAND}" -E make_directory "${UEFI_DRIVERS_UDRV_DIR}"
        COMMAND "${Python3_EXECUTABLE}" ${_udrv_args}
        COMMAND "${CMAKE_COMMAND}" -E touch "${_udrv_stamp}"
        DEPENDS ${_sdk_deps}
        COMMENT "Building & auditing freestanding Linux .udrv modules (${UEFI_DRIVERS_DRIVERS})"
        VERBATIM
    )
    add_custom_target(udrv_modules ALL DEPENDS "${_udrv_stamp}")

    add_library(dde_core_torture_kern STATIC
        src/dde_core.c
        src/dde_fiber.S
        src/dde_mac80211.c
        src/dde_wpa2.c
        src/dde_sim80211.c
        src/dde_virtio_bus.c
        tests/dde_core_torture_kernel.c
    )
    add_dependencies(dde_core_torture_kern udrv_modules)
    target_compile_definitions(dde_core_torture_kern PRIVATE DDE_TEST_MAC80211)
    target_include_directories(dde_core_torture_kern PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../abi"
        "${UEFI_DRIVERS_UDRV_DIR}"
    )
    target_compile_options(dde_core_torture_kern PRIVATE
        $<$<COMPILE_LANGUAGE:C>:-std=gnu11 -O2 -ffreestanding -fno-builtin -Wall -Wextra -Wno-sign-compare>
    )

    add_executable(dde_core_torture_test
        tests/dde_core_torture_host.c
    )
    target_include_directories(dde_core_torture_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/../abi"
    )
    target_compile_options(dde_core_torture_test PRIVATE
        -std=gnu11 -O2 -Wall -Wextra
    )
    target_link_libraries(dde_core_torture_test PRIVATE dde_core_torture_kern)
    add_test(NAME adversarial_dde_core_torture COMMAND dde_core_torture_test)
    set_tests_properties(adversarial_dde_core_torture PROPERTIES LABELS "unit;stress;memory")
else()
    message(STATUS "UEFI_DRIVERS_LINUX_SRC not set; skipping .udrv builds (pass -DUEFI_DRIVERS_LINUX_SRC=/path/to/linux-6.18.x)")
endif()
