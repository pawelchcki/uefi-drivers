/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Native adversarial fuzz & boundary torture tests for:
 *   1. sdk/src/dde_wpa2.c (AES-CCMP-128, RFC 3394 AES-KW, HMAC-SHA1/PBKDF2)
 *   2. host-c/src/elf.c   (ELF64 ET_DYN loader with PROT_NONE guard pages)
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "dde_wpa2.h"
#include "elf_internal.h"

static uint64_t g_rng = 0x9e3779b97f4a7c15ULL;
static uint64_t xorshift64(void) {
    uint64_t x = g_rng;
    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_rng = x;
    return x;
}

static void fill_rand(uint8_t *buf, size_t n) {
    for (size_t i = 0; i < n; i++) buf[i] = (uint8_t)(xorshift64() >> 24);
}

/* ==========================================================================
 * 1. Adversarial WPA2 / CCMP / AES-KW Torture
 * ========================================================================== */
static int test_wpa2_adversarial(void) {
    uint8_t tk[16], kek[16], hdr[24];
    fill_rand(tk, sizeof(tk));
    fill_rand(kek, sizeof(kek));

    /* Standard 802.11 Data frame (FromDS) */
    memset(hdr, 0, sizeof(hdr));
    hdr[0] = 0x08; /* Data */
    hdr[1] = 0x02; /* FromDS */
    fill_rand(hdr + 4, 18); /* A1, A2, A3 */

    /* 1a. Boundary lengths: 0, 1, 15, 16, 17, 1500, 2312 (max), 2313 (reject!) */
    static const size_t lens[] = { 0, 1, 7, 15, 16, 17, 31, 32, 64, 513, 1500, 2312 };
    uint8_t plain[2400], enc[2500], dec[2500];

    for (size_t li = 0; li < sizeof(lens) / sizeof(lens[0]); li++) {
        size_t plen = lens[li];
        fill_rand(plain, plen);
        uint64_t pn = ((uint64_t)(li + 1) << 32) | 0xCAFEBABEu;
        size_t enc_len = 0, dec_len = 0;
        uint64_t dec_pn = 0;

        if (!dde_ccmp_encrypt(tk, (uint8_t)(li & 3), pn, hdr, plain, plen, enc, &enc_len)) {
            fprintf(stderr, "FAIL: ccmp_encrypt failed for len=%zu\n", plen);
            return 1;
        }
        if (enc_len != 24 + 8 + plen + 8) {
            fprintf(stderr, "FAIL: ccmp_encrypt bad enc_len=%zu for plen=%zu\n", enc_len, plen);
            return 1;
        }
        if (!dde_ccmp_decrypt(tk, enc, enc_len, dec, &dec_len, &dec_pn)) {
            fprintf(stderr, "FAIL: ccmp_decrypt failed for len=%zu\n", plen);
            return 1;
        }
        if (dec_len != 24 + plen || dec_pn != pn ||
            (plen > 0 && memcmp(dec + 24, plain, plen) != 0)) {
            fprintf(stderr, "FAIL: ccmp plaintext/PN mismatch for len=%zu\n", plen);
            return 1;
        }

        /* Single-bit tamper test across AAD/IV/ciphertext/MIC: EVERY flip must fail! */
        for (size_t pos = 0; pos < enc_len; pos++) {
            /* Skip FC/SC bits explicitly masked out by 802.11i AAD (Duration, Retry/Pwr/MD, Seq, subtype bits 4..6, CCMP reserved byte 26, key_id bits 6..7 in byte 27). */
            if (pos == 2 || pos == 3 || pos == 23 || pos == 26) continue;
            uint8_t bit = (pos == 0) ? 0x01u :
                          (pos == 1) ? 0x01u :
                          (pos == 22) ? 0x01u :
                          (pos == 27) ? 0x20u : 0x80u;
            enc[pos] ^= bit;
            if (dde_ccmp_decrypt(tk, enc, enc_len, dec, &dec_len, &dec_pn)) {
                fprintf(stderr, "FAIL: ccmp accepted tampered frame len=%zu pos=%zu bit=0x%02x\n",
                        plen, pos, bit);
                return 1;
            }
            enc[pos] ^= bit;
        }
    }

    /* 1b. Oversized encrypt/decrypt (> 2312) MUST be rejected */
    size_t dummy_len = 0;
    uint64_t dummy_pn = 0;
    if (dde_ccmp_encrypt(tk, 0, 1, hdr, plain, 2313, enc, &dummy_len)) {
        fprintf(stderr, "FAIL: ccmp_encrypt accepted oversized 2313B payload\n");
        return 1;
    }
    memset(enc, 0, sizeof(enc));
    enc[1] = 0x42;
    enc[27] = 0x20;
    if (dde_ccmp_decrypt(tk, enc, 24 + 8 + 2313 + 8, dec, &dummy_len, &dummy_pn)) {
        fprintf(stderr, "FAIL: ccmp_decrypt accepted oversized 2313B frame\n");
        return 1;
    }

    /* 1c. Truncated & malformed CCMP frames (len 0..39, missing Protected/ExtIV, wrong key) */
    for (size_t l = 0; l < 40; l++) {
        fill_rand(enc, l);
        if (l > 1) enc[1] |= 0x40;
        if (l > 27) enc[27] |= 0x20;
        if (dde_ccmp_decrypt(tk, enc, l, dec, &dummy_len, &dummy_pn)) {
            fprintf(stderr, "FAIL: ccmp_decrypt accepted truncated len=%zu\n", l);
            return 1;
        }
    }
    uint8_t wrong_tk[16];
    memcpy(wrong_tk, tk, 16);
    wrong_tk[0] ^= 0x01;
    fill_rand(plain, 128);
    size_t elen = 0;
    dde_ccmp_encrypt(tk, 0, 42, hdr, plain, 128, enc, &elen);
    if (dde_ccmp_decrypt(wrong_tk, enc, elen, dec, &dummy_len, &dummy_pn)) {
        fprintf(stderr, "FAIL: ccmp_decrypt accepted wrong key\n");
        return 1;
    }

    /* 1d. 2,000 random garbage CCMP frames must all fail */
    for (int i = 0; i < 2000; i++) {
        size_t flen = (size_t)(xorshift64() % 1600);
        fill_rand(enc, flen);
        if (flen >= 40) { enc[1] |= 0x40; enc[27] |= 0x20; }
        if (dde_ccmp_decrypt(tk, enc, flen, dec, &dummy_len, &dummy_pn)) {
            fprintf(stderr, "FAIL: random CCMP frame %d unexpectedly decrypted\n", i);
            return 1;
        }
    }

    /* 1d2. 26-byte QoS Data frames (different TIDs, tampered QoS control, Key ID, WDS/+HTC reject) */
    for (uint8_t tid = 0; tid < 16; tid++) {
        uint8_t qhdr[26];
        memset(qhdr, 0, sizeof(qhdr));
        qhdr[0] = 0x88; /* QoS Data (FTYPE=0x08 | STYPE=0x80) */
        qhdr[1] = 0x02; /* FromDS */
        fill_rand(qhdr + 4, 18); /* A1, A2, A3 */
        qhdr[22] = 0x20; /* seq=2, frag=0 */
        qhdr[24] = tid;  /* QoS Control: TID */
        qhdr[25] = 0x00;

        size_t plen = 64 + (size_t)tid * 7;
        fill_rand(plain, plen);
        uint64_t pn = 0x1000ULL + tid;
        uint8_t key_id = tid & 3u;
        size_t qenc_len = 0, qdec_len = 0;
        uint64_t qdec_pn = 0;

        if (!dde_ccmp_encrypt(tk, key_id, pn, qhdr, plain, plen, enc, &qenc_len)) {
            fprintf(stderr, "FAIL: qos ccmp_encrypt failed tid=%u\n", tid);
            return 1;
        }
        if (qenc_len != 26 + 8 + plen + 8) {
            fprintf(stderr, "FAIL: qos ccmp_encrypt bad len=%zu tid=%u\n", qenc_len, tid);
            return 1;
        }
        /* Verify Key ID and ExtIV encoded at offset 26 + 3 = 29 */
        if ((enc[29] >> 6) != key_id || (enc[29] & 0x20u) == 0) {
            fprintf(stderr, "FAIL: qos ccmp header key_id/ExtIV mismatch tid=%u\n", tid);
            return 1;
        }
        if (!dde_ccmp_decrypt(tk, enc, qenc_len, dec, &qdec_len, &qdec_pn)) {
            fprintf(stderr, "FAIL: qos ccmp_decrypt failed tid=%u\n", tid);
            return 1;
        }
        if (qdec_len != 26 + plen || qdec_pn != pn ||
            dec[24] != tid || memcmp(dec + 26, plain, plen) != 0) {
            fprintf(stderr, "FAIL: qos ccmp roundtrip mismatch tid=%u\n", tid);
            return 1;
        }

        /* Tampering QoS Control TID bits (bits 0..3) MUST fail MIC! */
        enc[24] ^= 0x01u;
        if (dde_ccmp_decrypt(tk, enc, qenc_len, dec, &qdec_len, &qdec_pn)) {
            fprintf(stderr, "FAIL: qos ccmp accepted tampered TID bit 0 (tid=%u)\n", tid);
            return 1;
        }
        enc[24] ^= 0x01u;

        enc[24] ^= 0x08u;
        if (dde_ccmp_decrypt(tk, enc, qenc_len, dec, &qdec_len, &qdec_pn)) {
            fprintf(stderr, "FAIL: qos ccmp accepted tampered TID bit 3 (tid=%u)\n", tid);
            return 1;
        }
        enc[24] ^= 0x08u;

        /* Clearing QoS bit in FC[0] (trying to parse 26B QoS as 24B Data) MUST fail! */
        enc[0] ^= 0x80u;
        if (dde_ccmp_decrypt(tk, enc, qenc_len, dec, &qdec_len, &qdec_pn)) {
            fprintf(stderr, "FAIL: qos ccmp accepted QoS-stripped FC (tid=%u)\n", tid);
            return 1;
        }
        enc[0] ^= 0x80u;

        /* Clearing ExtIV bit MUST fail! */
        enc[29] &= (uint8_t)~0x20u;
        if (dde_ccmp_decrypt(tk, enc, qenc_len, dec, &qdec_len, &qdec_pn)) {
            fprintf(stderr, "FAIL: qos ccmp accepted missing ExtIV (tid=%u)\n", tid);
            return 1;
        }
        enc[29] |= 0x20u;
    }

    /* 4-address WDS and +HTC/Order frames MUST be rejected by CCMP */
    {
        uint8_t bad_hdr[26];
        memset(bad_hdr, 0, sizeof(bad_hdr));
        bad_hdr[0] = 0x88;
        bad_hdr[1] = 0x03; /* ToDS | FromDS (4-addr WDS) */
        if (dde_ccmp_encrypt(tk, 0, 1, bad_hdr, plain, 32, enc, &dummy_len)) {
            fprintf(stderr, "FAIL: ccmp_encrypt accepted 4-addr WDS\n");
            return 1;
        }
        bad_hdr[1] = 0x82; /* Order/+HTC */
        if (dde_ccmp_encrypt(tk, 0, 1, bad_hdr, plain, 32, enc, &dummy_len)) {
            fprintf(stderr, "FAIL: ccmp_encrypt accepted +HTC/Order\n");
            return 1;
        }
    }

    /* 1e. RFC 3394 AES Key Wrap / Unwrap boundary & tamper torture */
    uint8_t kw_in[256], kw_out[264], kw_dec[256];
    size_t kw_olen = 0, kw_dlen = 0;
    /* Invalid lengths must fail */
    static const size_t bad_wrap_lens[] = { 0, 1, 7, 8, 15, 17, 23, 25 };
    for (size_t i = 0; i < sizeof(bad_wrap_lens) / sizeof(bad_wrap_lens[0]); i++) {
        if (dde_aes128_key_wrap(kek, kw_in, bad_wrap_lens[i], kw_out, &kw_olen)) {
            fprintf(stderr, "FAIL: aes_key_wrap accepted bad len=%zu\n", bad_wrap_lens[i]);
            return 1;
        }
    }
    static const size_t bad_unwrap_lens[] = { 0, 8, 16, 23, 25, 31 };
    for (size_t i = 0; i < sizeof(bad_unwrap_lens) / sizeof(bad_unwrap_lens[0]); i++) {
        if (dde_aes128_key_unwrap(kek, kw_out, bad_unwrap_lens[i], kw_dec, &kw_dlen)) {
            fprintf(stderr, "FAIL: aes_key_unwrap accepted bad len=%zu\n", bad_unwrap_lens[i]);
            return 1;
        }
    }
    for (size_t klen = 16; klen <= 128; klen += 8) {
        fill_rand(kw_in, klen);
        if (!dde_aes128_key_wrap(kek, kw_in, klen, kw_out, &kw_olen) || kw_olen != klen + 8) {
            fprintf(stderr, "FAIL: aes_key_wrap failed klen=%zu\n", klen);
            return 1;
        }
        if (!dde_aes128_key_unwrap(kek, kw_out, kw_olen, kw_dec, &kw_dlen) ||
            kw_dlen != klen || memcmp(kw_in, kw_dec, klen) != 0) {
            fprintf(stderr, "FAIL: aes_key_unwrap roundtrip failed klen=%zu\n", klen);
            return 1;
        }
        /* Flip every byte of wrapped blob -> MUST fail integrity IV check */
        for (size_t pos = 0; pos < kw_olen; pos++) {
            kw_out[pos] ^= 0x40;
            if (dde_aes128_key_unwrap(kek, kw_out, kw_olen, kw_dec, &kw_dlen)) {
                fprintf(stderr, "FAIL: aes_key_unwrap accepted tampered blob klen=%zu pos=%zu\n",
                        klen, pos);
                return 1;
            }
            kw_out[pos] ^= 0x40;
        }
    }

    printf("PASS: wpa2 adversarial torture (CCMP bit-flip/bounds/fuzz + AES-KW)\n");
    return 0;
}

/* ==========================================================================
 * 2. Adversarial ELF64 Loader Torture (with PROT_NONE guard pages!)
 * ========================================================================== */
#define MAX_MOCK_ALLOCS 256
struct mock_alloc {
    void  *raw_map;
    void  *user_ptr;
    size_t total_map_len;
    size_t pages;
    int    used;
};

static struct mock_alloc g_mock_allocs[MAX_MOCK_ALLOCS];
static size_t g_live_pages = 0;

static EFI_STATUS EFIAPI mock_alloc_pages(EFI_ALLOCATE_TYPE type, EFI_MEMORY_TYPE mtype,
                                          UINTN pages, EFI_PHYSICAL_ADDRESS *memory) {
    (void)type; (void)mtype;
    if (!memory || pages == 0 || pages > 4096) return EFI_OUT_OF_RESOURCES;
    size_t slot = MAX_MOCK_ALLOCS;
    for (size_t i = 0; i < MAX_MOCK_ALLOCS; i++) {
        if (!g_mock_allocs[i].used) { slot = i; break; }
    }
    if (slot == MAX_MOCK_ALLOCS) return EFI_OUT_OF_RESOURCES;

    /* Surround the allocation with PROT_NONE guard pages so ANY 1-byte OOB kills us! */
    size_t body = (size_t)pages * 4096u;
    size_t total = body + 8192u;
    uint8_t *raw = (uint8_t *)mmap(NULL, total, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (raw == MAP_FAILED) return EFI_OUT_OF_RESOURCES;
    if (mprotect(raw + 4096u, body, PROT_READ | PROT_WRITE) != 0) {
        munmap(raw, total);
        return EFI_OUT_OF_RESOURCES;
    }
    g_mock_allocs[slot].raw_map = raw;
    g_mock_allocs[slot].user_ptr = raw + 4096u;
    g_mock_allocs[slot].total_map_len = total;
    g_mock_allocs[slot].pages = (size_t)pages;
    g_mock_allocs[slot].used = 1;
    g_live_pages += (size_t)pages;
    *memory = (EFI_PHYSICAL_ADDRESS)(uintptr_t)(raw + 4096u);
    return EFI_SUCCESS;
}

static EFI_STATUS EFIAPI mock_free_pages(EFI_PHYSICAL_ADDRESS memory, UINTN pages) {
    void *ptr = (void *)(uintptr_t)memory;
    for (size_t i = 0; i < MAX_MOCK_ALLOCS; i++) {
        if (g_mock_allocs[i].used && g_mock_allocs[i].user_ptr == ptr) {
            if (g_mock_allocs[i].pages != (size_t)pages) {
                fprintf(stderr, "FAIL: FreePages size mismatch (%zu != %zu)\n",
                        (size_t)pages, g_mock_allocs[i].pages);
                abort();
            }
            munmap(g_mock_allocs[i].raw_map, g_mock_allocs[i].total_map_len);
            g_live_pages -= g_mock_allocs[i].pages;
            g_mock_allocs[i].used = 0;
            return EFI_SUCCESS;
        }
    }
    fprintf(stderr, "FAIL: FreePages on unknown pointer %p\n", ptr);
    abort();
}

typedef struct {
    uint8_t  e_ident[16];
    uint16_t e_type, e_machine;
    uint32_t e_version;
    uint64_t e_entry, e_phoff, e_shoff;
    uint32_t e_flags;
    uint16_t e_ehsize, e_phentsize, e_phnum, e_shentsize, e_shnum, e_shstrndx;
} test_ehdr_t;

typedef struct {
    uint32_t p_type, p_flags;
    uint64_t p_offset, p_vaddr, p_paddr, p_filesz, p_memsz, p_align;
} test_phdr_t;

static void build_valid_minimal_elf(uint8_t *buf, size_t cap, size_t *out_len) {
    memset(buf, 0, cap);
    test_ehdr_t eh = { 0 };
    eh.e_ident[0] = 0x7f; eh.e_ident[1] = 'E'; eh.e_ident[2] = 'L'; eh.e_ident[3] = 'F';
    eh.e_ident[4] = 2; eh.e_ident[5] = 1; eh.e_ident[6] = 1;
    eh.e_type = 3;      /* ET_DYN */
    eh.e_machine = 62;  /* EM_X86_64 */
    eh.e_version = 1;
    eh.e_entry = 0x1000;
    eh.e_phoff = sizeof(test_ehdr_t);
    eh.e_ehsize = sizeof(test_ehdr_t);
    eh.e_phentsize = sizeof(test_phdr_t);
    eh.e_phnum = 2;

    /* Layout inside 2 pages (0x1000..0x3000):
     *   0x1000: code/data + reloc target at 0x1080
     *   0x1100: PT_DYNAMIC (4 entries = 64B)
     *   0x1200: RELA table (1 R_X86_64_RELATIVE entry = 24B)
     */
    test_phdr_t ph[2];
    memset(ph, 0, sizeof(ph));
    ph[0].p_type = 1; /* PT_LOAD */
    ph[0].p_offset = 0x200;
    ph[0].p_vaddr = 0x1000;
    ph[0].p_filesz = 0x400;
    ph[0].p_memsz = 0x1800;
    ph[0].p_align = 0x1000;

    ph[1].p_type = 2; /* PT_DYNAMIC */
    ph[1].p_offset = 0x300;
    ph[1].p_vaddr = 0x1100;
    ph[1].p_filesz = 64;
    ph[1].p_memsz = 64;

    Elf64_Dyn dyn[4] = {
        { DT_RELA,    0x1200 },
        { DT_RELASZ,  sizeof(Elf64_Rela) },
        { DT_RELAENT, sizeof(Elf64_Rela) },
        { DT_NULL,    0 },
    };
    Elf64_Rela rel = {
        .r_offset = 0x1080,
        .r_info   = R_X86_64_RELATIVE,
        .r_addend = 0x1040,
    };

    memcpy(buf, &eh, sizeof(eh));
    memcpy(buf + eh.e_phoff, ph, sizeof(ph));
    memcpy(buf + 0x300, dyn, sizeof(dyn));
    memcpy(buf + 0x400, &rel, sizeof(rel));
    *out_len = 0x600;
}

static int test_elf_adversarial(void) {
    EFI_BOOT_SERVICES bs;
    memset(&bs, 0, sizeof(bs));
    bs.AllocatePages = mock_alloc_pages;
    bs.FreePages = mock_free_pages;

    uint8_t base_elf[2048];
    size_t base_len = 0;
    build_valid_minimal_elf(base_elf, sizeof(base_elf), &base_len);

    /* Sanity: valid ELF loads, relocates cleanly, and unloads with 0 leaked pages */
    struct udrv_loaded_elf loaded;
    if (udrv_elf_load(&bs, base_elf, base_len, &loaded) != 0) {
        fprintf(stderr, "FAIL: valid minimal ELF failed to load\n");
        return 1;
    }
    uint64_t reloc_val = 0;
    memcpy(&reloc_val, loaded.base + 0x80, sizeof(reloc_val));
    uint64_t expected_val = (uint64_t)((uintptr_t)loaded.base - 0x1000u) + 0x1040u;
    if (reloc_val != expected_val) {
        fprintf(stderr, "FAIL: relocation mismatch 0x%llx != 0x%llx\n",
                (unsigned long long)reloc_val, (unsigned long long)expected_val);
        return 1;
    }
    udrv_elf_unload(&loaded);
    if (g_live_pages != 0) {
        fprintf(stderr, "FAIL: leaked %zu pages after valid unload\n", g_live_pages);
        return 1;
    }

    /* Handcrafted exploit cases — EVERY ONE must fail cleanly with 0 leaked pages! */
    uint8_t evil[2048];
    #define MUST_REJECT(label) do { \
        if (udrv_elf_load(&bs, evil, base_len, &loaded) == 0) { \
            fprintf(stderr, "FAIL: ELF loader accepted %s!\n", (label)); \
            udrv_elf_unload(&loaded); \
            return 1; \
        } \
        if (g_live_pages != 0) { \
            fprintf(stderr, "FAIL: ELF loader leaked %zu pages on %s!\n", g_live_pages, (label)); \
            return 1; \
        } \
    } while (0)

    /* 1. NULL / empty / truncated */
    if (udrv_elf_load(&bs, base_elf, 0, &loaded) == 0 ||
        udrv_elf_load(&bs, base_elf, 16, &loaded) == 0 ||
        udrv_elf_load(NULL, base_elf, base_len, &loaded) == 0) {
        fprintf(stderr, "FAIL: ELF loader accepted NULL/truncated input\n");
        return 1;
    }

    /* 2. ET_EXEC instead of ET_DYN */
    memcpy(evil, base_elf, base_len);
    ((test_ehdr_t *)evil)->e_type = 2;
    MUST_REJECT("ET_EXEC");

    /* 3. Wrong arch (ARM64) */
    memcpy(evil, base_elf, base_len);
    ((test_ehdr_t *)evil)->e_machine = 183;
    MUST_REJECT("EM_AARCH64");

    /* 4. p_filesz > p_memsz */
    memcpy(evil, base_elf, base_len);
    ((test_phdr_t *)(evil + sizeof(test_ehdr_t)))[0].p_filesz = 0x2000;
    MUST_REJECT("p_filesz > p_memsz");

    /* 5. p_offset + p_filesz integer overflow */
    memcpy(evil, base_elf, base_len);
    ((test_phdr_t *)(evil + sizeof(test_ehdr_t)))[0].p_offset = UINT64_MAX - 16;
    MUST_REJECT("p_offset overflow");

    /* 6. p_vaddr + p_memsz integer overflow */
    memcpy(evil, base_elf, base_len);
    ((test_phdr_t *)(evil + sizeof(test_ehdr_t)))[0].p_vaddr = UINT64_MAX - 0x100;
    MUST_REJECT("p_vaddr + p_memsz overflow");

    /* 7. Huge p_memsz span wraparound (UINT64_MAX - 10) */
    memcpy(evil, base_elf, base_len);
    ((test_phdr_t *)(evil + sizeof(test_ehdr_t)))[0].p_vaddr = 0;
    ((test_phdr_t *)(evil + sizeof(test_ehdr_t)))[0].p_memsz = UINT64_MAX - 10;
    MUST_REJECT("huge p_memsz wraparound");

    /* 8. e_entry outside loadable range */
    memcpy(evil, base_elf, base_len);
    ((test_ehdr_t *)evil)->e_entry = 0x999999;
    MUST_REJECT("e_entry OOB");

    /* 9. Forbidden R_X86_64_GLOB_DAT relocation */
    memcpy(evil, base_elf, base_len);
    ((Elf64_Rela *)(evil + 0x400))->r_info = 6; /* R_X86_64_GLOB_DAT */
    MUST_REJECT("R_X86_64_GLOB_DAT");

    /* 10. Relocation target r_offset out-of-bounds (right at mapped_len - 4!) */
    memcpy(evil, base_elf, base_len);
    ((Elf64_Rela *)(evil + 0x400))->r_offset = 0x1000 + 0x2000 - 4;
    MUST_REJECT("r_offset straddling end guard page");

    /* 11. Malicious DT_RELASZ = UINT64_MAX */
    memcpy(evil, base_elf, base_len);
    ((Elf64_Dyn *)(evil + 0x300))[1].d_val = UINT64_MAX;
    MUST_REJECT("DT_RELASZ = UINT64_MAX");

    /* 12. Malicious DT_RELA before base_vaddr */
    memcpy(evil, base_elf, base_len);
    ((Elf64_Dyn *)(evil + 0x300))[0].d_val = 0x100;
    MUST_REJECT("DT_RELA < base_vaddr");

    /* 13. Malicious PT_DYNAMIC dyn_memsz OOB */
    memcpy(evil, base_elf, base_len);
    ((test_phdr_t *)(evil + sizeof(test_ehdr_t)))[1].p_memsz = 0x100000;
    MUST_REJECT("PT_DYNAMIC dyn_memsz OOB");

    /* 14. Extreme r_addend = INT64_MAX (must NOT trigger signed-overflow UB!) */
    memcpy(evil, base_elf, base_len);
    ((Elf64_Rela *)(evil + 0x400))->r_addend = INT64_MAX;
    if (udrv_elf_load(&bs, evil, base_len, &loaded) != 0) {
        fprintf(stderr, "FAIL: valid extreme r_addend rejected unexpectedly\n");
        return 1;
    }
    udrv_elf_unload(&loaded);
    if (g_live_pages != 0) {
        fprintf(stderr, "FAIL: leaked pages after extreme r_addend\n");
        return 1;
    }

    /* 15. 2,000 deterministic random mutations of valid ELF — zero crashes, zero leaks! */
    for (int iter = 0; iter < 2000; iter++) {
        memcpy(evil, base_elf, base_len);
        size_t nflips = 1 + (size_t)(xorshift64() % 12);
        for (size_t f = 0; f < nflips; f++) {
            size_t pos = (size_t)(xorshift64() % base_len);
            evil[pos] ^= (uint8_t)(1u << (xorshift64() & 7));
        }
        size_t flen = (iter % 5 == 0) ? (size_t)(xorshift64() % base_len) : base_len;
        if (udrv_elf_load(&bs, evil, flen, &loaded) == 0) {
            udrv_elf_unload(&loaded);
        }
        if (g_live_pages != 0) {
            fprintf(stderr, "FAIL: fuzz iter %d leaked %zu pages!\n", iter, g_live_pages);
            return 1;
        }
    }

    printf("PASS: ELF64 adversarial & fuzz torture (14 exploits + 2000 mutated ELFs, guard pages, 0 leaks)\n");
    return 0;
}

int main(void) {
    if (test_wpa2_adversarial() != 0) return 1;
    if (test_elf_adversarial() != 0) return 1;
    printf("ALL ADVERSARIAL CRYPTO + ELF TORTURE TESTS PASSED\n");
    return 0;
}
