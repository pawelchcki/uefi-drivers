/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Minimal synchronous crypto_shash interface for UEFI DDE (crc32c/xxhash64/sha256/blake2b-256).
 */
#ifndef DDE_CRYPTO_HASH_H
#define DDE_CRYPTO_HASH_H

#include <dde_vfs.h>

#define HASH_MAX_DIGESTSIZE 64
#define HASH_MAX_STATESIZE  512
#define SHASH_DESC_ON_STACK(shash, ctx)                                       \
    char __##shash##_desc[sizeof(struct shash_desc) + 256]                    \
        __attribute__((aligned(16)));                                         \
    struct shash_desc *shash = (struct shash_desc *)__##shash##_desc

enum dde_shash_alg {
    DDE_SHASH_CRC32C = 0,
    DDE_SHASH_XXHASH64 = 1,
    DDE_SHASH_SHA256 = 2,
    DDE_SHASH_BLAKE2B_256 = 3,
};

struct crypto_shash {
    enum dde_shash_alg alg;
    const char *driver_name;
    unsigned int digestsize;
    unsigned int descsize;
};

struct shash_desc {
    struct crypto_shash *tfm;
    void *__ctx[] __attribute__((aligned(8)));
};

static inline void *shash_desc_ctx(struct shash_desc *desc) {
    return desc->__ctx;
}

struct crypto_shash *crypto_alloc_shash(const char *alg_name, u32 type, u32 mask);
void crypto_free_shash(struct crypto_shash *tfm);
int crypto_shash_init(struct shash_desc *desc);
int crypto_shash_update(struct shash_desc *desc, const u8 *data, unsigned int len);
int crypto_shash_final(struct shash_desc *desc, u8 *out);
int crypto_shash_finup(struct shash_desc *desc, const u8 *data, unsigned int len, u8 *out);
int crypto_shash_digest(struct shash_desc *desc, const u8 *data, unsigned int len, u8 *out);

static inline unsigned int crypto_shash_digestsize(struct crypto_shash *tfm) {
    return tfm ? tfm->digestsize : 0;
}
static inline unsigned int crypto_shash_descsize(struct crypto_shash *tfm) {
    return tfm ? tfm->descsize : 0;
}
static inline const char *crypto_shash_driver_name(struct crypto_shash *tfm) {
    return (tfm && tfm->driver_name) ? tfm->driver_name : "dde-generic";
}

#endif /* DDE_CRYPTO_HASH_H */
