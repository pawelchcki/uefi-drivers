/* SPDX-License-Identifier: MIT OR Apache-2.0 */
#ifndef UDRV_ELF_INTERNAL_H
#define UDRV_ELF_INTERNAL_H

#include <stddef.h>
#include <stdint.h>
#include "uefi_min.h"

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
