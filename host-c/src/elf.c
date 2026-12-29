/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Bounds-checked freestanding ELF64 ET_DYN (R_X86_64_RELATIVE) loader
 * mapping .udrv modules into UEFI EfiLoaderCode pages.
 */
#include <stddef.h>
#include <stdint.h>

#include "elf_internal.h"

extern void *memcpy(void *dst, const void *src, size_t n);
extern void *memset(void *dst, int c, size_t n);

#define UDRV_PAGE_SIZE 4096ULL

#define PT_LOAD    1u
#define PT_DYNAMIC 2u

#define DT_NULL    0
#define DT_RELA    7
#define DT_RELASZ  8
#define DT_RELAENT 9

#define R_X86_64_NONE     0u
#define R_X86_64_RELATIVE 8u

typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type;
    uint16_t e_machine;
    uint32_t e_version;
    uint64_t e_entry;
    uint64_t e_phoff;
    uint64_t e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize;
    uint16_t e_phentsize;
    uint16_t e_phnum;
    uint16_t e_shentsize;
    uint16_t e_shnum;
    uint16_t e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t p_type;
    uint32_t p_flags;
    uint64_t p_offset;
    uint64_t p_vaddr;
    uint64_t p_paddr;
    uint64_t p_filesz;
    uint64_t p_memsz;
    uint64_t p_align;
} Elf64_Phdr;

typedef struct {
    int64_t  d_tag;
    uint64_t d_val;
} Elf64_Dyn;

typedef struct {
    uint64_t r_offset;
    uint64_t r_info;
    int64_t  r_addend;
} Elf64_Rela;

static inline int add_overflow_u64(uint64_t a, uint64_t b, uint64_t *res)
{
    if (a > UINT64_MAX - b) {
        return 1;
    }
    *res = a + b;
    return 0;
}

int udrv_elf_load(EFI_BOOT_SERVICES *bs, const void *bytes, size_t len,
                  struct udrv_loaded_elf *out)
{
    if (!bs || !bytes || !out || len < sizeof(Elf64_Ehdr)) {
        return -22;
    }
    memset(out, 0, sizeof(*out));

    const uint8_t *buf = (const uint8_t *)bytes;
    Elf64_Ehdr ehdr;
    memcpy(&ehdr, buf, sizeof(ehdr));

    if (ehdr.e_ident[0] != 0x7fu || ehdr.e_ident[1] != 'E' ||
        ehdr.e_ident[2] != 'L'  || ehdr.e_ident[3] != 'F' ||
        ehdr.e_ident[4] != 2u   || /* ELFCLASS64 */
        ehdr.e_ident[5] != 1u   || /* ELFDATA2LSB */
        ehdr.e_type != 3u       || /* ET_DYN */
        ehdr.e_machine != 62u) {   /* EM_X86_64 */
        return -8; /* -ENOEXEC */
    }

    if (ehdr.e_phentsize != sizeof(Elf64_Phdr) || ehdr.e_phnum == 0) {
        return -8;
    }

    uint64_t ph_bytes = (uint64_t)ehdr.e_phnum * (uint64_t)sizeof(Elf64_Phdr);
    uint64_t ph_end = 0;
    if (add_overflow_u64(ehdr.e_phoff, ph_bytes, &ph_end) || ph_end > (uint64_t)len) {
        return -8;
    }

    uint64_t min_vaddr = UINT64_MAX;
    uint64_t max_vaddr = 0;
    int has_dyn = 0;
    uint64_t dyn_vaddr = 0;
    uint64_t dyn_memsz = 0;

    for (uint16_t i = 0; i < ehdr.e_phnum; ++i) {
        Elf64_Phdr ph;
        memcpy(&ph, buf + ehdr.e_phoff + (uint64_t)i * sizeof(Elf64_Phdr), sizeof(ph));
        if (ph.p_type == PT_LOAD) {
            if (ph.p_filesz > ph.p_memsz) {
                return -8;
            }
            uint64_t f_end = 0;
            uint64_t seg_end = 0;
            if (add_overflow_u64(ph.p_offset, ph.p_filesz, &f_end) || f_end > (uint64_t)len) {
                return -8;
            }
            if (add_overflow_u64(ph.p_vaddr, ph.p_memsz, &seg_end)) {
                return -8;
            }
            if (ph.p_vaddr < min_vaddr) {
                min_vaddr = ph.p_vaddr;
            }
            if (seg_end > max_vaddr) {
                max_vaddr = seg_end;
            }
        } else if (ph.p_type == PT_DYNAMIC) {
            has_dyn = 1;
            dyn_vaddr = ph.p_vaddr;
            dyn_memsz = ph.p_memsz;
        }
    }

    if (min_vaddr >= max_vaddr) {
        return -8;
    }

    uint64_t base_vaddr = min_vaddr & ~(UDRV_PAGE_SIZE - 1ULL);
    uint64_t span = max_vaddr - base_vaddr;
    uint64_t num_pages = (span + UDRV_PAGE_SIZE - 1ULL) / UDRV_PAGE_SIZE;
    if (num_pages == 0 || num_pages > (64ULL * 1024ULL)) { /* sanity cap: 256 MiB */
        return -12;
    }
    uint64_t mapped_len = num_pages * UDRV_PAGE_SIZE;

    EFI_PHYSICAL_ADDRESS phys = 0;
    EFI_STATUS st = bs->AllocatePages(AllocateAnyPages, EfiLoaderCode, num_pages, &phys);
    if (EFI_ERROR(st) || phys == 0) {
        return -12; /* -ENOMEM */
    }

    uint8_t *base = (uint8_t *)(uintptr_t)phys;
    memset(base, 0, (size_t)mapped_len);
    uintptr_t load_bias = (uintptr_t)base - (uintptr_t)base_vaddr;

    for (uint16_t i = 0; i < ehdr.e_phnum; ++i) {
        Elf64_Phdr ph;
        memcpy(&ph, buf + ehdr.e_phoff + (uint64_t)i * sizeof(Elf64_Phdr), sizeof(ph));
        if (ph.p_type == PT_LOAD && ph.p_filesz > 0) {
            uint64_t dst_off = ph.p_vaddr - base_vaddr;
            if (dst_off > mapped_len || ph.p_filesz > mapped_len - dst_off) {
                bs->FreePages(phys, num_pages);
                return -8;
            }
            memcpy(base + dst_off, buf + ph.p_offset, (size_t)ph.p_filesz);
        }
    }

    if (has_dyn) {
        if (dyn_vaddr < base_vaddr) {
            bs->FreePages(phys, num_pages);
            return -8;
        }
        uint64_t dyn_off = dyn_vaddr - base_vaddr;
        uint64_t count = dyn_memsz / sizeof(Elf64_Dyn);

        int has_rela = 0;
        uint64_t rela_vaddr = 0;
        uint64_t rela_sz = 0;
        uint64_t rela_ent = sizeof(Elf64_Rela);

        for (uint64_t i = 0; i < count; ++i) {
            uint64_t off = dyn_off + i * sizeof(Elf64_Dyn);
            if (off > mapped_len || sizeof(Elf64_Dyn) > mapped_len - off) {
                bs->FreePages(phys, num_pages);
                return -8;
            }
            Elf64_Dyn d;
            memcpy(&d, base + off, sizeof(d));
            if (d.d_tag == DT_NULL) {
                break;
            } else if (d.d_tag == DT_RELA) {
                has_rela = 1;
                rela_vaddr = d.d_val;
            } else if (d.d_tag == DT_RELASZ) {
                rela_sz = d.d_val;
            } else if (d.d_tag == DT_RELAENT) {
                rela_ent = d.d_val;
            }
        }

        if (has_rela && rela_sz > 0) {
            if (rela_ent != sizeof(Elf64_Rela) || rela_vaddr < base_vaddr) {
                bs->FreePages(phys, num_pages);
                return -8;
            }
            uint64_t r_off = rela_vaddr - base_vaddr;
            uint64_t nrel = rela_sz / sizeof(Elf64_Rela);
            for (uint64_t i = 0; i < nrel; ++i) {
                uint64_t ent_off = r_off + i * sizeof(Elf64_Rela);
                if (ent_off > mapped_len || sizeof(Elf64_Rela) > mapped_len - ent_off) {
                    bs->FreePages(phys, num_pages);
                    return -8;
                }
                Elf64_Rela rel;
                memcpy(&rel, base + ent_off, sizeof(rel));
                uint32_t rtype = (uint32_t)(rel.r_info & 0xFFFFFFFFu);
                if (rtype == R_X86_64_NONE) {
                    continue;
                }
                if (rtype != R_X86_64_RELATIVE) {
                    bs->FreePages(phys, num_pages);
                    return -8;
                }
                if (rel.r_offset < base_vaddr) {
                    bs->FreePages(phys, num_pages);
                    return -8;
                }
                uint64_t target_off = rel.r_offset - base_vaddr;
                if (target_off > mapped_len || 8ULL > mapped_len - target_off) {
                    bs->FreePages(phys, num_pages);
                    return -8;
                }
                uint64_t val = (uint64_t)((int64_t)load_bias + rel.r_addend);
                memcpy(base + target_off, &val, sizeof(val));
            }
        }
    }

    if (ehdr.e_entry < base_vaddr || ehdr.e_entry >= max_vaddr) {
        bs->FreePages(phys, num_pages);
        return -8;
    }

    out->bs = bs;
    out->base = base;
    out->num_pages = (size_t)num_pages;
    out->entry_addr = load_bias + (uintptr_t)ehdr.e_entry;
    return 0;
}

void udrv_elf_unload(struct udrv_loaded_elf *elf)
{
    if (!elf || !elf->bs || !elf->base || elf->num_pages == 0) {
        return;
    }
    elf->bs->FreePages((EFI_PHYSICAL_ADDRESS)(uintptr_t)elf->base, elf->num_pages);
    elf->base = NULL;
    elf->num_pages = 0;
    elf->entry_addr = 0;
}
