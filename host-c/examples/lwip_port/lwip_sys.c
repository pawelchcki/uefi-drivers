/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Freestanding lwIP 2.2.1 system glue (sys_now, PRNG, assert, string helpers)
 * for UEFI x86_64 applications (zero libc).
 */
#include <stddef.h>
#include <stdint.h>

#include "lwip/sys.h"
#include "uefi_drivers.h"
#include "efi_util.h"

static const struct udrv_net *g_lwip_clock_dev = NULL;
static uint32_t g_lwip_prng_state = 0;

void udrv_lwip_set_clock_dev(const struct udrv_net *dev)
{
    g_lwip_clock_dev = dev;
}

u32_t sys_now(void)
{
    if (!g_lwip_clock_dev) {
        return 0;
    }
    return (u32_t)udrv_net_now_ms(g_lwip_clock_dev);
}

static inline uint64_t udrv_rdtsc(void)
{
    uint32_t lo = 0, hi = 0;
    __asm__ __volatile__("rdtsc" : "=a"(lo), "=d"(hi));
    return ((uint64_t)hi << 32) | (uint64_t)lo;
}

uint32_t udrv_lwip_rand(void)
{
    if (g_lwip_prng_state == 0) {
        uint64_t tsc = udrv_rdtsc();
        g_lwip_prng_state = (uint32_t)(tsc ^ (tsc >> 32)) ^ 0x9E3779B9u;
        if (g_lwip_prng_state == 0) {
            g_lwip_prng_state = 0xA5A55A5Au;
        }
    }
    uint32_t x = g_lwip_prng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_lwip_prng_state = x;
    return x;
}

void udrv_lwip_assert(const char *msg, const char *file, int line)
{
    log_str("LWIP_ASSERT: ");
    log_str(msg ? msg : "(null)");
    log_str(" at ");
    log_str(file ? file : "?");
    log_str(":");
    log_i64((int64_t)line);
    log_str("\n");
}

/* Minimal freestanding string/conversion helpers needed by lwIP core (zero libc). */

int strcmp(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i] || a[i] == '\0') {
            return (int)(unsigned char)a[i] - (int)(unsigned char)b[i];
        }
    }
    return 0;
}

char *strchr(const char *s, int c)
{
    char ch = (char)c;
    while (*s != '\0') {
        if (*s == ch) {
            return (char *)s;
        }
        ++s;
    }
    return (ch == '\0') ? (char *)s : NULL;
}

char *strcpy(char *dst, const char *src)
{
    char *p = dst;
    while ((*p++ = *src++) != '\0') {
    }
    return dst;
}

char *strncpy(char *dst, const char *src, size_t n)
{
    size_t i = 0;
    for (; i < n && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
    for (; i < n; ++i) {
        dst[i] = '\0';
    }
    return dst;
}

int atoi(const char *s)
{
    if (!s) {
        return 0;
    }
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') {
        ++s;
    }
    int neg = 0;
    if (*s == '-') {
        neg = 1;
        ++s;
    } else if (*s == '+') {
        ++s;
    }
    unsigned int acc = 0;
    while (*s >= '0' && *s <= '9') {
        acc = acc * 10u + (unsigned int)(*s - '0');
        ++s;
    }
    return neg ? -(int)acc : (int)acc;
}
