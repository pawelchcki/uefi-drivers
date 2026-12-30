#include "dde_wpa2.h"

/* Freestanding memory helpers (avoid libc dependency when built into .rdrv) */
static void wpa_memcpy(void *d, const void *s, size_t n) {
    uint8_t *dp = (uint8_t *)d;
    const uint8_t *sp = (const uint8_t *)s;
    while (n--) *dp++ = *sp++;
}
static void wpa_memset(void *d, uint8_t v, size_t n) {
    uint8_t *dp = (uint8_t *)d;
    while (n--) *dp++ = v;
}
static int wpa_memcmp(const uint8_t *a, const uint8_t *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) return (int)a[i] - (int)b[i];
    }
    return 0;
}
static void put_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v);
}
static void xor_be64(uint8_t dst[8], const uint8_t src[8], uint64_t t) {
    for (int k = 0; k < 8; k++) dst[k] = src[k] ^ (uint8_t)(t >> (56 - k * 8));
}

static int wpa_memcmp_ct(const uint8_t *a, const uint8_t *b, size_t n) {
    uint8_t diff = 0;
    for (size_t i = 0; i < n; i++) diff |= (uint8_t)(a[i] ^ b[i]);
    return diff;
}

/* ==========================================================================
 * SHA-1 (FIPS 180-4)
 * ========================================================================== */
static inline uint32_t rol32(uint32_t x, unsigned int n) {
    return (x << n) | (x >> (32u - n));
}

struct sha1_ctx {
    uint32_t state[5];
    uint64_t count;
    uint8_t  buf[64];
};

static void sha1_transform(uint32_t st[5], const uint8_t blk[64]) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++) {
        w[i] = ((uint32_t)blk[i * 4] << 24) |
               ((uint32_t)blk[i * 4 + 1] << 16) |
               ((uint32_t)blk[i * 4 + 2] << 8) |
               ((uint32_t)blk[i * 4 + 3]);
    }
    for (int i = 16; i < 80; i++) {
        w[i] = rol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    }
    uint32_t a = st[0], b = st[1], c = st[2], d = st[3], e = st[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20)      { f = (b & c) | ((~b) & d); k = 0x5A827999u; }
        else if (i < 40) { f = b ^ c ^ d;            k = 0x6ED9EBA1u; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDCu; }
        else             { f = b ^ c ^ d;            k = 0xCA62C1D6u; }
        uint32_t tmp = rol32(a, 5) + f + e + k + w[i];
        e = d; d = c; c = rol32(b, 30); b = a; a = tmp;
    }
    st[0] += a; st[1] += b; st[2] += c; st[3] += d; st[4] += e;
}

static void sha1_init(struct sha1_ctx *ctx) {
    ctx->state[0] = 0x67452301u;
    ctx->state[1] = 0xEFCDAB89u;
    ctx->state[2] = 0x98BADCFEu;
    ctx->state[3] = 0x10325476u;
    ctx->state[4] = 0xC3D2E1F0u;
    ctx->count = 0;
}

static void sha1_update(struct sha1_ctx *ctx, const uint8_t *data, size_t len) {
    size_t idx = (size_t)(ctx->count & 63u);
    ctx->count += len;
    if (idx && idx + len >= 64u) {
        size_t take = 64u - idx;
        wpa_memcpy(ctx->buf + idx, data, take);
        sha1_transform(ctx->state, ctx->buf);
        data += take;
        len -= take;
        idx = 0;
    }
    while (len >= 64u) {
        sha1_transform(ctx->state, data);
        data += 64u;
        len -= 64u;
    }
    if (len > 0) wpa_memcpy(ctx->buf + idx, data, len);
}

static void sha1_final(struct sha1_ctx *ctx, uint8_t out[20]) {
    uint64_t bits = ctx->count * 8u;
    uint8_t pad = 0x80u;
    sha1_update(ctx, &pad, 1);
    uint8_t zero = 0;
    while ((ctx->count & 63u) != 56u) sha1_update(ctx, &zero, 1);
    uint8_t len_be[8];
    for (int i = 0; i < 8; i++) len_be[i] = (uint8_t)(bits >> (56 - i * 8));
    sha1_update(ctx, len_be, 8);
    for (int i = 0; i < 5; i++) put_be32(out + i * 4, ctx->state[i]);
}

void dde_sha1(const uint8_t *data, size_t len, uint8_t out[20]) {
    struct sha1_ctx ctx;
    sha1_init(&ctx);
    sha1_update(&ctx, data, len);
    sha1_final(&ctx, out);
}

void dde_hmac_sha1(const uint8_t *key, size_t key_len,
                   const uint8_t *data, size_t data_len,
                   uint8_t out[20]) {
    uint8_t kblk[64];
    wpa_memset(kblk, 0, sizeof(kblk));
    if (key_len > 64u) {
        dde_sha1(key, key_len, kblk);
    } else {
        wpa_memcpy(kblk, key, key_len);
    }
    uint8_t ipad[64], opad[64];
    for (int i = 0; i < 64; i++) {
        ipad[i] = kblk[i] ^ 0x36u;
        opad[i] = kblk[i] ^ 0x5cu;
    }
    struct sha1_ctx ctx;
    uint8_t inner[20];
    sha1_init(&ctx);
    sha1_update(&ctx, ipad, 64);
    sha1_update(&ctx, data, data_len);
    sha1_final(&ctx, inner);

    sha1_init(&ctx);
    sha1_update(&ctx, opad, 64);
    sha1_update(&ctx, inner, 20);
    sha1_final(&ctx, out);
}

void dde_pbkdf2_sha1(const uint8_t *pass, size_t pass_len,
                     const uint8_t *ssid, size_t ssid_len,
                     uint32_t iterations, uint8_t *out, size_t out_len) {
    uint8_t salt_blk[64];
    size_t pos = 0;
    uint32_t block_idx = 1;
    while (pos < out_len) {
        size_t slen = ssid_len > 60 ? 60 : ssid_len;
        wpa_memcpy(salt_blk, ssid, slen);
        put_be32(salt_blk + slen, block_idx);

        uint8_t u[20], t[20];
        dde_hmac_sha1(pass, pass_len, salt_blk, slen + 4, u);
        wpa_memcpy(t, u, 20);
        for (uint32_t i = 1; i < iterations; i++) {
            dde_hmac_sha1(pass, pass_len, u, 20, u);
            for (int j = 0; j < 20; j++) t[j] ^= u[j];
        }
        size_t copy = out_len - pos;
        if (copy > 20) copy = 20;
        wpa_memcpy(out + pos, t, copy);
        pos += copy;
        block_idx++;
    }
}

static void copy_sorted_pair(uint8_t *dst, const uint8_t *a, const uint8_t *b, size_t n) {
    bool a_first = wpa_memcmp(a, b, n) < 0;
    wpa_memcpy(dst,     a_first ? a : b, n);
    wpa_memcpy(dst + n, a_first ? b : a, n);
}

void dde_wpa2_derive_ptk(const uint8_t pmk[32],
                         const uint8_t aa[6], const uint8_t spa[6],
                         const uint8_t anonce[32], const uint8_t snonce[32],
                         uint8_t ptk[48]) {
    /* Label = "Pairwise key expansion" (22 bytes) + 0x00 + 76-byte context + counter */
    static const char label[] = "Pairwise key expansion";
    uint8_t msg[22 + 1 + 76 + 1];
    wpa_memcpy(msg, label, 22);
    msg[22] = 0x00;

    copy_sorted_pair(msg + 23, aa, spa, 6);
    copy_sorted_pair(msg + 35, anonce, snonce, 32);

    uint8_t tmp[60];
    for (uint8_t i = 0; i < 3; i++) {
        msg[sizeof(msg) - 1] = i;
        dde_hmac_sha1(pmk, 32, msg, sizeof(msg), tmp + i * 20);
    }
    wpa_memcpy(ptk, tmp, 48);
}

/* ==========================================================================
 * AES-128 (FIPS 197)
 * ========================================================================== */
static const uint8_t SBOX[256] = {
    0x63,0x7c,0x77,0x7b,0xf2,0x6b,0x6f,0xc5,0x30,0x01,0x67,0x2b,0xfe,0xd7,0xab,0x76,
    0xca,0x82,0xc9,0x7d,0xfa,0x59,0x47,0xf0,0xad,0xd4,0xa2,0xaf,0x9c,0xa4,0x72,0xc0,
    0xb7,0xfd,0x93,0x26,0x36,0x3f,0xf7,0xcc,0x34,0xa5,0xe5,0xf1,0x71,0xd8,0x31,0x15,
    0x04,0xc7,0x23,0xc3,0x18,0x96,0x05,0x9a,0x07,0x12,0x80,0xe2,0xeb,0x27,0xb2,0x75,
    0x09,0x83,0x2c,0x1a,0x1b,0x6e,0x5a,0xa0,0x52,0x3b,0xd6,0xb3,0x29,0xe3,0x2f,0x84,
    0x53,0xd1,0x00,0xed,0x20,0xfc,0xb1,0x5b,0x6a,0xcb,0xbe,0x39,0x4a,0x4c,0x58,0xcf,
    0xd0,0xef,0xaa,0xfb,0x43,0x4d,0x33,0x85,0x45,0xf9,0x02,0x7f,0x50,0x3c,0x9f,0xa8,
    0x51,0xa3,0x40,0x8f,0x92,0x9d,0x38,0xf5,0xbc,0xb6,0xda,0x21,0x10,0xff,0xf3,0xd2,
    0xcd,0x0c,0x13,0xec,0x5f,0x97,0x44,0x17,0xc4,0xa7,0x7e,0x3d,0x64,0x5d,0x19,0x73,
    0x60,0x81,0x4f,0xdc,0x22,0x2a,0x90,0x88,0x46,0xee,0xb8,0x14,0xde,0x5e,0x0b,0xdb,
    0xe0,0x32,0x3a,0x0a,0x49,0x06,0x24,0x5c,0xc2,0xd3,0xac,0x62,0x91,0x95,0xe4,0x79,
    0xe7,0xc8,0x37,0x6d,0x8d,0xd5,0x4e,0xa9,0x6c,0x56,0xf4,0xea,0x65,0x7a,0xae,0x08,
    0xba,0x78,0x25,0x2e,0x1c,0xa6,0xb4,0xc6,0xe8,0xdd,0x74,0x1f,0x4b,0xbd,0x8b,0x8a,
    0x70,0x3e,0xb5,0x66,0x48,0x03,0xf6,0x0e,0x61,0x35,0x57,0xb9,0x86,0xc1,0x1d,0x9e,
    0xe1,0xf8,0x98,0x11,0x69,0xd9,0x8e,0x94,0x9b,0x1e,0x87,0xe9,0xce,0x55,0x28,0xdf,
    0x8c,0xa1,0x89,0x0d,0xbf,0xe6,0x42,0x68,0x41,0x99,0x2d,0x0f,0xb0,0x54,0xbb,0x16
};

static const uint8_t INV_SBOX[256] = {
    0x52,0x09,0x6a,0xd5,0x30,0x36,0xa5,0x38,0xbf,0x40,0xa3,0x9e,0x81,0xf3,0xd7,0xfb,
    0x7c,0xe3,0x39,0x82,0x9b,0x2f,0xff,0x87,0x34,0x8e,0x43,0x44,0xc4,0xde,0xe9,0xcb,
    0x54,0x7b,0x94,0x32,0xa6,0xc2,0x23,0x3d,0xee,0x4c,0x95,0x0b,0x42,0xfa,0xc3,0x4e,
    0x08,0x2e,0xa1,0x66,0x28,0xd9,0x24,0xb2,0x76,0x5b,0xa2,0x49,0x6d,0x8b,0xd1,0x25,
    0x72,0xf8,0xf6,0x64,0x86,0x68,0x98,0x16,0xd4,0xa4,0x5c,0xcc,0x5d,0x65,0xb6,0x92,
    0x6c,0x70,0x48,0x50,0xfd,0xed,0xb9,0xda,0x5e,0x15,0x46,0x57,0xa7,0x8d,0x9d,0x84,
    0x90,0xd8,0xab,0x00,0x8c,0xbc,0xd3,0x0a,0xf7,0xe4,0x58,0x05,0xb8,0xb3,0x45,0x06,
    0xd0,0x2c,0x1e,0x8f,0xca,0x3f,0x0f,0x02,0xc1,0xaf,0xbd,0x03,0x01,0x13,0x8a,0x6b,
    0x3a,0x91,0x11,0x41,0x4f,0x67,0xdc,0xea,0x97,0xf2,0xcf,0xce,0xf0,0xb4,0xe6,0x73,
    0x96,0xac,0x74,0x22,0xe7,0xad,0x35,0x85,0xe2,0xf9,0x37,0xe8,0x1c,0x75,0xdf,0x6e,
    0x47,0xf1,0x1a,0x71,0x1d,0x29,0xc5,0x89,0x6f,0xb7,0x62,0x0e,0xaa,0x18,0xbe,0x1b,
    0xfc,0x56,0x3e,0x4b,0xc6,0xd2,0x79,0x20,0x9a,0xdb,0xc0,0xfe,0x78,0xcd,0x5a,0xf4,
    0x1f,0xdd,0xa8,0x33,0x88,0x07,0xc7,0x31,0xb1,0x12,0x10,0x59,0x27,0x80,0xec,0x5f,
    0x60,0x51,0x7f,0xa9,0x19,0xb5,0x4a,0x0d,0x2d,0xe5,0x7a,0x9f,0x93,0xc9,0x9c,0xef,
    0xa0,0xe0,0x3b,0x4d,0xae,0x2a,0xf5,0xb0,0xc8,0xeb,0xbb,0x3c,0x83,0x53,0x99,0x61,
    0x17,0x2b,0x04,0x7e,0xba,0x77,0xd6,0x26,0xe1,0x69,0x14,0x63,0x55,0x21,0x0c,0x7d
};

static const uint8_t RCON[10] = { 0x01,0x02,0x04,0x08,0x10,0x20,0x40,0x80,0x1b,0x36 };

static inline uint8_t xtime(uint8_t x) { return (uint8_t)((x << 1) ^ ((x & 0x80u) ? 0x1bu : 0u)); }
static inline uint8_t gmul(uint8_t a, uint8_t b) {
    uint8_t p = 0;
    for (int i = 0; i < 8; i++) {
        if (b & 1) p ^= a;
        a = xtime(a);
        b >>= 1;
    }
    return p;
}

static void aes128_expand_key(const uint8_t key[16], uint8_t rk[176]) {
    wpa_memcpy(rk, key, 16);
    for (int i = 16; i < 176; i += 4) {
        uint8_t t[4] = { rk[i - 4], rk[i - 3], rk[i - 2], rk[i - 1] };
        if ((i & 15) == 0) {
            uint8_t tmp = t[0];
            t[0] = SBOX[t[1]] ^ RCON[(i / 16) - 1];
            t[1] = SBOX[t[2]];
            t[2] = SBOX[t[3]];
            t[3] = SBOX[tmp];
        }
        for (int j = 0; j < 4; j++) rk[i + j] = rk[i - 16 + j] ^ t[j];
    }
}

void dde_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
    uint8_t rk[176], s[16];
    aes128_expand_key(key, rk);
    for (int i = 0; i < 16; i++) s[i] = in[i] ^ rk[i];
    for (int r = 1; r <= 10; r++) {
        for (int i = 0; i < 16; i++) s[i] = SBOX[s[i]];
        uint8_t t;
        t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
        t = s[2]; s[2] = s[10]; s[10] = t; t = s[6]; s[6] = s[14]; s[14] = t;
        t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;
        if (r < 10) {
            for (int c = 0; c < 4; c++) {
                uint8_t *col = s + c * 4;
                uint8_t a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3];
                uint8_t xr = a0 ^ a1 ^ a2 ^ a3;
                col[0] ^= xr ^ xtime(a0 ^ a1);
                col[1] ^= xr ^ xtime(a1 ^ a2);
                col[2] ^= xr ^ xtime(a2 ^ a3);
                col[3] ^= xr ^ xtime(a3 ^ a0);
            }
        }
        for (int i = 0; i < 16; i++) s[i] ^= rk[r * 16 + i];
    }
    wpa_memcpy(out, s, 16);
}

void dde_aes128_decrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
    uint8_t rk[176], s[16];
    aes128_expand_key(key, rk);
    for (int i = 0; i < 16; i++) s[i] = in[i] ^ rk[160 + i];
    for (int r = 9; r >= 0; r--) {
        uint8_t t;
        t = s[13]; s[13] = s[9]; s[9] = s[5]; s[5] = s[1]; s[1] = t;
        t = s[2]; s[2] = s[10]; s[10] = t; t = s[6]; s[6] = s[14]; s[14] = t;
        t = s[3]; s[3] = s[7]; s[7] = s[11]; s[11] = s[15]; s[15] = t;
        for (int i = 0; i < 16; i++) s[i] = INV_SBOX[s[i]];
        for (int i = 0; i < 16; i++) s[i] ^= rk[r * 16 + i];
        if (r > 0) {
            for (int c = 0; c < 4; c++) {
                uint8_t *col = s + c * 4;
                uint8_t a0 = col[0], a1 = col[1], a2 = col[2], a3 = col[3];
                col[0] = gmul(a0, 14) ^ gmul(a1, 11) ^ gmul(a2, 13) ^ gmul(a3, 9);
                col[1] = gmul(a0, 9)  ^ gmul(a1, 14) ^ gmul(a2, 11) ^ gmul(a3, 13);
                col[2] = gmul(a0, 13) ^ gmul(a1, 9)  ^ gmul(a2, 14) ^ gmul(a3, 11);
                col[3] = gmul(a0, 11) ^ gmul(a1, 13) ^ gmul(a2, 9)  ^ gmul(a3, 14);
            }
        }
    }
    wpa_memcpy(out, s, 16);
}

/* ==========================================================================
 * RFC 3394 AES-128 Key Wrap / Unwrap
 * ========================================================================== */
bool dde_aes128_key_wrap(const uint8_t kek[16],
                         const uint8_t *in, size_t in_len,
                         uint8_t *out, size_t *out_len) {
    if (in_len < 16 || (in_len % 8) != 0) return false;
    size_t n = in_len / 8;
    uint8_t a[8];
    wpa_memset(a, 0xA6u, 8);
    wpa_memcpy(out + 8, in, in_len);
    for (size_t j = 0; j <= 5; j++) {
        for (size_t i = 1; i <= n; i++) {
            uint8_t b[16];
            wpa_memcpy(b, a, 8);
            wpa_memcpy(b + 8, out + i * 8, 8);
            dde_aes128_encrypt(kek, b, b);
            xor_be64(a, b, (uint64_t)(n * j + i));
            wpa_memcpy(out + i * 8, b + 8, 8);
        }
    }
    wpa_memcpy(out, a, 8);
    if (out_len) *out_len = in_len + 8;
    return true;
}

bool dde_aes128_key_unwrap(const uint8_t kek[16],
                           const uint8_t *in, size_t in_len,
                           uint8_t *out, size_t *out_len) {
    if (in_len < 24 || (in_len % 8) != 0) return false;
    size_t n = (in_len / 8) - 1;
    uint8_t a[8];
    wpa_memcpy(a, in, 8);
    wpa_memcpy(out, in + 8, n * 8);
    for (int j = 5; j >= 0; j--) {
        for (size_t i = n; i >= 1; i--) {
            uint8_t b[16];
            xor_be64(b, a, (uint64_t)(n * (size_t)j + i));
            wpa_memcpy(b + 8, out + (i - 1) * 8, 8);
            dde_aes128_decrypt(kek, b, b);
            wpa_memcpy(a, b, 8);
            wpa_memcpy(out + (i - 1) * 8, b + 8, 8);
        }
    }
    static const uint8_t iv[8] = { 0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6,0xA6 };
    if (wpa_memcmp_ct(a, iv, 8) != 0) return false;
    if (out_len) *out_len = n * 8;
    return true;
}

/* ==========================================================================
 * IEEE 802.11i AES-CCMP-128 (24-byte Data & 26-byte QoS Data MAC headers)
 * ========================================================================== */
static bool ccmp_hdr_info(const uint8_t *hdr, size_t *hdr_len_out) {
    /* Reject 4-address WDS (ToDS=1 && FromDS=1) and +HTC/Order frames */
    if ((hdr[1] & 0x03u) == 0x03u || (hdr[1] & 0x80u) != 0) return false;
    bool is_qos = ((hdr[0] & 0x8Cu) == 0x88u); /* Type=Data(0x08), QoS bit(0x80) */
    *hdr_len_out = is_qos ? 26u : 24u;
    return true;
}

static void ccmp_build_nonce_and_aad(const uint8_t *hdr, size_t hdr_len, uint64_t pn,
                                     uint8_t nonce[13], uint8_t aad[24], size_t *aad_len_out) {
    bool is_qos = (hdr_len == 26u);
    /* Nonce: priority(TID for QoS, 0 otherwise) | A2[6] | PN5..PN0 (big-endian) */
    nonce[0] = is_qos ? (uint8_t)(hdr[24] & 0x0Fu) : 0x00u;
    wpa_memcpy(nonce + 1, hdr + 10, 6);
    nonce[7]  = (uint8_t)(pn >> 40);
    nonce[8]  = (uint8_t)(pn >> 32);
    nonce[9]  = (uint8_t)(pn >> 24);
    nonce[10] = (uint8_t)(pn >> 16);
    nonce[11] = (uint8_t)(pn >> 8);
    nonce[12] = (uint8_t)(pn);

    /* AAD (22 bytes for non-QoS, 24 bytes for QoS 3-address data frame):
     * Masked FC[2] | A1[6] | A2[6] | A3[6] | Masked SC[2] [| Masked QC[2]] */
    aad[0] = hdr[0] & 0x8Fu;           /* mask subtype bits 4..6 (for data frames) */
    aad[1] = (hdr[1] & 0xC7u) | 0x40u; /* mask retry/pwr/moredata, force Protected=1 */
    wpa_memcpy(aad + 2, hdr + 4, 18);  /* A1, A2, A3 */
    aad[20] = hdr[22] & 0x0Fu;         /* fragment number only, seq=0 */
    aad[21] = 0x00;
    if (is_qos) {
        /* IEEE 802.11-2020 12.5.3.3.3: keep TID bits 0..3, zero bits 4..15 */
        aad[22] = hdr[24] & 0x0Fu;
        aad[23] = 0x00;
        *aad_len_out = 24u;
    } else {
        *aad_len_out = 22u;
    }
}

static void ccmp_cbc_step(const uint8_t tk[16], uint8_t x[16], uint8_t b[16]) {
    for (int i = 0; i < 16; i++) b[i] ^= x[i];
    dde_aes128_encrypt(tk, b, x);
}

static void ccmp_cbc_mac(const uint8_t tk[16], const uint8_t nonce[13],
                         const uint8_t *aad, size_t aad_len,
                         const uint8_t *plain, size_t len,
                         uint8_t mic[8]) {
    uint8_t x[16], b[16];
    /* B_0: Flags=0x59 (Adata=1, M'=3 -> 8B MIC, L'=1 -> 2B len) | Nonce[13] | len_be16 */
    b[0] = 0x59u;
    wpa_memcpy(b + 1, nonce, 13);
    b[14] = (uint8_t)(len >> 8);
    b[15] = (uint8_t)(len);
    dde_aes128_encrypt(tk, b, x);

    /* AAD blocks: 2B length (22 or 24) + aad_len bytes -> 2 padded 16B blocks */
    wpa_memset(b, 0, 16);
    b[1] = (uint8_t)aad_len;
    wpa_memcpy(b + 2, aad, 14);
    ccmp_cbc_step(tk, x, b);

    wpa_memset(b, 0, 16);
    wpa_memcpy(b, aad + 14, aad_len - 14);
    ccmp_cbc_step(tk, x, b);

    /* Plaintext blocks */
    for (size_t off = 0; off < len; off += 16) {
        wpa_memset(b, 0, 16);
        size_t chunk = (len - off > 16) ? 16 : (len - off);
        wpa_memcpy(b, plain + off, chunk);
        ccmp_cbc_step(tk, x, b);
    }
    wpa_memcpy(mic, x, 8);
}

static void ccmp_ctr_crypt(const uint8_t tk[16], const uint8_t nonce[13],
                           const uint8_t *in, uint8_t *out, size_t len,
                           const uint8_t mic_in[8], uint8_t mic_out[8]) {
    uint8_t ctr[16], s[16];
    ctr[0] = 0x01u; /* L'=1 */
    wpa_memcpy(ctr + 1, nonce, 13);
    /* S_0 masks the 8-byte MIC */
    ctr[14] = 0; ctr[15] = 0;
    dde_aes128_encrypt(tk, ctr, s);
    for (int i = 0; i < 8; i++) mic_out[i] = mic_in[i] ^ s[i];

    uint16_t blk_idx = 1;
    for (size_t off = 0; off < len; off += 16, blk_idx++) {
        ctr[14] = (uint8_t)(blk_idx >> 8);
        ctr[15] = (uint8_t)(blk_idx);
        dde_aes128_encrypt(tk, ctr, s);
        size_t chunk = (len - off > 16) ? 16 : (len - off);
        for (size_t i = 0; i < chunk; i++) out[off + i] = in[off + i] ^ s[i];
    }
}

bool dde_ccmp_encrypt(const uint8_t tk[16], uint8_t key_id, uint64_t pn,
                      const uint8_t hdr[24],
                      const uint8_t *plain, size_t plain_len,
                      uint8_t *out_frame, size_t *out_len) {
    if (!tk || !hdr || !out_frame || (!plain && plain_len > 0)) return false;
    if (plain_len > 2312) return false;
    size_t hdr_len = 24u;
    if (!ccmp_hdr_info(hdr, &hdr_len)) return false;

    uint8_t nonce[13], aad[24], raw_mic[8], enc_mic[8];
    size_t aad_len = 0;
    wpa_memcpy(out_frame, hdr, hdr_len);
    out_frame[1] |= 0x40u; /* Protected Frame bit */

    /* 8-byte CCMP header: PN0, PN1, 0, ExtIV(0x20)|(key_id<<6), PN2, PN3, PN4, PN5 */
    uint8_t *ccmp = out_frame + hdr_len;
    ccmp[0] = (uint8_t)(pn);
    ccmp[1] = (uint8_t)(pn >> 8);
    ccmp[2] = 0x00;
    ccmp[3] = (uint8_t)(0x20u | ((key_id & 3u) << 6));
    ccmp[4] = (uint8_t)(pn >> 16);
    ccmp[5] = (uint8_t)(pn >> 24);
    ccmp[6] = (uint8_t)(pn >> 32);
    ccmp[7] = (uint8_t)(pn >> 40);

    ccmp_build_nonce_and_aad(out_frame, hdr_len, pn, nonce, aad, &aad_len);
    ccmp_cbc_mac(tk, nonce, aad, aad_len, plain, plain_len, raw_mic);
    ccmp_ctr_crypt(tk, nonce, plain, out_frame + hdr_len + 8, plain_len, raw_mic, enc_mic);
    wpa_memcpy(out_frame + hdr_len + 8 + plain_len, enc_mic, 8);
    if (out_len) *out_len = hdr_len + 8 + plain_len + 8;
    return true;
}

bool dde_ccmp_decrypt(const uint8_t tk[16],
                      const uint8_t *enc_frame, size_t enc_len,
                      uint8_t *out_frame, size_t *out_len,
                      uint64_t *out_pn) {
    if (!tk || !enc_frame || !out_frame) return false;
    if (enc_len < 24 + 8 + 8) return false;
    if (!(enc_frame[1] & 0x40u)) return false;
    size_t hdr_len = 24u;
    if (!ccmp_hdr_info(enc_frame, &hdr_len)) return false;
    if (enc_len < hdr_len + 8 + 8) return false;

    const uint8_t *ccmp = enc_frame + hdr_len;
    if (!(ccmp[3] & 0x20u)) return false; /* ExtIV must be set */

    uint64_t pn = ((uint64_t)ccmp[0]) |
                  ((uint64_t)ccmp[1] << 8) |
                  ((uint64_t)ccmp[4] << 16) |
                  ((uint64_t)ccmp[5] << 24) |
                  ((uint64_t)ccmp[6] << 32) |
                  ((uint64_t)ccmp[7] << 40);
    size_t plain_len = enc_len - hdr_len - 8 - 8;
    if (plain_len > 2312) return false;

    uint8_t nonce[13], aad[24], dec_mic[8], calc_mic[8];
    size_t aad_len = 0;
    ccmp_build_nonce_and_aad(enc_frame, hdr_len, pn, nonce, aad, &aad_len);
    ccmp_ctr_crypt(tk, nonce, enc_frame + hdr_len + 8, out_frame + hdr_len, plain_len,
                   enc_frame + hdr_len + 8 + plain_len, dec_mic);
    ccmp_cbc_mac(tk, nonce, aad, aad_len, out_frame + hdr_len, plain_len, calc_mic);
    if (wpa_memcmp_ct(dec_mic, calc_mic, 8) != 0) return false;

    wpa_memcpy(out_frame, enc_frame, hdr_len);
    out_frame[1] &= (uint8_t)~0x40u;
    if (out_len) *out_len = hdr_len + plain_len;
    if (out_pn) *out_pn = pn;
    return true;
}
