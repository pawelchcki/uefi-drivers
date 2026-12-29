#ifndef UEFI_DRIVERS_LINUX_COMPAT_H
#define UEFI_DRIVERS_LINUX_COMPAT_H

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdarg.h>
#include <limits.h>

/* --------------------------------------------------------------------------
 * Basic Linux kernel integer & annotation types (LP64)
 * -------------------------------------------------------------------------- */
typedef uint8_t   u8,  __u8,  u_int8_t;
typedef uint16_t  u16, __u16, u_int16_t;
typedef uint32_t  u32, __u32, u_int32_t;
typedef unsigned long long u64, __u64, u_int64_t;
typedef int8_t    s8,  __s8;
typedef int16_t   s16, __s16;
typedef int32_t   s32, __s32;
typedef long long s64, __s64;
typedef int64_t   off_t;
typedef char     *caddr_t;

typedef uint8_t   unchar;
typedef uint16_t  ushort;
typedef uint32_t  uint;
typedef unsigned long ulong;

typedef uint16_t  __le16;
typedef uint32_t  __le32;
typedef uint64_t  __le64;
typedef uint16_t  __be16;
typedef uint32_t  __be32;
typedef uint64_t  __be64;
typedef uint16_t  __sum16;
typedef uint32_t  __wsum;

typedef uint64_t  dma_addr_t;
typedef uint64_t  phys_addr_t;
typedef uint64_t  resource_size_t;
typedef uint32_t  gfp_t;
typedef uint64_t  netdev_features_t;
typedef int       netdev_tx_t;
typedef uint32_t  pci_power_t;
typedef uint16_t  pci_dev_flags_t;
typedef int       pci_ers_result_t;
typedef int       pci_channel_state_t;
typedef int       pm_message_t;
typedef int       irqreturn_t;
typedef int64_t   ssize_t;
typedef uint64_t  ktime_t;
typedef uint32_t  dev_t;
typedef uint32_t  umode_t;
typedef int64_t   loff_t;
typedef int32_t   pid_t;

#define __iomem
#define __user
#define __kernel
#define __force
#define __bitwise
#define __rcu
#define __percpu
#define __init
#define __exit
#define __initdata
#define __initconst
#define __exitdata
#define __read_mostly
#define __ro_after_init
#define __must_check
#define __maybe_unused      __attribute__((unused))
#define __always_unused     __attribute__((unused))
#define __packed            __attribute__((packed))
#define __aligned(x)        __attribute__((aligned(x)))
#define __printf(a, b)      __attribute__((format(printf, a, b)))
#define __weak              __attribute__((weak))
#define __counted_by(x)
#define __nonstring
#define __acquires(x)
#define __releases(x)
#define __must_hold(x)
#define __acquire(x) do { (void)0; } while (0)
#define __release(x) do { (void)0; } while (0)
#define __cond_lock(x, c) (c)
#define lock_map_acquire(l) do { (void)0; } while (0)
#define lock_map_acquire_read(l) do { (void)0; } while (0)
#define lock_map_release(l) do { (void)0; } while (0)
#define lockdep_assert(cond) do { (void)(cond); } while (0)
#define fips_enabled 0
#define __compiletime_error(msg)
#define typecheck(type, x) ({ type __dummy; typeof(x) __dummy2; (void)(&__dummy == &__dummy2); 1; })
#define typecheck_pointer(x) ((void)(x), 1)
#define DECLARE_FLEX_ARRAY(TYPE, NAME) \
    struct { struct {} __empty_##NAME; TYPE NAME[]; }
#ifndef __always_inline
#define __always_inline     inline __attribute__((always_inline))
#endif
#define noinline            __attribute__((noinline))
#define fallthrough         __attribute__((fallthrough))
#define likely(x)           __builtin_expect(!!(x), 1)
#define unlikely(x)         __builtin_expect(!!(x), 0)
#define barrier()           __asm__ __volatile__("" : : : "memory")
#define ACCESS_ONCE(x)      (*(volatile typeof(x) *)&(x))
#define READ_ONCE(x)        (*(const volatile typeof(x) *)&(x))
#define WRITE_ONCE(x, val)  do { *(volatile typeof(x) *)&(x) = (val); } while (0)
#define asmlinkage

#define BITS_PER_LONG       64
#define BITS_PER_BYTE       8
#define PAGE_SHIFT          12
#ifndef PAGE_SIZE
#define PAGE_SIZE           (1UL << PAGE_SHIFT)
#endif
#define PAGE_MASK           (~(PAGE_SIZE - 1))
#define L1_CACHE_BYTES      64
#define L1_CACHE_ALIGN(x)   ALIGN(x, L1_CACHE_BYTES)
#define SMP_CACHE_BYTES     64
#define ____cacheline_aligned __aligned(SMP_CACHE_BYTES)
#define ____cacheline_aligned_in_smp __aligned(SMP_CACHE_BYTES)
#define ____cacheline_internodealigned_in_smp __aligned(SMP_CACHE_BYTES)
#define ARCH_DMA_MINALIGN   64
#define MAX_ERRNO           4095

#define CONFIG_64BIT        1
#define CONFIG_PCI          1
#define CONFIG_NET          1
#define CONFIG_INET         1

/* Linux kconfig IS_ENABLED() */
#define __ARG_PLACEHOLDER_1 0,
#define __take_second_arg(__ignored, val, ...) val
#define __is_defined(x) ___is_defined(x)
#define ___is_defined(val) ____is_defined(__ARG_PLACEHOLDER_##val)
#define ____is_defined(arg1_or_junk) __take_second_arg(arg1_or_junk 1, 0)
#define IS_ENABLED(option) __is_defined(option)
#define IS_REACHABLE(option) IS_ENABLED(option)

#define __struct_group(TAG, NAME, ATTRS, MEMBERS...) \
    union { \
        struct { MEMBERS } ATTRS; \
        struct TAG { MEMBERS } ATTRS NAME; \
    } ATTRS
#define struct_group_tagged(TAG, NAME, MEMBERS...) \
    __struct_group(TAG, NAME, , MEMBERS)
#define struct_group(NAME, MEMBERS...) \
    __struct_group(/* no tag */, NAME, , MEMBERS)
#define struct_size(p, member, count) (sizeof(*(p)) + sizeof((p)->member[0]) * (count))
#define struct_size_t(type, member, count) (sizeof(type) + sizeof(((type *)0)->member[0]) * (count))
#define __struct_size(p) sizeof(*(p))
#define DEFINE_RAW_FLEX(type, name, member, count) \
    union { \
        u8 bytes[sizeof(type) + sizeof(((type *)0)->member[0]) * (count)]; \
        type obj; \
    } __##name##_u = { 0 }; \
    type *name = &__##name##_u.obj
#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#ifndef static_assert
#define static_assert(expr, ...) _Static_assert(expr, #expr)
#endif

/* --------------------------------------------------------------------------
 * Errno values
 * -------------------------------------------------------------------------- */
#define EPERM        1
#define ENOENT       2
#define ESRCH        3
#define EINTR        4
#define EIO          5
#define ENXIO        6
#define E2BIG        7
#define ENOEXEC      8
#define EBADF        9
#define ECHILD      10
#define EAGAIN      11
#define ENOMEM      12
#define EACCES      13
#define EFAULT      14
#define EBUSY       16
#define EEXIST      17
#define ENODEV      19
#define ENOTDIR     20
#define EISDIR      21
#define EINVAL      22
#define ENFILE      23
#define EMFILE      24
#define ENOTTY      25
#define ENOSPC      28
#define EROFS       30
#define EPIPE       32
#define EDOM        33
#define ERANGE      34
#define EDEADLK     35
#define ENAMETOOLONG 36
#define ENOSYS      38
#define EWOULDBLOCK EAGAIN
#define ENOMSG      42
#define ELNRNG      48
#define ENODATA     61
#define ENOSR       63
#define ENOLINK     67
#define ECOMM       70
#define EPROTO      71
#define EMSGSIZE    90
#define EOPNOTSUPP  95
#define ENOMEDIUM   123
#define ERFKILL     132
#define EAFNOSUPPORT 97
#define EADDRINUSE  98
#define EADDRNOTAVAIL 99
#define ENETDOWN   100
#define ENETUNREACH 101
#define ECONNRESET 104
#define ENOBUFS    105
#define ETIMEDOUT  110
#define ECONNREFUSED 111
#define EHOSTDOWN  112
#define EHOSTUNREACH 113
#define EALREADY   114
#define EINPROGRESS 115
#define ESHUTDOWN  108
#define ERESTARTSYS 512
#define EPROBE_DEFER 517
#define ENOTSUPP   524

static inline void *ERR_PTR(long error) { return (void *)error; }
static inline long PTR_ERR(const void *ptr) { return (long)ptr; }
static inline bool IS_ERR(const void *ptr) {
    return unlikely((unsigned long)(void *)ptr >= (unsigned long)-MAX_ERRNO);
}
static inline bool IS_ERR_OR_NULL(const void *ptr) {
    return unlikely(!ptr) || IS_ERR(ptr);
}
static inline int PTR_ERR_OR_ZERO(const void *ptr) {
    return IS_ERR(ptr) ? (int)PTR_ERR(ptr) : 0;
}

/* --------------------------------------------------------------------------
 * Common kernel macros, min/max, align, bitops, byteorder
 * -------------------------------------------------------------------------- */
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))
#define container_of(ptr, type, member) ({                      \
    const typeof(((type *)0)->member) *__mptr = (ptr);          \
    (type *)((char *)__mptr - offsetof(type, member));          \
})
#define container_of_const(ptr, type, member) container_of(ptr, type, member)
#define offsetofend(TYPE, MEMBER) (offsetof(TYPE, MEMBER) + sizeof(((TYPE *)0)->MEMBER))
#define sizeof_field(TYPE, MEMBER) sizeof((((TYPE *)0)->MEMBER))
#define flex_array_size(p, member, count) (sizeof((p)->member[0]) * (count))
#define BITS_PER_TYPE(type) (sizeof(type) * BITS_PER_BYTE)

#define ALIGN(x, a)         (((x) + ((typeof(x))(a) - 1)) & ~((typeof(x))(a) - 1))
#define ALIGN_DOWN(x, a)    ((x) & ~((typeof(x))(a) - 1))
#define PTR_ALIGN(p, a)     ((typeof(p))ALIGN((unsigned long)(p), (a)))
#define IS_ALIGNED(x, a)    (((x) & ((typeof(x))(a) - 1)) == 0)
#define DIV_ROUND_UP(n, d)  (((n) + (d) - 1) / (d))
#define DIV_ROUND_DOWN_ULL(ll, d) ((unsigned long long)(ll) / (d))
#define DIV_ROUND_CLOSEST(x, d) (((x) + ((d) / 2)) / (d))
#define round_up(x, y)      ((((x) - 1) | ((typeof(x))(y) - 1)) + 1)
#define round_down(x, y)    ((x) & ~((typeof(x))(y) - 1))
#define roundup(x, y)       ((((x) + ((y) - 1)) / (y)) * (y))
#define rounddown(x, y)     ((x) - ((x) % (y)))
static inline u64 roundup_u64(u64 x, u32 y) { return ((x + y - 1) / y) * y; }

#define min(x, y) ({ typeof(x) _x = (x); typeof(y) _y = (y); _x < _y ? _x : _y; })
#define max(x, y) ({ typeof(x) _x = (x); typeof(y) _y = (y); _x > _y ? _x : _y; })
#define min3(x, y, z) min(min((x), (y)), (z))
#define max3(x, y, z) max(max((x), (y)), (z))
#define umin(x, y) min_t(unsigned long long, (x), (y))
#define umax(x, y) max_t(unsigned long long, (x), (y))
#define min_t(type, x, y) ({ type _x = (x); type _y = (y); _x < _y ? _x : _y; })
#define max_t(type, x, y) ({ type _x = (x); type _y = (y); _x > _y ? _x : _y; })
#define clamp(val, lo, hi) min((typeof(val))max(val, lo), hi)
#define clamp_t(type, val, lo, hi) min_t(type, max_t(type, val, lo), hi)
#define clamp_val(val, lo, hi) clamp_t(typeof(val), val, lo, hi)
#define swap(a, b) do { typeof(a) __tmp = (a); (a) = (b); (b) = __tmp; } while (0)
#define abs(x) ({ long __x = (x); __x < 0 ? -__x : __x; })
#define abs_diff(a, b) ({ typeof(a) __a = (a); typeof(b) __b = (b); __a > __b ? __a - __b : __b - __a; })

#define BIT(nr)             (1UL << (nr))
#define BIT_ULL(nr)         (1ULL << (nr))
#define BITS_TO_LONGS(nr)   DIV_ROUND_UP(nr, BITS_PER_LONG)
#define BITS_TO_BYTES(nr)   DIV_ROUND_UP(nr, BITS_PER_BYTE)
#define BITS_TO_U32(nr)     DIV_ROUND_UP(nr, 32)
#define BITS_TO_U64(nr)     DIV_ROUND_UP(nr, 64)
#define DECLARE_BITMAP(name, bits) unsigned long name[BITS_TO_LONGS(bits)]
#define GENMASK(h, l)       (((~0UL) - (1UL << (l)) + 1) & (~0UL >> (BITS_PER_LONG - 1 - (h))))
#define GENMASK_ULL(h, l)   (((~0ULL) - (1ULL << (l)) + 1) & (~0ULL >> (64 - 1 - (h))))

#define upper_32_bits(n)    ((u32)(((n) >> 16) >> 16))
#define lower_32_bits(n)    ((u32)((n) & 0xffffffffUL))
#define U64_MAX             ((u64)~0ULL)
#define U32_MAX             ((u32)~0U)
#define U16_MAX             ((u16)~0U)
#define U8_MAX              ((u8)~0U)
#define S64_MAX             ((s64)(U64_MAX >> 1))
#define S64_MIN             (-S64_MAX - 1)
#define S32_MAX             ((s32)(U32_MAX >> 1))
#define S32_MIN             (-S32_MAX - 1)
#define S16_MAX             ((s16)(U16_MAX >> 1))
#define S16_MIN             ((s16)(-S16_MAX - 1))
#define S8_MAX              ((s8)(U8_MAX >> 1))
#define S8_MIN              ((s8)(-S8_MAX - 1))
#define INT_MAX_K           INT_MAX
#define UINT_MAX_K          UINT_MAX

#define BUILD_BUG_ON(condition) ((void)sizeof(char[1 - 2 * !!(condition)]))
#define BUILD_BUG_ON_MSG(cond, msg) BUILD_BUG_ON(cond)
#define BUILD_BUG_ON_ZERO(e)    ((int)(sizeof(struct { int:(-!!(e)); })))
#define __BUILD_BUG_ON_NOT_POWER_OF_2(n) BUILD_BUG_ON(((n) == 0) || (((n) & ((n) - 1)) != 0))
#define BUG()                   do { dde_bug(__FILE__, __LINE__); } while (0)
#define BUG_ON(cond)            do { if (unlikely(cond)) BUG(); } while (0)
#define WARN_ON(cond)           ({ int __r = !!(cond); if (unlikely(__r)) dde_warn(__FILE__, __LINE__); __r; })
#define WARN_ON_ONCE(cond)      WARN_ON(cond)
#define WARN(cond, fmt, ...)    ({ int __r = !!(cond); if (unlikely(__r)) printk(fmt, ##__VA_ARGS__); __r; })
#define WARN_ONCE(cond, fmt, ...) WARN(cond, fmt, ##__VA_ARGS__)

void dde_bug(const char *file, int line);
void dde_warn(const char *file, int line);

static inline int is_power_of_2(unsigned long n) { return (n != 0 && ((n & (n - 1)) == 0)); }
static inline unsigned long __roundup_pow_of_two(unsigned long n) {
    if (n <= 1) return 1;
    return 1UL << (64 - __builtin_clzl(n - 1));
}
#define roundup_pow_of_two(n) \
    (__builtin_constant_p(n) ? (((n) <= 1) ? 1UL : (1UL << (64 - __builtin_clzl((unsigned long)(n) - 1)))) : __roundup_pow_of_two(n))
static inline unsigned long rounddown_pow_of_two(unsigned long n) {
    if (n == 0) return 0;
    return 1UL << (63 - __builtin_clzl(n));
}
static inline int fls(unsigned int x) { return x ? 32 - __builtin_clz(x) : 0; }
static inline unsigned long __fls(unsigned long word) { return 63 - (unsigned long)__builtin_clzl(word); }
static inline int ffs(int x) { return __builtin_ffs(x); }
static inline unsigned long ffz(unsigned long word) { return __builtin_ctzl(~word); }
static inline s32 sign_extend32(u32 value, int index) {
    u8 shift = (u8)(31 - index);
    return (s32)(value << shift) >> shift;
}
static inline s64 sign_extend64(u64 value, int index) {
    u8 shift = (u8)(63 - index);
    return (s64)(value << shift) >> shift;
}
static inline unsigned int bcd2bin(unsigned char val) {
    return (val & 0x0f) + (val >> 4) * 10;
}
static inline unsigned char bin2bcd(unsigned int val) {
    return (unsigned char)(((val / 10) << 4) + (val % 10));
}
void sort(void *base, size_t num, size_t size,
          int (*cmp_func)(const void *, const void *),
          void (*swap_func)(void *, void *, int size));
void *bsearch(const void *key, const void *base, size_t num, size_t size,
              int (*cmp)(const void *key, const void *elt));
#define ilog2(n) ((n) ? (63 - __builtin_clzll((unsigned long long)(n))) : 0)
static inline unsigned long __ffs(unsigned long word) { return __builtin_ctzl(word); }
static inline unsigned long __ffs64(u64 word) { return (unsigned long)__builtin_ctzll(word); }
static inline unsigned int hweight32(unsigned int w) {
    w -= (w >> 1) & 0x55555555u;
    w = (w & 0x33333333u) + ((w >> 2) & 0x33333333u);
    return (((w + (w >> 4)) & 0x0f0f0f0fu) * 0x01010101u) >> 24;
}
static inline unsigned int hweight16(unsigned int w) { return hweight32(w & 0xffffu); }
static inline unsigned int hweight8(unsigned int w) { return hweight32(w & 0xffu); }
static inline unsigned long hweight_long(unsigned long w) {
    return (unsigned long)hweight32((unsigned int)w) + (unsigned long)hweight32((unsigned int)(w >> 32));
}
#define HWEIGHT32(w) __builtin_popcount((unsigned int)(w))
#define HWEIGHT16(w) __builtin_popcount((unsigned int)((w) & 0xffffu))
#define HWEIGHT8(w)  __builtin_popcount((unsigned int)((w) & 0xffu))
static inline u64 div_u64(u64 dividend, u32 divisor) { return dividend / divisor; }
static inline u64 div_u64_rem(u64 dividend, u32 divisor, u32 *remainder) {
    *remainder = (u32)(dividend % divisor);
    return dividend / divisor;
}
static inline s64 div_s64(s64 dividend, s32 divisor) { return dividend / divisor; }
static inline u64 div64_u64(u64 dividend, u64 divisor) { return dividend / divisor; }
#define do_div(n, base) ({ \
    u32 __base = (u32)(base); \
    u32 __rem = (u32)((u64)(n) % __base); \
    (n) = (u64)(n) / __base; \
    __rem; \
})
#define NUMA_NO_NODE (-1)

/* Bitops */
static inline void set_bit(long nr, volatile unsigned long *addr) {
    addr[nr / BITS_PER_LONG] |= (1UL << (nr % BITS_PER_LONG));
}
static inline void __set_bit(long nr, volatile unsigned long *addr) { set_bit(nr, addr); }
static inline void clear_bit(long nr, volatile unsigned long *addr) {
    addr[nr / BITS_PER_LONG] &= ~(1UL << (nr % BITS_PER_LONG));
}
static inline void __clear_bit(long nr, volatile unsigned long *addr) { clear_bit(nr, addr); }
static inline void clear_bit_unlock(long nr, volatile unsigned long *addr) { barrier(); clear_bit(nr, addr); }
static inline int test_bit(long nr, const volatile unsigned long *addr) {
    return (int)((addr[nr / BITS_PER_LONG] >> (nr % BITS_PER_LONG)) & 1UL);
}
static inline int test_and_set_bit(long nr, volatile unsigned long *addr) {
    int old = test_bit(nr, addr);
    set_bit(nr, addr);
    return old;
}
static inline int __test_and_set_bit(long nr, volatile unsigned long *addr) {
    return test_and_set_bit(nr, addr);
}
static inline int __test_and_clear_bit(long nr, volatile unsigned long *addr) {
    int old = test_bit(nr, addr);
    clear_bit(nr, addr);
    return old;
}
static inline int test_and_set_bit_lock(long nr, volatile unsigned long *addr) {
    return test_and_set_bit(nr, addr);
}
static inline int test_and_clear_bit(long nr, volatile unsigned long *addr) {
    int old = test_bit(nr, addr);
    clear_bit(nr, addr);
    return old;
}
static inline void bitmap_zero(unsigned long *dst, unsigned int nbits) {
    unsigned int len = BITS_TO_LONGS(nbits);
    for (unsigned int i = 0; i < len; i++) dst[i] = 0;
}
static inline void bitmap_fill(unsigned long *dst, unsigned int nbits) {
    unsigned int len = BITS_TO_LONGS(nbits);
    for (unsigned int i = 0; i < len; i++) dst[i] = ~0UL;
}
static inline void bitmap_copy(unsigned long *dst, const unsigned long *src, unsigned int nbits) {
    unsigned int len = BITS_TO_LONGS(nbits);
    for (unsigned int i = 0; i < len; i++) dst[i] = src[i];
}
static inline void bitmap_or(unsigned long *dst, const unsigned long *src1,
                             const unsigned long *src2, unsigned int nbits) {
    unsigned int len = BITS_TO_LONGS(nbits);
    for (unsigned int i = 0; i < len; i++) dst[i] = src1[i] | src2[i];
}
static inline void bitmap_and(unsigned long *dst, const unsigned long *src1,
                              const unsigned long *src2, unsigned int nbits) {
    unsigned int len = BITS_TO_LONGS(nbits);
    for (unsigned int i = 0; i < len; i++) dst[i] = src1[i] & src2[i];
}
static inline unsigned int bitmap_weight(const unsigned long *src, unsigned int nbits) {
    unsigned int w = 0;
    for (unsigned int i = 0; i < nbits; i++) {
        if (test_bit((long)i, src)) w++;
    }
    return w;
}
static inline bool bitmap_empty(const unsigned long *src, unsigned int nbits) {
    return bitmap_weight(src, nbits) == 0;
}
static inline unsigned long find_next_bit(const unsigned long *addr, unsigned long size, unsigned long offset) {
    for (unsigned long i = offset; i < size; i++) {
        if (test_bit((long)i, addr)) return i;
    }
    return size;
}
static inline unsigned long find_next_zero_bit(const unsigned long *addr, unsigned long size, unsigned long offset) {
    for (unsigned long i = offset; i < size; i++) {
        if (!test_bit((long)i, addr)) return i;
    }
    return size;
}
static inline unsigned long find_first_bit(const unsigned long *addr, unsigned long size) {
    return find_next_bit(addr, size, 0);
}
static inline unsigned long find_first_zero_bit(const unsigned long *addr, unsigned long size) {
    return find_next_zero_bit(addr, size, 0);
}
static inline unsigned long find_last_bit(const unsigned long *addr, unsigned long size) {
    for (unsigned long i = size; i > 0; i--) {
        if (test_bit((long)(i - 1), addr)) return i - 1;
    }
    return size;
}
#define for_each_set_bit(bit, addr, size) \
    for ((bit) = find_next_bit((addr), (size), 0); (bit) < (size); (bit) = find_next_bit((addr), (size), (bit) + 1))
#define for_each_clear_bit(bit, addr, size) \
    for ((bit) = find_next_zero_bit((addr), (size), 0); (bit) < (size); (bit) = find_next_zero_bit((addr), (size), (bit) + 1))

/* Byteorder (x86_64 is little-endian) */
#ifndef __LITTLE_ENDIAN
#define __LITTLE_ENDIAN 1234
#endif
#ifndef __BYTE_ORDER
#define __BYTE_ORDER __LITTLE_ENDIAN
#endif

static inline u16 swab16(u16 x) { return __builtin_bswap16(x); }
static inline u32 swab32(u32 x) { return __builtin_bswap32(x); }
static inline u64 swab64(u64 x) { return __builtin_bswap64(x); }

#define cpu_to_le16(x)  ((__le16)(u16)(x))
#define le16_to_cpu(x)  ((u16)(__le16)(x))
#define cpu_to_le32(x)  ((__le32)(u32)(x))
#define le32_to_cpu(x)  ((u32)(__le32)(x))
#define cpu_to_le64(x)  ((__le64)(u64)(x))
#define le64_to_cpu(x)  ((u64)(__le64)(x))
#define __cpu_to_le16(x) cpu_to_le16(x)
#define __le16_to_cpu(x) le16_to_cpu(x)
#define __cpu_to_le32(x) cpu_to_le32(x)
#define __le32_to_cpu(x) le32_to_cpu(x)
#define __cpu_to_le64(x) cpu_to_le64(x)
#define __le64_to_cpu(x) le64_to_cpu(x)
#define __constant_cpu_to_le16(x) cpu_to_le16(x)
#define __constant_cpu_to_le32(x) cpu_to_le32(x)
#define __constant_le16_to_cpu(x) le16_to_cpu(x)
#define __constant_le32_to_cpu(x) le32_to_cpu(x)
#define le16_to_cpup(p) le16_to_cpu(*(const __le16 *)(p))
#define le32_to_cpup(p) le32_to_cpu(*(const __le32 *)(p))
#define le64_to_cpup(p) le64_to_cpu(*(const __le64 *)(p))
#define __le16_to_cpup(p) le16_to_cpup(p)
#define __le32_to_cpup(p) le32_to_cpup(p)
#define __le64_to_cpup(p) le64_to_cpup(p)
static inline void le16_add_cpu(__le16 *var, u16 val) { *var = cpu_to_le16(le16_to_cpu(*var) + val); }
static inline void le32_add_cpu(__le32 *var, u32 val) { *var = cpu_to_le32(le32_to_cpu(*var) + val); }

#define __swab16_const(x) ((u16)((((u16)(x) & 0x00ffu) << 8) | (((u16)(x) & 0xff00u) >> 8)))
#define __swab32_const(x) ((u32)((((u32)(x) & 0x000000ffu) << 24) | \
                                 (((u32)(x) & 0x0000ff00u) <<  8) | \
                                 (((u32)(x) & 0x00ff0000u) >>  8) | \
                                 (((u32)(x) & 0xff000000u) >> 24)))
#define cpu_to_be16(x)  ((__be16)__swab16_const(x))
#define be16_to_cpu(x)  __swab16_const(x)
#define cpu_to_be32(x)  ((__be32)__swab32_const(x))
#define be32_to_cpu(x)  __swab32_const(x)
#define cpu_to_be64(x)  ((__be64)swab64((u64)(x)))
#define be64_to_cpu(x)  swab64((u64)(__be64)(x))
#define __cpu_to_be16(x) cpu_to_be16(x)
#define __be16_to_cpu(x) be16_to_cpu(x)
#define __cpu_to_be32(x) cpu_to_be32(x)
#define __be32_to_cpu(x) be32_to_cpu(x)
#define __cpu_to_be64(x) cpu_to_be64(x)
#define __be64_to_cpu(x) be64_to_cpu(x)
#define be16_to_cpup(p) be16_to_cpu(*(const __be16 *)(p))
#define be32_to_cpup(p) be32_to_cpu(*(const __be32 *)(p))
#define htons(x)        cpu_to_be16(x)
#define ntohs(x)        be16_to_cpu(x)
#define htonl(x)        cpu_to_be32(x)
#define ntohl(x)        be32_to_cpu(x)

static inline u16 get_unaligned_le16(const void *p) { u16 v; __builtin_memcpy(&v, p, 2); return v; }
static inline u32 get_unaligned_le32(const void *p) { u32 v; __builtin_memcpy(&v, p, 4); return v; }
static inline u64 get_unaligned_le64(const void *p) { u64 v; __builtin_memcpy(&v, p, 8); return v; }
static inline u16 get_unaligned_be16(const void *p) { u16 v; __builtin_memcpy(&v, p, 2); return swab16(v); }
static inline u32 get_unaligned_be32(const void *p) { u32 v; __builtin_memcpy(&v, p, 4); return swab32(v); }
static inline void put_unaligned_le16(u16 v, void *p) { __builtin_memcpy(p, &v, 2); }
static inline void put_unaligned_le32(u32 v, void *p) { __builtin_memcpy(p, &v, 4); }
static inline void put_unaligned_le64(u64 v, void *p) { __builtin_memcpy(p, &v, 8); }
static inline void put_unaligned_be16(u16 v, void *p) { u16 b = swab16(v); __builtin_memcpy(p, &b, 2); }
static inline void put_unaligned_be32(u32 v, void *p) { u32 b = swab32(v); __builtin_memcpy(p, &b, 4); }

#include "upstream_hdrs/bitfield.h"

/* Memory barriers */
#define mb()        __asm__ __volatile__("mfence" ::: "memory")
#define rmb()       __asm__ __volatile__("lfence" ::: "memory")
#define wmb()       __asm__ __volatile__("sfence" ::: "memory")
#define dma_rmb()   barrier()
#define dma_wmb()   barrier()
#define smp_mb()    mb()
#define smp_rmb()   barrier()
#define smp_wmb()   barrier()
#define smp_mb__before_atomic() barrier()
#define smp_mb__after_atomic()  barrier()
#define smp_load_acquire(p)     ({ typeof(*(p)) __v = READ_ONCE(*(p)); barrier(); __v; })
#define smp_store_release(p, v) do { barrier(); WRITE_ONCE(*(p), (v)); } while (0)
#define mmiowb()    wmb()
#define prefetch(x) __builtin_prefetch(x)
#define prefetchw(x) __builtin_prefetch(x, 1)

/* --------------------------------------------------------------------------
 * Atomic, spinlock, mutex, completion, waitqueue (single-core cooperative)
 * -------------------------------------------------------------------------- */
typedef struct { int counter; } atomic_t;
typedef struct { s64 counter; } atomic64_t;
typedef struct { atomic_t refs; } refcount_t;
static inline void refcount_set(refcount_t *r, int n) { r->refs.counter = n; }
static inline unsigned int refcount_read(const refcount_t *r) { return (unsigned int)r->refs.counter; }
static inline void refcount_inc(refcount_t *r) { r->refs.counter++; }
static inline bool refcount_dec_and_test(refcount_t *r) { return (--r->refs.counter) == 0; }
static inline bool refcount_inc_not_zero(refcount_t *r) {
    if (r->refs.counter == 0) return false;
    r->refs.counter++;
    return true;
}
#define ATOMIC_INIT(i) { (i) }
#define ATOMIC64_INIT(i) { (i) }
static inline int atomic_read(const atomic_t *v) { return READ_ONCE(v->counter); }
static inline void atomic_set(atomic_t *v, int i) { WRITE_ONCE(v->counter, i); }
static inline void atomic_inc(atomic_t *v) { v->counter++; }
static inline void atomic_dec(atomic_t *v) { v->counter--; }
static inline int atomic_dec_and_test(atomic_t *v) { return (--v->counter) == 0; }
static inline int atomic_inc_and_test(atomic_t *v) { return (++v->counter) == 0; }
static inline int atomic_dec_if_positive(atomic_t *v) {
    int c = v->counter;
    if (c > 0) v->counter = c - 1;
    return c - 1;
}
static inline int atomic_inc_return(atomic_t *v) { return ++v->counter; }
static inline int atomic_dec_return(atomic_t *v) { return --v->counter; }
static inline void atomic_add(int i, atomic_t *v) { v->counter += i; }
static inline void atomic_sub(int i, atomic_t *v) { v->counter -= i; }
static inline int atomic_cmpxchg(atomic_t *v, int old, int new_val) {
    int cur = v->counter;
    if (cur == old) v->counter = new_val;
    return cur;
}
static inline int atomic_fetch_add_unless(atomic_t *v, int a, int u) {
    int cur = v->counter;
    if (cur != u) v->counter = cur + a;
    return cur;
}
static inline bool atomic_add_unless(atomic_t *v, int a, int u) {
    return atomic_fetch_add_unless(v, a, u) != u;
}
static inline s64 atomic64_read(const atomic64_t *v) { return READ_ONCE(v->counter); }
static inline void atomic64_set(atomic64_t *v, s64 i) { WRITE_ONCE(v->counter, i); }
static inline void atomic64_inc(atomic64_t *v) { v->counter++; }
static inline void atomic64_dec(atomic64_t *v) { v->counter--; }
static inline s64 atomic64_inc_return(atomic64_t *v) { return ++v->counter; }
static inline s64 atomic64_add_return(s64 i, atomic64_t *v) { return (v->counter += i); }

typedef struct { int locked; } spinlock_t;
#define DEFINE_SPINLOCK(x) spinlock_t x = { 0 }
#define spin_lock_init(l)  do { (l)->locked = 0; } while (0)
#define spin_lock(l)       do { (l)->locked = 1; } while (0)
#define spin_unlock(l)     do { (l)->locked = 0; } while (0)
#define spin_lock_irq(l)   spin_lock(l)
#define spin_unlock_irq(l) spin_unlock(l)
#define spin_lock_nested(l, s) do { (void)(s); spin_lock(l); } while (0)
#define spin_lock_bh(l)    spin_lock(l)
#define spin_unlock_bh(l)  spin_unlock(l)
#define spin_lock_irqsave(l, flags)     do { (flags) = 0; (l)->locked = 1; } while (0)
#define spin_unlock_irqrestore(l, flags) do { (void)(flags); (l)->locked = 0; } while (0)
#define spin_trylock(l)    (!(l)->locked ? ((l)->locked = 1, 1) : 0)
#define spin_trylock_bh(l) spin_trylock(l)

struct mutex { int locked; };
#define DEFINE_MUTEX(x) struct mutex x = { 0 }
static inline void mutex_init(struct mutex *m) { m->locked = 0; }
static inline void mutex_destroy(struct mutex *m) { (void)m; }
static inline void mutex_lock(struct mutex *m) { m->locked = 1; }
static inline void mutex_unlock(struct mutex *m) { m->locked = 0; }
static inline int  mutex_trylock(struct mutex *m) { return !m->locked ? (m->locked = 1, 1) : 0; }
static inline int  mutex_is_locked(struct mutex *m) { return m->locked; }
struct lock_class_key { int dummy; };
#define lockdep_set_class(lock, key) do { (void)(lock); (void)(key); } while (0)
#define lockdep_is_held(l)     ((void)(l), 1)
static inline void dump_stack(void) {}
#define lockdep_assert_held(l) do { (void)(l); } while (0)
#define lockdep_assert_not_held(l) do { (void)(l); } while (0)

static inline void rtnl_lock(void) {}
static inline void rtnl_unlock(void) {}
static inline int  rtnl_is_locked(void) { return 1; }
static inline void rcu_read_lock(void) {}
static inline void rcu_read_unlock(void) {}
static inline void synchronize_rcu(void) {}
static inline void synchronize_net(void) {}

struct rcu_head {
    struct rcu_head *next;
    void (*func)(struct rcu_head *head);
};
#define rcu_dereference(p)              (p)
#define rcu_dereference_protected(p, c) ((void)(c), (p))
#define rcu_dereference_check(p, c)     ((void)(c), (p))
#define rcu_dereference_raw(p)          (p)
#define rcu_access_pointer(p)           (p)
#define rcu_assign_pointer(p, v)        do { barrier(); (p) = (v); } while (0)
#define rcu_replace_pointer(p, v, c)    ({ typeof(p) __old = (p); (void)(c); barrier(); (p) = (v); __old; })
#define RCU_INIT_POINTER(p, v)          do { (p) = (v); } while (0)
static inline void call_rcu(struct rcu_head *head, void (*func)(struct rcu_head *)) {
    if (func && head) func(head);
}
#define kfree_rcu(ptr, rhf)             do { (void)&(ptr)->rhf; kfree(ptr); } while (0)
#define __DDE_CONCAT2(a, b) a##b
#define __DDE_CONCAT(a, b)  __DDE_CONCAT2(a, b)
static inline int __dde_guard_rcu(void) { return 0; }
static inline int __dde_guard_mutex(void *m) { (void)m; return 0; }
static inline int __dde_guard_spinlock(void *l) { (void)l; return 0; }
static inline int __dde_guard_spinlock_irq(void *l) { (void)l; return 0; }
static inline int __dde_guard_spinlock_irqsave(void *l) { (void)l; return 0; }
static inline int __dde_guard_spinlock_bh(void *l) { (void)l; return 0; }
static inline int __dde_guard_wiphy(void *w) { (void)w; return 0; }
#define guard(name) int __DDE_CONCAT(__dde_g_, __LINE__) __maybe_unused = __dde_guard_##name
#define scoped_guard(name, args...) for (int __dde_sg = 0; !__dde_sg; __dde_sg = 1)
#define DEFINE_GUARD(_name, _type, _lock, _unlock) \
    static inline int __dde_guard_##_name(_type _T) { (void)_T; return 0; }
static inline void local_bh_disable(void) {}
static inline void local_bh_enable(void) {}
static inline void preempt_disable(void) {}
static inline void preempt_enable(void) {}
static inline int  in_interrupt(void) { return 0; }
static inline int  in_atomic(void) { return 0; }
static inline void might_sleep(void) {}
static inline int  cond_resched(void) { return 0; }

/* --------------------------------------------------------------------------
 * Doubly-linked list (struct list_head)
 * -------------------------------------------------------------------------- */
struct list_head {
    struct list_head *next, *prev;
};

#define LIST_HEAD_INIT(name) { &(name), &(name) }
#define LIST_HEAD(name) struct list_head name = LIST_HEAD_INIT(name)

static inline void INIT_LIST_HEAD(struct list_head *list) {
    list->next = list;
    list->prev = list;
}
static inline void __list_add(struct list_head *n, struct list_head *prev, struct list_head *next) {
    next->prev = n;
    n->next = next;
    n->prev = prev;
    prev->next = n;
}
static inline void list_add(struct list_head *n, struct list_head *head) {
    __list_add(n, head, head->next);
}
static inline void list_add_tail(struct list_head *n, struct list_head *head) {
    __list_add(n, head->prev, head);
}
static inline void list_del(struct list_head *entry) {
    entry->next->prev = entry->prev;
    entry->prev->next = entry->next;
    entry->next = NULL;
    entry->prev = NULL;
}
static inline void list_del_init(struct list_head *entry) {
    list_del(entry);
    INIT_LIST_HEAD(entry);
}
static inline void list_replace(struct list_head *old, struct list_head *n) {
    n->next = old->next;
    n->next->prev = n;
    n->prev = old->prev;
    n->prev->next = n;
}
static inline void list_replace_init(struct list_head *old, struct list_head *n) {
    list_replace(old, n);
    INIT_LIST_HEAD(old);
}
static inline int list_empty(const struct list_head *head) {
    return head->next == head;
}
static inline int list_is_singular(const struct list_head *head) {
    return !list_empty(head) && (head->next == head->prev);
}
static inline void list_move(struct list_head *list, struct list_head *head) {
    list_del(list);
    list_add(list, head);
}
static inline void list_move_tail(struct list_head *list, struct list_head *head) {
    list_del(list);
    list_add_tail(list, head);
}
static inline void list_splice_tail(const struct list_head *list, struct list_head *head) {
    if (!list_empty(list)) {
        struct list_head *first = list->next;
        struct list_head *last = list->prev;
        struct list_head *at = head->prev;
        first->prev = at;
        at->next = first;
        last->next = head;
        head->prev = last;
    }
}
static inline void list_splice_tail_init(struct list_head *list, struct list_head *head) {
    if (!list_empty(list)) {
        list_splice_tail(list, head);
        INIT_LIST_HEAD(list);
    }
}
static inline void list_cut_position(struct list_head *list, struct list_head *head, struct list_head *entry) {
    if (list_empty(head)) return;
    if (list_is_singular(head) && head->next != entry && head != entry) return;
    if (entry == head) {
        INIT_LIST_HEAD(list);
    } else {
        struct list_head *new_first = entry->next;
        list->next = head->next;
        list->next->prev = list;
        list->prev = entry;
        entry->next = list;
        head->next = new_first;
        new_first->prev = head;
    }
}
static inline void list_splice_init(struct list_head *list, struct list_head *head) {
    if (!list_empty(list)) {
        struct list_head *first = list->next;
        struct list_head *last = list->prev;
        struct list_head *at = head->next;
        first->prev = head;
        head->next = first;
        last->next = at;
        at->prev = last;
        INIT_LIST_HEAD(list);
    }
}
#define list_entry(ptr, type, member) container_of(ptr, type, member)
#define list_first_entry(ptr, type, member) list_entry((ptr)->next, type, member)
#define list_last_entry(ptr, type, member) list_entry((ptr)->prev, type, member)
#define list_first_entry_or_null(ptr, type, member) ({ \
    struct list_head *__head = (ptr); \
    struct list_head *__pos = __head->next; \
    __pos != __head ? list_entry(__pos, type, member) : NULL; \
})
static inline int list_is_last(const struct list_head *list, const struct list_head *head) {
    return list->next == head;
}
#define list_for_each(pos, head) \
    for ((pos) = (head)->next; (pos) != (head); (pos) = (pos)->next)
#define list_for_each_safe(pos, n, head) \
    for ((pos) = (head)->next, (n) = (pos)->next; (pos) != (head); (pos) = (n), (n) = (pos)->next)
#define list_for_each_entry(pos, head, member) \
    for ((pos) = list_entry((head)->next, typeof(*(pos)), member); \
         &(pos)->member != (head); \
         (pos) = list_entry((pos)->member.next, typeof(*(pos)), member))
#define list_for_each_entry_continue(pos, head, member) \
    for ((pos) = list_entry((pos)->member.next, typeof(*(pos)), member); \
         &(pos)->member != (head); \
         (pos) = list_entry((pos)->member.next, typeof(*(pos)), member))
#define list_for_each_entry_safe(pos, n, head, member) \
    for ((pos) = list_entry((head)->next, typeof(*(pos)), member), \
         (n) = list_entry((pos)->member.next, typeof(*(pos)), member); \
         &(pos)->member != (head); \
         (pos) = (n), (n) = list_entry((n)->member.next, typeof(*(n)), member))
static inline size_t list_count_nodes(struct list_head *head) {
    struct list_head *pos;
    size_t cnt = 0;
    list_for_each(pos, head) cnt++;
    return cnt;
}

struct hlist_node { struct hlist_node *next, **pprev; };
struct hlist_head { struct hlist_node *first; };
#define INIT_HLIST_HEAD(ptr) ((ptr)->first = NULL)
static inline void hlist_add_head(struct hlist_node *n, struct hlist_head *h) {
    struct hlist_node *first = h->first;
    n->next = first;
    if (first) first->pprev = &n->next;
    h->first = n;
    n->pprev = &h->first;
}
static inline void hlist_del_init(struct hlist_node *n) {
    if (n->pprev) {
        struct hlist_node *next = n->next;
        struct hlist_node **pprev = n->pprev;
        *pprev = next;
        if (next) next->pprev = pprev;
        n->next = NULL;
        n->pprev = NULL;
    }
}
#define hlist_entry(ptr, type, member) container_of(ptr, type, member)
#define hlist_entry_safe(ptr, type, member) ({ typeof(ptr) ____ptr = (ptr); ____ptr ? hlist_entry(____ptr, type, member) : NULL; })
#define hlist_for_each_entry(pos, head, member) \
    for ((pos) = hlist_entry_safe((head)->first, typeof(*(pos)), member); \
         (pos); \
         (pos) = hlist_entry_safe((pos)->member.next, typeof(*(pos)), member))
#define hlist_for_each_entry_safe(pos, n, head, member) \
    for ((pos) = hlist_entry_safe((head)->first, typeof(*(pos)), member); \
         (pos) && ({ (n) = (pos)->member.next; 1; }); \
         (pos) = hlist_entry_safe((n), typeof(*(pos)), member))

#define DECLARE_HASHTABLE(name, bits) struct hlist_head name[1 << (bits)]
#define HASH_SIZE(name) (ARRAY_SIZE(name))
#define HASH_BITS(name) ilog2(HASH_SIZE(name))
static inline u32 __dde_hash_min(u64 val, unsigned int bits) {
    return (u32)((val * 0x61C88647ULL) >> (32 - bits)) & ((1u << bits) - 1u);
}
#define hash_init(hashtable) do { \
    for (unsigned int __i = 0; __i < HASH_SIZE(hashtable); __i++) INIT_HLIST_HEAD(&(hashtable)[__i]); \
} while (0)
#define hash_add(hashtable, node, key) \
    hlist_add_head((node), &(hashtable)[__dde_hash_min((u64)(key), HASH_BITS(hashtable))])
#define hash_del(node) hlist_del_init(node)
#define hash_for_each_possible(name, obj, member, key) \
    hlist_for_each_entry((obj), &(name)[__dde_hash_min((u64)(key), HASH_BITS(name))], member)
#define hash_for_each_safe(name, bkt, tmp, obj, member) \
    for ((bkt) = 0; (bkt) < HASH_SIZE(name); (bkt)++) \
        hlist_for_each_entry_safe((obj), (tmp), &(name)[(bkt)], member)

/* --------------------------------------------------------------------------
 * String, memory, printk
 * -------------------------------------------------------------------------- */
void *memcpy(void *dst, const void *src, size_t n);
void *memmove(void *dst, const void *src, size_t n);
void *memset(void *dst, int c, size_t n);
static inline void memzero_explicit(void *s, size_t count) { memset(s, 0, count); barrier(); }
static inline void *memchr_inv(const void *start, int c, size_t bytes) {
    const u8 *p = (const u8 *)start;
    for (size_t i = 0; i < bytes; i++) {
        if (p[i] != (u8)c) return (void *)(p + i);
    }
    return NULL;
}
static inline const char *str_enable_disable(bool v) { return v ? "enable" : "disable"; }
static inline const char *str_enabled_disabled(bool v) { return v ? "enabled" : "disabled"; }
static inline const char *str_yes_no(bool v) { return v ? "yes" : "no"; }
static inline const char *str_on_off(bool v) { return v ? "on" : "off"; }
static inline const char *str_true_false(bool v) { return v ? "true" : "false"; }
static inline u32 get_random_u32(void) {
    static u32 s = 0x12345678u;
    s = s * 1664525u + 1013904223u;
    return s;
}
static inline u32 get_random_u32_inclusive(u32 floor, u32 ceil) {
    if (ceil <= floor) return floor;
    return floor + (get_random_u32() % (ceil - floor + 1));
}
static inline u8 get_random_u8(void) { return (u8)get_random_u32(); }
static inline u16 get_random_u16(void) { return (u16)get_random_u32(); }
static inline void get_random_bytes(void *buf, size_t nbytes) {
    u8 *p = (u8 *)buf;
    for (size_t i = 0; i < nbytes; i++) p[i] = get_random_u8();
}
int   memcmp(const void *a, const void *b, size_t n);

static inline int isdigit(int c) { return c >= '0' && c <= '9'; }
static inline int isupper(int c) { return c >= 'A' && c <= 'Z'; }
static inline int islower(int c) { return c >= 'a' && c <= 'z'; }
static inline int isalpha(int c) { return isupper(c) || islower(c); }
static inline int isalnum(int c) { return isalpha(c) || isdigit(c); }
static inline int isxdigit(int c) { return isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
static inline int isspace(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }
static inline int isprint(int c) { return c >= 0x20 && c <= 0x7e; }
static inline int isascii(int c) { return (unsigned int)c <= 0x7f; }
static inline int tolower(int c) { return isupper(c) ? (c + 32) : c; }
static inline int toupper(int c) { return islower(c) ? (c - 32) : c; }

static inline int kstrtol(const char *s, unsigned int base, long *res) {
    if (!s || !res) return -EINVAL;
    while (isspace((unsigned char)*s)) s++;
    int neg = 0;
    if (*s == '-') { neg = 1; s++; }
    else if (*s == '+') { s++; }
    if (base == 0) {
        if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
        else if (s[0] == '0') { base = 8; s++; }
        else { base = 10; }
    } else if (base == 16 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        s += 2;
    }
    long v = 0;
    bool any = false;
    while (*s) {
        int d = -1;
        if (*s >= '0' && *s <= '9') d = *s - '0';
        else if (*s >= 'a' && *s <= 'f') d = *s - 'a' + 10;
        else if (*s >= 'A' && *s <= 'F') d = *s - 'A' + 10;
        if (d < 0 || (unsigned int)d >= base) break;
        v = v * (long)base + d;
        any = true;
        s++;
    }
    if (!any) return -EINVAL;
    *res = neg ? -v : v;
    return 0;
}
static inline int kstrtoul(const char *s, unsigned int base, unsigned long *res) {
    long v = 0;
    int r = kstrtol(s, base, &v);
    if (!r) *res = (unsigned long)v;
    return r;
}
static inline int kstrtoint(const char *s, unsigned int base, int *res) {
    long v = 0;
    int r = kstrtol(s, base, &v);
    if (!r) *res = (int)v;
    return r;
}
static inline int kstrtou32(const char *s, unsigned int base, u32 *res) {
    unsigned long v = 0;
    int r = kstrtoul(s, base, &v);
    if (!r) *res = (u32)v;
    return r;
}
static inline int kstrtou8(const char *s, unsigned int base, u8 *res) {
    unsigned long v = 0;
    int r = kstrtoul(s, base, &v);
    if (!r) *res = (u8)v;
    return r;
}
size_t strlen(const char *s);
size_t strnlen(const char *s, size_t maxlen);
int   strcmp(const char *a, const char *b);
int   strncmp(const char *a, const char *b, size_t n);
static inline int strcasecmp(const char *a, const char *b) {
    while (*a && *b) {
        unsigned char ca = (unsigned char)*a++, cb = (unsigned char)*b++;
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return (int)ca - (int)cb;
    }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}
char *strcpy(char *dst, const char *src);
char *strncpy(char *dst, const char *src, size_t n);
ssize_t strscpy(char *dst, const char *src, size_t count);
ssize_t strscpy_pad(char *dst, const char *src, size_t count);
static inline size_t strlcat(char *dst, const char *src, size_t count) {
    size_t dlen = strlen(dst), slen = strlen(src);
    if (dlen < count) {
        size_t copy = count - dlen - 1;
        if (copy > slen) copy = slen;
        memcpy(dst + dlen, src, copy);
        dst[dlen + copy] = '\0';
    }
    return dlen + slen;
}
char *strchr(const char *s, int c);
int   snprintf(char *buf, size_t size, const char *fmt, ...) __printf(3, 4);
int   scnprintf(char *buf, size_t size, const char *fmt, ...) __printf(3, 4);
int   vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int   sprintf(char *buf, const char *fmt, ...) __printf(2, 3);
int   printk(const char *fmt, ...) __printf(1, 2);

struct va_format {
    const char *fmt;
    va_list *va;
};

#define KERN_EMERG   ""
#define KERN_ALERT   ""
#define KERN_CRIT    ""
#define KERN_ERR     ""
#define KERN_WARNING ""
#define KERN_NOTICE  ""
#define KERN_INFO    ""
#define KERN_DEBUG   ""

#define pr_emerg(fmt, ...)   printk(fmt, ##__VA_ARGS__)
#define pr_alert(fmt, ...)   printk(fmt, ##__VA_ARGS__)
#define pr_crit(fmt, ...)    printk(fmt, ##__VA_ARGS__)
#define pr_err(fmt, ...)     printk(fmt, ##__VA_ARGS__)
#define pr_warn(fmt, ...)    printk(fmt, ##__VA_ARGS__)
#define pr_notice(fmt, ...)  printk(fmt, ##__VA_ARGS__)
#define pr_info(fmt, ...)    printk(fmt, ##__VA_ARGS__)
#define pr_debug(fmt, ...)   do { if (0) printk(fmt, ##__VA_ARGS__); } while (0)
#define pr_info_once(fmt, ...) pr_info(fmt, ##__VA_ARGS__)
#define pr_err_once(fmt, ...)  pr_err(fmt, ##__VA_ARGS__)
#define pr_warn_once(fmt, ...) pr_warn(fmt, ##__VA_ARGS__)
#define DUMP_PREFIX_NONE    0
#define DUMP_PREFIX_ADDRESS 1
#define DUMP_PREFIX_OFFSET  2
static inline void print_hex_dump(const char *level, const char *prefix_str, int prefix_type,
                                  int rowsize, int groupsize, const void *buf, size_t len, bool ascii) {
    (void)level; (void)prefix_str; (void)prefix_type; (void)rowsize; (void)groupsize;
    (void)buf; (void)len; (void)ascii;
}
#define net_ratelimit()      1
#define printk_ratelimit()   1

#ifndef pr_fmt
#define pr_fmt(fmt) fmt
#endif

/* --------------------------------------------------------------------------
 * Memory allocation (kmalloc / vmalloc / pages)
 * -------------------------------------------------------------------------- */
#define GFP_KERNEL      0x01u
#define GFP_ATOMIC      0x02u
#define GFP_DMA         0x04u
#define GFP_DMA32       0x08u
#define __GFP_ZERO      0x100u
#define __GFP_NOWARN    0x200u
#define __GFP_COMP      0x400u
#define __GFP_COLD      0x0u

void *kmalloc(size_t size, gfp_t flags);
void *kzalloc(size_t size, gfp_t flags);
void *kcalloc(size_t n, size_t size, gfp_t flags);
void *kmalloc_array(size_t n, size_t size, gfp_t flags);
void *krealloc(const void *p, size_t new_size, gfp_t flags);
void  kfree(const void *ptr);
void *vmalloc(unsigned long size);
void *vzalloc(unsigned long size);
void *kvcalloc(size_t n, size_t size, gfp_t flags);
void *kvzalloc(size_t size, gfp_t flags);
void  vfree(const void *addr);
void  kvfree(const void *addr);
static inline void kfree_sensitive(const void *p) { kfree(p); }
static inline void *kmemdup(const void *src, size_t len, gfp_t gfp) {
    void *p = kmalloc(len, gfp);
    if (p) memcpy(p, src, len);
    return p;
}
static inline void *kvmemdup(const void *src, size_t len, gfp_t gfp) {
    return kmemdup(src, len, gfp);
}

/* Minimal kmem_cache backed by kmalloc/kfree */
#define SLAB_HWCACHE_ALIGN 0x00002000UL
struct kmem_cache { size_t obj_size; };
static inline struct kmem_cache *kmem_cache_create(const char *name, unsigned int size,
                                                   unsigned int align, unsigned int flags,
                                                   void (*ctor)(void *)) {
    (void)name; (void)align; (void)flags; (void)ctor;
    struct kmem_cache *s = (struct kmem_cache *)kzalloc(sizeof(*s), GFP_KERNEL);
    if (s) s->obj_size = size;
    return s;
}
static inline void kmem_cache_destroy(struct kmem_cache *s) { kfree(s); }
static inline void *kmem_cache_alloc(struct kmem_cache *s, gfp_t gfp) {
    return s ? kmalloc(s->obj_size, gfp) : NULL;
}
static inline void *kmem_cache_zalloc(struct kmem_cache *s, gfp_t gfp) {
    return s ? kzalloc(s->obj_size, gfp) : NULL;
}
static inline void kmem_cache_free(struct kmem_cache *s, void *x) { (void)s; kfree(x); }

/* Single-core per-CPU stubs */
typedef struct { unsigned long bits[1]; } cpumask_t;
#define for_each_possible_cpu(cpu) for ((cpu) = 0; (cpu) < 1; (cpu)++)
#define alloc_percpu(type) ((type *)kzalloc(sizeof(type), GFP_KERNEL))
#define free_percpu(ptr) kfree(ptr)
#define per_cpu_ptr(ptr, cpu) ((void)(cpu), (ptr))
#define this_cpu_ptr(ptr) (ptr)
static inline int irq_set_affinity_hint(unsigned int irq, const cpumask_t *m) { (void)irq; (void)m; return 0; }
static inline unsigned int get_order(unsigned long size) {
    unsigned int order = 0;
    size = (size - 1) >> PAGE_SHIFT;
    while (size) { size >>= 1; order++; }
    return order;
}

/* Identity-mapped struct page representation */
struct page_pool;
struct page {
    void *virt_addr;
    unsigned int order;
    atomic_t _refcount;
    struct page_pool *pp;
};

struct page *alloc_pages(gfp_t gfp_mask, unsigned int order);
#define alloc_page(gfp_mask) alloc_pages(gfp_mask, 0)
static inline struct page *dev_alloc_pages(unsigned int order) {
    return alloc_pages(GFP_ATOMIC | __GFP_COMP, order);
}
static inline struct page *dev_alloc_page(void) { return dev_alloc_pages(0); }
void __free_pages(struct page *page, unsigned int order);
#define __free_page(page) __free_pages(page, 0)
void put_page(struct page *page);
void get_page(struct page *page);
struct page *virt_to_head_page(const void *x);
static inline void free_pages(unsigned long addr, unsigned int order) {
    struct page *p = virt_to_head_page((const void *)addr);
    if (p) __free_pages(p, order);
}
static inline unsigned long __get_free_pages(gfp_t gfp, unsigned int order) {
    struct page *p = alloc_pages(gfp, order);
    return p ? (unsigned long)p->virt_addr : 0;
}
static inline void *page_address(const struct page *page) { return page ? page->virt_addr : NULL; }
static inline void *kmap_local_page(struct page *page) { return page_address(page); }
static inline void kunmap_local(const void *addr) { (void)addr; }
static inline void *kmap_atomic(struct page *page) { return page_address(page); }
static inline void kunmap_atomic(void *addr) { (void)addr; }
static inline struct page *virt_to_page(const void *x) { return virt_to_head_page(x); }
static inline phys_addr_t virt_to_phys(volatile void *addr) { return (phys_addr_t)(uintptr_t)addr; }
static inline phys_addr_t page_to_phys(const struct page *page) { return (phys_addr_t)(uintptr_t)page_address(page); }
static inline void *phys_to_virt(phys_addr_t addr) { return (void *)(uintptr_t)addr; }

/* --------------------------------------------------------------------------
 * MMIO & Port I/O (UEFI x86_64 identity-mapped)
 * -------------------------------------------------------------------------- */
static inline u8  readb(const volatile void __iomem *addr) { return *(const volatile u8 *)addr; }
static inline u16 readw(const volatile void __iomem *addr) { return *(const volatile u16 *)addr; }
static inline u32 readl(const volatile void __iomem *addr) { return *(const volatile u32 *)addr; }
static inline u64 readq(const volatile void __iomem *addr) { return *(const volatile u64 *)addr; }
static inline void writeb(u8  v, volatile void __iomem *addr) { *(volatile u8  *)addr = v; }
static inline void writew(u16 v, volatile void __iomem *addr) { *(volatile u16 *)addr = v; }
static inline void writel(u32 v, volatile void __iomem *addr) { *(volatile u32 *)addr = v; }
static inline void writeq(u64 v, volatile void __iomem *addr) { *(volatile u64 *)addr = v; }

static inline u8  ioread8(const volatile void __iomem *addr)  { return readb(addr); }
static inline u16 ioread16(const volatile void __iomem *addr) { return readw(addr); }
static inline u32 ioread32(const volatile void __iomem *addr) { return readl(addr); }
static inline void iowrite8(u8 v, volatile void __iomem *addr)   { writeb(v, addr); }
static inline void iowrite16(u16 v, volatile void __iomem *addr) { writew(v, addr); }
static inline void iowrite32(u32 v, volatile void __iomem *addr) { writel(v, addr); }

static inline void ioread16_rep(const volatile void __iomem *addr, void *buf, unsigned long count) {
    u16 *b = (u16 *)buf;
    while (count--) *b++ = readw(addr);
}
static inline void iowrite16_rep(volatile void __iomem *addr, const void *buf, unsigned long count) {
    const u16 *b = (const u16 *)buf;
    while (count--) writew(*b++, addr);
}
static inline void __iowrite32_copy(void __iomem *to, const void *from, size_t count) {
    volatile u32 *dst = (volatile u32 *)to;
    const u32 *src = (const u32 *)from;
    while (count--) *dst++ = *src++;
}
static inline void __ioread32_copy(void *to, const void __iomem *from, size_t count) {
    u32 *dst = (u32 *)to;
    const volatile u32 *src = (const volatile u32 *)from;
    while (count--) *dst++ = *src++;
}
static inline void memcpy_fromio(void *to, const volatile void __iomem *from, size_t count) {
    u8 *dst = (u8 *)to;
    const volatile u8 *src = (const volatile u8 *)from;
    while (count--) *dst++ = *src++;
}
static inline void memcpy_toio(volatile void __iomem *to, const void *from, size_t count) {
    volatile u8 *dst = (volatile u8 *)to;
    const u8 *src = (const u8 *)from;
    while (count--) *dst++ = *src++;
}
static inline void memset_io(volatile void __iomem *dst, int c, size_t count) {
    volatile u8 *d = (volatile u8 *)dst;
    while (count--) *d++ = (u8)c;
}

static inline u8 inb(unsigned long port) {
    u8 val;
    __asm__ __volatile__("inb %w1, %b0" : "=a"(val) : "Nd"(port));
    return val;
}
static inline u16 inw(unsigned long port) {
    u16 val;
    __asm__ __volatile__("inw %w1, %w0" : "=a"(val) : "Nd"(port));
    return val;
}
static inline u32 inl(unsigned long port) {
    u32 val;
    __asm__ __volatile__("inl %w1, %0" : "=a"(val) : "Nd"(port));
    return val;
}
static inline void outb(u8 val, unsigned long port) {
    __asm__ __volatile__("outb %b0, %w1" :: "a"(val), "Nd"(port));
}
static inline void outw(u16 val, unsigned long port) {
    __asm__ __volatile__("outw %w0, %w1" :: "a"(val), "Nd"(port));
}
static inline void outl(u32 val, unsigned long port) {
    __asm__ __volatile__("outl %0, %w1" :: "a"(val), "Nd"(port));
}

static inline void __iomem *ioremap(phys_addr_t phys_addr, size_t size) {
    (void)size;
    return (void __iomem *)(uintptr_t)phys_addr;
}
static inline void iounmap(volatile void __iomem *addr) { (void)addr; }

/* --------------------------------------------------------------------------
 * Time, jiffies, delays, timers, workqueues
 * -------------------------------------------------------------------------- */
#define HZ 1000UL
#define MSEC_PER_SEC 1000L
#define USEC_PER_MSEC 1000L
#define USEC_PER_SEC 1000000L
#define NSEC_PER_USEC 1000L
#define NSEC_PER_SEC 1000000000L
#ifndef CLOCK_REALTIME
#define CLOCK_REALTIME 0
#endif
#ifndef CLOCK_BOOTTIME
#define CLOCK_BOOTTIME 7
#endif
typedef s64 time64_t;

extern volatile unsigned long jiffies;
unsigned long dde_jiffies(void);
static inline ktime_t ktime_get_boottime(void) { return (ktime_t)dde_jiffies() * 1000000ULL; }
static inline u64 ktime_get_boottime_ns(void) { return (u64)ktime_get_boottime(); }
static inline time64_t ktime_get_boottime_seconds(void) { return (time64_t)(dde_jiffies() / 1000UL); }
static inline ktime_t ktime_get(void) { return ktime_get_boottime(); }
static inline ktime_t ktime_get_real(void) { return ktime_get_boottime(); }
static inline ktime_t ktime_get_raw(void) { return ktime_get_boottime(); }
static inline s64 ktime_to_ns(ktime_t kt) { return (s64)kt; }
#define NR_CPUS 1
static inline unsigned int num_possible_cpus(void) { return 1; }
static inline unsigned int num_online_cpus(void) { return 1; }

#define read_poll_timeout_atomic(op, val, cond, delay_us, timeout_us, delay_before_read, args...) ({ \
    unsigned long __timeout_us = (timeout_us); \
    unsigned long __delay_us = (delay_us); \
    unsigned long __elapsed = 0; \
    if ((delay_before_read) && __delay_us) { udelay(__delay_us); __elapsed += __delay_us; } \
    for (;;) { \
        (val) = op(args); \
        if (cond) break; \
        if (__timeout_us && __elapsed >= __timeout_us) { (val) = op(args); break; } \
        if (__delay_us) { udelay(__delay_us); __elapsed += __delay_us; } \
        else { udelay(1); __elapsed += 1; } \
    } \
    (cond) ? 0 : -ETIMEDOUT; \
})
#define read_poll_timeout(op, val, cond, sleep_us, timeout_us, sleep_before_read, args...) \
    read_poll_timeout_atomic(op, val, cond, sleep_us, timeout_us, sleep_before_read, args)
#define readx_poll_timeout(op, addr, val, cond, sleep_us, timeout_us) \
    read_poll_timeout(op, val, cond, sleep_us, timeout_us, false, addr)
#define readx_poll_timeout_atomic(op, addr, val, cond, delay_us, timeout_us) \
    read_poll_timeout_atomic(op, val, cond, delay_us, timeout_us, false, addr)
#define readl_poll_timeout(addr, val, cond, sleep_us, timeout_us) \
    readx_poll_timeout(readl, addr, val, cond, sleep_us, timeout_us)
#define readl_poll_timeout_atomic(addr, val, cond, delay_us, timeout_us) \
    readx_poll_timeout_atomic(readl, addr, val, cond, delay_us, timeout_us)
static inline ktime_t ktime_sub(ktime_t lhs, ktime_t rhs) { return lhs - rhs; }
static inline s64 ktime_to_us(ktime_t kt) { return (s64)(kt / 1000ULL); }
static inline s64 ktime_to_ms(ktime_t kt) { return (s64)(kt / 1000000ULL); }
static inline s64 ktime_us_delta(ktime_t later, ktime_t earlier) { return ktime_to_us(ktime_sub(later, earlier)); }
static inline s64 ktime_ms_delta(ktime_t later, ktime_t earlier) { return ktime_to_ms(ktime_sub(later, earlier)); }
struct device;
struct scatterlist {
    struct page *page;
    unsigned int offset;
    unsigned int length;
    dma_addr_t dma_address;
    unsigned int dma_length;
    struct scatterlist *chain_next;
};
struct sg_table {
    struct scatterlist *sgl;
    unsigned int nents;
    unsigned int orig_nents;
};
static inline dma_addr_t sg_dma_address(const struct scatterlist *sg) { return sg->dma_address; }
static inline unsigned int sg_dma_len(const struct scatterlist *sg) { return sg->dma_length ? sg->dma_length : sg->length; }
#define for_each_sgtable_dma_sg(sgt, sg, i) \
    for ((i) = 0, (sg) = (sgt)->sgl; (i) < (sgt)->nents; (i)++, (sg) = sg_next(sg))
#define DMA_ATTR_SKIP_CPU_SYNC (1UL << 5)
static inline void sg_init_table(struct scatterlist *sgl, unsigned int nents) {
    memset(sgl, 0, sizeof(*sgl) * nents);
}
static inline void sg_set_page(struct scatterlist *sg, struct page *page, unsigned int len, unsigned int offset) {
    sg->page = page; sg->length = len; sg->offset = offset;
}
static inline void sg_set_buf(struct scatterlist *sg, const void *buf, unsigned int buflen) {
    sg->page = (struct page *)(uintptr_t)buf; sg->length = buflen; sg->offset = 0;
}
static inline void sg_chain(struct scatterlist *prv, unsigned int prv_nents, struct scatterlist *sgl) {
    if (prv && prv_nents > 0) prv[prv_nents - 1].chain_next = sgl;
}
static inline struct scatterlist *sg_next(struct scatterlist *sg) {
    return sg ? (sg->chain_next ? sg->chain_next : sg + 1) : NULL;
}
static inline int sg_nents(struct scatterlist *sg) { return sg ? 1 : 0; }
#define for_each_sg(sglist, sg, nr, __i) \
    for (__i = 0, (sg) = (sglist); __i < (nr); __i++, (sg) = sg_next(sg))
static inline size_t sg_pcopy_from_buffer(struct scatterlist *sgl, unsigned int nents,
                                          const void *buf, size_t buflen, off_t skip) {
    (void)sgl; (void)nents; (void)buf; (void)skip; return buflen;
}
static inline void _devcd_free_sgtable(struct scatterlist *table) { kfree(table); }
static inline void dev_coredumpv(struct device *dev, void *data, size_t datalen, gfp_t gfp) {
    (void)dev; (void)datalen; (void)gfp; vfree(data);
}
static inline void dev_coredumpsg(struct device *dev, struct scatterlist *table, size_t datalen, gfp_t gfp) {
    (void)dev; (void)datalen; (void)gfp; _devcd_free_sgtable(table);
}

static inline unsigned long msecs_to_jiffies(const unsigned int m) { return (unsigned long)m; }
static inline unsigned long usecs_to_jiffies(const unsigned int u) { return (unsigned long)DIV_ROUND_UP(u, 1000u); }
static inline unsigned int jiffies_to_msecs(const unsigned long j) { return (unsigned int)j; }
#define time_after(a, b)      (dde_jiffies(), (long)((b) - (a)) < 0)
#define time_before(a, b)     time_after(b, a)
#define time_after_eq(a, b)   (dde_jiffies(), (long)((a) - (b)) >= 0)
#define time_before_eq(a, b)  time_after_eq(b, a)
#define time_after32(a, b)    ((s32)((u32)(b) - (u32)(a)) < 0)
#define time_before32(a, b)   time_after32(b, a)
#define time_is_after_jiffies(a)  time_before(jiffies, a)
#define time_is_before_jiffies(a) time_after(jiffies, a)
#define time_is_after_eq_jiffies(a)  time_before_eq(jiffies, a)
#define time_is_before_eq_jiffies(a) time_after_eq(jiffies, a)
static inline unsigned long round_jiffies(unsigned long j) { return j; }
static inline unsigned long round_jiffies_up(unsigned long j) { return j; }
static inline unsigned long round_jiffies_relative(unsigned long j) { return j; }

typedef struct { u8 b[16]; } guid_t;
typedef struct { u8 b[16]; } uuid_t;
#define UUID_STRING_LEN 36
#define GUID_INIT(a, b, c, d0, d1, d2, d3, d4, d5, d6, d7) \
    ((guid_t){{ (u8)((a) & 0xff), (u8)(((a) >> 8) & 0xff), (u8)(((a) >> 16) & 0xff), (u8)(((a) >> 24) & 0xff), \
                (u8)((b) & 0xff), (u8)(((b) >> 8) & 0xff), (u8)((c) & 0xff), (u8)(((c) >> 8) & 0xff), \
                (d0), (d1), (d2), (d3), (d4), (d5), (d6), (d7) }})
static inline void guid_gen(guid_t *u) { memset(u, 0, sizeof(*u)); }

/* Minimal ACPI object/DSM stubs */
typedef void *acpi_handle;
typedef char *acpi_string;
typedef u32 acpi_status;
static inline acpi_status acpi_get_handle(acpi_handle parent, acpi_string pathname, acpi_handle *ret_handle) {
    (void)parent; (void)pathname; if (ret_handle) *ret_handle = NULL; return 5;
}
#define ACPI_TYPE_INTEGER 0x01
#define ACPI_TYPE_STRING  0x02
#define ACPI_TYPE_BUFFER  0x03
#define ACPI_TYPE_PACKAGE 0x04
#define ACPI_SUCCESS(a)   (!(a))
#define ACPI_FAILURE(a)   ((a) != 0)
#define AE_OK             0
#define AE_NOT_FOUND      5
union acpi_object {
    u32 type;
    struct { u32 type; u64 value; } integer;
    struct { u32 type; u32 length; char *pointer; } string;
    struct { u32 type; u32 length; u8 *pointer; } buffer;
    struct { u32 type; u32 count; union acpi_object *elements; } package;
};
struct acpi_buffer { size_t length; void *pointer; };
#define ACPI_ALLOCATE_BUFFER ((size_t)-1)
static inline acpi_handle ACPI_HANDLE(struct device *dev) { (void)dev; return NULL; }
static inline union acpi_object *acpi_evaluate_dsm(acpi_handle handle, const guid_t *guid,
                                                   u64 rev, u64 func, union acpi_object *argv4) {
    (void)handle; (void)guid; (void)rev; (void)func; (void)argv4; return NULL;
}
static inline union acpi_object *acpi_evaluate_dsm_typed(acpi_handle handle, const guid_t *guid,
                                                         u64 rev, u64 func, union acpi_object *argv4, u32 type) {
    (void)handle; (void)guid; (void)rev; (void)func; (void)argv4; (void)type; return NULL;
}
static inline bool acpi_check_dsm(acpi_handle handle, const guid_t *guid, u64 rev, u64 funcs) {
    (void)handle; (void)guid; (void)rev; (void)funcs; return false;
}
static inline acpi_status acpi_evaluate_object(acpi_handle obj, char *path, void *params, struct acpi_buffer *ret) {
    (void)obj; (void)path; (void)params; (void)ret; return AE_NOT_FOUND;
}
static inline void ACPI_FREE(void *ptr) { kfree(ptr); }

struct timespec64 {
    s64 tv_sec;
    long tv_nsec;
};
static inline void ktime_get_real_ts64(struct timespec64 *ts) {
    u64 ns = ktime_get_boottime_ns();
    ts->tv_sec = (s64)(ns / NSEC_PER_SEC);
    ts->tv_nsec = (long)(ns % NSEC_PER_SEC);
}

/* hrtimer stubs */
enum hrtimer_restart { HRTIMER_NORESTART = 0, HRTIMER_RESTART = 1 };
enum hrtimer_mode { HRTIMER_MODE_ABS = 0, HRTIMER_MODE_REL = 1, HRTIMER_MODE_REL_PINNED = 5 };
#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif
struct hrtimer {
    enum hrtimer_restart (*function)(struct hrtimer *);
    ktime_t expires;
    bool active;
};
static inline void hrtimer_init(struct hrtimer *timer, int clock_id, enum hrtimer_mode mode) {
    (void)clock_id; (void)mode;
    memset(timer, 0, sizeof(*timer));
}
static inline void hrtimer_setup(struct hrtimer *timer, enum hrtimer_restart (*fn)(struct hrtimer *),
                                 int clock_id, enum hrtimer_mode mode) {
    hrtimer_init(timer, clock_id, mode);
    timer->function = fn;
}
static inline void hrtimer_start(struct hrtimer *timer, ktime_t tim, enum hrtimer_mode mode) {
    (void)mode;
    timer->expires = tim;
    timer->active = true;
}
static inline int hrtimer_cancel(struct hrtimer *timer) {
    int was = timer->active ? 1 : 0;
    timer->active = false;
    return was;
}
static inline ktime_t ns_to_ktime(u64 ns) { return (ktime_t)ns; }
static inline ktime_t ms_to_ktime(u64 ms) { return (ktime_t)(ms * 1000000ULL); }
static inline ktime_t ktime_set(const s64 secs, const unsigned long nsecs) {
    return (ktime_t)secs * NSEC_PER_SEC + nsecs;
}

void udelay(unsigned long usecs);
void mdelay(unsigned long msecs);
void msleep(unsigned int msecs);
unsigned long msleep_interruptible(unsigned int msecs);
void usleep_range(unsigned long min_us, unsigned long max_us);
static inline void fsleep(unsigned long usecs) {
    if (usecs <= 10) udelay(usecs);
    else if (usecs <= 20000) usleep_range(usecs, usecs * 2);
    else msleep((unsigned int)DIV_ROUND_UP(usecs, 1000));
}

struct timer_list {
    struct list_head entry;
    unsigned long    expires;
    void           (*function)(struct timer_list *);
    u32              flags;
    bool             active;
};

#define timer_container_of(var, callback_timer, timer_fieldname) \
    container_of(callback_timer, typeof(*(var)), timer_fieldname)
#define from_timer(var, callback_timer, timer_fieldname) \
    timer_container_of(var, callback_timer, timer_fieldname)

void timer_setup(struct timer_list *timer, void (*callback)(struct timer_list *), unsigned int flags);
int  mod_timer(struct timer_list *timer, unsigned long expires);
static inline void add_timer(struct timer_list *timer) { mod_timer(timer, timer->expires); }
int  del_timer(struct timer_list *timer);
int  del_timer_sync(struct timer_list *timer);
int  timer_delete_sync(struct timer_list *timer);
static inline int timer_delete(struct timer_list *timer) { return del_timer(timer); }
int  timer_shutdown_sync(struct timer_list *timer);

struct work_struct;
typedef void (*work_func_t)(struct work_struct *work);

struct work_struct {
    struct list_head entry;
    work_func_t      func;
    bool             pending;
};

struct delayed_work {
    struct work_struct work;
    struct timer_list  timer;
    bool               delayed_pending;
};

#define INIT_WORK(_work, _func) do { \
    INIT_LIST_HEAD(&(_work)->entry); \
    (_work)->func = (_func); \
    (_work)->pending = false; \
} while (0)

#define INIT_DELAYED_WORK(_dwork, _func) do { \
    INIT_WORK(&(_dwork)->work, (_func)); \
    memset(&(_dwork)->timer, 0, sizeof((_dwork)->timer)); \
    (_dwork)->delayed_pending = false; \
} while (0)

static inline struct delayed_work *to_delayed_work(struct work_struct *work) {
    return container_of(work, struct delayed_work, work);
}

bool schedule_work(struct work_struct *work);
bool schedule_delayed_work(struct delayed_work *dwork, unsigned long delay);
bool cancel_work_sync(struct work_struct *work);
static inline bool cancel_work(struct work_struct *work) { return cancel_work_sync(work); }
bool cancel_delayed_work(struct delayed_work *dwork);
bool cancel_delayed_work_sync(struct delayed_work *dwork);
static inline bool work_pending(const struct work_struct *work) { return work && work->pending; }
static inline bool delayed_work_pending(const struct delayed_work *dwork) {
    return dwork && (dwork->delayed_pending || dwork->work.pending);
}
void flush_scheduled_work(void);
struct workqueue_struct { int dummy; };
#define system_wq ((struct workqueue_struct *)0)
#define system_highpri_wq ((struct workqueue_struct *)0)
#define system_unbound_wq ((struct workqueue_struct *)0)
#define WQ_UNBOUND    BIT(1)
#define WQ_FREEZABLE  BIT(2)
#define WQ_MEM_RECLAIM BIT(3)
#define WQ_HIGHPRI    BIT(4)
#define WQ_CPU_INTENSIVE BIT(5)
static inline struct workqueue_struct *alloc_ordered_workqueue(const char *fmt, unsigned int flags, ...) {
    (void)fmt; (void)flags;
    static struct workqueue_struct wq;
    return &wq;
}
static inline struct workqueue_struct *alloc_workqueue(const char *fmt, unsigned int flags, int max_active, ...) {
    (void)fmt; (void)flags; (void)max_active;
    static struct workqueue_struct wq;
    return &wq;
}
static inline struct workqueue_struct *create_singlethread_workqueue(const char *name) {
    (void)name;
    static struct workqueue_struct wq;
    return &wq;
}
static inline void destroy_workqueue(struct workqueue_struct *wq) { (void)wq; }
static inline bool queue_work(struct workqueue_struct *wq, struct work_struct *work) {
    (void)wq; return schedule_work(work);
}
static inline bool queue_delayed_work(struct workqueue_struct *wq, struct delayed_work *dwork, unsigned long delay) {
    (void)wq; return schedule_delayed_work(dwork, delay);
}
static inline void flush_workqueue(struct workqueue_struct *wq) { (void)wq; flush_scheduled_work(); }
static inline void flush_work(struct work_struct *work) { (void)work; flush_scheduled_work(); }
static inline void flush_delayed_work(struct delayed_work *dwork) { (void)dwork; flush_scheduled_work(); }
static inline bool mod_delayed_work(struct workqueue_struct *wq, struct delayed_work *dwork, unsigned long delay) {
    (void)wq; cancel_delayed_work(dwork); return schedule_delayed_work(dwork, delay);
}

/* --------------------------------------------------------------------------
 * Generic device, DMA, PCI
 * -------------------------------------------------------------------------- */
struct device_node;
struct bus_type { const char *name; };
struct kobject { int dummy; };
#define KOBJ_CHANGE 2
static inline int kobject_uevent_env(struct kobject *kobj, int action, char *envp[]) {
    (void)kobj; (void)action; (void)envp; return 0;
}
struct device {
    const char *name;
    void       *driver_data;
    u64         dma_mask_val;
    u64        *dma_mask;
    u64         coherent_dma_mask;
    struct device_node *of_node;
    struct device *parent;
    struct bus_type *bus;
    struct kobject kobj;
};
static inline void device_release_driver(struct device *dev) { (void)dev; }
static inline int device_reprobe(struct device *dev) { (void)dev; return 0; }
static inline struct device *get_device(struct device *dev) { return dev; }
static inline void put_device(struct device *dev) { (void)dev; }
static inline int sysfs_create_link(struct kobject *kobj, struct kobject *target, const char *name) {
    (void)kobj; (void)target; (void)name; return 0;
}
static inline void sysfs_remove_link(struct kobject *kobj, const char *name) {
    (void)kobj; (void)name;
}
struct regmap { int dummy; };
static inline int regmap_update_bits(struct regmap *map, unsigned int reg, unsigned int mask, unsigned int val) {
    (void)map; (void)reg; (void)mask; (void)val; return 0;
}
static inline int regmap_read(struct regmap *map, unsigned int reg, unsigned int *val) {
    (void)map; (void)reg; if (val) *val = 0; return 0;
}
static inline int regmap_write(struct regmap *map, unsigned int reg, unsigned int val) {
    (void)map; (void)reg; (void)val; return 0;
}
struct platform_driver {
    int (*probe)(void *);
    void (*remove)(void *);
    struct { const char *name; const void *of_match_table; } driver;
};
static inline int platform_driver_register(struct platform_driver *drv) { (void)drv; return 0; }
static inline void platform_driver_unregister(struct platform_driver *drv) { (void)drv; }

static inline struct device_node *of_get_child_by_name(const struct device_node *node, const char *name) {
    (void)node; (void)name; return NULL;
}
static inline void of_node_put(struct device_node *node) { (void)node; }
static inline const void *of_get_property(const struct device_node *node, const char *name, int *lenp) {
    (void)node; (void)name; if (lenp) *lenp = 0; return NULL;
}
static inline int of_property_read_u32(const struct device_node *np, const char *propname, u32 *out) {
    (void)np; (void)propname; (void)out; return -ENOENT;
}
static inline int of_property_read_u8(const struct device_node *np, const char *propname, u8 *out) {
    (void)np; (void)propname; (void)out; return -ENOENT;
}
static inline int of_property_read_u8_array(const struct device_node *np, const char *propname, u8 *out, size_t sz) {
    (void)np; (void)propname; (void)out; (void)sz; return -ENOENT;
}
static inline int of_property_read_string(const struct device_node *np, const char *propname, const char **out) {
    (void)np; (void)propname; (void)out; return -ENOENT;
}
static inline int of_property_read_string_index(const struct device_node *np, const char *propname, int index, const char **out) {
    (void)np; (void)propname; (void)index; (void)out; return -ENOENT;
}
static inline bool of_property_read_bool(const struct device_node *np, const char *propname) {
    (void)np; (void)propname; return false;
}
static inline int of_get_mac_address(struct device_node *np, u8 *addr) {
    (void)np; (void)addr; return -ENOENT;
}
static inline int device_get_mac_address(struct device *dev, char *addr) {
    (void)dev; (void)addr; return -ENOENT;
}
struct property { const char *name; int length; void *value; };
static inline struct property *of_find_property(const struct device_node *np, const char *name, int *lenp) {
    (void)np; (void)name; if (lenp) *lenp = 0; return NULL;
}
static inline const char *of_prop_next_string(struct property *prop, const char *cur) {
    (void)prop; (void)cur; return NULL;
}
#define for_each_child_of_node(parent, child) \
    for ((child) = NULL; (child) != NULL; (child) = NULL)
static inline bool of_device_is_available(const struct device_node *np) { (void)np; return false; }
struct nvmem_cell { int dummy; };
static inline struct nvmem_cell *of_nvmem_cell_get(struct device_node *np, const char *id) {
    (void)np; (void)id; return ERR_PTR(-ENOENT);
}
static inline struct nvmem_cell *devm_nvmem_cell_get(struct device *dev, const char *id) {
    (void)dev; (void)id; return ERR_PTR(-ENOENT);
}
static inline void *nvmem_cell_read(struct nvmem_cell *cell, size_t *len) {
    (void)cell; if (len) *len = 0; return ERR_PTR(-ENOENT);
}
static inline void nvmem_cell_put(struct nvmem_cell *cell) { (void)cell; }

/* GPIO & DMI stubs */
#define GPIOF_IN            0x01
#define GPIOF_OUT_INIT_LOW  0x00
#define GPIOF_OUT_INIT_HIGH 0x02
static inline int devm_gpio_request_one(struct device *dev, unsigned gpio, unsigned long flags, const char *label) {
    (void)dev; (void)gpio; (void)flags; (void)label; return -ENODEV;
}
static inline int gpio_get_value(unsigned gpio) { (void)gpio; return 0; }
static inline void gpio_set_value(unsigned gpio, int value) { (void)gpio; (void)value; }

enum dmi_field {
    DMI_NONE = 0, DMI_BIOS_VENDOR, DMI_BIOS_VERSION, DMI_BIOS_DATE,
    DMI_SYS_VENDOR, DMI_PRODUCT_NAME, DMI_PRODUCT_VERSION, DMI_PRODUCT_SERIAL,
    DMI_PRODUCT_UUID, DMI_PRODUCT_SKU, DMI_PRODUCT_FAMILY,
    DMI_BOARD_VENDOR, DMI_BOARD_NAME, DMI_BOARD_VERSION,
    DMI_CHASSIS_VENDOR, DMI_CHASSIS_TYPE, DMI_CHASSIS_VERSION,
};
struct dmi_strmatch { u8 slot:7; u8 exact_match:1; char substr[79]; };
struct dmi_system_id {
    int (*callback)(const struct dmi_system_id *d);
    const char *ident;
    struct dmi_strmatch matches[4];
    void *driver_data;
};
#define DMI_MATCH(a, b)       { .slot = (a), .exact_match = 0, .substr = (b) }
#define DMI_EXACT_MATCH(a, b) { .slot = (a), .exact_match = 1, .substr = (b) }
static inline int dmi_check_system(const struct dmi_system_id *list) { (void)list; return 0; }
static inline const struct dmi_system_id *dmi_first_match(const struct dmi_system_id *list) { (void)list; return NULL; }
struct dmi_header { u8 type; u8 length; u16 handle; };
static inline int dmi_walk(void (*decode)(const struct dmi_header *, void *), void *private_data) {
    (void)decode; (void)private_data; return -ENOENT;
}
struct pm_qos_request { int dummy; };
static inline void cpu_latency_qos_add_request(struct pm_qos_request *req, s32 value) { (void)req; (void)value; }
static inline void cpu_latency_qos_remove_request(struct pm_qos_request *req) { (void)req; }
enum led_brightness {
    LED_OFF  = 0,
    LED_ON   = 1,
    LED_HALF = 127,
    LED_FULL = 255,
};
struct led_classdev {
    const char *name;
    const char *default_trigger;
    enum led_brightness max_brightness;
    void (*brightness_set)(struct led_classdev *led_cdev, enum led_brightness brightness);
    int  (*brightness_set_blocking)(struct led_classdev *led_cdev, enum led_brightness brightness);
    int  (*blink_set)(struct led_classdev *led_cdev, unsigned long *delay_on, unsigned long *delay_off);
};
struct gpio_led {
    const char *name;
    const char *default_trigger;
    unsigned int gpio;
    unsigned int active_low:1;
    unsigned int retain_state_suspended:1;
    unsigned int default_state:2;
};
static inline const char *dmi_get_system_info(int field) { (void)field; return NULL; }

static inline const char *dev_name(const struct device *dev) {
    return (dev && dev->name) ? dev->name : "dde-dev";
}
static inline void *dev_get_drvdata(const struct device *dev) { return dev->driver_data; }
static inline void  dev_set_drvdata(struct device *dev, void *data) { dev->driver_data = data; }

#define dev_err(dev, fmt, ...)    printk("ERR %s: " fmt, dev_name(dev), ##__VA_ARGS__)
#define dev_warn(dev, fmt, ...)   printk("WRN %s: " fmt, dev_name(dev), ##__VA_ARGS__)
#define dev_info(dev, fmt, ...)   printk("INF %s: " fmt, dev_name(dev), ##__VA_ARGS__)
#define dev_info_once(dev, fmt, ...) dev_info(dev, fmt, ##__VA_ARGS__)
#define dev_warn_once(dev, fmt, ...) dev_warn(dev, fmt, ##__VA_ARGS__)
#define dev_warn_ratelimited(dev, fmt, ...) dev_warn(dev, fmt, ##__VA_ARGS__)
#define dev_err_ratelimited(dev, fmt, ...)  dev_err(dev, fmt, ##__VA_ARGS__)
#define dev_err_once(dev, fmt, ...)  dev_err(dev, fmt, ##__VA_ARGS__)
#define dev_crit(dev, fmt, ...)      printk("CRT %s: " fmt, dev_name(dev), ##__VA_ARGS__)
#define dev_notice(dev, fmt, ...) printk("NTC %s: " fmt, dev_name(dev), ##__VA_ARGS__)
#define dev_dbg(dev, fmt, ...)    do { if (0) printk(fmt, ##__VA_ARGS__); } while (0)

/* DMA */
enum dma_data_direction {
    DMA_BIDIRECTIONAL = 0,
    DMA_TO_DEVICE = 1,
    DMA_FROM_DEVICE = 2,
    DMA_NONE = 3,
};

#define DMA_BIT_MASK(n) (((n) == 64) ? ~0ULL : ((1ULL << ((n) & 63)) - 1))
#define DMA_MAPPING_ERROR (~(dma_addr_t)0)

void *dma_alloc_coherent(struct device *dev, size_t size, dma_addr_t *dma_handle, gfp_t gfp);
void  dma_free_coherent(struct device *dev, size_t size, void *cpu_addr, dma_addr_t dma_handle);
static inline void *dmam_alloc_coherent(struct device *dev, size_t size, dma_addr_t *dma_handle, gfp_t gfp) {
    return dma_alloc_coherent(dev, size, dma_handle, gfp);
}
static inline void dmam_free_coherent(struct device *dev, size_t size, void *vaddr, dma_addr_t dma_handle) {
    dma_free_coherent(dev, size, vaddr, dma_handle);
}
struct dma_pool { struct device *dev; size_t size; };
static inline struct dma_pool *dma_pool_create(const char *name, struct device *dev,
                                               size_t size, size_t align, size_t allocation) {
    (void)name; (void)align; (void)allocation;
    struct dma_pool *p = (struct dma_pool *)kzalloc(sizeof(*p), GFP_KERNEL);
    if (p) { p->dev = dev; p->size = size; }
    return p;
}
static inline struct dma_pool *dmam_pool_create(const char *name, struct device *dev,
                                                size_t size, size_t align, size_t allocation) {
    return dma_pool_create(name, dev, size, align, allocation);
}
static inline void dma_pool_destroy(struct dma_pool *pool) { kfree(pool); }
static inline void *dma_pool_alloc(struct dma_pool *pool, gfp_t mem_flags, dma_addr_t *handle) {
    if (!pool) return NULL;
    return dma_alloc_coherent(pool->dev, pool->size, handle, mem_flags);
}
static inline void *dma_pool_zalloc(struct dma_pool *pool, gfp_t mem_flags, dma_addr_t *handle) {
    return dma_pool_alloc(pool, mem_flags | __GFP_ZERO, handle);
}
static inline void dma_pool_free(struct dma_pool *pool, void *vaddr, dma_addr_t dma) {
    if (pool) dma_free_coherent(pool->dev, pool->size, vaddr, dma);
}
dma_addr_t dma_map_single(struct device *dev, void *ptr, size_t size, enum dma_data_direction dir);
void  dma_unmap_single(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir);
dma_addr_t dma_map_page(struct device *dev, struct page *page, size_t offset, size_t size, enum dma_data_direction dir);
void  dma_unmap_page(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir);
static inline dma_addr_t dma_map_page_attrs(struct device *dev, struct page *page, size_t offset,
                                            size_t size, enum dma_data_direction dir, unsigned long attrs) {
    (void)attrs; return dma_map_page(dev, page, offset, size, dir);
}
static inline int dma_map_sgtable(struct device *dev, struct sg_table *sgt, enum dma_data_direction dir, unsigned long attrs) {
    (void)dev; (void)dir; (void)attrs;
    for (unsigned int i = 0; i < sgt->orig_nents; i++) {
        struct scatterlist *sg = &sgt->sgl[i];
        sg->dma_address = (dma_addr_t)((uintptr_t)page_address(sg->page) + sg->offset);
        sg->dma_length = sg->length;
    }
    sgt->nents = sgt->orig_nents;
    return 0;
}
static inline void dma_unmap_sgtable(struct device *dev, struct sg_table *sgt, enum dma_data_direction dir, unsigned long attrs) {
    (void)dev; (void)sgt; (void)dir; (void)attrs;
}
static inline int dma_mapping_error(struct device *dev, dma_addr_t addr) { (void)dev; return addr == 0; }
static inline void dma_sync_single_for_cpu(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)addr; (void)size; (void)dir; rmb();
}
static inline void dma_sync_single_for_device(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)addr; (void)size; (void)dir; wmb();
}
static inline int dma_set_mask_and_coherent(struct device *dev, u64 mask) {
    if (dev) {
        dev->dma_mask_val = mask;
        dev->dma_mask = &dev->dma_mask_val;
        dev->coherent_dma_mask = mask;
    }
    return 0;
}
static inline int dma_set_mask(struct device *dev, u64 mask) { return dma_set_mask_and_coherent(dev, mask); }
static inline int dma_set_coherent_mask(struct device *dev, u64 mask) { return dma_set_mask_and_coherent(dev, mask); }

/* PCI constants & structures */
#define PCI_STD_NUM_BARS        6
#define PCI_ANY_ID              (~0u)
#define PCI_VENDOR_ID_INTEL     0x8086
#define PCI_VENDOR_ID_VMWARE    0x15ad
#define PCI_VENDOR_ID_MEDIATEK  0x14c3
#define PCI_VENDOR_ID_ITTIM     0x17aa
#define PCI_VENDOR_ID_REALTEK   0x10ec
#define PCI_VENDOR_ID_ATHEROS   0x168c
#define PCI_VENDOR_ID_QCOM      0x17cb
#define PCI_VENDOR_ID_BROADCOM  0x14e4
#define PCI_VENDOR_ID_UBIQUITI  0x0777
#define PCI_VENDOR_ID_ASMEDIA   0x1b21
#define PCI_EXT_CAP_ID_L1SS     0x1e
#define PCI_L1SS_CTL1           0x08
#define PCI_L1SS_CTL1_L1SS_MASK 0x0000000f
#define PCI_L1SS_CTL1_PCIPM_L1_1 0x00000001
#define PCI_L1SS_CTL1_PCIPM_L1_2 0x00000002
#define PCI_L1SS_CTL1_ASPM_L1_1  0x00000004
#define PCI_L1SS_CTL1_ASPM_L1_2  0x00000008

#define PCI_COMMAND             0x04
#define PCI_COMMAND_IO          0x0001
#define PCI_COMMAND_MEMORY      0x0002
#define PCI_COMMAND_MASTER      0x0004
#define PCI_COMMAND_INVALIDATE  0x0010
#define PCI_COMMAND_INTX_DISABLE 0x0400
#define PCI_STATUS              0x06
#define PCI_CACHE_LINE_SIZE     0x0c
#define PCI_LATENCY_TIMER       0x0d
#define PCI_HEADER_TYPE         0x0e
#define PCI_BASE_ADDRESS_0      0x10
#define PCI_BASE_ADDRESS_MEM_TYPE_64 0x04
#define PCI_SUBSYSTEM_VENDOR_ID 0x2c
#define PCI_SUBSYSTEM_ID        0x2e
#define PCI_CAPABILITY_LIST     0x34
#define PCI_INTERRUPT_LINE      0x3c
#define PCI_CAP_ID_PM           0x01
#define PCI_CAP_ID_PCIX         0x07
#define PCI_CAP_ID_EXP          0x10
#define PCI_X_CMD               2
#define PCI_X_CMD_MAX_READ      0x000c
#define PCI_X_CMD_MAX_SPLIT     0x0070
#define PCI_X_CMD_DPERR_E       0x0001
#define PCI_EXP_DEVCTL          8
#define PCI_EXP_DEVCTL_READRQ   0x7000
#define PCI_EXP_DEVCTL_NOSNOOP_EN 0x0800
#define PCI_EXP_LNKCTL          16
#define PCI_EXP_LNKCTL_ASPMC    0x0003
#define PCI_EXP_LNKCTL_ASPM_L0S 0x0001
#define PCI_EXP_LNKCTL_ASPM_L1  0x0002
#define PCI_EXP_LNKCTL_CLKREQ_EN 0x0100
#define PCI_EXP_LNKSTA          18
#define PCI_EXP_LNKSTA_CLS      0x000f
#define PCI_EXP_LNKSTA_CLS_2_5GB 0x0001
#define PCI_EXP_LNKSTA_CLS_5_0GB 0x0002
#define PCI_EXP_LNKSTA_CLS_8_0GB 0x0003
#define PCI_EXP_LNKSTA_NLW      0x03f0
#define PCI_EXP_DEVCTL2         40
#define PCI_EXP_DEVCTL2_COMP_TMOUT_DIS 0x0010
#define PCI_EXP_DEVCTL2_LTR_EN  0x0400
#define PCI_EXT_CAP_ID_ERR      0x01
#define PCI_ERR_ROOT_COMMAND    0x2c
#define PCI_ERR_ROOT_ERR_SRC    0x34
#define PCI_SLOT(devfn)         (((devfn) >> 3) & 0x1f)
#define PCI_FUNC(devfn)         ((devfn) & 0x07)
#define PCI_DEVFN(slot, func)   ((((slot) & 0x1f) << 3) | ((func) & 0x07))
struct msix_entry { u32 vector; u16 entry; };

#define IORESOURCE_IO           0x00000100
#define IORESOURCE_MEM          0x00000200
#define IORESOURCE_MEM_64       0x00100000

#define PCI_D0                  0
#define PCI_D3hot               3
#define PCI_D3cold              4
#define PCI_UNKNOWN             5
#define PCI_ERS_RESULT_NEED_RESET 2
#define PCI_ERS_RESULT_RECOVERED  3
#define PCI_ERS_RESULT_DISCONNECT 4
#define pci_channel_io_perm_failure 2

#define PCI_DEVICE(vend, dev) \
    .vendor = (vend), .device = (dev), \
    .subvendor = PCI_ANY_ID, .subdevice = PCI_ANY_ID
#define PCI_VDEVICE(vend, dev) \
    .vendor = PCI_VENDOR_ID_##vend, .device = (dev), \
    .subvendor = PCI_ANY_ID, .subdevice = PCI_ANY_ID
#define PCI_DEVICE_SUB(vend, dev, subvend, subdev) \
    .vendor = (vend), .device = (dev), \
    .subvendor = (subvend), .subdevice = (subdev)

struct pci_device_id {
    u32 vendor, device;
    u32 subvendor, subdevice;
    u32 class, class_mask;
    unsigned long driver_data;
};

struct pci_resource {
    resource_size_t start;
    resource_size_t end;
    unsigned long   flags;
};

struct pci_dev;
struct pci_bus {
    unsigned char number;
    struct pci_dev *self;
    struct pci_bus *parent;
};

struct pci_dev {
    struct device dev;
    void         *uefi_pci_handle;
    struct pci_bus *bus;
    struct pci_bus  bus_storage;
    unsigned int  devfn;
    u16           vendor;
    u16           device;
    u16           subsystem_vendor;
    u16           subsystem_device;
    u8            revision;
    u32           class;
    unsigned int  irq;
    u16           dev_flags;
    u8            pcie_cap;
    bool          is_pcie;
    struct pci_resource resource[6];
};

struct pci_error_handlers {
    pci_ers_result_t (*error_detected)(struct pci_dev *dev, pci_channel_state_t error);
    pci_ers_result_t (*mmio_enabled)(struct pci_dev *dev);
    pci_ers_result_t (*slot_reset)(struct pci_dev *dev);
    void (*resume)(struct pci_dev *dev);
};

struct dev_pm_ops {
    int (*suspend)(struct device *dev);
    int (*resume)(struct device *dev);
    int (*freeze)(struct device *dev);
    int (*thaw)(struct device *dev);
    int (*poweroff)(struct device *dev);
    int (*restore)(struct device *dev);
};
#define DEFINE_SIMPLE_DEV_PM_OPS(name, suspend_fn, resume_fn) \
    const struct dev_pm_ops name __maybe_unused = { .suspend = (suspend_fn), .resume = (resume_fn) }
#define SIMPLE_DEV_PM_OPS(name, suspend_fn, resume_fn) \
    const struct dev_pm_ops name __maybe_unused = { .suspend = (suspend_fn), .resume = (resume_fn) }
#define pm_sleep_ptr(ptr) NULL
static inline bool dev_is_pci(const struct device *dev) { (void)dev; return true; }
static inline pci_power_t pci_choose_state(struct pci_dev *dev, pm_message_t state) {
    (void)dev; (void)state; return PCI_D3hot;
}
struct device_driver {
    const struct dev_pm_ops *pm;
    void (*coredump)(struct device *dev);
};

struct pci_driver {
    struct list_head node;
    const char *name;
    const struct pci_device_id *id_table;
    int  (*probe)(struct pci_dev *dev, const struct pci_device_id *id);
    void (*remove)(struct pci_dev *dev);
    int  (*suspend)(struct pci_dev *dev, pm_message_t state);
    int  (*resume)(struct pci_dev *dev);
    void (*shutdown)(struct pci_dev *dev);
    const struct pci_error_handlers *err_handler;
    struct device_driver driver;
};

int  pci_register_driver(struct pci_driver *drv);
void pci_unregister_driver(struct pci_driver *drv);
int  pci_enable_device(struct pci_dev *dev);
int  pci_enable_device_mem(struct pci_dev *dev);
void pci_disable_device(struct pci_dev *dev);
void pci_set_master(struct pci_dev *dev);
void pci_clear_master(struct pci_dev *dev);
int  pci_select_bars(struct pci_dev *dev, unsigned long flags);
int  pci_request_selected_regions(struct pci_dev *dev, int bars, const char *res_name);
void pci_release_selected_regions(struct pci_dev *dev, int bars);
int  pci_request_regions(struct pci_dev *dev, const char *res_name);
void pci_release_regions(struct pci_dev *dev);
static inline int  pci_request_region(struct pci_dev *pdev, int bar, const char *res_name) {
    (void)pdev; (void)bar; (void)res_name; return 0;
}
static inline void pci_release_region(struct pci_dev *pdev, int bar) { (void)pdev; (void)bar; }
void __iomem *pci_ioremap_bar(struct pci_dev *pdev, int bar);
int  pci_read_config_byte(const struct pci_dev *dev, int where, u8 *val);
int  pci_read_config_word(const struct pci_dev *dev, int where, u16 *val);
int  pci_read_config_dword(const struct pci_dev *dev, int where, u32 *val);
int  pci_write_config_byte(const struct pci_dev *dev, int where, u8 val);
int  pci_write_config_word(const struct pci_dev *dev, int where, u16 val);
int  pci_write_config_dword(const struct pci_dev *dev, int where, u32 val);
int  pci_find_capability(struct pci_dev *dev, int cap);
int  pci_set_mwi(struct pci_dev *dev);
void pci_clear_mwi(struct pci_dev *dev);
int  pci_save_state(struct pci_dev *dev);
void pci_restore_state(struct pci_dev *dev);
int  pci_set_power_state(struct pci_dev *dev, pci_power_t state);
int  pci_enable_wake(struct pci_dev *dev, pci_power_t state, bool enable);
bool pci_channel_offline(const struct pci_dev *pdev);
void pci_disable_pcie_error_reporting(struct pci_dev *dev);
int  pci_enable_pcie_error_reporting(struct pci_dev *dev);
int  pcie_capability_read_word(struct pci_dev *dev, int pos, u16 *val);
int  pcie_capability_write_word(struct pci_dev *dev, int pos, u16 val);
static inline int pcie_capability_clear_word(struct pci_dev *dev, int pos, u16 clear) {
    u16 val = 0;
    int r = pcie_capability_read_word(dev, pos, &val);
    if (r) return r;
    return pcie_capability_write_word(dev, pos, (u16)(val & ~clear));
}
static inline int pcie_capability_set_word(struct pci_dev *dev, int pos, u16 set) {
    u16 val = 0;
    int r = pcie_capability_read_word(dev, pos, &val);
    if (r) return r;
    return pcie_capability_write_word(dev, pos, (u16)(val | set));
}
static inline int pcie_capability_clear_and_set_word(struct pci_dev *dev, int pos, u16 clear, u16 set) {
    u16 val = 0;
    int r = pcie_capability_read_word(dev, pos, &val);
    if (r) return r;
    return pcie_capability_write_word(dev, pos, (u16)((val & ~clear) | set));
}
static inline void __iomem *pci_iomap(struct pci_dev *dev, int bar, unsigned long maxlen) {
    (void)maxlen;
    return pci_ioremap_bar(dev, bar);
}
static inline void pci_iounmap(struct pci_dev *dev, void __iomem *p) { (void)dev; (void)p; }
static inline struct pci_dev *pci_upstream_bridge(struct pci_dev *dev) { (void)dev; return NULL; }
static inline int pci_enable_msi(struct pci_dev *dev) { (void)dev; return -EOPNOTSUPP; }
static inline void pci_disable_msi(struct pci_dev *dev) { (void)dev; }
static inline int pci_find_ext_capability(struct pci_dev *dev, int cap) { (void)dev; (void)cap; return 0; }
static inline int pci_assign_resource(struct pci_dev *dev, int i) { (void)dev; (void)i; return 0; }
static inline int pcim_request_all_regions(struct pci_dev *pdev, const char *name) { (void)pdev; (void)name; return 0; }
static inline void __iomem *pcim_iomap(struct pci_dev *pdev, int bar, unsigned long maxlen) {
    (void)maxlen; return pci_ioremap_bar(pdev, bar);
}
static inline struct pci_dev *pcie_find_root_port(struct pci_dev *dev) { (void)dev; return NULL; }
static inline bool pci_pme_capable(struct pci_dev *dev, pci_power_t state) { (void)dev; (void)state; return false; }
static inline int pci_enable_msix_range(struct pci_dev *dev, struct msix_entry *entries, int minvec, int maxvec) {
    (void)dev; (void)entries; (void)minvec; (void)maxvec; return -EOPNOTSUPP;
}
static inline int pci_reset_function(struct pci_dev *dev) { (void)dev; return 0; }
static inline void pci_lock_rescan_remove(void) {}
static inline void pci_unlock_rescan_remove(void) {}
static inline const struct pci_device_id *pci_match_id(const struct pci_device_id *ids, struct pci_dev *dev) {
    if (!ids || !dev) return NULL;
    for (const struct pci_device_id *id = ids; id->vendor || id->device; id++) {
        if (id->vendor != PCI_ANY_ID && id->vendor != dev->vendor) continue;
        if (id->device != PCI_ANY_ID && id->device != dev->device) continue;
        return id;
    }
    return NULL;
}
static inline struct pci_dev *pci_get_slot(struct pci_bus *bus, unsigned int devfn) { (void)bus; (void)devfn; return NULL; }
static inline void pci_stop_and_remove_bus_device(struct pci_dev *dev) { (void)dev; }
static inline unsigned int pci_rescan_bus(struct pci_bus *bus) { (void)bus; return 0; }
#define for_each_pci_dev(d) for ((d) = NULL; (d) != NULL; (d) = NULL)
#define pci_info(pdev, fmt, ...) dev_info(&(pdev)->dev, fmt, ##__VA_ARGS__)
#define pci_warn(pdev, fmt, ...) dev_warn(&(pdev)->dev, fmt, ##__VA_ARGS__)
#define pci_err(pdev, fmt, ...)  dev_err(&(pdev)->dev, fmt, ##__VA_ARGS__)
#define PCIE_LINK_STATE_L0S  BIT(0)
#define PCIE_LINK_STATE_L1   BIT(1)
#define PCIE_LINK_STATE_CLKPM BIT(2)
static inline int pci_disable_link_state(struct pci_dev *pdev, int state) {
    (void)pdev; (void)state; return 0;
}
static inline int pcix_get_mmrbc(struct pci_dev *dev) { (void)dev; return 512; }
static inline int pcix_set_mmrbc(struct pci_dev *dev, int mmrbc) { (void)dev; (void)mmrbc; return 0; }

static inline resource_size_t pci_resource_start(const struct pci_dev *dev, int bar) { return dev->resource[bar].start; }
static inline resource_size_t pci_resource_end(const struct pci_dev *dev, int bar)   { return dev->resource[bar].end; }
static inline resource_size_t pci_resource_len(const struct pci_dev *dev, int bar) {
    return (dev->resource[bar].end >= dev->resource[bar].start && dev->resource[bar].start)
        ? (dev->resource[bar].end - dev->resource[bar].start + 1) : 0;
}
static inline unsigned long pci_resource_flags(const struct pci_dev *dev, int bar) { return dev->resource[bar].flags; }
static inline void *pci_get_drvdata(struct pci_dev *pdev) { return dev_get_drvdata(&pdev->dev); }
static inline void  pci_set_drvdata(struct pci_dev *pdev, void *data) { dev_set_drvdata(&pdev->dev, data); }
static inline bool  pci_is_pcie(struct pci_dev *dev) { return dev->is_pcie; }
static inline struct pci_dev *pci_get_device(unsigned int vendor, unsigned int device, struct pci_dev *from) {
    (void)vendor; (void)device; (void)from; return NULL;
}
static inline void pci_dev_put(struct pci_dev *dev) { (void)dev; }
static inline struct pci_dev *pci_dev_get(struct pci_dev *dev) { return dev; }
#define to_pci_dev(n) container_of(n, struct pci_dev, dev)
static inline int pci_wake_from_d3(struct pci_dev *dev, bool enable) { (void)dev; (void)enable; return 0; }
enum system_states { SYSTEM_BOOTING = 0, SYSTEM_RUNNING = 1, SYSTEM_POWER_OFF = 2 };
static const enum system_states system_state = SYSTEM_RUNNING;
static inline const char *pci_name(const struct pci_dev *pdev) { return dev_name(&pdev->dev); }
static inline int pci_dev_run_wake(struct pci_dev *dev) { (void)dev; return 0; }
static inline void device_set_wakeup_enable(struct device *dev, bool enable) { (void)dev; (void)enable; }
static inline void device_init_wakeup(struct device *dev, bool val) { (void)dev; (void)val; }
static inline bool device_may_wakeup(struct device *dev) { (void)dev; return false; }

/* --------------------------------------------------------------------------
 * Interrupts (polled IRQ dispatch in UEFI)
 * -------------------------------------------------------------------------- */
#define IRQ_NONE        0
#define IRQ_HANDLED     1
#define IRQ_WAKE_THREAD 2
#define IRQF_SHARED     0x00000080
#define IRQF_ONESHOT    0x00002000

typedef irqreturn_t (*irq_handler_t)(int irq, void *dev_id);

int  request_irq(unsigned int irq, irq_handler_t handler, unsigned long flags, const char *name, void *dev);
int  request_threaded_irq(unsigned int irq, irq_handler_t handler, irq_handler_t thread_fn,
                          unsigned long flags, const char *name, void *dev);
void free_irq(unsigned int irq, void *dev_id);
void synchronize_irq(unsigned int irq);
void disable_irq(unsigned int irq);
void enable_irq(unsigned int irq);

/* --------------------------------------------------------------------------
 * Module / param / reboot / capability stubs
 * -------------------------------------------------------------------------- */
typedef int (*dde_initcall_t)(void);
typedef void (*dde_exitcall_t)(void);

#define module_init(fn) \
    static const dde_initcall_t __dde_init_##fn \
        __attribute__((used, section("dde_initcalls"), aligned(8))) = (fn)

#define module_exit(fn) \
    static const dde_exitcall_t __dde_exit_##fn \
        __attribute__((used, section("dde_exitcalls"), aligned(8))) = (fn)

#define subsys_initcall(fn) module_init(fn)
#define core_initcall(fn)   module_init(fn)
#define late_initcall(fn)   module_init(fn)

#define __stringify_1(x...) #x
#define __stringify(x...)   __stringify_1(x)
#define __MODULE_STRING(s)  __stringify(s)
#define MODULE_AUTHOR(x)
#define MODULE_DESCRIPTION(x)
#define MODULE_LICENSE(x)
#define MODULE_VERSION(x)
#define MODULE_DEVICE_TABLE(type, name)
#define MODULE_PARM_DESC(parm, desc)
#define module_param(name, type, perm)
#define module_param_named(name, value, type, perm)
#define module_param_array(name, type, nump, perm)
#define module_param_array_named(name, array, type, nump, perm)
#define MODULE_FIRMWARE(fw)
#define MODULE_IMPORT_NS(ns)
#define module_pci_driver(drv) \
    static int __init __dde_pci_init_##drv(void) { return pci_register_driver(&(drv)); } \
    static void __exit __dde_pci_exit_##drv(void) { pci_unregister_driver(&(drv)); } \
    module_init(__dde_pci_init_##drv); \
    module_exit(__dde_pci_exit_##drv)
#define EXPORT_SYMBOL(sym)
#define EXPORT_SYMBOL_GPL(sym)
#define THIS_MODULE NULL
static inline bool try_module_get(void *m) { (void)m; return true; }
static inline void module_put(void *m) { (void)m; }
static inline int request_module_nowait(const char *fmt, ...) { (void)fmt; return 0; }
static inline int request_module(const char *fmt, ...) { (void)fmt; return 0; }
#define CAP_NET_ADMIN 12
static inline bool capable(int cap) { (void)cap; return true; }

struct notifier_block { int (*notifier_call)(struct notifier_block *, unsigned long, void *); };
static inline int register_reboot_notifier(struct notifier_block *nb) { (void)nb; return 0; }
static inline int unregister_reboot_notifier(struct notifier_block *nb) { (void)nb; return 0; }

/* --------------------------------------------------------------------------
 * Networking: Ethernet, IP/TCP/UDP headers, sk_buff, net_device, NAPI, ethtool
 * -------------------------------------------------------------------------- */
#define ETH_ALEN         6
#define ETH_HLEN         14
#define ETH_ZLEN         60
#define ETH_DATA_LEN     1500
#define ETH_FRAME_LEN    1514
#define ETH_FCS_LEN      4
#define VLAN_HLEN        4
#define VLAN_ETH_HLEN    18
#define VLAN_N_VID       4096
#define VLAN_VID_MASK    0x0fff
#define ETH_P_IP         0x0800
#define ETH_P_ARP        0x0806
#define ETH_P_802_3_MIN  0x0600
#define ETH_P_AARP       0x80F3
#define ETH_P_IPX        0x8137
#define ETH_P_8021Q      0x8100
#define ETH_P_IPV6       0x86DD
#define ETH_P_TDLS       0x890D
#define ETH_P_8021AD     0x88A8
#define IPPROTO_ICMP     1
#define IPPROTO_TCP      6
#define IPPROTO_UDP      17
#define NET_IP_ALIGN     2
#define NET_SKB_PAD      64
#define SKB_DATA_ALIGN(X) ALIGN(X, SMP_CACHE_BYTES)
#define SKB_WITH_OVERHEAD(X) ((X) - SKB_DATA_ALIGN(sizeof(struct skb_shared_info)))
#define IFNAMSIZ         16
#define MAX_ADDR_LEN     32
#define MAX_SKB_FRAGS    17

#define NETDEV_TX_OK     0
#define NETDEV_TX_BUSY   0x10

#define CHECKSUM_NONE        0
#define CHECKSUM_UNNECESSARY 1
#define CHECKSUM_COMPLETE    2
#define CHECKSUM_PARTIAL     3

#define IFF_UP           0x0001
#define IFF_BROADCAST    0x0002
#define IFF_PROMISC      0x0100
#define IFF_ALLMULTI     0x0200
#define IFF_MULTICAST    0x1000
#define IFF_UNICAST_FLT  0x20000
#define IFF_SUPP_NOFCS   0x80000

#define NETIF_F_SG                  BIT_ULL(0)
#define NETIF_F_IP_CSUM             BIT_ULL(1)
#define NETIF_F_HW_CSUM             BIT_ULL(3)
#define NETIF_F_IPV6_CSUM           BIT_ULL(4)
#define NETIF_F_CSUM_MASK           (NETIF_F_IP_CSUM | NETIF_F_IPV6_CSUM | NETIF_F_HW_CSUM)
#define NETIF_F_HIGHDMA             BIT_ULL(5)
#define NETIF_F_HW_VLAN_CTAG_TX     BIT_ULL(7)
#define NETIF_F_HW_VLAN_CTAG_RX     BIT_ULL(8)
#define NETIF_F_HW_VLAN_CTAG_FILTER BIT_ULL(9)
#define NETIF_F_RXCSUM              BIT_ULL(14)
#define NETIF_F_TSO                 BIT_ULL(16)
#define NETIF_F_TSO6                BIT_ULL(18)
#define NETIF_F_RXFCS               BIT_ULL(26)
#define NETIF_F_RXALL               BIT_ULL(27)
#define NETIF_F_GSO                 BIT_ULL(11)
#define NETIF_F_GRO                 BIT_ULL(14)
#define NETIF_F_HW_TC               BIT_ULL(28)

#define NETIF_MSG_DRV       0x0001
#define NETIF_MSG_PROBE     0x0002
#define NETIF_MSG_LINK      0x0004
#define NETIF_MSG_TIMER     0x0008
#define NETIF_MSG_IFDOWN    0x0010
#define NETIF_MSG_IFUP      0x0020
#define NETIF_MSG_RX_ERR    0x0040
#define NETIF_MSG_TX_ERR    0x0080
#define NETIF_MSG_TX_QUEUED 0x0100
#define NETIF_MSG_INTR      0x0200
#define NETIF_MSG_TX_DONE   0x0400
#define NETIF_MSG_RX_STATUS 0x0800
#define NETIF_MSG_PKTDATA   0x1000
#define NETIF_MSG_HW        0x2000
#define NETIF_MSG_WOL       0x4000

#define netif_msg_init(debug_value, default_msg_enable_bits) (default_msg_enable_bits)
#define netif_msg_drv(p)     0
#define netif_msg_probe(p)   0
#define netif_msg_link(p)    1
#define netif_msg_ifup(p)    0
#define netif_msg_ifdown(p)  0
#define netif_msg_rx_err(p)  1
#define netif_msg_rx_status(p) 0
#define netif_msg_tx_err(p)  1
#define netif_msg_tx_done(p) 0
#define netif_msg_tx_queued(p) 0
#define netif_msg_intr(p)    0
#define netif_msg_hw(p)      0
#define netif_msg_wol(p)     0

#define netdev_err(dev, fmt, ...)    printk("NET ERR: " fmt, ##__VA_ARGS__)
#define netdev_warn(dev, fmt, ...)   printk("NET WRN: " fmt, ##__VA_ARGS__)
#define netdev_info(dev, fmt, ...)   printk("NET INF: " fmt, ##__VA_ARGS__)
#define netdev_dbg(dev, fmt, ...)    do { if (0) printk(fmt, ##__VA_ARGS__); } while (0)
#define netif_err(p, t, d, fmt, ...)  netdev_err(d, fmt, ##__VA_ARGS__)
#define netif_warn(p, t, d, fmt, ...) netdev_warn(d, fmt, ##__VA_ARGS__)
#define netif_info(p, t, d, fmt, ...) netdev_info(d, fmt, ##__VA_ARGS__)
#define netif_dbg(p, t, d, fmt, ...)  netdev_dbg(d, fmt, ##__VA_ARGS__)

struct ethhdr {
    unsigned char h_dest[ETH_ALEN];
    unsigned char h_source[ETH_ALEN];
    __be16        h_proto;
} __packed;

struct iphdr {
    u8    ihl:4, version:4;
    u8    tos;
    __be16 tot_len;
    __be16 id;
    __be16 frag_off;
    u8    ttl;
    u8    protocol;
    __sum16 check;
    __be32 saddr;
    __be32 daddr;
} __packed;

struct in6_addr { u8 s6_addr[16]; };
struct ipv6hdr {
    u8    priority:4, version:4;
    u8    flow_lbl[3];
    __be16 payload_len;
    u8    nexthdr;
    u8    hop_limit;
    struct in6_addr saddr;
    struct in6_addr daddr;
} __packed;

struct tcphdr {
    __be16 source;
    __be16 dest;
    __be32 seq;
    __be32 ack_seq;
    u16    res1:4, doff:4, fin:1, syn:1, rst:1, psh:1, ack:1, urg:1, ece:1, cwr:1;
    __be16 window;
    __sum16 check;
    __be16 urg_ptr;
} __packed;

struct udphdr {
    __be16 source;
    __be16 dest;
    __be16 len;
    __sum16 check;
} __packed;

#define ARPHRD_ETHER 1
#define ARPOP_REQUEST 1
#define ARPOP_REPLY   2
struct arphdr {
    __be16 ar_hrd;
    __be16 ar_pro;
    unsigned char ar_hln;
    unsigned char ar_pln;
    __be16 ar_op;
} __packed;

typedef struct skb_frag {
    struct page *page;
    u32 offset;
    u32 size;
} skb_frag_t;

struct skb_shared_info {
    unsigned short nr_frags;
    unsigned short gso_size;
    unsigned short gso_segs;
    unsigned int   gso_type;
    struct sk_buff *frag_list;
    skb_frag_t     frags[MAX_SKB_FRAGS];
};

struct net_device;

struct sk_buff {
    union {
        struct {
            struct sk_buff *next;
            struct sk_buff *prev;
        };
        struct list_head list;
    };
    struct net_device *dev;
    unsigned char     *head;
    unsigned char     *data;
    unsigned char     *tail;
    unsigned char     *end;
    unsigned int       len;
    unsigned int       data_len;
    unsigned int       truesize;
    u32                priority;
    u16                queue_mapping;
    __be16             protocol;
    u8                 ip_summed;
    __wsum             csum;
    u16                csum_start;
    u16                csum_offset;
    u16                network_header;
    u16                transport_header;
    u16                mac_header;
    u16                vlan_tci;
    __be16             vlan_proto;
    bool               vlan_present;
    bool               no_fcs;
    atomic_t           users;
    char               cb[48] __aligned(8);
    struct skb_shared_info shinfo;
};

static inline struct sk_buff *skb_get(struct sk_buff *skb) {
    if (skb) atomic_inc(&skb->users);
    return skb;
}

static inline struct skb_shared_info *skb_shinfo(const struct sk_buff *skb) {
    return (struct skb_shared_info *)&skb->shinfo;
}
static inline unsigned int skb_headlen(const struct sk_buff *skb) { return skb->len - skb->data_len; }
static inline bool skb_is_nonlinear(const struct sk_buff *skb) { return skb->data_len != 0; }
static inline bool skb_is_gso(const struct sk_buff *skb) { return skb->shinfo.gso_size != 0; }
static inline bool skb_is_gso_v6(const struct sk_buff *skb) { (void)skb; return false; }
#define SKB_GSO_TCPV4 BIT(0)
#define SKB_GSO_TCPV6 BIT(4)
static inline struct sk_buff *skb_gso_segment(struct sk_buff *skb, netdev_features_t features) {
    (void)features; return skb;
}
#define skb_list_walk_safe(first, skb, next) \
    for ((skb) = (first), (next) = (skb) ? (skb)->next : NULL; (skb); (skb) = (next), (next) = (skb) ? (skb)->next : NULL)
struct tso_t {
    int next_frag_idx;
    int size;
    size_t total_len;
    u16 ip_id;
    u32 tcp_seq;
    bool ipv6;
    char *data;
};
static inline int tso_start(struct sk_buff *skb, struct tso_t *tso) {
    memset(tso, 0, sizeof(*tso));
    tso->data = (char *)skb->data;
    tso->size = (int)skb->len;
    tso->total_len = skb->len;
    return 0;
}
static inline void tso_build_hdr(const struct sk_buff *skb, char *hdr, struct tso_t *tso, int size, bool is_last) {
    (void)skb; (void)hdr; (void)tso; (void)size; (void)is_last;
}
static inline void tso_build_data(const struct sk_buff *skb, struct tso_t *tso, int size) {
    (void)skb; (void)tso; (void)size;
}
static inline int tso_count_descs(const struct sk_buff *skb) { (void)skb; return 1; }
static inline unsigned int skb_frag_size(const skb_frag_t *frag) { return frag->size; }
static inline struct page *skb_frag_page(const skb_frag_t *frag) { return frag->page; }
static inline u32 skb_frag_off(const skb_frag_t *frag) { return frag->offset; }
static inline void *skb_frag_address(const skb_frag_t *frag) {
    return (u8 *)page_address(frag->page) + frag->offset;
}
static inline bool skb_has_frag_list(const struct sk_buff *skb) { return skb->shinfo.frag_list != NULL; }
static inline void skb_mark_not_on_list(struct sk_buff *skb) { skb->next = NULL; }
static inline int skb_to_sgvec(struct sk_buff *skb, struct scatterlist *sg, int offset, int len) {
    (void)skb; (void)sg; (void)offset; (void)len; return 1;
}
static inline void ip_send_check(struct iphdr *iph) { (void)iph; }
static inline dma_addr_t skb_frag_dma_map(struct device *dev, const skb_frag_t *f, size_t offset, size_t size, enum dma_data_direction dir) {
    return dma_map_page(dev, f->page, f->offset + offset, size, dir);
}
static inline void skb_fill_page_desc(struct sk_buff *skb, int i, struct page *page, int off, int size) {
    skb->shinfo.frags[i].page = page;
    skb->shinfo.frags[i].offset = (u32)off;
    skb->shinfo.frags[i].size = (u32)size;
    skb->shinfo.nr_frags = (unsigned short)(i + 1);
}
static inline void skb_add_rx_frag(struct sk_buff *skb, int i, struct page *page, int off, int size, unsigned int truesize) {
    skb_fill_page_desc(skb, i, page, off, size);
    skb->len += (unsigned int)size;
    skb->data_len += (unsigned int)size;
    skb->truesize += truesize;
}
#define skb_walk_frags(skb, iter) \
    for ((iter) = skb_shinfo(skb)->frag_list; (iter); (iter) = (iter)->next)
static inline u16 skb_get_queue_mapping(const struct sk_buff *skb) { return skb->queue_mapping; }
static inline void skb_set_queue_mapping(struct sk_buff *skb, u16 q) { skb->queue_mapping = q; }
static inline void skb_reserve(struct sk_buff *skb, int len) {
    skb->data += len;
    skb->tail += len;
}
static inline void *skb_put(struct sk_buff *skb, unsigned int len) {
    void *tmp = skb->tail;
    skb->tail += len;
    skb->len += len;
    return tmp;
}
static inline void *__skb_put(struct sk_buff *skb, unsigned int len) { return skb_put(skb, len); }
static inline void *skb_put_data(struct sk_buff *skb, const void *data, unsigned int len) {
    void *tmp = skb_put(skb, len);
    memcpy(tmp, data, len);
    return tmp;
}
static inline void *skb_put_zero(struct sk_buff *skb, unsigned int len) {
    void *tmp = skb_put(skb, len);
    memset(tmp, 0, len);
    return tmp;
}
static inline void *skb_push(struct sk_buff *skb, unsigned int len) {
    skb->data -= len;
    skb->len += len;
    return skb->data;
}
static inline void *__skb_push(struct sk_buff *skb, unsigned int len) { return skb_push(skb, len); }
static inline void skb_mark_for_recycle(struct sk_buff *skb) { (void)skb; }
static inline unsigned char *skb_mac_header(const struct sk_buff *skb) { return skb->head + skb->mac_header; }
static inline void skb_set_mac_header(struct sk_buff *skb, const int offset) {
    skb->mac_header = (u16)((skb->data - skb->head) + offset);
}
static inline void skb_reset_mac_header(struct sk_buff *skb) {
    skb->mac_header = (u16)(skb->data - skb->head);
}
static inline void *skb_pull(struct sk_buff *skb, unsigned int len) {
    skb->len -= len;
    return skb->data += len;
}
static inline void skb_trim(struct sk_buff *skb, unsigned int len) {
    if (skb->len > len) {
        skb->len = len;
        skb->tail = skb->data + len;
    }
}
static inline int pskb_trim(struct sk_buff *skb, unsigned int len) {
    skb_trim(skb, len);
    return 0;
}
static inline void skb_copy_to_linear_data(struct sk_buff *skb, const void *from, const unsigned int len) {
    memcpy(skb->data, from, len);
}
static inline void skb_copy_from_linear_data(const struct sk_buff *skb, void *to, const unsigned int len) {
    memcpy(to, skb->data, len);
}
static inline void skb_copy_from_linear_data_offset(const struct sk_buff *skb, const int offset, void *to, const unsigned int len) {
    memcpy(to, skb->data + offset, len);
}
static inline int pskb_expand_head(struct sk_buff *skb, int nhead, int ntail, gfp_t gfp_mask) {
    (void)skb; (void)nhead; (void)ntail; (void)gfp_mask; return 0;
}
static inline int skb_put_padto(struct sk_buff *skb, unsigned int len) {
    if (skb->len < len) {
        unsigned int pad = len - skb->len;
        void *p = skb_put(skb, pad);
        memset(p, 0, pad);
    }
    return 0;
}
static inline int skb_pad(struct sk_buff *skb, int pad) {
    if (pad > 0) memset(skb->tail, 0, (size_t)pad);
    return 0;
}
static inline int eth_skb_pad(struct sk_buff *skb) { return skb_put_padto(skb, ETH_ZLEN); }
static inline int skb_cow_head(struct sk_buff *skb, unsigned int headroom) { (void)skb; (void)headroom; return 0; }
static inline int skb_checksum_start_offset(const struct sk_buff *skb) { return skb->csum_start; }
static inline unsigned char *skb_network_header(const struct sk_buff *skb) { return skb->head + skb->network_header; }
static inline unsigned char *skb_transport_header(const struct sk_buff *skb) { return skb->head + skb->transport_header; }
static inline int skb_network_offset(const struct sk_buff *skb) { return (int)(skb_network_header(skb) - skb->data); }
static inline int skb_transport_offset(const struct sk_buff *skb) { return (int)(skb_transport_header(skb) - skb->data); }
static inline int skb_network_header_len(const struct sk_buff *skb) { return skb->transport_header - skb->network_header; }
static inline struct iphdr *ip_hdr(const struct sk_buff *skb) { return (struct iphdr *)skb_network_header(skb); }
static inline struct ipv6hdr *ipv6_hdr(const struct sk_buff *skb) { return (struct ipv6hdr *)skb_network_header(skb); }
static inline struct tcphdr *tcp_hdr(const struct sk_buff *skb) { return (struct tcphdr *)skb_transport_header(skb); }
static inline struct udphdr *udp_hdr(const struct sk_buff *skb) { return (struct udphdr *)skb_transport_header(skb); }
static inline unsigned int skb_headroom(const struct sk_buff *skb) { return (unsigned int)(skb->data - skb->head); }
static inline int skb_tailroom(const struct sk_buff *skb) { return (int)(skb->end - skb->tail); }
static inline unsigned int tcp_hdrlen(const struct sk_buff *skb) { return tcp_hdr(skb)->doff * 4; }
static inline int skb_tcp_all_headers(const struct sk_buff *skb) {
    return skb_transport_offset(skb) + (int)tcp_hdrlen(skb);
}
static inline void tcp_v6_gso_csum_prep(struct sk_buff *skb) { (void)skb; }
static inline unsigned char *skb_tail_pointer(const struct sk_buff *skb) { return skb->tail; }
static inline void skb_reset_tail_pointer(struct sk_buff *skb) { skb->tail = skb->data; }
static inline unsigned char *__pskb_pull_tail(struct sk_buff *skb, int delta) { (void)delta; return skb->tail; }
static inline void skb_checksum_none_assert(const struct sk_buff *skb) { (void)skb; }
static inline void skb_postpush_rcsum(struct sk_buff *skb, const void *start, unsigned int len) {
    (void)skb; (void)start; (void)len;
}
static inline int skb_checksum_help(struct sk_buff *skb) { (void)skb; return 0; }
static inline void skb_record_rx_queue(struct sk_buff *skb, u16 rx_queue) { (void)skb; (void)rx_queue; }
static inline bool skb_vlan_tag_present(const struct sk_buff *skb) { return skb->vlan_present; }
static inline u16 skb_vlan_tag_get(const struct sk_buff *skb) { return skb->vlan_tci; }
static inline void __vlan_hwaccel_put_tag(struct sk_buff *skb, __be16 proto, u16 tci) {
    skb->vlan_proto = proto;
    skb->vlan_tci = tci;
    skb->vlan_present = true;
}
static inline __be16 vlan_get_protocol(const struct sk_buff *skb) { return skb->protocol; }
static inline bool pskb_may_pull(struct sk_buff *skb, unsigned int len) { return skb_headlen(skb) >= len; }
static inline int skb_header_cloned(const struct sk_buff *skb) { (void)skb; return 0; }
static inline int skb_linearize(struct sk_buff *skb) { (void)skb; return 0; }
static inline int __skb_linearize(struct sk_buff *skb) { (void)skb; return 0; }
static inline void skb_tx_timestamp(struct sk_buff *skb) { (void)skb; }

struct sk_buff *__alloc_skb(unsigned int size, gfp_t gfp_mask, int flags, int node);
struct sk_buff *alloc_skb(unsigned int size, gfp_t priority);
struct sk_buff *netdev_alloc_skb(struct net_device *dev, unsigned int length);
struct sk_buff *netdev_alloc_skb_ip_align(struct net_device *dev, unsigned int length);
static inline struct sk_buff *__dev_alloc_skb(unsigned int length, gfp_t gfp_mask) {
    (void)gfp_mask;
    return netdev_alloc_skb(NULL, length);
}
static inline struct sk_buff *dev_alloc_skb(unsigned int length) {
    return __dev_alloc_skb(length, GFP_ATOMIC);
}
static inline struct sk_buff *skb_copy(const struct sk_buff *skb, gfp_t gfp) {
    if (!skb) return NULL;
    struct sk_buff *nskb = alloc_skb(skb->len + skb_headroom(skb) + 64, gfp);
    if (!nskb) return NULL;
    skb_reserve(nskb, (int)skb_headroom(skb));
    skb_put_data(nskb, skb->data, skb->len);
    memcpy(nskb->cb, skb->cb, sizeof(nskb->cb));
    nskb->dev = skb->dev;
    nskb->protocol = skb->protocol;
    return nskb;
}
static inline struct sk_buff *skb_realloc_headroom(struct sk_buff *skb, unsigned int headroom) {
    if (!skb) return NULL;
    struct sk_buff *nskb = alloc_skb(skb->len + headroom + 64, GFP_ATOMIC);
    if (!nskb) return NULL;
    skb_reserve(nskb, (int)headroom);
    skb_put_data(nskb, skb->data, skb->len);
    memcpy(nskb->cb, skb->cb, sizeof(nskb->cb));
    nskb->dev = skb->dev;
    nskb->protocol = skb->protocol;
    return nskb;
}
struct sk_buff *napi_alloc_skb(void *napi, unsigned int length);
struct sk_buff *build_skb(void *data, unsigned int frag_size);
static inline struct sk_buff *napi_build_skb(void *data, unsigned int frag_size) { return build_skb(data, frag_size); }
void *netdev_alloc_frag(unsigned int fragsz);
void skb_free_frag(void *addr);
void dev_kfree_skb(struct sk_buff *skb);
void dev_kfree_skb_any(struct sk_buff *skb);
void dev_kfree_skb_irq(struct sk_buff *skb);
void consume_skb(struct sk_buff *skb);
static inline void napi_consume_skb(struct sk_buff *skb, int budget) { (void)budget; consume_skb(skb); }
void kfree_skb(struct sk_buff *skb);
__be16 eth_type_trans(struct sk_buff *skb, struct net_device *dev);

/* Checksums */
__wsum csum_partial(const void *buff, int len, __wsum wsum);
static inline __sum16 csum_fold(__wsum csum) {
    u32 sum = (u32)csum;
    sum = (sum & 0xffff) + (sum >> 16);
    sum = (sum & 0xffff) + (sum >> 16);
    return (__sum16)~sum;
}
static inline __sum16 csum_tcpudp_magic(__be32 saddr, __be32 daddr, u32 len, u8 proto, __wsum sum) {
    (void)saddr; (void)daddr; (void)len; (void)proto; return csum_fold(sum);
}
static inline __sum16 csum_ipv6_magic(const struct in6_addr *saddr, const struct in6_addr *daddr, u32 len, u8 proto, __wsum csum) {
    (void)saddr; (void)daddr; (void)len; (void)proto; return csum_fold(csum);
}
static inline __sum16 tcp_v4_check(int len, __be32 saddr, __be32 daddr, __wsum base) {
    return csum_tcpudp_magic(saddr, daddr, (u32)len, IPPROTO_TCP, base);
}
static inline __sum16 tcp_v6_check(int len, const struct in6_addr *saddr, const struct in6_addr *daddr, __wsum base) {
    return csum_ipv6_magic(saddr, daddr, (u32)len, IPPROTO_TCP, base);
}
static inline __wsum csum_unfold(__sum16 n) { return (__wsum)n; }

/* NAPI */
#define NAPI_POLL_WEIGHT 64
struct napi_struct {
    struct list_head   poll_list;
    struct net_device *dev;
    int              (*poll)(struct napi_struct *, int);
    int                weight;
    bool               enabled;
    bool               scheduled;
};

void netif_napi_add_weight(struct net_device *dev, struct napi_struct *napi, int (*poll)(struct napi_struct *, int), int weight);
#define netif_napi_add(dev, napi, poll) netif_napi_add_weight((dev), (napi), (poll), 64)
#define netif_napi_add_tx(dev, napi, poll) netif_napi_add_weight((dev), (napi), (poll), 64)
void netif_napi_del(struct napi_struct *napi);
static inline void netif_napi_set_irq(struct napi_struct *napi, int irq) { (void)napi; (void)irq; }
static inline void napi_free_frags(struct napi_struct *napi) { (void)napi; }
void napi_enable(struct napi_struct *n);
void napi_disable(struct napi_struct *n);
static inline void napi_synchronize(const struct napi_struct *n) { (void)n; }
static inline bool napi_is_scheduled(struct napi_struct *n) { return n && n->scheduled; }
bool napi_schedule(struct napi_struct *n);
bool napi_schedule_prep(struct napi_struct *n);
void __napi_schedule(struct napi_struct *n);
bool napi_complete_done(struct napi_struct *n, int work_done);
static inline bool napi_complete(struct napi_struct *n) { return napi_complete_done(n, 0); }
enum netdev_queue_type { NETDEV_QUEUE_TYPE_RX = 0, NETDEV_QUEUE_TYPE_TX = 1 };
static inline void netif_queue_set_napi(struct net_device *dev, unsigned int queue_index,
                                        enum netdev_queue_type type, struct napi_struct *napi) {
    (void)dev; (void)queue_index; (void)type; (void)napi;
}
int  netif_receive_skb(struct sk_buff *skb);
static inline void netif_receive_skb_list(struct list_head *head) {
    struct sk_buff *skb, *tmp;
    list_for_each_entry_safe(skb, tmp, head, list) {
        list_del_init(&skb->list);
        netif_receive_skb(skb);
    }
}
int  napi_gro_receive(struct napi_struct *napi, struct sk_buff *skb);
struct sk_buff *napi_get_frags(struct napi_struct *napi);
int  napi_gro_frags(struct napi_struct *napi);

/* net_device */
struct net_device_stats {
    unsigned long rx_packets, tx_packets, rx_bytes, tx_bytes;
    unsigned long rx_errors, tx_errors, rx_dropped, tx_dropped;
    unsigned long multicast, collisions;
    unsigned long rx_length_errors, rx_over_errors, rx_crc_errors;
    unsigned long rx_frame_errors, rx_fifo_errors, rx_missed_errors;
    unsigned long tx_aborted_errors, tx_carrier_errors, tx_fifo_errors;
    unsigned long tx_heartbeat_errors, tx_window_errors;
};

struct netdev_hw_addr {
    struct list_head list;
    unsigned char    addr[MAX_ADDR_LEN];
};
struct netdev_hw_addr_list {
    struct list_head list;
    int count;
};
#define netdev_mc_count(dev) ((dev)->mc.count)
#define netdev_mc_empty(dev) (netdev_mc_count(dev) == 0)
#define netdev_for_each_mc_addr(ha, dev) list_for_each_entry(ha, &(dev)->mc.list, list)
#define netdev_uc_count(dev) ((dev)->uc.count)
#define netdev_for_each_uc_addr(ha, dev) list_for_each_entry(ha, &(dev)->uc.list, list)
#define netdev_hw_addr_list_count(l) ((l)->count)
#define netdev_hw_addr_list_for_each(ha, l) list_for_each_entry(ha, &(l)->list, list)
static inline void netdev_rss_key_fill(void *buffer, size_t len) { get_random_bytes(buffer, len); }

/* Minimal PTP clock structs (for drivers embedding ptp_clock_info) */
struct ptp_clock;
struct ptp_clock_info {
    void *owner;
    char name[16];
    s32 max_adj;
    int (*getcrosststamp)(struct ptp_clock_info *ptp, void *cts);
    int (*gettime64)(struct ptp_clock_info *ptp, struct timespec64 *ts);
    int (*adjtime)(struct ptp_clock_info *ptp, s64 delta);
};

struct sockaddr {
    unsigned short sa_family;
    char sa_data[14];
};

struct ifreq {
    char ifr_name[IFNAMSIZ];
    union {
        struct sockaddr ifr_hwaddr;
        u8 raw[24];
    };
};

struct mii_ioctl_data {
    u16 phy_id;
    u16 reg_num;
    u16 val_in;
    u16 val_out;
};
static inline struct mii_ioctl_data *if_mii(struct ifreq *rq) { return (struct mii_ioctl_data *)&rq->raw; }

struct net_device_ops {
    int        (*ndo_open)(struct net_device *dev);
    int        (*ndo_stop)(struct net_device *dev);
    netdev_tx_t (*ndo_start_xmit)(struct sk_buff *skb, struct net_device *dev);
    void       (*ndo_set_rx_mode)(struct net_device *dev);
    int        (*ndo_validate_addr)(struct net_device *dev);
    int        (*ndo_set_mac_address)(struct net_device *dev, void *addr);
    int        (*ndo_change_mtu)(struct net_device *dev, int new_mtu);
    int        (*ndo_eth_ioctl)(struct net_device *dev, struct ifreq *ifr, int cmd);
    int        (*ndo_siocdevprivate)(struct net_device *dev, struct ifreq *ifr, void *data, int cmd);
    void       (*ndo_tx_timeout)(struct net_device *dev, unsigned int txqueue);
    int        (*ndo_vlan_rx_add_vid)(struct net_device *dev, __be16 proto, u16 vid);
    int        (*ndo_vlan_rx_kill_vid)(struct net_device *dev, __be16 proto, u16 vid);
    netdev_features_t (*ndo_fix_features)(struct net_device *dev, netdev_features_t features);
    int        (*ndo_set_features)(struct net_device *dev, netdev_features_t features);
};

struct ethtool_ops;

struct net_device {
    char name[IFNAMSIZ];
    unsigned long state;
    unsigned int flags;
    unsigned int priv_flags;
    unsigned int mtu;
    unsigned int min_mtu;
    unsigned int max_mtu;
    unsigned char dev_addr[MAX_ADDR_LEN];
    unsigned char addr_len;
    unsigned char perm_addr[MAX_ADDR_LEN];
    netdev_features_t features;
    netdev_features_t hw_features;
    netdev_features_t vlan_features;
    int watchdog_timeo;
    unsigned long mem_start;
    unsigned long mem_end;
    unsigned long base_addr;
    unsigned int irq;
    const struct net_device_ops *netdev_ops;
    const struct ethtool_ops *ethtool_ops;
    struct device dev;
    struct net_device_stats stats;
    struct netdev_hw_addr_list mc;
    struct netdev_hw_addr_list uc;
    bool carrier_on;
    bool queue_stopped;
    bool running;
    bool present;
    bool threaded;
    void *priv;
};

struct net_device *alloc_etherdev_mqs(int sizeof_priv, unsigned int txqs, unsigned int rxqs);
#define alloc_etherdev(sizeof_priv) alloc_etherdev_mqs((sizeof_priv), 1, 1)
static inline struct net_device *alloc_netdev_dummy(int sizeof_priv) { return alloc_etherdev(sizeof_priv); }
void free_netdev(struct net_device *dev);
int  register_netdev(struct net_device *dev);
void unregister_netdev(struct net_device *dev);
static inline void *netdev_priv(const struct net_device *dev) { return dev->priv; }
#define SET_NETDEV_DEV(net, pdev) do { (void)(net); (void)(pdev); } while (0)
static inline void eth_hw_addr_set(struct net_device *dev, const u8 *addr) { memcpy(dev->dev_addr, addr, ETH_ALEN); }
static inline bool is_zero_ether_addr(const u8 *addr) {
    return (addr[0] | addr[1] | addr[2] | addr[3] | addr[4] | addr[5]) == 0;
}
static inline bool is_valid_ether_addr(const u8 *addr) {
    return !is_zero_ether_addr(addr) && !(addr[0] & 0x01);
}
static inline bool is_unicast_ether_addr(const u8 *addr) {
    return !(addr[0] & 0x01);
}
static inline bool ether_addr_equal(const u8 *a, const u8 *b) {
    return memcmp(a, b, ETH_ALEN) == 0;
}
static inline bool ether_addr_equal_64bits(const u8 *a, const u8 *b) {
    return memcmp(a, b, ETH_ALEN) == 0;
}
static inline bool ether_addr_equal_unaligned(const u8 *a, const u8 *b) {
    return memcmp(a, b, ETH_ALEN) == 0;
}
static inline void ether_addr_copy(u8 *dst, const u8 *src) {
    memcpy(dst, src, ETH_ALEN);
}
static inline void eth_zero_addr(u8 *addr) {
    memset(addr, 0, ETH_ALEN);
}
static inline void eth_broadcast_addr(u8 *addr) {
    memset(addr, 0xff, ETH_ALEN);
}
static inline bool is_multicast_ether_addr(const u8 *addr) {
    return (addr[0] & 0x01) != 0;
}
static inline bool is_broadcast_ether_addr(const u8 *addr) {
    return (addr[0] & addr[1] & addr[2] & addr[3] & addr[4] & addr[5]) == 0xff;
}
static inline void eth_random_addr(u8 *addr) {
    addr[0] = 0x52; addr[1] = 0x54; addr[2] = 0x00; addr[3] = 0x12; addr[4] = 0x34; addr[5] = 0x56;
}
static inline void get_random_mask_addr(u8 *buf, const u8 *addr, const u8 *mask) {
    for (int i = 0; i < ETH_ALEN; i++) buf[i] = addr[i];
    (void)mask;
}
static inline int eth_validate_addr(struct net_device *dev) {
    return is_valid_ether_addr(dev->dev_addr) ? 0 : -EADDRNOTAVAIL;
}
static inline void netif_carrier_on(struct net_device *dev)  { dev->carrier_on = true; }
static inline void netif_carrier_off(struct net_device *dev) { dev->carrier_on = false; }
static inline bool netif_carrier_ok(const struct net_device *dev) { return dev->carrier_on; }
static inline void netif_start_queue(struct net_device *dev) { dev->queue_stopped = false; }
static inline void netif_wake_queue(struct net_device *dev)  { dev->queue_stopped = false; }
static inline void netif_stop_queue(struct net_device *dev)  { dev->queue_stopped = true; }
static inline bool netif_queue_stopped(const struct net_device *dev) { return dev->queue_stopped; }
static inline struct net_device *netdev_get_tx_queue(struct net_device *dev, unsigned int idx) { (void)idx; return dev; }
static inline bool netif_xmit_stopped(const struct net_device *q) { return q->queue_stopped; }
static inline bool netif_running(const struct net_device *dev) { return dev->running; }
static inline bool netif_device_present(const struct net_device *dev) { return dev->present; }
static inline void netif_device_detach(struct net_device *dev) { dev->present = false; }
static inline void netif_device_attach(struct net_device *dev) { dev->present = true; }
static inline void netif_tx_stop_all_queues(struct net_device *dev) { netif_stop_queue(dev); }
static inline void netif_tx_wake_all_queues(struct net_device *dev) { netif_wake_queue(dev); }
static inline void netif_tx_start_all_queues(struct net_device *dev) { netif_start_queue(dev); }
static inline void netif_tx_disable(struct net_device *dev) { netif_stop_queue(dev); }
static inline void netif_trans_update(struct net_device *dev) { (void)dev; }
static inline void netdev_sent_queue(struct net_device *dev, unsigned int bytes) { (void)dev; (void)bytes; }
static inline void netdev_completed_queue(struct net_device *dev, unsigned int pkts, unsigned int bytes) { (void)dev; (void)pkts; (void)bytes; }
static inline void netdev_reset_queue(struct net_device *dev) { (void)dev; }
static inline bool netdev_xmit_more(void) { return false; }

/* MII / ethtool minimal definitions */
#define MII_BMCR      0x00
#define MII_BMSR      0x01
#define MII_PHYSID1   0x02
#define MII_PHYSID2   0x03
#define MII_ADVERTISE 0x04
#define MII_LPA       0x05
#define MII_CTRL1000  0x09
#define MII_STAT1000  0x0a
#define SIOCGMIIPHY   0x8947
#define SIOCGMIIREG   0x8948
#define SIOCSMIIREG   0x8949

#define SPEED_10      10
#define SPEED_100     100
#define SPEED_1000    1000
#define SPEED_UNKNOWN -1
#define DUPLEX_HALF   0x00
#define DUPLEX_FULL   0x01
#define DUPLEX_UNKNOWN 0xff
#define AUTONEG_DISABLE 0x00
#define AUTONEG_ENABLE  0x01
#define PORT_TP       0x00
#define PORT_FIBRE    0x03
#define WAKE_PHY      (1 << 0)
#define WAKE_UCAST    (1 << 1)
#define WAKE_MCAST    (1 << 2)
#define WAKE_BCAST    (1 << 3)
#define WAKE_ARP      (1 << 4)
#define WAKE_MAGIC    (1 << 5)
#define ETH_GSTRING_LEN 32
#define ETH_SS_STATS    1
#define ETHTOOL_FWVERS_LEN 32

struct ethtool_stats { u32 cmd; u32 n_stats; };
struct ethtool_eeprom {
    u32 cmd;
    u32 magic;
    u32 offset;
    u32 len;
};

struct ethtool_ops {
    u32 (*get_link)(struct net_device *dev);
    int (*get_eeprom_len)(struct net_device *dev);
    int (*get_eeprom)(struct net_device *dev, struct ethtool_eeprom *eeprom, u8 *bytes);
};
static inline u32 ethtool_op_get_link(struct net_device *dev) { return netif_carrier_ok(dev) ? 1 : 0; }

typedef unsigned long kernel_ulong_t;

struct firmware {
    size_t size;
    const u8 *data;
};
int  request_firmware(const struct firmware **fw, const char *name, struct device *device);
int  firmware_request_nowarn(const struct firmware **fw, const char *name, struct device *device);
void release_firmware(const struct firmware *fw);
static inline int request_firmware_nowait(void *module, bool uevent, const char *name,
                                          struct device *device, gfp_t gfp, void *context,
                                          void (*cont)(const struct firmware *fw, void *context)) {
    (void)module; (void)uevent; (void)gfp;
    const struct firmware *fw = NULL;
    int rc = request_firmware(&fw, name, device);
    if (cont) cont(rc == 0 ? fw : NULL, context);
    return 0;
}
static inline int request_firmware_direct(const struct firmware **fw, const char *name, struct device *device) {
    return request_firmware(fw, name, device);
}

/* Tasklets (pumped cooperatively in dde_poll_impl) */
struct tasklet_struct {
    void (*func)(unsigned long);
    void (*callback)(struct tasklet_struct *t);
    unsigned long data;
    bool use_callback;
    bool scheduled;
    bool enabled;
};
void tasklet_init(struct tasklet_struct *t, void (*func)(unsigned long), unsigned long data);
void tasklet_setup(struct tasklet_struct *t, void (*callback)(struct tasklet_struct *t));
void tasklet_schedule(struct tasklet_struct *t);
static inline void tasklet_hi_schedule(struct tasklet_struct *t) { tasklet_schedule(t); }
void tasklet_kill(struct tasklet_struct *t);
static inline void tasklet_disable(struct tasklet_struct *t) { if (t) t->enabled = false; }
static inline void tasklet_disable_in_atomic(struct tasklet_struct *t) { tasklet_disable(t); }
static inline void tasklet_enable(struct tasklet_struct *t)  { if (t) t->enabled = true; }
#define from_tasklet(var, callback_tasklet, tasklet_fieldname) \
    container_of(callback_tasklet, typeof(*(var)), tasklet_fieldname)

/* Cooperative wait queues & completions (pump IRQ/tasklet/NAPI while waiting!) */
typedef struct { int dummy; } wait_queue_head_t;
#define init_waitqueue_head(wq) do { (wq)->dummy = 0; } while (0)
#define wake_up(wq)             do { (void)(wq); } while (0)
#define wake_up_all(wq)         do { (void)(wq); } while (0)
#define wake_up_interruptible(wq) do { (void)(wq); } while (0)

void dde_core_poll_once(void);
#define wait_event_timeout(wq, condition, timeout) ({               \
    unsigned long __dde_end = dde_jiffies() + (timeout);            \
    while (!(condition) && time_before(dde_jiffies(), __dde_end)) { \
        dde_core_poll_once();                                       \
        udelay(200);                                                \
    }                                                               \
    (condition) ? max(1L, (long)(__dde_end - dde_jiffies())) : 0L;  \
})
#define wait_event_interruptible_timeout(wq, cond, timeout) wait_event_timeout(wq, cond, timeout)

struct completion { unsigned int done; wait_queue_head_t wait; };
static inline void init_completion(struct completion *x) { x->done = 0; }
static inline void reinit_completion(struct completion *x) { x->done = 0; }
static inline void complete(struct completion *x) { x->done++; }
static inline void complete_all(struct completion *x) { x->done = ~0u; }
static inline bool completion_done(struct completion *x) { return x->done > 0; }
static inline unsigned long wait_for_completion_timeout(struct completion *x, unsigned long timeout) {
    unsigned long r = (unsigned long)wait_event_timeout(x->wait, x->done > 0, timeout);
    if (x->done > 0 && x->done != ~0u) x->done--;
    return r;
}
static inline void wait_for_completion(struct completion *x) {
    (void)wait_for_completion_timeout(x, 5000);
}
static inline int wait_for_completion_interruptible(struct completion *x) {
    wait_for_completion(x);
    return 0;
}
static inline long wait_for_completion_interruptible_timeout(struct completion *x, unsigned long timeout) {
    return (long)wait_for_completion_timeout(x, timeout);
}

/* sk_buff queue */
struct sk_buff_head {
    struct sk_buff *next;
    struct sk_buff *prev;
    u32 qlen;
    spinlock_t lock;
};
void skb_queue_head_init(struct sk_buff_head *list);
static inline void __skb_queue_head_init(struct sk_buff_head *list) { skb_queue_head_init(list); }
void __skb_queue_tail(struct sk_buff_head *list, struct sk_buff *newsk);
void skb_queue_tail(struct sk_buff_head *list, struct sk_buff *newsk);
void __skb_queue_head(struct sk_buff_head *list, struct sk_buff *newsk);
static inline void skb_queue_head(struct sk_buff_head *list, struct sk_buff *newsk) {
    __skb_queue_head(list, newsk);
}
struct sk_buff *__skb_dequeue(struct sk_buff_head *list);
struct sk_buff *skb_dequeue(struct sk_buff_head *list);
struct sk_buff *skb_dequeue_tail(struct sk_buff_head *list);
static inline struct sk_buff *skb_peek_tail(const struct sk_buff_head *list) {
    return list->qlen ? list->prev : NULL;
}
static inline u32 skb_queue_len_lockless(const struct sk_buff_head *list) { return list->qlen; }
void skb_queue_purge(struct sk_buff_head *list);
static inline void __skb_queue_purge(struct sk_buff_head *list) { skb_queue_purge(list); }
static inline void skb_queue_splice_tail_init(struct sk_buff_head *list, struct sk_buff_head *head) {
    struct sk_buff *skb;
    while ((skb = __skb_dequeue(list)) != NULL) __skb_queue_tail(head, skb);
}
static inline void skb_queue_splice_tail(struct sk_buff_head *list, struct sk_buff_head *head) {
    skb_queue_splice_tail_init(list, head);
}
static inline void skb_queue_splice_init(struct sk_buff_head *list, struct sk_buff_head *head) {
    skb_queue_splice_tail_init(list, head);
}
static inline bool skb_queue_is_first(const struct sk_buff_head *list, const struct sk_buff *skb) {
    return skb == list->next;
}
static inline struct sk_buff *skb_peek(const struct sk_buff_head *list) {
    return list->qlen ? list->next : NULL;
}
static inline void __skb_unlink(struct sk_buff *skb, struct sk_buff_head *list) {
    if (!skb || !list) return;
    struct sk_buff *next = skb->next;
    struct sk_buff *prev = skb->prev;
    if (next) next->prev = prev;
    if (prev) prev->next = next;
    skb->next = skb->prev = NULL;
    if (list->qlen > 0) list->qlen--;
}
static inline void skb_unlink(struct sk_buff *skb, struct sk_buff_head *list) {
    __skb_unlink(skb, list);
}
static inline void skb_list_del_init(struct sk_buff *skb) {
    if (skb) list_del_init(&skb->list);
}
#define skb_queue_walk(queue, skb) \
    for ((skb) = (queue)->next; (skb) != (struct sk_buff *)(queue); (skb) = (skb)->next)
#define skb_queue_walk_safe(queue, skb, tmp) \
    for ((skb) = (queue)->next, (tmp) = (skb)->next; (skb) != (struct sk_buff *)(queue); (skb) = (tmp), (tmp) = (skb)->next)
static inline int skb_queue_empty(const struct sk_buff_head *list) { return list->qlen == 0; }
static inline u32 skb_queue_len(const struct sk_buff_head *list) { return list->qlen; }

/* devm_* & pcim_* managed device helpers */
static inline void *devm_kmalloc(struct device *dev, size_t size, gfp_t gfp) { (void)dev; return kmalloc(size, gfp); }
static inline void *devm_kzalloc(struct device *dev, size_t size, gfp_t gfp) { (void)dev; return kzalloc(size, gfp); }
static inline void *devm_kcalloc(struct device *dev, size_t n, size_t sz, gfp_t gfp) { (void)dev; return kcalloc(n, sz, gfp); }
static inline void *devm_kmemdup(struct device *dev, const void *src, size_t len, gfp_t gfp) { (void)dev; return kmemdup(src, len, gfp); }
static inline void *devm_kmemdup_array(struct device *dev, const void *src, size_t n, size_t size, gfp_t gfp) {
    return devm_kmemdup(dev, src, n * size, gfp);
}
static inline void  devm_kfree(struct device *dev, const void *p) { (void)dev; kfree(p); }
static inline char *devm_kasprintf(struct device *dev, gfp_t gfp, const char *fmt, ...) {
    (void)dev;
    char *p = (char *)kmalloc(128, gfp);
    if (!p) return NULL;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(p, 128, fmt, ap);
    va_end(ap);
    return p;
}

/* hwmon / thermal / sysfs minimal stubs */
struct attribute { const char *name; umode_t mode; };
struct attribute_group { const char *name; struct attribute **attrs; };
struct device_attribute { struct attribute attr; };
struct sensor_device_attribute { struct device_attribute dev_attr; int index; };
#define to_sensor_dev_attr(_dev_attr) container_of((_dev_attr), struct sensor_device_attribute, dev_attr)
#define SENSOR_DEVICE_ATTR(_name, _mode, _show, _store, _index) \
    struct sensor_device_attribute sensor_dev_attr_##_name __maybe_unused = { .index = (_index) }
#define SENSOR_DEVICE_ATTR_RO(_name, _func, _index) \
    struct sensor_device_attribute sensor_dev_attr_##_name __maybe_unused = { .index = (_index) }
#define SENSOR_DEVICE_ATTR_RW(_name, _func, _index) \
    struct sensor_device_attribute sensor_dev_attr_##_name __maybe_unused = { .index = (_index) }
#define ATTRIBUTE_GROUPS(_name) \
    static const struct attribute_group _name##_group __maybe_unused = { .attrs = _name##_attrs }; \
    static const struct attribute_group *_name##_groups[] __maybe_unused = { &_name##_group, NULL }
static inline struct device *devm_hwmon_device_register_with_groups(
        struct device *dev, const char *name, void *drvdata, const struct attribute_group **groups) {
    (void)dev; (void)name; (void)drvdata; (void)groups; return dev;
}
struct thermal_cooling_device {
    void *devdata;
    struct device device;
};
struct thermal_cooling_device_ops {
    int (*get_max_state)(struct thermal_cooling_device *, unsigned long *);
    int (*get_cur_state)(struct thermal_cooling_device *, unsigned long *);
    int (*set_cur_state)(struct thermal_cooling_device *, unsigned long);
};
static inline struct thermal_cooling_device *thermal_cooling_device_register(
        const char *type, void *devdata, const struct thermal_cooling_device_ops *ops) {
    (void)type; (void)devdata; (void)ops; return NULL;
}
static inline void thermal_cooling_device_unregister(struct thermal_cooling_device *cdev) { (void)cdev; }
static inline int devm_request_irq(struct device *dev, unsigned int irq, irq_handler_t handler,
                                   unsigned long irqflags, const char *devname, void *dev_id) {
    (void)dev; return request_irq(irq, handler, irqflags, devname, dev_id);
}
static inline int devm_request_threaded_irq(struct device *dev, unsigned int irq,
                                            irq_handler_t handler, irq_handler_t thread_fn,
                                            unsigned long irqflags, const char *devname, void *dev_id) {
    (void)dev; return request_threaded_irq(irq, handler, thread_fn, irqflags, devname, dev_id);
}
static inline void devm_free_irq(struct device *dev, unsigned int irq, void *dev_id) {
    (void)dev; free_irq(irq, dev_id);
}

#define PCI_IRQ_LEGACY    (1 << 0)
#define PCI_IRQ_INTX      PCI_IRQ_LEGACY
#define PCI_IRQ_MSI       (1 << 1)
#define PCI_IRQ_MSIX      (1 << 2)
#define PCI_IRQ_ALL_TYPES (PCI_IRQ_LEGACY | PCI_IRQ_MSI | PCI_IRQ_MSIX)
static inline int  pcim_enable_device(struct pci_dev *pdev) { return pci_enable_device(pdev); }
static inline int  pcim_iomap_regions(struct pci_dev *pdev, int mask, const char *name) {
    (void)pdev; (void)mask; (void)name; return 0;
}
void __iomem * const *pcim_iomap_table(struct pci_dev *pdev);
static inline int  pci_alloc_irq_vectors(struct pci_dev *dev, unsigned int min_v, unsigned int max_v, unsigned int flags) {
    (void)dev; (void)min_v; (void)max_v; (void)flags; return 1;
}
static inline void pci_free_irq_vectors(struct pci_dev *dev) { (void)dev; }
static inline int  pci_irq_vector(struct pci_dev *dev, unsigned int nr) { (void)nr; return (int)dev->irq; }

/* Tracepoint no-op expansion */
#define TP_PROTO(args...) args
#define TP_ARGS(args...) args
#define TP_STRUCT__entry(args...)
#define TP_fast_assign(args...)
#define TP_printk(fmt, args...)
#define DECLARE_EVENT_CLASS(name, proto, args, tstruct, assign, print)
#define DEFINE_EVENT(template, name, proto, args) \
    static inline void trace_##name(proto) {}
#define TRACE_EVENT(name, proto, args, tstruct, assign, print) \
    static inline void trace_##name(proto) {}

/* CRC32 / misc */
u32 ether_crc_le(int length, unsigned char *data);
u32 crc32_le(u32 crc, unsigned char const *p, size_t len);

#endif /* UEFI_DRIVERS_LINUX_COMPAT_H */
