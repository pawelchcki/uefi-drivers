/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Internal ELF64 definitions shared by elf.c, reloc_efi_x86_64.c, and host.c.
 */
#ifndef UDRV_ELF_INTERNAL_H
#define UDRV_ELF_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include "uefi_min.h"

#define DT_NULL           0
#define DT_RELA           7
#define DT_RELASZ         8
#define DT_RELAENT        9
#define R_X86_64_NONE     0u
#define R_X86_64_RELATIVE 8u

typedef struct {
    int64_t  d_tag;
    uint64_t d_val;
} Elf64_Dyn;

typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t  r_addend;
} Elf64_Rela;

struct udrv_loaded_elf {
    EFI_BOOT_SERVICES *bs;
    uint8_t           *base;
    size_t             num_pages;
    uintptr_t          entry_addr;
};

int  udrv_elf_load(EFI_BOOT_SERVICES *bs, const void *bytes, size_t len,
                   struct udrv_loaded_elf *out);
void udrv_elf_unload(struct udrv_loaded_elf *elf);

#endif /* UDRV_ELF_INTERNAL_H */
