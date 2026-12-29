#ifndef UEFI_DRIVERS_WPA2_H
#define UEFI_DRIVERS_WPA2_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

/* SHA-1 & HMAC-SHA1 */
void dde_sha1(const uint8_t *data, size_t len, uint8_t out[20]);
void dde_hmac_sha1(const uint8_t *key, size_t key_len,
                   const uint8_t *data, size_t data_len,
                   uint8_t out[20]);

/* IEEE 802.11i PBKDF2-HMAC-SHA1 (4096 rounds) -> 32-byte PMK */
void dde_pbkdf2_sha1(const uint8_t *pass, size_t pass_len,
                     const uint8_t *ssid, size_t ssid_len,
                     uint32_t iterations, uint8_t *out, size_t out_len);

/* IEEE 802.11i PRF-384 -> 48-byte PTK (KCK[16] | KEK[16] | TK[16]) */
void dde_wpa2_derive_ptk(const uint8_t pmk[32],
                         const uint8_t aa[6], const uint8_t spa[6],
                         const uint8_t anonce[32], const uint8_t snonce[32],
                         uint8_t ptk[48]);

/* AES-128 block encrypt/decrypt */
void dde_aes128_encrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);
void dde_aes128_decrypt(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);

/* RFC 3394 AES-128 Key Unwrap (in_len must be multiple of 8, >= 24) */
bool dde_aes128_key_unwrap(const uint8_t kek[16],
                           const uint8_t *in, size_t in_len,
                           uint8_t *out, size_t *out_len);

/* RFC 3394 AES-128 Key Wrap (in_len must be multiple of 8, >= 16) */
bool dde_aes128_key_wrap(const uint8_t kek[16],
                         const uint8_t *in, size_t in_len,
                         uint8_t *out, size_t *out_len);

/* IEEE 802.11i AES-CCMP-128 (24-byte 802.11 MAC header, 8-byte CCMP hdr, 8-byte MIC).
 * Encrypt: takes 24-byte hdr + plaintext -> writes 24-byte hdr (Protected=1) + 8B CCMP hdr + ciphertext + 8B MIC.
 * Decrypt: takes full encrypted 802.11 frame -> verifies MIC and writes 24-byte hdr (Protected=0) + plaintext. */
bool dde_ccmp_encrypt(const uint8_t tk[16], uint8_t key_id, uint64_t pn,
                      const uint8_t hdr[24],
                      const uint8_t *plain, size_t plain_len,
                      uint8_t *out_frame, size_t *out_len);

bool dde_ccmp_decrypt(const uint8_t tk[16],
                      const uint8_t *enc_frame, size_t enc_len,
                      uint8_t *out_frame, size_t *out_len,
                      uint64_t *out_pn);

#endif /* UEFI_DRIVERS_WPA2_H */
