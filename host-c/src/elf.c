/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Bounds-checked freestanding ELF64 ET_DYN (R_X86_64_RELATIVE) loader.
 */
#include "elf_internal.h"

#define UDRV_PAGE_SIZE 4096ULL
#define PT_LOAD        1u
#define PT_DYNAMIC     2u

typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type, e_machine;
    uint32_t e_version;
    uint64_t e_entry, e_phoff, e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
} Elf64_Ehdr;

typedef struct {
    uint32_t p_type, p_flags;
    uint64_t p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} Elf64_Phdr;

struct elf_layout {
    uint64_t min_vaddr, max_vaddr;
    uint64_t dyn_vaddr, dyn_memsz;
    int      has_dyn;
};

static inline int range_ok(uint64_t off, uint64_t sz, uint64_t limit)
{
    return off <= limit && sz <= limit - off;
}

static int parse_and_scan_elf(const uint8_t *buf, size_t len,
                              Elf64_Ehdr *ehdr, struct elf_layout *lay)
{
    if (len < sizeof(*ehdr)) {
        return -22;
    }
    memcpy(ehdr, buf, sizeof(*ehdr));
    if (ehdr->e_ident[0] != 0x7fu || ehdr->e_ident[1] != 'E' ||
        ehdr->e_ident[2] != 'L'   || ehdr->e_ident[3] != 'F' ||
        ehdr->e_ident[4] != 2u    || ehdr->e_ident[5] != 1u  ||
        ehdr->e_type != 3u        || ehdr->e_machine != 62u  ||
        ehdr->e_phentsize != sizeof(Elf64_Phdr) || ehdr->e_phnum == 0) {
        return -8;
    }
    uint64_t ph_bytes = (uint64_t)ehdr->e_phnum * sizeof(Elf64_Phdr);
    if (!range_ok(ehdr->e_phoff, ph_bytes, (uint64_t)len)) {
        return -8;
    }

    memset(lay, 0, sizeof(*lay));
    lay->min_vaddr = UINT64_MAX;
    for (uint16_t i = 0; i < ehdr->e_phnum; ++i) {
        Elf64_Phdr ph;
        memcpy(&ph, buf + ehdr->e_phoff + (uint64_t)i * sizeof(ph), sizeof(ph));
        if (ph.p_type == PT_LOAD) {
            if (ph.p_filesz > ph.p_memsz ||
                !range_ok(ph.p_offset, ph.p_filesz, (uint64_t)len) ||
                ph.p_vaddr > UINT64_MAX - ph.p_memsz) {
                return -8;
            }
            if (ph.p_vaddr < lay->min_vaddr) lay->min_vaddr = ph.p_vaddr;
            if (ph.p_vaddr + ph.p_memsz > lay->max_vaddr) lay->max_vaddr = ph.p_vaddr + ph.p_memsz;
        } else if (ph.p_type == PT_DYNAMIC) {
            lay->has_dyn = 1;
            lay->dyn_vaddr = ph.p_vaddr;
            lay->dyn_memsz = ph.p_memsz;
        }
    }
    return lay->min_vaddr < lay->max_vaddr ? 0 : -8;
}

static int apply_dynamic_relocs(uint8_t *base, uint64_t mapped_len,
                                uint64_t base_vaddr, uintptr_t load_bias,
                                uint64_t dyn_vaddr, uint64_t dyn_memsz)
{
    if (dyn_vaddr < base_vaddr) {
        return -8;
    }
    uint64_t dyn_off = dyn_vaddr - base_vaddr;
    if (!range_ok(dyn_off, dyn_memsz, mapped_len)) {
        return -8;
    }
    uint64_t rela_vaddr = 0, rela_sz = 0, rela_ent = sizeof(Elf64_Rela);
    int has_rela = 0;

    for (uint64_t i = 0, n = dyn_memsz / sizeof(Elf64_Dyn); i < n; ++i) {
        uint64_t off = dyn_off + i * sizeof(Elf64_Dyn);
        if (!range_ok(off, sizeof(Elf64_Dyn), mapped_len)) {
            return -8;
        }
        Elf64_Dyn d;
        memcpy(&d, base + off, sizeof(d));
        if (d.d_tag == DT_NULL) break;
        if (d.d_tag == DT_RELA) { has_rela = 1; rela_vaddr = d.d_val; }
        else if (d.d_tag == DT_RELASZ) { rela_sz = d.d_val; }
        else if (d.d_tag == DT_RELAENT) { rela_ent = d.d_val; }
    }
    if (!has_rela || rela_sz == 0) {
        return 0;
    }
    if (rela_ent != sizeof(Elf64_Rela) || rela_vaddr < base_vaddr) {
        return -8;
    }

    uint64_t r_off = rela_vaddr - base_vaddr;
    if (!range_ok(r_off, rela_sz, mapped_len)) {
        return -8;
    }
    for (uint64_t i = 0, n = rela_sz / sizeof(Elf64_Rela); i < n; ++i) {
        uint64_t ent_off = r_off + i * sizeof(Elf64_Rela);
        if (!range_ok(ent_off, sizeof(Elf64_Rela), mapped_len)) {
            return -8;
        }
        Elf64_Rela rel;
        memcpy(&rel, base + ent_off, sizeof(rel));
        uint32_t rtype = (uint32_t)(rel.r_info & 0xFFFFFFFFu);
        if (rtype == R_X86_64_NONE) continue;
        if (rtype != R_X86_64_RELATIVE || rel.r_offset < base_vaddr) {
            return -8;
        }
        uint64_t target_off = rel.r_offset - base_vaddr;
        if (!range_ok(target_off, sizeof(uint64_t), mapped_len)) {
            return -8;
        }
        uint64_t val = (uint64_t)load_bias + (uint64_t)rel.r_addend;
        memcpy(base + target_off, &val, sizeof(val));
    }
    return 0;
}

int udrv_elf_load(EFI_BOOT_SERVICES *bs, const void *bytes, size_t len,
                  struct udrv_loaded_elf *out)
{
    if (!bs || !bytes || !out) {
        return -22;
    }
    memset(out, 0, sizeof(*out));

    const uint8_t *buf = (const uint8_t *)bytes;
    Elf64_Ehdr ehdr;
    struct elf_layout lay;
    int rc = parse_and_scan_elf(buf, len, &ehdr, &lay);
    if (rc != 0) {
        return rc;
    }

    uint64_t base_vaddr = lay.min_vaddr & ~(UDRV_PAGE_SIZE - 1ULL);
    uint64_t span = lay.max_vaddr - base_vaddr;
    if (span == 0 || span > 64ULL * 1024ULL * UDRV_PAGE_SIZE) {
        return -12;
    }
    uint64_t num_pages = (span + UDRV_PAGE_SIZE - 1ULL) / UDRV_PAGE_SIZE;
    uint64_t mapped_len = num_pages * UDRV_PAGE_SIZE;

    EFI_PHYSICAL_ADDRESS phys = 0;
    if (EFI_ERROR(bs->AllocatePages(AllocateAnyPages, EfiLoaderCode, num_pages, &phys)) || !phys) {
        return -12;
    }
    uint8_t *base = (uint8_t *)(uintptr_t)phys;
    memset(base, 0, (size_t)mapped_len);
    uintptr_t load_bias = (uintptr_t)base - (uintptr_t)base_vaddr;

    for (uint16_t i = 0; i < ehdr.e_phnum; ++i) {
        Elf64_Phdr ph;
        memcpy(&ph, buf + ehdr.e_phoff + (uint64_t)i * sizeof(ph), sizeof(ph));
        if (ph.p_type != PT_LOAD || ph.p_filesz == 0) continue;
        uint64_t dst_off = ph.p_vaddr - base_vaddr;
        if (!range_ok(dst_off, ph.p_filesz, mapped_len)) {
            goto fail;
        }
        memcpy(base + dst_off, buf + ph.p_offset, (size_t)ph.p_filesz);
    }

    if (lay.has_dyn &&
        apply_dynamic_relocs(base, mapped_len, base_vaddr, load_bias,
                             lay.dyn_vaddr, lay.dyn_memsz) != 0) {
        goto fail;
    }
    if (ehdr.e_entry < base_vaddr || ehdr.e_entry >= lay.max_vaddr) {
        goto fail;
    }

    out->bs = bs;
    out->base = base;
    out->num_pages = (size_t)num_pages;
    out->entry_addr = load_bias + (uintptr_t)ehdr.e_entry;
    return 0;

fail:
    bs->FreePages(phys, num_pages);
    return -8;
}

void udrv_elf_unload(struct udrv_loaded_elf *elf)
{
    if (!elf || !elf->bs || !elf->base || elf->num_pages == 0) {
        return;
    }
    elf->bs->FreePages((EFI_PHYSICAL_ADDRESS)(uintptr_t)elf->base, elf->num_pages);
    memset(elf, 0, sizeof(*elf));
}
