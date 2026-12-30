/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Minimal ELF64 R_X86_64_RELATIVE self-relocator for UEFI PE32+ images.
 */
#include "elf_internal.h"

EFI_STATUS _relocate(uint64_t ldbase, const Elf64_Dyn *dyn)
{
    if (!dyn) {
        return EFI_INVALID_PARAMETER;
    }

    uint64_t rela_off = 0, rela_sz = 0, rela_ent = 0;

    for (const Elf64_Dyn *d = dyn; d->d_tag != DT_NULL; ++d) {
        switch (d->d_tag) {
        case DT_RELA:    rela_off = d->d_val; break;
        case DT_RELASZ:  rela_sz = d->d_val; break;
        case DT_RELAENT: rela_ent = d->d_val; break;
        default: break;
        }
    }
    if (rela_off == 0 || rela_sz == 0) {
        return EFI_SUCCESS;
    }
    if (rela_ent == 0) {
        rela_ent = sizeof(Elf64_Rela);
    } else if (rela_ent != sizeof(Elf64_Rela)) {
        return EFI_LOAD_ERROR;
    }

    const uint8_t *p = (const uint8_t *)(uintptr_t)(ldbase + rela_off);
    uint64_t count = rela_sz / rela_ent;
    for (uint64_t i = 0; i < count; ++i) {
        Elf64_Rela r;
        memcpy(&r, p + i * rela_ent, sizeof(r));
        uint32_t rtype = (uint32_t)(r.r_info & 0xFFFFFFFFu);
        if (rtype == R_X86_64_RELATIVE) {
            uint64_t val = ldbase + (uint64_t)r.r_addend;
            memcpy((void *)(uintptr_t)(ldbase + r.r_offset), &val, sizeof(val));
        } else if (rtype != R_X86_64_NONE) {
            return EFI_LOAD_ERROR;
        }
    }
    return EFI_SUCCESS;
}
