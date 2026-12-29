#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "dde_wpa2.h"

static void check_eq(const char *name, const uint8_t *got, const uint8_t *exp, size_t n) {
    if (memcmp(got, exp, n) != 0) {
        fprintf(stderr, "FAIL %s\n", name);
        assert(0);
    }
}

int main(void) {
    /* 1. FIPS 180-4 SHA-1("abc") */
    uint8_t sha[20];
    static const uint8_t exp_sha[20] = {
        0xa9,0x99,0x3e,0x36,0x47,0x06,0x81,0x6a,0xba,0x3e,
        0x25,0x71,0x78,0x50,0xc2,0x6c,0x9c,0xd0,0xd8,0x9d
    };
    dde_sha1((const uint8_t *)"abc", 3, sha);
    check_eq("sha1", sha, exp_sha, 20);

    /* 2. IEEE 802.11i PBKDF2-HMAC-SHA1("password", "IEEE", 4096) -> 32B PMK */
    uint8_t pmk[32];
    static const uint8_t exp_pmk[32] = {
        0xf4,0x2c,0x6f,0xc5,0x2d,0xf0,0xeb,0xef,0x9e,0xbb,0x4b,0x90,0xb3,0x8a,0x5f,0x90,
        0x2e,0x83,0xfe,0x1b,0x13,0x5a,0x70,0xe2,0x3a,0xed,0x76,0x2e,0x97,0x10,0xa1,0x2e
    };
    dde_pbkdf2_sha1((const uint8_t *)"password", 8, (const uint8_t *)"IEEE", 4, 4096, pmk, 32);
    check_eq("pbkdf2_ieee", pmk, exp_pmk, 32);

    /* 3. FIPS 197 AES-128 test vector */
    static const uint8_t aes_k[16] = {
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f
    };
    static const uint8_t aes_p[16] = {
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff
    };
    static const uint8_t aes_c_exp[16] = {
        0x69,0xc4,0xe0,0xd8,0x6a,0x7b,0x04,0x30,0xd8,0xcd,0xb7,0x80,0x70,0xb4,0xc5,0x5a
    };
    uint8_t aes_c[16], aes_d[16];
    dde_aes128_encrypt(aes_k, aes_p, aes_c);
    check_eq("aes128_enc", aes_c, aes_c_exp, 16);
    dde_aes128_decrypt(aes_k, aes_c, aes_d);
    check_eq("aes128_dec", aes_d, aes_p, 16);

    /* 4. RFC 3394 Section 4.1 AES-128 Key Wrap / Unwrap */
    static const uint8_t kek[16] = {
        0x00,0x01,0x02,0x03,0x04,0x05,0x06,0x07,0x08,0x09,0x0a,0x0b,0x0c,0x0d,0x0e,0x0f
    };
    static const uint8_t kd[16] = {
        0x00,0x11,0x22,0x33,0x44,0x55,0x66,0x77,0x88,0x99,0xaa,0xbb,0xcc,0xdd,0xee,0xff
    };
    static const uint8_t wrapped_exp[24] = {
        0x1f,0xa6,0x8b,0x0a,0x81,0x12,0xb4,0x47,0xae,0xf3,0x4b,0xd8,
        0xfb,0x5a,0x7b,0x82,0x9d,0x3e,0x86,0x23,0x71,0xd2,0xcf,0xe5
    };
    uint8_t wrapped[24], unwrapped[16];
    size_t wlen = 0, ulen = 0;
    assert(dde_aes128_key_wrap(kek, kd, 16, wrapped, &wlen) && wlen == 24);
    check_eq("rfc3394_wrap", wrapped, wrapped_exp, 24);
    assert(dde_aes128_key_unwrap(kek, wrapped, 24, unwrapped, &ulen) && ulen == 16);
    check_eq("rfc3394_unwrap", unwrapped, kd, 16);
    /* Tampered ciphertext must fail integrity check */
    wrapped[10] ^= 1;
    assert(!dde_aes128_key_unwrap(kek, wrapped, 24, unwrapped, &ulen));

    /* 5. IEEE 802.11i AES-CCMP-128 encrypt / decrypt + tamper check */
    uint8_t hdr[24] = {
        0x08, 0x01, 0x00, 0x00, /* Data, ToDS */
        0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, /* BSSID */
        0x52, 0x54, 0x00, 0xde, 0xad, 0x01, /* SA */
        0x11, 0x22, 0x33, 0x44, 0x55, 0x66, /* DA */
        0x10, 0x00
    };
    const uint8_t msg[] = "Hello encrypted 802.11i UEFI world!";
    uint8_t enc[128], dec[128];
    size_t elen = 0, dlen = 0;
    uint64_t pn_out = 0;
    assert(dde_ccmp_encrypt(aes_k, 0, 0x010203040506ULL, hdr, msg, sizeof(msg), enc, &elen));
    assert(elen == 24 + 8 + sizeof(msg) + 8);
    assert(dde_ccmp_decrypt(aes_k, enc, elen, dec, &dlen, &pn_out));
    assert(dlen == 24 + sizeof(msg));
    assert(pn_out == 0x010203040506ULL);
    check_eq("ccmp_plain", dec + 24, msg, sizeof(msg));
    /* Flipping a byte in ciphertext must fail MIC check */
    enc[36] ^= 0x80;
    assert(!dde_ccmp_decrypt(aes_k, enc, elen, dec, &dlen, &pn_out));

    printf("ALL WPA2/AES-KW/CCMP VECTORS PASSED\n");
    return 0;
}
