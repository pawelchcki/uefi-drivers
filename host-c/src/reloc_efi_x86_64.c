/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Minimal ELF64 R_X86_64_RELATIVE self-relocator for UEFI PE32+ images.
 * Runs BEFORE any global pointers are dereferenced, so it must only use
 * stack/register values and arguments passed by crt0_efi_x86_64.S.
 */
#include <stdint.h>
#include "uefi_min.h"

#define DT_NULL    0
#define DT_RELA    7
#define DT_RELASZ  8
#define DT_RELAENT 9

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

EFI_STATUS _relocate(uint64_t ldbase, const Elf64_Dyn *dyn)
{
    uint64_t rela_off = 0;
    uint64_t rela_sz = 0;
    uint64_t rela_ent = 0;

    for (const Elf64_Dyn *d = dyn; d->d_tag != DT_NULL; ++d) {
        if (d->d_tag == DT_RELA) {
            rela_off = d->d_val;
        } else if (d->d_tag == DT_RELASZ) {
            rela_sz = d->d_val;
        } else if (d->d_tag == DT_RELAENT) {
            rela_ent = d->d_val;
        }
    }

    if (rela_off == 0 || rela_sz == 0) {
        return EFI_SUCCESS;
    }
    if (rela_ent == 0) {
        rela_ent = sizeof(Elf64_Rela);
    }

    const uint8_t *p = (const uint8_t *)(uintptr_t)(ldbase + rela_off);
    uint64_t count = rela_sz / rela_ent;

    for (uint64_t i = 0; i < count; ++i) {
        const Elf64_Rela *r = (const Elf64_Rela *)(p + i * rela_ent);
        uint32_t rtype = (uint32_t)(r->r_info & 0xFFFFFFFFu);
        if (rtype == R_X86_64_RELATIVE) {
            uint64_t *target = (uint64_t *)(uintptr_t)(ldbase + r->r_offset);
            *target = ldbase + (uint64_t)r->r_addend;
        } else if (rtype == R_X86_64_NONE) {
            continue;
        } else {
            return EFI_LOAD_ERROR;
        }
    }

    return EFI_SUCCESS;
}
