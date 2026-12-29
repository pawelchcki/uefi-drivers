/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Freestanding zero-libc FIPS 180-4 SHA-256.
 */
#ifndef UDRV_SHA256_H
#define UDRV_SHA256_H

#include <stddef.h>
#include <stdint.h>

struct udrv_sha256 {
    uint32_t state[8];
    uint64_t total_bits;
    uint8_t  buf[64];
    size_t   buf_len;
};

void udrv_sha256_init(struct udrv_sha256 *ctx);
void udrv_sha256_update(struct udrv_sha256 *ctx, const uint8_t *data, size_t len);
void udrv_sha256_final(struct udrv_sha256 *ctx, uint8_t out[32]);
void udrv_sha256_hex(const uint8_t *data, size_t len, char out_hex[65]);

#endif /* UDRV_SHA256_H */
