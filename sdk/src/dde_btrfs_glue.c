/* SPDX-License-Identifier: GPL-2.0
 *
 * Thin read-only glue for upstream Linux fs/btrfs in UEFI DDE.
 * Provides:
 *   - Real crypto_shash backend for crc32c, xxhash64, sha256, blake2b-256
 *   - Real xarray / radix_tree associative maps (used for extent_buffer & root caches)
 *   - Block device open & anonymous superblock mount helpers for btrfs_get_tree_subvol
 *   - Stubs for write-only / scrub / send / qgroup / zoned / ioctl / sysfs / raid56 /
 *     defrag / balance / relocation / delayed-ref / free-space-cache write paths.
 */
#include <dde_btrfs_compat.h>
#include <crypto/hash.h>
#include <linux/xxhash.h>

/* ============================================================================
 * 1. Real crypto_shash (crc32c, xxhash64, sha256, blake2b-256)
 * ============================================================================ */

/* ---- SHA-256 ---- */
struct dde_sha256_ctx {
    u32 state[8];
    u64 count;
    u8 buf[64];
};

static const u32 sha256_k[64] = {
    0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
    0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
    0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
    0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
    0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
    0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
    0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
    0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
    0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
    0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
    0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
    0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
    0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
    0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
    0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
    0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static inline u32 sha_rotr32(u32 x, unsigned int n) { return (x >> n) | (x << (32 - n)); }

static void dde_sha256_transform(u32 state[8], const u8 block[64]) {
    u32 w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = ((u32)block[i * 4] << 24) | ((u32)block[i * 4 + 1] << 16) |
               ((u32)block[i * 4 + 2] << 8) | (u32)block[i * 4 + 3];
    }
    for (int i = 16; i < 64; i++) {
        u32 s0 = sha_rotr32(w[i - 15], 7) ^ sha_rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        u32 s1 = sha_rotr32(w[i - 2], 17) ^ sha_rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    u32 a = state[0], b = state[1], c = state[2], d = state[3];
    u32 e = state[4], f = state[5], g = state[6], h = state[7];
    for (int i = 0; i < 64; i++) {
        u32 S1 = sha_rotr32(e, 6) ^ sha_rotr32(e, 11) ^ sha_rotr32(e, 25);
        u32 ch = (e & f) ^ ((~e) & g);
        u32 t1 = h + S1 + ch + sha256_k[i] + w[i];
        u32 S0 = sha_rotr32(a, 2) ^ sha_rotr32(a, 13) ^ sha_rotr32(a, 22);
        u32 maj = (a & b) ^ (a & c) ^ (b & c);
        u32 t2 = S0 + maj;
        h = g; g = f; f = e; e = d + t1;
        d = c; c = b; b = a; a = t1 + t2;
    }
    state[0] += a; state[1] += b; state[2] += c; state[3] += d;
    state[4] += e; state[5] += f; state[6] += g; state[7] += h;
}

static void dde_sha256_init(struct dde_sha256_ctx *ctx) {
    ctx->state[0] = 0x6a09e667u; ctx->state[1] = 0xbb67ae85u;
    ctx->state[2] = 0x3c6ef372u; ctx->state[3] = 0xa54ff53au;
    ctx->state[4] = 0x510e527fu; ctx->state[5] = 0x9b05688cu;
    ctx->state[6] = 0x1f83d9abu; ctx->state[7] = 0x5be0cd19u;
    ctx->count = 0;
}

static void dde_sha256_update(struct dde_sha256_ctx *ctx, const u8 *data, size_t len) {
    size_t idx = (size_t)(ctx->count & 63u);
    ctx->count += len;
    if (idx && idx + len >= 64) {
        size_t take = 64 - idx;
        memcpy(ctx->buf + idx, data, take);
        dde_sha256_transform(ctx->state, ctx->buf);
        data += take;
        len -= take;
        idx = 0;
    }
    while (len >= 64) {
        dde_sha256_transform(ctx->state, data);
        data += 64;
        len -= 64;
    }
    if (len) memcpy(ctx->buf + idx, data, len);
}

static void dde_sha256_final(struct dde_sha256_ctx *ctx, u8 out[32]) {
    u64 bits = ctx->count * 8u;
    u8 pad = 0x80;
    dde_sha256_update(ctx, &pad, 1);
    u8 zero = 0;
    while ((ctx->count & 63u) != 56u) dde_sha256_update(ctx, &zero, 1);
    u8 len_be[8];
    for (int i = 0; i < 8; i++) len_be[i] = (u8)(bits >> (56 - i * 8));
    dde_sha256_update(ctx, len_be, 8);
    for (int i = 0; i < 8; i++) {
        out[i * 4]     = (u8)(ctx->state[i] >> 24);
        out[i * 4 + 1] = (u8)(ctx->state[i] >> 16);
        out[i * 4 + 2] = (u8)(ctx->state[i] >> 8);
        out[i * 4 + 3] = (u8)(ctx->state[i]);
    }
}

/* ---- BLAKE2b-256 ---- */
struct dde_blake2b_ctx {
    u64 h[8];
    u64 t[2];
    u8 buf[128];
    size_t buflen;
};

static const u64 blake2b_iv[8] = {
    0x6a09e667f3bcc908ULL, 0xbb67ae8584caa73bULL,
    0x3c6ef372fe94f82bULL, 0xa54ff53a5f1d36f1ULL,
    0x510e527fade682d1ULL, 0x9b05688c2b3e6c1fULL,
    0x1f83d9abfb41bd6bULL, 0x5be0cd19137e2179ULL
};

static const u8 blake2b_sigma[12][16] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,15 },
    {14,10, 4, 8, 9,15,13, 6, 1,12, 0, 2,11, 7, 5, 3 },
    {11, 8,12, 0, 5, 2,15,13,10,14, 3, 6, 7, 1, 9, 4 },
    { 7, 9, 3, 1,13,12,11,14, 2, 6, 5,10, 4, 0,15, 8 },
    { 9, 0, 5, 7, 2, 4,10,15,14, 1,11,12, 6, 8, 3,13 },
    { 2,12, 6,10, 0,11, 8, 3, 4,13, 7, 5,15,14, 1, 9 },
    {12, 5, 1,15,14,13, 4,10, 0, 7, 6, 3, 9, 2, 8,11 },
    {13,11, 7,14,12, 1, 3, 9, 5, 0,15, 4, 8, 6, 2,10 },
    { 6,15,14, 9,11, 3, 0, 8,12, 2,13, 7, 1, 4,10, 5 },
    {10, 2, 8, 4, 7, 6, 1, 5,15,11, 9,14, 3,12,13, 0 },
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,15 },
    {14,10, 4, 8, 9,15,13, 6, 1,12, 0, 2,11, 7, 5, 3 }
};

static inline u64 b2_rotr64(u64 x, unsigned int n) { return (x >> n) | (x << (64 - n)); }

static void dde_blake2b_compress(struct dde_blake2b_ctx *ctx, const u8 block[128], bool last) {
    u64 m[16], v[16];
    for (int i = 0; i < 16; i++) {
        memcpy(&m[i], block + i * 8, 8);
    }
    for (int i = 0; i < 8; i++) {
        v[i] = ctx->h[i];
        v[i + 8] = blake2b_iv[i];
    }
    v[12] ^= ctx->t[0];
    v[13] ^= ctx->t[1];
    if (last) v[14] = ~v[14];

#define B2_G(r, i, a, b, c, d) do { \
    a = a + b + m[blake2b_sigma[r][2 * i + 0]]; \
    d = b2_rotr64(d ^ a, 32); \
    c = c + d; \
    b = b2_rotr64(b ^ c, 24); \
    a = a + b + m[blake2b_sigma[r][2 * i + 1]]; \
    d = b2_rotr64(d ^ a, 16); \
    c = c + d; \
    b = b2_rotr64(b ^ c, 63); \
} while (0)

    for (int r = 0; r < 12; r++) {
        B2_G(r, 0, v[0], v[4], v[8],  v[12]);
        B2_G(r, 1, v[1], v[5], v[9],  v[13]);
        B2_G(r, 2, v[2], v[6], v[10], v[14]);
        B2_G(r, 3, v[3], v[7], v[11], v[15]);
        B2_G(r, 4, v[0], v[5], v[10], v[15]);
        B2_G(r, 5, v[1], v[6], v[11], v[12]);
        B2_G(r, 6, v[2], v[7], v[8],  v[13]);
        B2_G(r, 7, v[3], v[4], v[9],  v[14]);
    }
#undef B2_G

    for (int i = 0; i < 8; i++) ctx->h[i] ^= v[i] ^ v[i + 8];
}

static void dde_blake2b_init256(struct dde_blake2b_ctx *ctx) {
    memset(ctx, 0, sizeof(*ctx));
    for (int i = 0; i < 8; i++) ctx->h[i] = blake2b_iv[i];
    ctx->h[0] ^= 0x01010000ULL ^ 32ULL; /* digest_len=32, fanout=1, depth=1 */
}

static void dde_blake2b_update(struct dde_blake2b_ctx *ctx, const u8 *in, size_t inlen) {
    while (inlen > 0) {
        if (ctx->buflen == 128) {
            ctx->t[0] += 128;
            if (ctx->t[0] < 128) ctx->t[1]++;
            dde_blake2b_compress(ctx, ctx->buf, false);
            ctx->buflen = 0;
        }
        size_t take = 128 - ctx->buflen;
        if (take > inlen) take = inlen;
        memcpy(ctx->buf + ctx->buflen, in, take);
        ctx->buflen += take;
        in += take;
        inlen -= take;
    }
}

static void dde_blake2b_final256(struct dde_blake2b_ctx *ctx, u8 out[32]) {
    ctx->t[0] += ctx->buflen;
    if (ctx->t[0] < ctx->buflen) ctx->t[1]++;
    if (ctx->buflen < 128) memset(ctx->buf + ctx->buflen, 0, 128 - ctx->buflen);
    dde_blake2b_compress(ctx, ctx->buf, true);
    memcpy(out, ctx->h, 32);
}

struct crypto_shash *crypto_alloc_shash(const char *alg_name, u32 type, u32 mask) {
    (void)type; (void)mask;
    if (!alg_name) return ERR_PTR(-EINVAL);
    struct crypto_shash *tfm = kzalloc(sizeof(*tfm), GFP_KERNEL);
    if (!tfm) return ERR_PTR(-ENOMEM);
    if (strcmp(alg_name, "crc32c") == 0) {
        tfm->alg = DDE_SHASH_CRC32C;
        tfm->driver_name = "crc32c-dde";
        tfm->digestsize = 4;
        tfm->descsize = sizeof(u32);
    } else if (strcmp(alg_name, "xxhash64") == 0) {
        tfm->alg = DDE_SHASH_XXHASH64;
        tfm->driver_name = "xxhash64-dde";
        tfm->digestsize = 8;
        tfm->descsize = sizeof(struct xxh64_state);
    } else if (strcmp(alg_name, "sha256") == 0) {
        tfm->alg = DDE_SHASH_SHA256;
        tfm->driver_name = "sha256-dde";
        tfm->digestsize = 32;
        tfm->descsize = sizeof(struct dde_sha256_ctx);
    } else if (strcmp(alg_name, "blake2b-256") == 0) {
        tfm->alg = DDE_SHASH_BLAKE2B_256;
        tfm->driver_name = "blake2b-256-dde";
        tfm->digestsize = 32;
        tfm->descsize = sizeof(struct dde_blake2b_ctx);
    } else {
        kfree(tfm);
        return ERR_PTR(-ENOENT);
    }
    return tfm;
}

void crypto_free_shash(struct crypto_shash *tfm) {
    kfree(tfm);
}

int crypto_shash_init(struct shash_desc *desc) {
    if (!desc || !desc->tfm) return -EINVAL;
    switch (desc->tfm->alg) {
    case DDE_SHASH_CRC32C:
        *(u32 *)shash_desc_ctx(desc) = ~0u;
        return 0;
    case DDE_SHASH_XXHASH64:
        xxh64_reset((struct xxh64_state *)shash_desc_ctx(desc), 0);
        return 0;
    case DDE_SHASH_SHA256:
        dde_sha256_init((struct dde_sha256_ctx *)shash_desc_ctx(desc));
        return 0;
    case DDE_SHASH_BLAKE2B_256:
        dde_blake2b_init256((struct dde_blake2b_ctx *)shash_desc_ctx(desc));
        return 0;
    }
    return -EINVAL;
}

int crypto_shash_update(struct shash_desc *desc, const u8 *data, unsigned int len) {
    if (!desc || !desc->tfm) return -EINVAL;
    switch (desc->tfm->alg) {
    case DDE_SHASH_CRC32C: {
        u32 *crc = (u32 *)shash_desc_ctx(desc);
        *crc = crc32c(*crc, data, len);
        return 0;
    }
    case DDE_SHASH_XXHASH64:
        xxh64_update((struct xxh64_state *)shash_desc_ctx(desc), data, len);
        return 0;
    case DDE_SHASH_SHA256:
        dde_sha256_update((struct dde_sha256_ctx *)shash_desc_ctx(desc), data, len);
        return 0;
    case DDE_SHASH_BLAKE2B_256:
        dde_blake2b_update((struct dde_blake2b_ctx *)shash_desc_ctx(desc), data, len);
        return 0;
    }
    return -EINVAL;
}

int crypto_shash_final(struct shash_desc *desc, u8 *out) {
    if (!desc || !desc->tfm || !out) return -EINVAL;
    switch (desc->tfm->alg) {
    case DDE_SHASH_CRC32C: {
        u32 v = ~(*(u32 *)shash_desc_ctx(desc));
        memcpy(out, &v, 4);
        return 0;
    }
    case DDE_SHASH_XXHASH64: {
        u64 v = xxh64_digest((struct xxh64_state *)shash_desc_ctx(desc));
        memcpy(out, &v, 8);
        return 0;
    }
    case DDE_SHASH_SHA256:
        dde_sha256_final((struct dde_sha256_ctx *)shash_desc_ctx(desc), out);
        return 0;
    case DDE_SHASH_BLAKE2B_256:
        dde_blake2b_final256((struct dde_blake2b_ctx *)shash_desc_ctx(desc), out);
        return 0;
    }
    return -EINVAL;
}

int crypto_shash_finup(struct shash_desc *desc, const u8 *data, unsigned int len, u8 *out) {
    int rc = crypto_shash_update(desc, data, len);
    if (rc) return rc;
    return crypto_shash_final(desc, out);
}

int crypto_shash_digest(struct shash_desc *desc, const u8 *data, unsigned int len, u8 *out) {
    int rc = crypto_shash_init(desc);
    if (rc) return rc;
    return crypto_shash_finup(desc, data, len, out);
}

/* ============================================================================
 * 2. Real XArray / Radix-Tree implementation (sorted array by index)
 * ============================================================================ */
static size_t xa_lower_bound(const struct xarray *xa, unsigned long index) {
    size_t lo = 0, hi = xa ? xa->count : 0;
    while (lo < hi) {
        size_t mid = lo + ((hi - lo) >> 1);
        if (xa->items[mid].index < index) lo = mid + 1;
        else hi = mid;
    }
    return lo;
}

void *xa_load(struct xarray *xa, unsigned long index) {
    if (!xa || xa->count == 0) return NULL;
    size_t pos = xa_lower_bound(xa, index);
    if (pos < xa->count && xa->items[pos].index == index)
        return xa->items[pos].entry;
    return NULL;
}

void *__xa_erase(struct xarray *xa, unsigned long index) {
    if (!xa || xa->count == 0) return NULL;
    size_t pos = xa_lower_bound(xa, index);
    if (pos >= xa->count || xa->items[pos].index != index) return NULL;
    void *old = xa->items[pos].entry;
    if (pos + 1 < xa->count) {
        memmove(&xa->items[pos], &xa->items[pos + 1],
                (xa->count - pos - 1) * sizeof(xa->items[0]));
    }
    xa->count--;
    return old;
}

void *xa_erase(struct xarray *xa, unsigned long index) {
    return __xa_erase(xa, index);
}

void *__xa_store(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp) {
    if (!xa) return ERR_PTR(-EINVAL);
    if (!entry) return __xa_erase(xa, index);
    size_t pos = xa_lower_bound(xa, index);
    if (pos < xa->count && xa->items[pos].index == index) {
        void *old = xa->items[pos].entry;
        xa->items[pos].entry = entry;
        return old;
    }
    if (xa->count == xa->cap) {
        size_t new_cap = xa->cap ? xa->cap * 2 : 16;
        struct dde_xa_item *ni = kmalloc(new_cap * sizeof(*ni), gfp);
        if (!ni) return ERR_PTR(-ENOMEM);
        if (xa->items) {
            memcpy(ni, xa->items, xa->count * sizeof(*ni));
            kfree(xa->items);
        }
        xa->items = ni;
        xa->cap = new_cap;
    }
    if (pos < xa->count) {
        memmove(&xa->items[pos + 1], &xa->items[pos],
                (xa->count - pos) * sizeof(xa->items[0]));
    }
    xa->items[pos].index = index;
    xa->items[pos].entry = entry;
    xa->items[pos].marks = 0;
    xa->count++;
    return NULL;
}

void *xa_store(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp) {
    return __xa_store(xa, index, entry, gfp);
}

int __xa_insert(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp) {
    if (!xa) return -EINVAL;
    if (xa_load(xa, index)) return -EEXIST;
    void *r = __xa_store(xa, index, entry, gfp);
    return IS_ERR(r) ? (int)PTR_ERR(r) : 0;
}

int xa_insert(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp) {
    return __xa_insert(xa, index, entry, gfp);
}

void *__xa_cmpxchg(struct xarray *xa, unsigned long index, void *old_e, void *new_e, gfp_t gfp) {
    void *cur = xa_load(xa, index);
    if (cur == old_e) {
        void *r = __xa_store(xa, index, new_e, gfp);
        if (IS_ERR(r)) return r;
    }
    return cur;
}

void *xa_cmpxchg(struct xarray *xa, unsigned long index, void *old_e, void *new_e, gfp_t gfp) {
    return __xa_cmpxchg(xa, index, old_e, new_e, gfp);
}

void __xa_set_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    if (!xa) return;
    size_t pos = xa_lower_bound(xa, index);
    if (pos < xa->count && xa->items[pos].index == index)
        xa->items[pos].marks |= (1u << mark);
}

void xa_set_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    __xa_set_mark(xa, index, mark);
}

void __xa_clear_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    if (!xa) return;
    size_t pos = xa_lower_bound(xa, index);
    if (pos < xa->count && xa->items[pos].index == index)
        xa->items[pos].marks &= ~(1u << mark);
}

void xa_clear_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    __xa_clear_mark(xa, index, mark);
}

bool xa_get_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    if (!xa) return false;
    size_t pos = xa_lower_bound(xa, index);
    if (pos < xa->count && xa->items[pos].index == index)
        return (xa->items[pos].marks & (1u << mark)) != 0;
    return false;
}

bool xa_marked(const struct xarray *xa, xa_mark_t mark) {
    if (!xa) return false;
    unsigned int bit = 1u << mark;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->items[i].marks & bit) return true;
    }
    return false;
}

void *xa_find(struct xarray *xa, unsigned long *indexp, unsigned long max, xa_mark_t filter) {
    if (!xa || !indexp || xa->count == 0) return NULL;
    size_t pos = xa_lower_bound(xa, *indexp);
    while (pos < xa->count && xa->items[pos].index <= max) {
        if (filter == XA_PRESENT || (xa->items[pos].marks & (1u << filter))) {
            *indexp = xa->items[pos].index;
            return xa->items[pos].entry;
        }
        pos++;
    }
    return NULL;
}

void *xa_find_after(struct xarray *xa, unsigned long *indexp, unsigned long max, xa_mark_t filter) {
    if (!xa || !indexp || *indexp == ULONG_MAX) return NULL;
    (*indexp)++;
    return xa_find(xa, indexp, max, filter);
}

void xa_destroy(struct xarray *xa) {
    if (!xa) return;
    kfree(xa->items);
    xa->items = NULL;
    xa->count = 0;
    xa->cap = 0;
}

unsigned int radix_tree_gang_lookup(const struct radix_tree_root *root, void **results,
                                    unsigned long first_index, unsigned int max_items) {
    if (!root || !results || max_items == 0) return 0;
    size_t pos = xa_lower_bound(root, first_index);
    unsigned int n = 0;
    while (pos < root->count && n < max_items) {
        results[n++] = root->items[pos++].entry;
    }
    return n;
}

unsigned int radix_tree_gang_lookup_tag(const struct radix_tree_root *root, void **results,
                                        unsigned long first_index, unsigned int max_items,
                                        unsigned int tag) {
    if (!root || !results || max_items == 0) return 0;
    size_t pos = xa_lower_bound(root, first_index);
    unsigned int n = 0;
    unsigned int bit = 1u << tag;
    while (pos < root->count && n < max_items) {
        if (root->items[pos].marks & bit) {
            results[n++] = root->items[pos].entry;
        }
        pos++;
    }
    return n;
}

/* ============================================================================
 * 3. Block device & anonymous superblock mount helpers for btrfs
 * ============================================================================ */
static struct block_device g_btrfs_bdev;
static struct gendisk      g_btrfs_gendisk;
static struct inode        g_btrfs_bdev_inode;
static struct backing_dev_info g_btrfs_bdi = { .ra_pages = 32, .io_pages = 32 };
static bool                g_btrfs_bdev_inited = false;

static int dde_bdev_read_folio(struct file *file, struct folio *folio) {
    (void)file;
    if (!folio) return -EINVAL;
    u64 off = (u64)folio_pos(folio);
    int rc = dde_host_block_read(off, folio_address(folio), folio_size(folio));
    folio_end_read(folio, rc == 0);
    return rc;
}

static const struct address_space_operations dde_bdev_aops = {
    .read_folio = dde_bdev_read_folio,
};

static int ensure_btrfs_bdev(void) {
    uint64_t byte_size = 0;
    uint32_t blk_size = 512;
    int32_t rc = dde_host_block_info(&byte_size, &blk_size);
    if (rc != 0 || byte_size == 0) return rc ? rc : -ENODEV;

    if (!g_btrfs_bdev_inited) {
        memset(&g_btrfs_bdev, 0, sizeof(g_btrfs_bdev));
        memset(&g_btrfs_gendisk, 0, sizeof(g_btrfs_gendisk));
        inode_init_once(&g_btrfs_bdev_inode);
        memcpy(g_btrfs_gendisk.disk_name, "uefi0", 6);
        g_btrfs_bdev_inode.i_data.a_ops = &dde_bdev_aops;
        g_btrfs_bdev.bd_dev = 1;
        g_btrfs_bdev.bd_disk = &g_btrfs_gendisk;
        g_btrfs_bdev.bd_inode = &g_btrfs_bdev_inode;
        g_btrfs_bdev.bd_mapping = &g_btrfs_bdev_inode.i_data;
        g_btrfs_bdev.bd_read_only = true;
        g_btrfs_bdev_inited = true;
    }
    g_btrfs_bdev_inode.i_size = (loff_t)byte_size;
    g_btrfs_bdev.bd_nr_sectors = byte_size >> SECTOR_SHIFT;
    g_btrfs_bdev.bd_logical_block_size = blk_size ? blk_size : 512u;
    g_btrfs_bdev.bd_block_size = g_btrfs_bdev.bd_logical_block_size;
    return 0;
}

struct file *bdev_file_open_by_path(const char *path, blk_mode_t mode, void *holder,
                                    const struct blk_holder_ops *ops) {
    (void)path; (void)mode; (void)holder; (void)ops;
    int rc = ensure_btrfs_bdev();
    if (rc) return ERR_PTR(rc);
    struct file *f = kzalloc(sizeof(*f), GFP_KERNEL);
    if (!f) return ERR_PTR(-ENOMEM);
    f->private_data = &g_btrfs_bdev;
    f->f_inode = &g_btrfs_bdev_inode;
    f->f_mapping = &g_btrfs_bdev_inode.i_data;
    return f;
}

struct super_block *sget_fc(struct fs_context *fc,
                            int (*test)(struct super_block *, struct fs_context *),
                            int (*set)(struct super_block *, struct fs_context *)) {
    (void)test;
    if (!fc) return ERR_PTR(-EINVAL);
    struct super_block *sb = kzalloc(sizeof(*sb), GFP_KERNEL);
    if (!sb) return ERR_PTR(-ENOMEM);
    sb->s_type = fc->fs_type;
    sb->s_flags = fc->sb_flags | SB_RDONLY;
    sb->s_user_ns = &init_user_ns;
    sb->s_bdi = &g_btrfs_bdi;
    sb->s_maxbytes = MAX_LFS_FILESIZE;
    sb->s_time_gran = 1;
    INIT_LIST_HEAD(&sb->s_inodes);
    init_rwsem(&sb->s_umount);
    down_write(&sb->s_umount);
    if (set) {
        int rc = set(sb, fc);
        if (rc) {
            kfree(sb);
            return ERR_PTR(rc);
        }
    }
    return sb;
}

int set_anon_super_fc(struct super_block *sb, struct fs_context *fc) {
    if (!sb || !fc) return -EINVAL;
    sb->s_fs_info = fc->s_fs_info;
    fc->s_fs_info = NULL;
    sb->s_dev = 1;
    return 0;
}

void kill_anon_super(struct super_block *sb) {
    kill_block_super(sb);
}

void deactivate_locked_super(struct super_block *s) {
    if (!s) return;
    up_write(&s->s_umount);
    kill_anon_super(s);
    kfree(s);
}

struct fs_context *vfs_dup_fs_context(struct fs_context *src_fc) {
    if (!src_fc) return ERR_PTR(-EINVAL);
    struct fs_context *dup = kzalloc(sizeof(*dup), GFP_KERNEL);
    if (!dup) return ERR_PTR(-ENOMEM);
    *dup = *src_fc;
    dup->s_fs_info = NULL;
    dup->root = NULL;
    if (dup->ops && dup->ops->dup) {
        int rc = dup->ops->dup(dup, src_fc);
        if (rc) {
            kfree(dup);
            return ERR_PTR(rc);
        }
    }
    return dup;
}

void put_fs_context(struct fs_context *fc) {
    if (!fc) return;
    if (fc->ops && fc->ops->free) fc->ops->free(fc);
    kfree(fc);
}

struct vfsmount *vfs_create_mount(struct fs_context *fc) {
    if (!fc || !fc->root) return ERR_PTR(-EINVAL);
    struct vfsmount *mnt = kzalloc(sizeof(*mnt), GFP_KERNEL);
    if (!mnt) return ERR_PTR(-ENOMEM);
    mnt->mnt_root = dget(fc->root);
    mnt->mnt_sb = fc->root->d_sb;
    return mnt;
}

struct dentry *mount_subtree(struct vfsmount *m, const char *name) {
    if (!m || !m->mnt_root) return ERR_PTR(-EINVAL);
    (void)name;
    struct dentry *root = dget(m->mnt_root);
    mntput(m);
    return root;
}

void mntput(struct vfsmount *mnt) {
    if (!mnt) return;
    if (mnt->mnt_root) dput(mnt->mnt_root);
    kfree(mnt);
}

/* ============================================================================
 * 4. Read-path & init helpers for upstream fs/btrfs
 * ============================================================================ */
#include "ctree.h"
#include "fs.h"
#include "btrfs_inode.h"
#include "volumes.h"
#include "bio.h"
#include "async-thread.h"
#include "ordered-data.h"
#include "delayed-inode.h"
#include "delayed-ref.h"
#include "block-rsv.h"
#include "block-group.h"
#include "space-info.h"
#include "free-space-cache.h"
#include "free-space-tree.h"
#include "discard.h"
#include "transaction.h"
#include "extent-tree.h"
#include "tree-log.h"
#include "tree-mod-log.h"
#include "qgroup.h"
#include "sysfs.h"
#include "dev-replace.h"
#include "relocation.h"
#include "scrub.h"
#include "defrag.h"
#include "backref.h"
#include "raid56.h"
#include "uuid-tree.h"
#include "orphan.h"
#include "export.h"
#include "ioctl.h"
#include "fiemap.h"
#include "direct-io.h"
#include "reflink.h"
#include "print-tree.h"
#include "delalloc-space.h"
#include <linux/zlib.h>
#include <linux/lzo.h>
#include <linux/zstd.h>

static struct cgroup_subsys_state g_blkcg_root_css;
struct cgroup_subsys_state *blkcg_root_css = &g_blkcg_root_css;

const struct inode_operations simple_dir_inode_operations = { 0 };
const struct file_operations simple_dir_operations = { 0 };
const struct export_operations btrfs_export_ops = { 0 };

/* Real bio_split for chunk/stripe-crossing reads */
struct bio *bio_split(struct bio *bio, int sectors, gfp_t gfp, struct bio_set *bs) {
    if (!bio || sectors <= 0) return NULL;
    struct bio *split = bio_alloc_clone(bio->bi_bdev, bio, gfp, bs);
    if (!split) return NULL;
    u32 split_bytes = (u32)sectors << SECTOR_SHIFT;
    bio_trim(split, 0, (sector_t)sectors);
    bio_advance(bio, split_bytes);
    return split;
}

/* Synchronous btrfs workqueue (executes read/endio callbacks immediately) */
struct btrfs_workqueue {
    struct btrfs_fs_info *fs_info;
};

struct btrfs_workqueue *btrfs_alloc_workqueue(struct btrfs_fs_info *fs_info,
                                              const char *name,
                                              unsigned int flags,
                                              int limit_active,
                                              int thresh) {
    (void)name; (void)flags; (void)limit_active; (void)thresh;
    struct btrfs_workqueue *wq = kzalloc(sizeof(*wq), GFP_KERNEL);
    if (wq) wq->fs_info = fs_info;
    return wq;
}

struct btrfs_workqueue *btrfs_alloc_ordered_workqueue(struct btrfs_fs_info *fs_info,
                                                      const char *name,
                                                      unsigned int flags) {
    return btrfs_alloc_workqueue(fs_info, name, flags, 1, 0);
}

void btrfs_init_work(struct btrfs_work *work, btrfs_func_t func,
                     btrfs_ordered_func_t ordered_func) {
    if (!work) return;
    work->func = func;
    work->ordered_func = ordered_func;
    INIT_LIST_HEAD(&work->ordered_list);
}

void btrfs_queue_work(struct btrfs_workqueue *wq, struct btrfs_work *work) {
    if (!work) return;
    work->wq = wq;
    if (work->func) work->func(work);
    if (work->ordered_func) work->ordered_func(work, false);
}

void btrfs_destroy_workqueue(struct btrfs_workqueue *wq) { kfree(wq); }
void btrfs_workqueue_set_max(struct btrfs_workqueue *wq, int max) { (void)wq; (void)max; }
void btrfs_flush_workqueue(struct btrfs_workqueue *wq) { (void)wq; flush_scheduled_work(); }
struct btrfs_fs_info *btrfs_work_owner(const struct btrfs_work *work) {
    return (work && work->wq) ? work->wq->fs_info : NULL;
}

/* Ordered-data range locking (must actually lock io_tree for btrfs_do_readpage!) */
void btrfs_lock_and_flush_ordered_range(struct btrfs_inode *inode, u64 start,
                                        u64 end, struct extent_state **cached_state) {
    struct extent_state *cache = NULL;
    struct extent_state **cachedp = cached_state ? cached_state : &cache;
    btrfs_lock_extent(&inode->io_tree, start, end, cachedp);
    if (!cached_state && cache) refcount_dec(&cache->refs);
}

bool btrfs_try_lock_ordered_range(struct btrfs_inode *inode, u64 start, u64 end,
                                  struct extent_state **cached_state) {
    return btrfs_try_lock_extent(&inode->io_tree, start, end, cached_state);
}

struct btrfs_ordered_extent *btrfs_lookup_first_ordered_extent(struct btrfs_inode *inode, u64 file_offset) {
    (void)inode; (void)file_offset; return NULL;
}

/* Delayed inode / dir read-path contracts */
int btrfs_fill_inode(struct btrfs_inode *inode, u32 *rdev) {
    (void)inode; (void)rdev;
    return -ENOENT; /* not in delayed cache -> read from B-tree! */
}

void btrfs_init_delayed_root(struct btrfs_delayed_root *delayed_root) {
    if (!delayed_root) return;
    memset(delayed_root, 0, sizeof(*delayed_root));
    spin_lock_init(&delayed_root->lock);
    init_waitqueue_head(&delayed_root->wait);
    INIT_LIST_HEAD(&delayed_root->node_list);
    INIT_LIST_HEAD(&delayed_root->prepare_list);
}

bool btrfs_readdir_get_delayed_items(struct btrfs_inode *inode, u64 last_index,
                                     struct list_head *ins_list, struct list_head *del_list) {
    (void)inode; (void)last_index; (void)ins_list; (void)del_list;
    return false;
}

bool btrfs_should_delete_dir_index(const struct list_head *del_list, u64 index) {
    (void)del_list; (void)index; return false;
}

bool btrfs_readdir_delayed_dir_index(struct dir_context *ctx, const struct list_head *ins_list) {
    (void)ctx; (void)ins_list; return false;
}

void btrfs_readdir_put_delayed_items(struct btrfs_inode *inode,
                                     struct list_head *ins_list, struct list_head *del_list) {
    (void)inode; (void)ins_list; (void)del_list;
}

/* Init helpers called during btrfs_init_fs_info / btrfs_alloc_root */
void btrfs_init_block_rsv(struct btrfs_block_rsv *rsv, enum btrfs_rsv_type type) {
    if (!rsv) return;
    memset(rsv, 0, sizeof(*rsv));
    spin_lock_init(&rsv->lock);
    rsv->type = type;
}

void btrfs_init_metadata_block_rsv(struct btrfs_fs_info *fs_info,
                                   struct btrfs_block_rsv *rsv, enum btrfs_rsv_type type) {
    (void)fs_info;
    btrfs_init_block_rsv(rsv, type);
}

void btrfs_init_root_block_rsv(struct btrfs_root *root) {
    if (root) root->block_rsv = NULL;
}

void btrfs_init_free_cluster(struct btrfs_free_cluster *cluster) {
    if (!cluster) return;
    memset(cluster, 0, sizeof(*cluster));
    spin_lock_init(&cluster->lock);
    spin_lock_init(&cluster->refill_lock);
    cluster->root = RB_ROOT;
    INIT_LIST_HEAD(&cluster->block_group_list);
}

void btrfs_discard_init(struct btrfs_fs_info *fs_info) {
    if (!fs_info) return;
    struct btrfs_discard_ctl *dc = &fs_info->discard_ctl;
    memset(dc, 0, sizeof(*dc));
    spin_lock_init(&dc->lock);
    for (int i = 0; i < BTRFS_NR_DISCARD_LISTS; i++)
        INIT_LIST_HEAD(&dc->discard_list[i]);
}

void btrfs_init_async_reclaim_work(struct btrfs_fs_info *fs_info) {
    (void)fs_info;
}

void btrfs_sync_inode_flags_to_i_flags(struct btrfs_inode *inode) {
    if (!inode) return;
    unsigned int new_fl = 0;
    if (inode->flags & BTRFS_INODE_SYNC) new_fl |= S_SYNC;
    if (inode->flags & BTRFS_INODE_IMMUTABLE) new_fl |= S_IMMUTABLE;
    if (inode->flags & BTRFS_INODE_APPEND) new_fl |= S_APPEND;
    if (inode->flags & BTRFS_INODE_NOATIME) new_fl |= S_NOATIME;
    if (inode->flags & BTRFS_INODE_DIRSYNC) new_fl |= S_DIRSYNC;
    if (inode->ro_flags & BTRFS_INODE_RO_VERITY) new_fl |= S_VERITY;
    inode->vfs_inode.i_flags = (inode->vfs_inode.i_flags &
        ~(S_SYNC | S_APPEND | S_IMMUTABLE | S_NOATIME | S_DIRSYNC | S_VERITY)) | new_fl;
}

/* Write-only transaction / allocation / IOCTL / direct-IO / compression-write stubs */
struct btrfs_trans_handle *btrfs_start_transaction(struct btrfs_root *root, unsigned int num_items) {
    (void)root; (void)num_items; return ERR_PTR(-EROFS);
}
struct btrfs_trans_handle *btrfs_start_transaction_fallback_global_rsv(struct btrfs_root *root, unsigned int num_items) {
    (void)root; (void)num_items; return ERR_PTR(-EROFS);
}
struct btrfs_trans_handle *btrfs_join_transaction(struct btrfs_root *root) {
    (void)root; return ERR_PTR(-EROFS);
}
struct btrfs_trans_handle *btrfs_join_transaction_spacecache(struct btrfs_root *root) {
    (void)root; return ERR_PTR(-EROFS);
}
struct btrfs_trans_handle *btrfs_attach_transaction(struct btrfs_root *root) {
    (void)root; return ERR_PTR(-ENOENT);
}
struct btrfs_trans_handle *btrfs_attach_transaction_barrier(struct btrfs_root *root) {
    (void)root; return ERR_PTR(-ENOENT);
}
struct btrfs_trans_handle *btrfs_start_trans_remove_block_group(struct btrfs_fs_info *fs_info, const u64 chunk_offset) {
    (void)fs_info; (void)chunk_offset; return ERR_PTR(-EROFS);
}
struct extent_buffer *btrfs_alloc_tree_block(struct btrfs_trans_handle *trans, struct btrfs_root *root,
                                             u64 parent, u64 root_objectid, const struct btrfs_disk_key *key,
                                             int level, u64 hint, u64 empty_size, u64 reloc_src_root,
                                             enum btrfs_lock_nesting nest) {
    (void)trans; (void)root; (void)parent; (void)root_objectid; (void)key;
    (void)level; (void)hint; (void)empty_size; (void)reloc_src_root; (void)nest;
    return ERR_PTR(-EROFS);
}
struct btrfs_ordered_extent *btrfs_alloc_ordered_extent(struct btrfs_inode *inode, u64 file_offset,
                                                        const struct btrfs_file_extent *file_extent,
                                                        unsigned long flags) {
    (void)inode; (void)file_offset; (void)file_extent; (void)flags;
    return ERR_PTR(-EROFS);
}
struct extent_buffer *btrfs_get_old_root(struct btrfs_root *root, u64 time_seq) {
    (void)root; (void)time_seq; return NULL;
}
struct extent_buffer *btrfs_tree_mod_log_rewind(struct btrfs_fs_info *fs_info,
                                                struct extent_buffer *eb, u64 time_seq) {
    (void)fs_info; (void)time_seq; return eb;
}
struct btrfs_block_group *btrfs_make_block_group(struct btrfs_trans_handle *trans,
                                                 struct btrfs_space_info *space_info,
                                                 u64 type, u64 chunk_offset, u64 size) {
    (void)trans; (void)space_info; (void)type; (void)chunk_offset; (void)size; return ERR_PTR(-EROFS);
}
ssize_t btrfs_direct_read(struct kiocb *iocb, struct iov_iter *to) {
    (void)iocb; (void)to; return -EOPNOTSUPP;
}
ssize_t btrfs_direct_write(struct kiocb *iocb, struct iov_iter *from) {
    (void)iocb; (void)from; return -EROFS;
}
long btrfs_ioctl(struct file *file, unsigned int cmd, unsigned long arg) {
    (void)file; (void)cmd; (void)arg; return -EOPNOTSUPP;
}
loff_t btrfs_remap_file_range(struct file *src_file, loff_t off, struct file *dst_file,
                              loff_t destoff, loff_t len, unsigned int remap_flags) {
    (void)src_file; (void)off; (void)dst_file; (void)destoff; (void)len; (void)remap_flags;
    return -EROFS;
}
int btrfs_fiemap(struct inode *inode, struct fiemap_extent_info *fieinfo, u64 start, u64 len) {
    (void)inode; (void)fieinfo; (void)start; (void)len; return -EOPNOTSUPP;
}
int btrfs_fileattr_get(struct dentry *dentry, struct file_kattr *fa) {
    (void)dentry; (void)fa; return -EOPNOTSUPP;
}
int btrfs_fileattr_set(struct mnt_idmap *idmap, struct dentry *dentry, struct file_kattr *fa) {
    (void)idmap; (void)dentry; (void)fa; return -EROFS;
}
int btrfs_uring_cmd(struct io_uring_cmd *cmd, unsigned int issue_flags) {
    (void)cmd; (void)issue_flags; return -EOPNOTSUPP;
}
bool btrfs_qgroup_enabled(const struct btrfs_fs_info *fs_info) { (void)fs_info; return false; }
int btrfs_read_qgroup_config(struct btrfs_fs_info *fs_info) { (void)fs_info; return 0; }
int btrfs_recover_log_trees(struct btrfs_root *tree_root) { (void)tree_root; return 0; }
bool btrfs_dev_replace_is_ongoing(struct btrfs_dev_replace *dev_replace) { (void)dev_replace; return false; }
int btrfs_should_cancel_balance(const struct btrfs_fs_info *fs_info) { (void)fs_info; return 0; }
bool btrfs_should_end_transaction(struct btrfs_trans_handle *trans) { (void)trans; return false; }
bool btrfs_free_space_cache_v1_active(struct btrfs_fs_info *fs_info) { (void)fs_info; return false; }

/* Compression-write stubs (only decompression is compiled in read-only UEFI mode) */
int lzo1x_1_compress(const unsigned char *src, size_t src_len,
                     unsigned char *dst, size_t *dst_len, void *wrkmem) {
    (void)src; (void)src_len; (void)dst; (void)dst_len; (void)wrkmem; return -EROFS;
}
int zlib_deflate_workspacesize(int windowBits, int memLevel) {
    (void)windowBits; (void)memLevel; return 0;
}
int zlib_deflate_dfltcc_enabled(void) { return 0; }
int zlib_deflateInit2(z_streamp strm, int level, int method, int windowBits, int memLevel, int strategy) {
    (void)strm; (void)level; (void)method; (void)windowBits; (void)memLevel; (void)strategy; return Z_STREAM_ERROR;
}
int zlib_deflate(z_streamp strm, int flush) { (void)strm; (void)flush; return Z_STREAM_ERROR; }
int zlib_deflateEnd(z_streamp strm) { (void)strm; return Z_OK; }
size_t zstd_cstream_workspace_bound(const zstd_compression_parameters *cparams) {
    (void)cparams; return 0;
}
zstd_parameters zstd_get_params(int level, unsigned long long estimated_src_size) {
    (void)level; (void)estimated_src_size;
    zstd_parameters p;
    memset(&p, 0, sizeof(p));
    return p;
}
zstd_cstream *zstd_init_cstream(const zstd_parameters *parameters,
                                unsigned long long pledged_src_size,
                                void *workspace, size_t workspace_size) {
    (void)parameters; (void)pledged_src_size; (void)workspace; (void)workspace_size; return NULL;
}
size_t zstd_compress_stream(zstd_cstream *cstream, zstd_out_buffer *output, zstd_in_buffer *input) {
    (void)cstream; (void)output; (void)input; return (size_t)-1;
}
size_t zstd_end_stream(zstd_cstream *cstream, zstd_out_buffer *output) {
    (void)cstream; (void)output; return (size_t)-1;
}

/* ============================================================================
 * 5. Write-only / maintenance subsystem stubs (unreachable under SB_RDONLY)
 * ============================================================================ */
void __btrfs_abort_transaction(struct btrfs_trans_handle *trans, const char *function, unsigned int line, int error, bool first_hit) { }
void __btrfs_qgroup_free_meta(struct btrfs_root *root, int num_bytes, enum btrfs_qgroup_rsv_type type) { }
int __btrfs_qgroup_reserve_meta(struct btrfs_root *root, int num_bytes, enum btrfs_qgroup_rsv_type type, bool enforce, bool noflush) { return 0; }
u64 btrfs_account_ro_block_groups_free_space(struct btrfs_space_info *sinfo) { return 0; }
void btrfs_add_dead_root(struct btrfs_root *root) { }
void btrfs_add_inode_defrag(struct btrfs_inode *inode, u32 extent_thresh) { }
void btrfs_add_ordered_sum(struct btrfs_ordered_extent *entry, struct btrfs_ordered_sum *sum) { }
int btrfs_alloc_data_chunk_ondemand(const struct btrfs_inode *inode, u64 bytes) { return 0; }
int btrfs_alloc_reserved_file_extent(struct btrfs_trans_handle *trans, struct btrfs_root *root, u64 owner, u64 offset, u64 ram_bytes, struct btrfs_key *ins) { return 0; }
int btrfs_alloc_stripe_hash_table(struct btrfs_fs_info *info) { return 0; }
void btrfs_assert_delayed_root_empty(struct btrfs_fs_info *fs_info) { }
void btrfs_auto_defrag_exit(void) { }
int btrfs_auto_defrag_init(void) { return 0; }
void btrfs_balance_delayed_items(struct btrfs_fs_info *fs_info) { }
void btrfs_bio_counter_inc_blocked(struct btrfs_fs_info *fs_info) { }
void btrfs_bio_counter_sub(struct btrfs_fs_info *fs_info, s64 amount) { }
int btrfs_block_rsv_add(struct btrfs_fs_info *fs_info, struct btrfs_block_rsv *block_rsv, u64 num_bytes, enum btrfs_reserve_flush_enum flush) { return 0; }
int btrfs_block_rsv_migrate(struct btrfs_block_rsv *src_rsv, struct btrfs_block_rsv *dst_rsv, u64 num_bytes, bool update_size) { return 0; }
int btrfs_block_rsv_refill(struct btrfs_fs_info *fs_info, struct btrfs_block_rsv *block_rsv, u64 num_bytes, enum btrfs_reserve_flush_enum flush) { return 0; }
u64 btrfs_block_rsv_release(struct btrfs_fs_info *fs_info, struct btrfs_block_rsv *block_rsv, u64 num_bytes, u64 *qgroup_to_release) { return 0; }
int btrfs_check_data_free_space(struct btrfs_inode *inode, struct extent_changeset **reserved, u64 start, u64 len, bool noflush) { return 0; }
bool btrfs_check_quota_leak(const struct btrfs_fs_info *fs_info) { return false; }
bool btrfs_check_space_for_delayed_refs(struct btrfs_fs_info *fs_info) { return false; }
void btrfs_cleanup_defrag_inodes(struct btrfs_fs_info *fs_info) { }
void btrfs_clear_space_info_full(struct btrfs_fs_info *info) { }
int btrfs_commit_current_transaction(struct btrfs_root *root) { return 0; }
int btrfs_commit_inode_delayed_inode(struct btrfs_inode *inode) { return 0; }
int btrfs_commit_transaction(struct btrfs_trans_handle *trans) { return 0; }
int btrfs_create_free_space_tree(struct btrfs_fs_info *fs_info) { return 0; }
int btrfs_create_uuid_tree(struct btrfs_fs_info *fs_info) { return 0; }
int btrfs_cross_ref_exist(struct btrfs_inode *inode, u64 offset, u64 bytenr, struct btrfs_path *path) { return 0; }
void btrfs_dec_block_group_reservations(struct btrfs_fs_info *fs_info, const u64 start) { }
void btrfs_dec_delayed_refs_rsv_bg_updates(struct btrfs_fs_info *fs_info) { }
void btrfs_dec_nocow_writers(struct btrfs_block_group *bg) { }
int btrfs_dec_ref(struct btrfs_trans_handle *trans, struct btrfs_root *root, struct extent_buffer *buf, bool full_backref) { return 0; }
bool btrfs_dec_test_ordered_pending(struct btrfs_inode *inode, struct btrfs_ordered_extent **cached, u64 file_offset, u64 io_size) { return false; }
void btrfs_del_dir_entries_in_log(struct btrfs_trans_handle *trans, struct btrfs_root *root, const struct fscrypt_str *name, struct btrfs_inode *dir, u64 index) { }
void btrfs_del_inode_ref_in_log(struct btrfs_trans_handle *trans, struct btrfs_root *root, const struct fscrypt_str *name, struct btrfs_inode *inode, u64 dirid) { }
int btrfs_del_orphan_item(struct btrfs_trans_handle *trans, struct btrfs_root *root, u64 offset) { return 0; }
void btrfs_delalloc_release_extents(struct btrfs_inode *inode, u64 num_bytes) { }
void btrfs_delalloc_release_metadata(struct btrfs_inode *inode, u64 num_bytes, bool qgroup_free) { }
void btrfs_delalloc_release_space(struct btrfs_inode *inode, struct extent_changeset *reserved, u64 start, u64 len, bool qgroup_free) { }
int btrfs_delalloc_reserve_metadata(struct btrfs_inode *inode, u64 num_bytes, u64 disk_num_bytes, bool noflush) { return 0; }
int btrfs_delalloc_reserve_space(struct btrfs_inode *inode, struct extent_changeset **reserved, u64 start, u64 len) { return 0; }
int btrfs_delayed_delete_inode_ref(struct btrfs_inode *inode) { return 0; }
void btrfs_delayed_inode_exit(void) { }
int btrfs_delayed_inode_init(void) { return 0; }
void btrfs_delayed_ref_exit(void) { }
int btrfs_delayed_ref_init(void) { return 0; }
int btrfs_delayed_refs_rsv_refill(struct btrfs_fs_info *fs_info, enum btrfs_reserve_flush_enum flush) { return 0; }
int btrfs_delayed_update_inode(struct btrfs_trans_handle *trans, struct btrfs_inode *inode) { return 0; }
int btrfs_delete_delayed_dir_index(struct btrfs_trans_handle *trans, struct btrfs_inode *dir, u64 index) { return 0; }
int btrfs_delete_free_space_tree(struct btrfs_fs_info *fs_info) { return 0; }
void btrfs_delete_unused_bgs(struct btrfs_fs_info *fs_info) { }
void btrfs_destroy_delayed_inodes(struct btrfs_fs_info *fs_info) { }
void btrfs_destroy_delayed_refs(struct btrfs_transaction *trans) { }
void btrfs_destroy_dio(void) { }
void btrfs_dev_replace_suspend_for_unmount(struct btrfs_fs_info *fs_info) { }
void btrfs_discard_cancel_work(struct btrfs_discard_ctl *discard_ctl, struct btrfs_block_group *block_group) { }
void btrfs_discard_cleanup(struct btrfs_fs_info *fs_info) { }
int btrfs_discard_extent(struct btrfs_fs_info *fs_info, u64 bytenr, u64 num_bytes, u64 *actual_bytes) { return 0; }
void btrfs_discard_resume(struct btrfs_fs_info *fs_info) { }
void btrfs_discard_stop(struct btrfs_fs_info *fs_info) { }
void btrfs_end_log_trans(struct btrfs_root *root) { }
int btrfs_end_transaction(struct btrfs_trans_handle *trans) { return 0; }
void btrfs_error_unpin_extent_range(struct btrfs_fs_info *fs_info, u64 start, u64 end) { }
void btrfs_exit_sysfs(void) { }
struct btrfs_space_info * btrfs_find_space_info(struct btrfs_fs_info *info, u64 flags) { return NULL; }
void btrfs_finish_ordered_extent(struct btrfs_ordered_extent *ordered, struct folio *folio, u64 file_offset, u64 len, bool uptodate) { }
int btrfs_force_chunk_alloc(struct btrfs_trans_handle *trans, u64 type) { return 0; }
int btrfs_free_block_groups(struct btrfs_fs_info *info) { return 0; }
int btrfs_free_extent(struct btrfs_trans_handle *trans, struct btrfs_ref *ref) { return 0; }
int btrfs_free_log(struct btrfs_trans_handle *trans, struct btrfs_root *root) { return 0; }
int btrfs_free_log_root_tree(struct btrfs_trans_handle *trans, struct btrfs_fs_info *fs_info) { return 0; }
void btrfs_free_qgroup_config(struct btrfs_fs_info *fs_info) { }
void btrfs_free_reserved_data_space(struct btrfs_inode *inode, struct extent_changeset *reserved, u64 start, u64 len) { }
void btrfs_free_reserved_data_space_noquota(struct btrfs_inode *inode, u64 len) { }
int btrfs_free_reserved_extent(struct btrfs_fs_info *fs_info, u64 start, u64 len, bool is_delalloc) { return 0; }
void btrfs_free_space_exit(void) { }
int btrfs_free_space_init(void) { return 0; }
void btrfs_free_stripe_hash_table(struct btrfs_fs_info *info) { }
int btrfs_free_tree_block(struct btrfs_trans_handle *trans, u64 root_id, struct extent_buffer *buf, u64 parent, int last_ref) { return 0; }
u64 btrfs_get_alloc_profile(struct btrfs_fs_info *fs_info, u64 orig_flags) { return 0; }
void btrfs_get_ordered_extents_for_logging(struct btrfs_inode *inode, struct list_head *list) { }
u64 btrfs_get_reloc_bg_bytenr(const struct btrfs_fs_info *fs_info) { return 0; }
int btrfs_inc_extent_ref(struct btrfs_trans_handle *trans, struct btrfs_ref *generic_ref) { return 0; }
struct btrfs_block_group * btrfs_inc_nocow_writers(struct btrfs_fs_info *fs_info, u64 bytenr) { return NULL; }
int btrfs_inc_ref(struct btrfs_trans_handle *trans, struct btrfs_root *root, struct extent_buffer *buf, bool full_backref) { return 0; }
void btrfs_init_data_ref(struct btrfs_ref *generic_ref, u64 ino, u64 offset, u64 mod_root, bool skip_qgroup) { }
int btrfs_init_dev_replace(struct btrfs_fs_info *fs_info) { return 0; }
int btrfs_init_dio(void) { return 0; }
void btrfs_init_log_ctx(struct btrfs_log_ctx *ctx, struct btrfs_inode *inode) { }
void btrfs_init_log_ctx_scratch_eb(struct btrfs_log_ctx *ctx) { }
int btrfs_init_space_info(struct btrfs_fs_info *fs_info) { return 0; }
int btrfs_init_sysfs(void) { return 0; }
int btrfs_inode_delayed_dir_index_count(struct btrfs_inode *inode) { return 0; }
int btrfs_insert_delayed_dir_index(struct btrfs_trans_handle *trans, const char *name, int name_len, struct btrfs_inode *dir, const struct btrfs_disk_key *disk_key, u8 flags, u64 index) { return 0; }
int btrfs_insert_orphan_item(struct btrfs_trans_handle *trans, struct btrfs_root *root, u64 offset) { return 0; }
void btrfs_kill_delayed_inode_items(struct btrfs_inode *inode) { }
void btrfs_kobject_uevent(struct block_device *bdev, enum kobject_action action) { }
int btrfs_log_dentry_safe(struct btrfs_trans_handle *trans, struct dentry *dentry, struct btrfs_log_ctx *ctx) { return 0; }
void btrfs_log_new_name(struct btrfs_trans_handle *trans, struct dentry *old_dentry, struct btrfs_inode *old_dir, u64 old_dir_index, struct dentry *parent) { }
struct btrfs_block_group * btrfs_lookup_block_group(struct btrfs_fs_info *info, u64 bytenr) { return NULL; }
int btrfs_lookup_extent_info(struct btrfs_trans_handle *trans, struct btrfs_fs_info *fs_info, u64 bytenr, u64 offset, int metadata, u64 *refs, u64 *flags, u64 *owner_root) { return 0; }
struct btrfs_block_group * btrfs_lookup_first_block_group(struct btrfs_fs_info *info, u64 bytenr) { return NULL; }
struct btrfs_ordered_extent * btrfs_lookup_first_ordered_range(struct btrfs_inode *inode, u64 file_offset, u64 len) { return NULL; }
struct btrfs_ordered_extent * btrfs_lookup_ordered_extent(struct btrfs_inode *inode, u64 file_offset) { return NULL; }
struct btrfs_ordered_extent * btrfs_lookup_ordered_range(struct btrfs_inode *inode, u64 file_offset, u64 len) { return NULL; }
void btrfs_mark_ordered_extent_error(struct btrfs_ordered_extent *ordered) { }
void btrfs_mark_ordered_io_finished(struct btrfs_inode *inode, struct folio *folio, u64 file_offset, u64 num_bytes, bool uptodate) { }
void btrfs_pin_log_trans(struct btrfs_root *root) { }
void btrfs_prelim_ref_exit(void) { }
int btrfs_prelim_ref_init(void) { return 0; }
void btrfs_print_leaf(const struct extent_buffer *l) { }
void btrfs_print_tree(const struct extent_buffer *c, bool follow) { }
void btrfs_put_block_group(struct btrfs_block_group *cache) { }
void btrfs_put_block_group_cache(struct btrfs_fs_info *info) { }
void btrfs_put_ordered_extent(struct btrfs_ordered_extent *entry) { }
void btrfs_put_transaction(struct btrfs_transaction *transaction) { }
void btrfs_qgroup_check_reserved_leak(struct btrfs_inode *inode) { }
void btrfs_qgroup_convert_reserved_meta(struct btrfs_root *root, int num_bytes) { }
int btrfs_qgroup_free_data(struct btrfs_inode *inode, struct extent_changeset *reserved, u64 start, u64 len, u64 *freed) { return 0; }
void btrfs_qgroup_free_meta_all_pertrans(struct btrfs_root *root) { }
void btrfs_qgroup_free_refroot(struct btrfs_fs_info *fs_info, u64 ref_root, u64 num_bytes, enum btrfs_qgroup_rsv_type type) { }
void btrfs_qgroup_init_swapped_blocks(struct btrfs_qgroup_swapped_blocks *swapped_blocks) { }
int btrfs_qgroup_release_data(struct btrfs_inode *inode, u64 start, u64 len, u64 *released) { return 0; }
void btrfs_qgroup_rescan_resume(struct btrfs_fs_info *fs_info) { }
int btrfs_qgroup_reserve_data(struct btrfs_inode *inode, struct extent_changeset **reserved, u64 start, u64 len) { return 0; }
int btrfs_qgroup_trace_subtree_after_cow(struct btrfs_trans_handle *trans, struct btrfs_root *root, struct extent_buffer *eb) { return 0; }
int btrfs_qgroup_wait_for_completion(struct btrfs_fs_info *fs_info, bool interruptible) { return 0; }
int btrfs_read_block_groups(struct btrfs_fs_info *info) { return 0; }
int btrfs_rebuild_free_space_tree(struct btrfs_fs_info *fs_info) { return 0; }
void btrfs_reclaim_bgs_work(struct work_struct *work) { }
int btrfs_record_root_in_trans(struct btrfs_trans_handle *trans, struct btrfs_root *root) { return 0; }
void btrfs_record_snapshot_destroy(struct btrfs_trans_handle *trans, struct btrfs_inode *dir) { }
void btrfs_record_unlink_dir(struct btrfs_trans_handle *trans, struct btrfs_inode *dir, struct btrfs_inode *inode, bool for_rename) { }
int btrfs_recover_relocation(struct btrfs_fs_info *fs_info) { return 0; }
void btrfs_release_log_ctx_extents(struct btrfs_log_ctx *ctx) { }
int btrfs_reloc_clone_csums(struct btrfs_ordered_extent *ordered) { return 0; }
int btrfs_reloc_cow_block(struct btrfs_trans_handle *trans, struct btrfs_root *root, const struct extent_buffer *buf, struct extent_buffer *cow) { return 0; }
int btrfs_relocate_block_group(struct btrfs_fs_info *fs_info, u64 group_start, bool verbose) { return 0; }
int btrfs_remove_block_group(struct btrfs_trans_handle *trans, struct btrfs_chunk_map *map) { return 0; }
void btrfs_remove_delayed_node(struct btrfs_inode *inode) { }
void btrfs_remove_ordered_extent(struct btrfs_inode *btrfs_inode, struct btrfs_ordered_extent *entry) { }
void btrfs_reserve_chunk_metadata(struct btrfs_trans_handle *trans, bool is_item_insertion) { }
int btrfs_reserve_extent(struct btrfs_root *root, u64 ram_bytes, u64 num_bytes, u64 min_alloc_size, u64 empty_size, u64 hint_byte, struct btrfs_key *ins, int is_data, int delalloc) { return 0; }
int btrfs_resume_dev_replace_async(struct btrfs_fs_info *fs_info) { return 0; }
int btrfs_scrub_cancel(struct btrfs_fs_info *info) { return 0; }
int btrfs_scrub_cancel_dev(struct btrfs_device *dev) { return 0; }
void btrfs_scrub_continue(struct btrfs_fs_info *fs_info) { }
void btrfs_scrub_pause(struct btrfs_fs_info *fs_info) { }
int btrfs_set_disk_extent_flags(struct btrfs_trans_handle *trans, struct extent_buffer *eb, u64 flags) { return 0; }
int btrfs_set_free_space_cache_v1_active(struct btrfs_fs_info *fs_info, bool active) { return 0; }
void btrfs_start_ordered_extent_nowriteback(struct btrfs_ordered_extent *entry, u64 nowriteback_start, u32 nowriteback_len) { }
int btrfs_sync_log(struct btrfs_trans_handle *trans, struct btrfs_root *root, struct btrfs_log_ctx *ctx) { return 0; }
int btrfs_sysfs_add_device(struct btrfs_device *device) { return 0; }
int btrfs_sysfs_add_fsid(struct btrfs_fs_devices *fs_devs) { return 0; }
int btrfs_sysfs_add_mounted(struct btrfs_fs_info *fs_info) { return 0; }
void btrfs_sysfs_remove_device(struct btrfs_device *device) { }
void btrfs_sysfs_remove_fsid(struct btrfs_fs_devices *fs_devs) { }
void btrfs_sysfs_remove_mounted(struct btrfs_fs_info *fs_info) { }
void btrfs_sysfs_update_sprout_fsid(struct btrfs_fs_devices *fs_devices) { }
void btrfs_trans_release_chunk_metadata(struct btrfs_trans_handle *trans) { }
void btrfs_transaction_exit(void) { }
int btrfs_transaction_init(void) { return 0; }
int btrfs_tree_mod_log_eb_copy(struct extent_buffer *dst, const struct extent_buffer *src, unsigned long dst_offset, unsigned long src_offset, int nr_items) { return 0; }
int btrfs_tree_mod_log_free_eb(struct extent_buffer *eb) { return 0; }
int btrfs_tree_mod_log_insert_key(const struct extent_buffer *eb, int slot, enum btrfs_mod_log_op op) { return 0; }
int btrfs_tree_mod_log_insert_move(const struct extent_buffer *eb, int dst_slot, int src_slot, int nr_items) { return 0; }
int btrfs_tree_mod_log_insert_root(struct extent_buffer *old_root, struct extent_buffer *new_root, bool log_removal) { return 0; }
void btrfs_update_ioctl_balance_args(struct btrfs_fs_info *fs_info, struct btrfs_ioctl_balance_args *bargs) { }
void btrfs_uring_read_extent_endio(void *ctx, int err) { }
int btrfs_uuid_tree_remove(struct btrfs_trans_handle *trans, const u8 *uuid, u8 type, u64 subid) { return 0; }
int btrfs_wait_for_commit(struct btrfs_fs_info *fs_info, u64 transid) { return 0; }
int btrfs_wait_ordered_range(struct btrfs_inode *inode, u64 start, u64 len) { return 0; }
void btrfs_wait_ordered_roots(struct btrfs_fs_info *fs_info, u64 nr, const struct btrfs_block_group *bg) { }
void check_system_chunk(struct btrfs_trans_handle *trans, const u64 type) { }
int extent_from_logical(struct btrfs_fs_info *fs_info, u64 logical, struct btrfs_path *path, struct btrfs_key *found_key, u64 *flags) { return 0; }
void free_ipath(struct inode_fs_paths *ipath) { }
u64 hash_extent_data_ref(u64 root_objectid, u64 owner, u64 offset) { return 0; }
struct inode_fs_paths * init_ipath(s32 total_bytes, struct btrfs_root *fs_root, struct btrfs_path *path) { return NULL; }
int iterate_extent_inodes(struct btrfs_backref_walk_ctx *ctx, bool search_commit_root, iterate_extent_inodes_t *iterate, void *user_ctx) { return 0; }
void ordered_data_exit(void) { }
int ordered_data_init(void) { return 0; }
int paths_from_inode(u64 inum, struct inode_fs_paths *ipath) { return 0; }
void raid56_parity_recover(struct bio *bio, struct btrfs_io_context *bioc, int mirror_num) { }
void raid56_parity_write(struct bio *bio, struct btrfs_io_context *bioc) { }
int tree_backref_for_extent(unsigned long *ptr, struct extent_buffer *eb, struct btrfs_key *key, struct btrfs_extent_item *ei, u32 item_size, u64 *out_root, u8 *out_level) { return 0; }
