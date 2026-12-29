/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Freestanding x86_64 LP64 UEFI compiler/architecture definitions for lwIP 2.2.1.
 */
#ifndef UDRV_LWIP_ARCH_CC_H
#define UDRV_LWIP_ARCH_CC_H

#include <stddef.h>
#include <stdint.h>

#define BYTE_ORDER              LITTLE_ENDIAN

/* Only use freestanding compiler headers (<stddef.h>, <stdint.h>) */
#define LWIP_NO_STDDEF_H        0
#define LWIP_NO_STDINT_H        0
#define LWIP_NO_INTTYPES_H      1
#define LWIP_NO_LIMITS_H        1
#define LWIP_NO_CTYPE_H         1
#define LWIP_NO_UNISTD_H        1

#ifndef INT_MAX
#define INT_MAX                 0x7fffffff
#endif
#ifndef UINT_MAX
#define UINT_MAX                0xffffffffU
#endif
#ifndef SHRT_MAX
#define SHRT_MAX                0x7fff
#endif
#ifndef USHRT_MAX
#define USHRT_MAX               0xffffU
#endif

/* printf format specifiers for lwIP types (LP64) */
#define X8_F                    "02x"
#define U16_F                   "u"
#define S16_F                   "d"
#define X16_F                   "x"
#define U32_F                   "u"
#define S32_F                   "d"
#define X32_F                   "x"
#define SZT_F                   "lu"

/* Structure packing */
#define PACK_STRUCT_FIELD(x)    x
#define PACK_STRUCT_STRUCT      __attribute__((packed))
#define PACK_STRUCT_BEGIN
#define PACK_STRUCT_END

/* Pseudo-random generator (implemented in lwip_sys.c, zero libc) */
uint32_t udrv_lwip_rand(void);
#define LWIP_RAND()             ((u32_t)udrv_lwip_rand())

/* Diagnostics & assertions (zero libc) */
void udrv_lwip_assert(const char *msg, const char *file, int line);
#define LWIP_PLATFORM_DIAG(x)   do { (void)0; } while (0)
#define LWIP_PLATFORM_ASSERT(x) udrv_lwip_assert((x), __FILE__, __LINE__)

#endif /* UDRV_LWIP_ARCH_CC_H */
