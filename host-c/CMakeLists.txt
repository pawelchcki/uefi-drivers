# SPDX-License-Identifier: MIT OR Apache-2.0
cmake_minimum_required(VERSION 3.20)
project(uefi_drivers_host_c LANGUAGES C ASM)

include(FetchContent)

find_program(OBJCOPY_EXECUTABLE NAMES objcopy REQUIRED)

option(UEFI_DRIVERS_BUILD_C_EXAMPLES "Build pure-C UEFI example apps" ON)
option(UEFI_DRIVERS_BUILD_LWIP_EXAMPLES "Build lwIP 2.2.1 pure-C UEFI network examples" ON)
option(UEFI_DRIVERS_BUILD_BENCHMARKS "Build pure-C UEFI L2/SNP benchmark app (c-bench.efi)" ON)

set(UDRV_ABI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../abi")
set(UDRV_LDS "${CMAKE_CURRENT_SOURCE_DIR}/src/efi_x86_64.lds")

set(UDRV_FREESTANDING_CFLAGS
    -std=gnu11
    -O2
    -ffreestanding
    -fPIC
    -fno-plt
    -fshort-wchar
    -fvisibility=hidden
    -mno-red-zone
    -mno-mmx
    -mno-sse
    -mno-sse2
    -fno-stack-protector
    -fno-builtin
    -fno-asynchronous-unwind-tables
    -fno-unwind-tables
)

set(UDRV_COMMON_CFLAGS
    ${UDRV_FREESTANDING_CFLAGS}
    -Wall
    -Wextra
)

# ---------------------------------------------------------------------------
# Core libc-less, dependency-free UEFI driver host library
# (NEVER depends on lwIP or any third-party networking stack)
# ---------------------------------------------------------------------------
add_library(uefi_drivers_host STATIC
    src/crt0_efi_x86_64.S
    src/reloc_efi_x86_64.c
    src/mem.c
    src/elf.c
    src/pci.c
    src/block.c
    src/fs_sfs.c
    src/host.c
)

target_include_directories(uefi_drivers_host PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${UDRV_ABI_DIR}"
)

target_compile_options(uefi_drivers_host PRIVATE
    $<$<COMPILE_LANGUAGE:C>:${UDRV_COMMON_CFLAGS}>
)

# ---------------------------------------------------------------------------
# Helper to build self-relocating PE32+ UEFI applications
# ---------------------------------------------------------------------------
function(add_uefi_efi_app TARGET_NAME EFI_FILENAME)
    cmake_parse_arguments(APP "" "" "SOURCES;LIBS" ${ARGN})
    set(SO_TARGET "${TARGET_NAME}_elf")
    add_executable("${SO_TARGET}" ${APP_SOURCES})

    target_include_directories("${SO_TARGET}" PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/examples"
        "${UDRV_ABI_DIR}"
    )

    target_compile_options("${SO_TARGET}" PRIVATE
        $<$<COMPILE_LANGUAGE:C>:${UDRV_COMMON_CFLAGS}>
    )

    target_link_libraries("${SO_TARGET}" PRIVATE
        ${APP_LIBS}
        uefi_drivers_host
    )

    # Clear CMake default implicit libraries and link as freestanding shared PIE ELF
    set_target_properties("${SO_TARGET}" PROPERTIES
        SUFFIX ".so"
        LINK_DEPENDS "${UDRV_LDS}"
    )

    target_link_options("${SO_TARGET}" PRIVATE
        -nostdlib
        -Wl,-nostdlib
        -Wl,-shared
        -Wl,-Bsymbolic
        -Wl,-znocombreloc
        -Wl,--no-undefined
        -Wl,-u,_start
        -Wl,-e,_start
        -Wl,--build-id=none
        "-Wl,-T,${UDRV_LDS}"
    )

    set(EFI_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/${EFI_FILENAME}")
    add_custom_command(
        OUTPUT "${EFI_OUTPUT}"
        COMMAND "${OBJCOPY_EXECUTABLE}"
            -j .text
            -j .rodata
            -j .sdata
            -j .data
            -j .dynamic
            -j .dynsym
            -j .rel
            -j .rela
            -j .rel.*
            -j .rela.*
            -j .reloc
            --target=efi-app-x86_64
            "$<TARGET_FILE:${SO_TARGET}>"
            "${EFI_OUTPUT}"
        DEPENDS "${SO_TARGET}"
        COMMENT "Converting ${TARGET_NAME} ELF to PE32+ UEFI binary ${EFI_FILENAME}"
        VERBATIM
    )

    add_custom_target("${TARGET_NAME}" ALL DEPENDS "${EFI_OUTPUT}")
endfunction()

if(UEFI_DRIVERS_BUILD_C_EXAMPLES)
    add_uefi_efi_app(c_driver_load_demo c-driver-load-demo.efi
        SOURCES examples/driver_load_demo.c
    )
    add_uefi_efi_app(c_fs_demo c-fs-demo.efi
        SOURCES
            examples/fs_demo.c
            examples/sha256.c
    )
    add_uefi_efi_app(c_fs_stress_demo c-fs-stress-demo.efi
        SOURCES
            examples/fs_stress_demo.c
            examples/sha256.c
    )
endif()

if(UEFI_DRIVERS_BUILD_BENCHMARKS AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/examples/bench_l2.c")
    add_uefi_efi_app(c_bench c-bench.efi
        SOURCES examples/bench_l2.c
    )
endif()

# ---------------------------------------------------------------------------
# Upstream lwIP 2.2.1 (NO_SYS=1, zero libc) — ONLY for C network examples
# ---------------------------------------------------------------------------
if(UEFI_DRIVERS_BUILD_C_EXAMPLES AND UEFI_DRIVERS_BUILD_LWIP_EXAMPLES)
    set(LWIP_SRC "" CACHE PATH "Optional local path to lwIP 2.2.1 source tree (for offline builds)")
    if(LWIP_SRC)
        set(LWIP_SOURCE_DIR "${LWIP_SRC}")
    else()
        FetchContent_Declare(
            lwip
            URL https://github.com/lwip-tcpip/lwip/archive/refs/tags/STABLE-2_2_1_RELEASE.tar.gz
            SOURCE_SUBDIR src
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        )
        FetchContent_MakeAvailable(lwip)
        set(LWIP_SOURCE_DIR "${lwip_SOURCE_DIR}")
    endif()

    set(LWIP_PORT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/examples/lwip_port")

    file(GLOB LWIP_CORE_SRCS CONFIGURE_DEPENDS
        "${LWIP_SOURCE_DIR}/src/core/*.c"
        "${LWIP_SOURCE_DIR}/src/core/ipv4/*.c"
    )

    # Freestanding lwIP system glue (sys_now, PRNG, assert, string helpers)
    add_library(lwip_uefi_sys STATIC
        examples/lwip_port/lwip_sys.c
    )

    target_include_directories(lwip_uefi_sys PRIVATE
        "${LWIP_PORT_DIR}"
        "${LWIP_SOURCE_DIR}/src/include"
        "${CMAKE_CURRENT_SOURCE_DIR}/examples"
    )

    target_compile_options(lwip_uefi_sys PRIVATE
        $<$<COMPILE_LANGUAGE:C>:${UDRV_COMMON_CFLAGS}>
    )

    target_link_libraries(lwip_uefi_sys PUBLIC
        uefi_drivers_host
    )

    add_library(lwip_uefi STATIC
        ${LWIP_CORE_SRCS}
        "${LWIP_SOURCE_DIR}/src/netif/ethernet.c"
    )

    target_include_directories(lwip_uefi
        PUBLIC
            "${LWIP_PORT_DIR}"
            "${LWIP_SOURCE_DIR}/src/include"
        PRIVATE
            "${LWIP_PORT_DIR}/libc_shim"
    )

    target_compile_options(lwip_uefi PRIVATE
        $<$<COMPILE_LANGUAGE:C>:${UDRV_FREESTANDING_CFLAGS}>
    )

    target_link_libraries(lwip_uefi PUBLIC
        lwip_uefi_sys
    )

    # Adapter + SHA-256 (compiled strictly with -Wall -Wextra)
    add_library(udrv_lwip_adapter STATIC
        examples/lwip_port/udrv_lwip.c
        examples/sha256.c
    )

    target_include_directories(udrv_lwip_adapter PUBLIC
        "${LWIP_PORT_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/examples"
    )

    target_compile_options(udrv_lwip_adapter PRIVATE
        $<$<COMPILE_LANGUAGE:C>:${UDRV_COMMON_CFLAGS}>
    )

    target_link_libraries(udrv_lwip_adapter PUBLIC
        lwip_uefi
        uefi_drivers_host
    )

    add_uefi_efi_app(c_net_demo c-net-demo.efi
        SOURCES examples/net_demo.c
        LIBS udrv_lwip_adapter
    )

    add_uefi_efi_app(c_wifi_wpa2_demo c-wifi-wpa2-demo.efi
        SOURCES examples/wifi_wpa2_demo.c
        LIBS udrv_lwip_adapter
    )

    add_uefi_efi_app(c_net_stress_demo c-net-stress-demo.efi
        SOURCES examples/net_stress_demo.c
        LIBS udrv_lwip_adapter
    )

    add_uefi_efi_app(c_wifi_stress_demo c-wifi-stress-demo.efi
        SOURCES examples/wifi_stress_demo.c
        LIBS udrv_lwip_adapter
    )
endif()
