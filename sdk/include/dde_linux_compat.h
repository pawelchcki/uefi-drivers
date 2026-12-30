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
typedef uint64_t  u64, __u64, u_int64_t;
typedef int8_t    s8,  __s8;
typedef int16_t   s16, __s16;
typedef int32_t   s32, __s32;
typedef int64_t   s64, __s64;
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
#define PAGE_ALIGN(addr)    ALIGN(addr, PAGE_SIZE)
#define offset_in_page(p)   ((unsigned long)(p) & ~PAGE_MASK)
#define __KERNEL_DIV_ROUND_UP(n, d) (((n) + (d) - 1) / (d))
#define data_race(expr)     (expr)
#define cpu_relax()         __asm__ __volatile__("pause" ::: "memory")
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
#define __TRAILING_OVERLAP(TYPE, NAME, FAM, ATTRS, MEMBERS) \
    union { \
        TYPE NAME; \
        struct { \
            unsigned char __offset_to_##NAME[offsetof(TYPE, FAM)]; \
            MEMBERS \
        } ATTRS; \
    } ATTRS
#define TRAILING_OVERLAP(TYPE, NAME, FAM, MEMBERS) \
    __TRAILING_OVERLAP(TYPE, NAME, FAM, , MEMBERS)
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
#define EUNATCH     49
#define EOVERFLOW   75
#define EPROTONOSUPPORT 93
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
#define SZ_1K   0x00000400
#define SZ_2K   0x00000800
#define SZ_4K   0x00001000
#define SZ_8K   0x00002000
#define SZ_16K  0x00004000
#define SZ_32K  0x00008000
#define SZ_64K  0x00010000

#define ALIGN(x, a)         (((x) + ((typeof(x))(a) - 1)) & ~((typeof(x))(a) - 1))
#define ALIGN_DOWN(x, a)    ((x) & ~((typeof(x))(a) - 1))
#define PTR_ALIGN(p, a)     ((typeof(p))ALIGN((unsigned long)(p), (a)))
#define IS_ALIGNED(x, a)    (((x) & ((typeof(x))(a) - 1)) == 0)
#define DIV_ROUND_UP(n, d)  (((n) + (d) - 1) / (d))
#define DIV_ROUND_DOWN_ULL(ll, d) ((unsigned long long)(ll) / (d))
#define DIV_ROUND_UP_ULL(ll, d) DIV_ROUND_UP((unsigned long long)(ll), (unsigned long long)(d))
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
static inline unsigned int num_online_cpus(void) { return 1; }
static inline unsigned int num_possible_cpus(void) { return 1; }
static inline unsigned int smp_processor_id(void) { return 0; }
static inline unsigned int raw_smp_processor_id(void) { return 0; }
#define nr_cpu_ids 1U
#define for_each_online_cpu(cpu) for ((cpu) = 0; (cpu) < 1; (cpu)++)
#define for_each_online_cpu_wrap(cpu, start) for ((cpu) = 0; (cpu) < 1; (cpu)++)
#define for_each_possible_cpu(cpu) for ((cpu) = 0; (cpu) < 1; (cpu)++)
struct hlist_node;
struct module;
enum cpuhp_state { CPUHP_INVALID = -1, CPUHP_VIRT_NET_DEAD = 100, CPUHP_AP_ONLINE_DYN = 200 };
static inline int cpuhp_setup_state_multi(enum cpuhp_state state, const char *name,
                                          int (*startup)(unsigned int cpu, struct hlist_node *node),
                                          int (*teardown)(unsigned int cpu, struct hlist_node *node)) {
    (void)name; (void)startup; (void)teardown;
    return (state == CPUHP_AP_ONLINE_DYN) ? 200 : 0;
}
static inline void cpuhp_remove_multi_state(enum cpuhp_state state) { (void)state; }
static inline int cpuhp_state_add_instance_nocalls(enum cpuhp_state state, struct hlist_node *node) { (void)state; (void)node; return 0; }
static inline int cpuhp_state_remove_instance_nocalls(enum cpuhp_state state, struct hlist_node *node) { (void)state; (void)node; return 0; }
static inline void cpus_read_lock(void) {}
static inline void cpus_read_unlock(void) {}
#define alloc_percpu(type) ((typeof(type) __percpu *)kzalloc(sizeof(type), GFP_KERNEL))
#define free_percpu(ptr) kfree(ptr)
#define per_cpu_ptr(ptr, cpu) ((void)(cpu), (ptr))
#define __this_cpu_add(pcp, val) do { (pcp) += (val); } while (0)
#define __this_cpu_inc(pcp) do { (pcp)++; } while (0)
static inline void get_random_bytes(void *buf, size_t len) {
    u8 *p = (u8 *)buf;
    static u32 seed = 0x52540011u;
    while (len--) { seed = seed * 1664525u + 1013904223u; *p++ = (u8)(seed >> 24); }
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
static inline s64 div_s64_rem(s64 dividend, s32 divisor, s32 *remainder) {
    *remainder = (s32)(dividend % divisor);
    return dividend / divisor;
}
static inline u64 div64_u64(u64 dividend, u64 divisor) { return dividend / divisor; }
static inline s64 div64_s64(s64 dividend, s64 divisor) { return dividend / divisor; }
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
#define for_each_set_bit_from(bit, addr, size) \
    for ((bit) = find_next_bit((addr), (size), (bit)); (bit) < (size); (bit) = find_next_bit((addr), (size), (bit) + 1))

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
#define __le16_to_cpu(x) le16_to_cpu(x)
#define __cpu_to_le16(x) cpu_to_le16(x)
#define __le32_to_cpu(x) le32_to_cpu(x)
#define __cpu_to_le32(x) cpu_to_le32(x)
#define __le64_to_cpu(x) le64_to_cpu(x)
#define __cpu_to_le64(x) cpu_to_le64(x)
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
static inline void le16_to_cpus(__le16 *p) { (void)p; }
static inline void le32_to_cpus(__le32 *p) { (void)p; }
static inline void le64_to_cpus(__le64 *p) { (void)p; }
static inline void cpu_to_le16s(u16 *p) { (void)p; }
static inline void cpu_to_le32s(u32 *p) { (void)p; }
static inline void cpu_to_le64s(u64 *p) { (void)p; }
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
static inline void cpu_to_be16s(u16 *p) { *p = swab16(*p); }
static inline void cpu_to_be32s(u32 *p) { *p = swab32(*p); }
static inline void be16_to_cpus(__be16 *p) { *p = swab16(*p); }
static inline void be32_to_cpus(__be32 *p) { *p = swab32(*p); }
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
#define get_unaligned(ptr) ({ typeof(*(ptr)) __v; __builtin_memcpy(&__v, (ptr), sizeof(__v)); __v; })
#define put_unaligned(val, ptr) do { typeof(*(ptr)) __v = (val); __builtin_memcpy((ptr), &__v, sizeof(__v)); } while (0)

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
#define virt_mb()   mb()
#define virt_rmb()  rmb()
#define virt_wmb()  wmb()
#define virt_store_mb(var, value) do { WRITE_ONCE(var, value); mb(); } while (0)
#define smp_mb__before_atomic() barrier()
#define smp_mb__after_atomic()  barrier()
#define smp_load_acquire(p)     ({ typeof(*(p)) __v = READ_ONCE(*(p)); barrier(); __v; })
#define smp_store_release(p, v) do { barrier(); WRITE_ONCE(*(p), (v)); } while (0)
#define mmiowb()    wmb()
#define prefetch(x) __builtin_prefetch(x)
#define prefetchw(x) __builtin_prefetch(x, 1)
#define net_prefetch(x) prefetch(x)
#define xchg(ptr, v) ({ typeof(*(ptr)) __old = *(ptr); *(ptr) = (v); __old; })
#define cmpxchg(ptr, o, n) ({ typeof(*(ptr)) __old = *(ptr); if (__old == (o)) *(ptr) = (n); __old; })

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

typedef struct spinlock { int locked; } spinlock_t;
typedef spinlock_t raw_spinlock_t;
#define raw_spin_lock_init(l)  spin_lock_init(l)
#define raw_spin_lock_irqsave(l, f) spin_lock_irqsave(l, f)
#define raw_spin_unlock_irqrestore(l, f) spin_unlock_irqrestore(l, f)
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
#define list_for_each_entry_reverse(pos, head, member) \
    for ((pos) = list_entry((head)->prev, typeof(*(pos)), member); \
         &(pos)->member != (head); \
         (pos) = list_entry((pos)->member.prev, typeof(*(pos)), member))

#define HLIST_HEAD_INIT { .first = NULL }
static inline void INIT_HLIST_NODE(struct hlist_node *h) { h->next = NULL; h->pprev = NULL; }
static inline int hlist_empty(const struct hlist_head *h) { return !h->first; }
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
static inline void hlist_del(struct hlist_node *n) {
    struct hlist_node *next = n->next;
    struct hlist_node **pprev = n->pprev;
    if (pprev) *pprev = next;
    if (next) next->pprev = pprev;
    n->next = NULL;
    n->pprev = NULL;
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
static inline bool mem_is_zero(const void *s, size_t n) {
    const u8 *p = (const u8 *)s;
    while (n--) if (*p++) return false;
    return true;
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
#define pr_cont(fmt, ...)    printk(fmt, ##__VA_ARGS__)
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
#define GFP_NOFS        GFP_KERNEL
#define GFP_NOIO        GFP_KERNEL
#define GFP_NOWAIT      GFP_ATOMIC
#define GFP_ATOMIC      0x02u
#define GFP_DMA         0x04u
#define GFP_DMA32       0x08u
#define __GFP_ZERO      0x100u
#define __GFP_NOWARN    0x200u
#define __GFP_COMP      0x400u
#define __GFP_COLD      0x0u
#define __GFP_HIGHMEM   0x0u
#define __GFP_RETRY_MAYFAIL 0x0u

void *kmalloc(size_t size, gfp_t flags);
void *kzalloc(size_t size, gfp_t flags);
void *kcalloc(size_t n, size_t size, gfp_t flags);
void *kmalloc_array(size_t n, size_t size, gfp_t flags);
static inline void *kmalloc_node(size_t size, gfp_t flags, int node) { (void)node; return kmalloc(size, flags); }
static inline void *kzalloc_node(size_t size, gfp_t flags, int node) { (void)node; return kzalloc(size, flags); }
static inline void *kcalloc_node(size_t n, size_t size, gfp_t flags, int node) { (void)node; return kcalloc(n, size, flags); }
static inline void *kmalloc_array_node(size_t n, size_t size, gfp_t flags, int node) { (void)node; return kmalloc_array(n, size, flags); }
static inline void *kvzalloc_node(size_t size, gfp_t flags, int node) { (void)node; return kzalloc(size, flags); }
static inline void *kvcalloc_node(size_t n, size_t size, gfp_t flags, int node) { (void)node; return kcalloc(n, size, flags); }
static inline void *vzalloc_node(unsigned long size, int node) { (void)node; return kzalloc((size_t)size, GFP_KERNEL); }
struct device;
static inline int dev_to_node(struct device *dev) { (void)dev; return NUMA_NO_NODE; }
void *krealloc(const void *p, size_t new_size, gfp_t flags);
void  kfree(const void *ptr);
size_t ksize(const void *ptr);
static inline size_t kmalloc_size_roundup(size_t size) { return ALIGN(size, 64); }
void *vmalloc(unsigned long size);
void *vzalloc(unsigned long size);
void *kvcalloc(size_t n, size_t size, gfp_t flags);
void *kvzalloc(size_t size, gfp_t flags);
void  vfree(const void *addr);
void  kvfree(const void *addr);
static inline void kfree_sensitive(const void *p) { kfree(p); }
static inline void kfree_cleanup_ptr(void *p) { void **pp = (void **)p; if (*pp) kfree(*pp); }
#define __free(name) __attribute__((__cleanup__(kfree_cleanup_ptr)))
static inline void *kmemdup(const void *src, size_t len, gfp_t gfp) {
    void *p = kmalloc(len, gfp);
    if (p) memcpy(p, src, len);
    return p;
}
static inline void *kvmemdup(const void *src, size_t len, gfp_t gfp) {
    return kmemdup(src, len, gfp);
}

/* Minimal kmem_cache backed by kmalloc/kfree */
#define SLAB_HWCACHE_ALIGN   0x00002000UL
#define SLAB_RECLAIM_ACCOUNT 0x00020000UL
#define SLAB_ACCOUNT         0x00400000UL
#define SLAB_MEM_SPREAD      0x00000000UL
struct kmem_cache {
    size_t obj_size;
    void (*ctor)(void *);
};
static inline struct kmem_cache *kmem_cache_create(const char *name, unsigned int size,
                                                   unsigned int align, unsigned int flags,
                                                   void (*ctor)(void *)) {
    (void)name; (void)align; (void)flags;
    struct kmem_cache *s = (struct kmem_cache *)kzalloc(sizeof(*s), GFP_KERNEL);
    if (s) {
        s->obj_size = size;
        s->ctor = ctor;
    }
    return s;
}
static inline struct kmem_cache *kmem_cache_create_usercopy(const char *name, unsigned int size,
                                                            unsigned int align, unsigned int flags,
                                                            unsigned int useroffset, unsigned int usersize,
                                                            void (*ctor)(void *)) {
    (void)useroffset; (void)usersize;
    return kmem_cache_create(name, size, align, flags, ctor);
}
static inline void kmem_cache_destroy(struct kmem_cache *s) { kfree(s); }
static inline void *kmem_cache_alloc(struct kmem_cache *s, gfp_t gfp) {
    if (!s) return NULL;
    void *p = kzalloc(s->obj_size, gfp);
    if (p && s->ctor) s->ctor(p);
    return p;
}
static inline void *kmem_cache_zalloc(struct kmem_cache *s, gfp_t gfp) {
    return kmem_cache_alloc(s, gfp | __GFP_ZERO);
}
static inline void kmem_cache_free(struct kmem_cache *s, void *x) { (void)s; kfree(x); }

/* Single-core per-CPU stubs */
struct cpumask { unsigned long bits[1]; };
typedef struct cpumask cpumask_t;
typedef struct cpumask cpumask_var_t[1];
#define this_cpu_ptr(ptr) (ptr)
static inline int irq_set_affinity_hint(unsigned int irq, const cpumask_t *m) { (void)irq; (void)m; return 0; }
static inline unsigned int get_order(unsigned long size) {
    unsigned int order = 0;
    size = (size - 1) >> PAGE_SHIFT;
    while (size) { size >>= 1; order++; }
    return order;
}

/* Identity-mapped struct page representation (also backs struct folio for VFS) */
struct page_pool;
struct address_space;
struct page {
    void *virt_addr;
    unsigned int order;
    unsigned long flags;
    unsigned long private;
    struct address_space *mapping;
    unsigned long index;
    atomic_t _refcount;
    struct page_pool *pp;
    struct list_head lru;
};
struct page_frag {
    struct page *page;
    __u32 offset;
    __u32 size;
};
static inline bool page_is_pfmemalloc(const struct page *page) { (void)page; return false; }

struct page *alloc_pages(gfp_t gfp_mask, unsigned int order);
#define alloc_page(gfp_mask) alloc_pages(gfp_mask, 0)
static inline struct page *dev_alloc_pages(unsigned int order) {
    return alloc_pages(GFP_ATOMIC | __GFP_COMP, order);
}
static inline struct page *alloc_pages_node(int nid, gfp_t gfp_mask, unsigned int order) { (void)nid; return alloc_pages(gfp_mask, order); }
static inline struct page *dev_alloc_page(void) { return dev_alloc_pages(0); }
void __free_pages(struct page *page, unsigned int order);
#define __free_page(page) __free_pages(page, 0)
void *alloc_pages_exact(size_t size, gfp_t gfp_mask);
void  free_pages_exact(void *virt, size_t size);
static inline bool is_vmalloc_addr(const void *x) { (void)x; return false; }
static inline bool xen_domain(void) { return false; }
static inline void kmsan_handle_dma(phys_addr_t phys, size_t size, int dir) {
    (void)phys; (void)size; (void)dir;
}
void put_page(struct page *page);
void get_page(struct page *page);
static inline int page_count(struct page *page) { return page ? atomic_read(&page->_refcount) : 0; }
static inline void page_ref_add(struct page *page, int nr) { if (page) atomic_add(nr, &page->_refcount); }
static inline void __page_frag_cache_drain(struct page *page, unsigned int count) {
    if (!page) return;
    atomic_sub((int)count, &page->_refcount);
    if (atomic_read(&page->_refcount) <= 0) __free_pages(page, page->order);
}
static inline bool dev_page_is_reusable(const struct page *page) { (void)page; return true; }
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
 * MMIO & Port I/O (UEFI x86_64 identity-mapped + PIO-tagged ioport_map)
 * -------------------------------------------------------------------------- */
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
static inline u8  inb_p(unsigned long port) { return inb(port); }
static inline u16 inw_p(unsigned long port) { return inw(port); }
static inline u32 inl_p(unsigned long port) { return inl(port); }
static inline void outb_p(u8 val, unsigned long port) { outb(val, port); }
static inline void outw_p(u16 val, unsigned long port) { outw(val, port); }
static inline void outl_p(u32 val, unsigned long port) { outl(val, port); }
static inline void insb(unsigned long port, void *addr, unsigned long count) {
    u8 *p = (u8 *)addr;
    while (count--) *p++ = inb(port);
}
static inline void insw(unsigned long port, void *addr, unsigned long count) {
    u16 *p = (u16 *)addr;
    while (count--) *p++ = inw(port);
}
static inline void insl(unsigned long port, void *addr, unsigned long count) {
    u32 *p = (u32 *)addr;
    while (count--) *p++ = inl(port);
}
static inline void outsb(unsigned long port, const void *addr, unsigned long count) {
    const u8 *p = (const u8 *)addr;
    while (count--) outb(*p++, port);
}
static inline void outsw(unsigned long port, const void *addr, unsigned long count) {
    const u16 *p = (const u16 *)addr;
    while (count--) outw(*p++, port);
}
static inline void outsl(unsigned long port, const void *addr, unsigned long count) {
    const u32 *p = (const u32 *)addr;
    while (count--) outl(*p++, port);
}

#define DDE_PIO_TAG (1ULL << 62)
static inline bool dde_is_pio_addr(const volatile void __iomem *addr) {
    return ((uintptr_t)addr & DDE_PIO_TAG) != 0;
}
static inline unsigned long dde_pio_port(const volatile void __iomem *addr) {
    return (unsigned long)((uintptr_t)addr & 0xffffUL);
}
static inline void __iomem *ioport_map(unsigned long port, unsigned int nr) {
    (void)nr;
    return (void __iomem *)(DDE_PIO_TAG | (uintptr_t)(port & 0xffffUL));
}
static inline void ioport_unmap(void __iomem *p) { (void)p; }

static inline u8  readb(const volatile void __iomem *addr) { return *(const volatile u8 *)addr; }
static inline u16 readw(const volatile void __iomem *addr) { return *(const volatile u16 *)addr; }
static inline u32 readl(const volatile void __iomem *addr) { return *(const volatile u32 *)addr; }
static inline u64 readq(const volatile void __iomem *addr) { return *(const volatile u64 *)addr; }
static inline void writeb(u8  v, volatile void __iomem *addr) { *(volatile u8  *)addr = v; }
static inline void writew(u16 v, volatile void __iomem *addr) { *(volatile u16 *)addr = v; }
static inline void writel(u32 v, volatile void __iomem *addr) { *(volatile u32 *)addr = v; }
static inline void writeq(u64 v, volatile void __iomem *addr) { *(volatile u64 *)addr = v; }

static inline u8  ioread8(const volatile void __iomem *addr)  { return dde_is_pio_addr(addr) ? inb(dde_pio_port(addr)) : readb(addr); }
static inline u16 ioread16(const volatile void __iomem *addr) { return dde_is_pio_addr(addr) ? inw(dde_pio_port(addr)) : readw(addr); }
static inline u32 ioread32(const volatile void __iomem *addr) { return dde_is_pio_addr(addr) ? inl(dde_pio_port(addr)) : readl(addr); }
static inline void iowrite8(u8 v, volatile void __iomem *addr)   { if (dde_is_pio_addr(addr)) outb(v, dde_pio_port(addr)); else writeb(v, addr); }
static inline void iowrite16(u16 v, volatile void __iomem *addr) { if (dde_is_pio_addr(addr)) outw(v, dde_pio_port(addr)); else writew(v, addr); }
static inline void iowrite32(u32 v, volatile void __iomem *addr) { if (dde_is_pio_addr(addr)) outl(v, dde_pio_port(addr)); else writel(v, addr); }

static inline void ioread8_rep(const volatile void __iomem *addr, void *buf, unsigned long count) {
    if (dde_is_pio_addr(addr)) { insb(dde_pio_port(addr), buf, count); return; }
    u8 *b = (u8 *)buf; while (count--) *b++ = readb(addr);
}
static inline void iowrite8_rep(volatile void __iomem *addr, const void *buf, unsigned long count) {
    if (dde_is_pio_addr(addr)) { outsb(dde_pio_port(addr), buf, count); return; }
    const u8 *b = (const u8 *)buf; while (count--) writeb(*b++, addr);
}
static inline void ioread16_rep(const volatile void __iomem *addr, void *buf, unsigned long count) {
    if (dde_is_pio_addr(addr)) { insw(dde_pio_port(addr), buf, count); return; }
    u16 *b = (u16 *)buf; while (count--) *b++ = readw(addr);
}
static inline void iowrite16_rep(volatile void __iomem *addr, const void *buf, unsigned long count) {
    if (dde_is_pio_addr(addr)) { outsw(dde_pio_port(addr), buf, count); return; }
    const u16 *b = (const u16 *)buf; while (count--) writew(*b++, addr);
}
static inline void ioread32_rep(const volatile void __iomem *addr, void *buf, unsigned long count) {
    if (dde_is_pio_addr(addr)) { insl(dde_pio_port(addr), buf, count); return; }
    u32 *b = (u32 *)buf; while (count--) *b++ = readl(addr);
}
static inline void iowrite32_rep(volatile void __iomem *addr, const void *buf, unsigned long count) {
    if (dde_is_pio_addr(addr)) { outsl(dde_pio_port(addr), buf, count); return; }
    const u32 *b = (const u32 *)buf; while (count--) writel(*b++, addr);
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
static inline u16 ioread16be(const volatile void __iomem *addr) { return swab16(ioread16(addr)); }
static inline u32 ioread32be(const volatile void __iomem *addr) { return swab32(ioread32(addr)); }
static inline void iowrite16be(u16 v, volatile void __iomem *addr) { iowrite16(swab16(v), addr); }
static inline void iowrite32be(u32 v, volatile void __iomem *addr) { iowrite32(swab32(v), addr); }

static inline void __iomem *ioremap(phys_addr_t phys_addr, size_t size) {
    (void)size;
    return (void __iomem *)(uintptr_t)phys_addr;
}
static inline void iounmap(volatile void __iomem *addr) { (void)addr; }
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
static inline void *request_region(unsigned long start, unsigned long n, const char *name) {
    (void)n; (void)name; return (void *)(uintptr_t)(start ? start : 1);
}
static inline void release_region(unsigned long start, unsigned long n) { (void)start; (void)n; }
static inline void *request_mem_region(unsigned long start, unsigned long n, const char *name) {
    (void)n; (void)name; return (void *)(uintptr_t)(start ? start : 1);
}
static inline void release_mem_region(unsigned long start, unsigned long n) { (void)start; (void)n; }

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
#define NSEC_PER_MSEC 1000000L
#define CLOCK_REALTIME  0
#define CLOCK_MONOTONIC 1
#define CLOCK_TAI       11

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
static inline ktime_t ktime_get_clocktai(void) { return ktime_get_boottime(); }
static inline ktime_t ns_to_ktime(u64 ns) { return (ktime_t)ns; }
static inline ktime_t ktime_set(const s64 secs, const unsigned long nsecs) { return (ktime_t)(secs * NSEC_PER_SEC + (s64)nsecs); }
static inline ktime_t ktime_add_ns(const ktime_t kt, u64 nsec) { return kt + nsec; }
static inline ktime_t ktime_sub_ns(const ktime_t kt, u64 nsec) { return kt - nsec; }
static inline int ktime_compare(const ktime_t cmp1, const ktime_t cmp2) {
    if (cmp1 < cmp2) return -1;
    if (cmp1 > cmp2) return 1;
    return 0;
}
struct system_time_snapshot {
    u64 cycles;
    ktime_t real;
    ktime_t raw;
    ktime_t mono;
    u8 cs_id;
    u8 clock_was_set_seq;
    bool cs_was_changed_seq;
};
enum hrtimer_restart { HRTIMER_NORESTART = 0, HRTIMER_RESTART = 1 };
enum hrtimer_mode { HRTIMER_MODE_ABS = 0, HRTIMER_MODE_REL = 1 };
struct hrtimer {
    enum hrtimer_restart (*function)(struct hrtimer *);
    ktime_t expires;
};
static inline void hrtimer_setup(struct hrtimer *timer, enum hrtimer_restart (*fn)(struct hrtimer *), int clock_id, enum hrtimer_mode mode) {
    (void)clock_id; (void)mode;
    if (timer) { timer->function = fn; timer->expires = 0; }
}
static inline void hrtimer_start(struct hrtimer *timer, ktime_t tim, const enum hrtimer_mode mode) {
    (void)mode; if (timer) timer->expires = tim;
}
static inline int hrtimer_cancel(struct hrtimer *timer) { (void)timer; return 0; }
struct static_key_false { int enabled; };
#define DECLARE_STATIC_KEY_FALSE(name) extern struct static_key_false name
#define DEFINE_STATIC_KEY_FALSE(name)  struct static_key_false name = { 0 }
#define static_branch_unlikely(x)      ((void)(x), false)
#define static_branch_likely(x)        ((void)(x), true)
static inline ktime_t ktime_sub(ktime_t lhs, ktime_t rhs) { return lhs - rhs; }
static inline s64 ktime_to_us(ktime_t kt) { return (s64)(kt / 1000ULL); }
static inline s64 ktime_to_ms(ktime_t kt) { return (s64)(kt / 1000000ULL); }
static inline s64 ktime_us_delta(ktime_t later, ktime_t earlier) { return ktime_to_us(ktime_sub(later, earlier)); }
static inline s64 ktime_ms_delta(ktime_t later, ktime_t earlier) { return ktime_to_ms(ktime_sub(later, earlier)); }
struct device;
#define SG_CHAIN  0x01UL
#define SG_END    0x02UL
#define SG_PAGE_LINK_MASK (SG_CHAIN | SG_END)

struct scatterlist {
    unsigned long page_link;
    unsigned int  offset;
    unsigned int  length;
    phys_addr_t   cpu_address;
    dma_addr_t    dma_address;
    unsigned int  dma_length;
};
struct sg_table {
    struct scatterlist *sgl;
    unsigned int nents;
    unsigned int orig_nents;
};
static inline bool sg_is_chain(const struct scatterlist *sg) { return (sg->page_link & SG_CHAIN) != 0; }
static inline bool sg_is_last(const struct scatterlist *sg)  { return (sg->page_link & SG_END) != 0; }
static inline struct scatterlist *sg_chain_ptr(const struct scatterlist *sg) {
    return (struct scatterlist *)(sg->page_link & ~SG_PAGE_LINK_MASK);
}
static inline struct page *sg_page(const struct scatterlist *sg) {
    return (struct page *)(sg->page_link & ~SG_PAGE_LINK_MASK);
}
static inline void sg_assign_page(struct scatterlist *sg, struct page *page) {
    unsigned long page_link = sg->page_link & SG_PAGE_LINK_MASK;
    sg->page_link = page_link | (unsigned long)page;
}
static inline void sg_set_page(struct scatterlist *sg, struct page *page, unsigned int len, unsigned int offset) {
    sg_assign_page(sg, page);
    sg->offset = offset;
    sg->length = len;
    sg->cpu_address = (phys_addr_t)((uintptr_t)page_address(page) + offset);
    sg->dma_address = (dma_addr_t)sg->cpu_address;
    sg->dma_length = len;
}
static inline void sg_set_buf(struct scatterlist *sg, const void *buf, unsigned int buflen) {
    struct page *pg = virt_to_page(buf);
    if (pg) {
        unsigned int off = (unsigned int)((uintptr_t)buf - (uintptr_t)page_address(pg));
        sg_set_page(sg, pg, buflen, off);
    } else {
        /* Fallback for kmalloc/stack buffers not in tracked pages: preserve CPU address separately from DMA IOVA */
        sg->page_link = sg->page_link & SG_PAGE_LINK_MASK;
        sg->offset = (unsigned int)((uintptr_t)buf & (PAGE_SIZE - 1));
        sg->length = buflen;
        sg->cpu_address = (phys_addr_t)(uintptr_t)buf;
        sg->dma_address = (dma_addr_t)(uintptr_t)buf;
        sg->dma_length = buflen;
    }
}
static inline phys_addr_t sg_phys(const struct scatterlist *sg) {
    struct page *pg = sg_page(sg);
    if (pg) return (phys_addr_t)((uintptr_t)page_address(pg) + sg->offset);
    return sg->cpu_address;
}
static inline void *sg_virt(const struct scatterlist *sg) {
    return (void *)(uintptr_t)sg_phys(sg);
}
#define sg_dma_address(sg) ((sg)->dma_address)
#define sg_dma_len(sg)     ((sg)->dma_length)
static inline void sg_mark_end(struct scatterlist *sg) {
    sg->page_link |= SG_END;
    sg->page_link &= ~SG_CHAIN;
}
static inline void sg_unmark_end(struct scatterlist *sg) { sg->page_link &= ~SG_END; }
static inline void sg_init_table(struct scatterlist *sgl, unsigned int nents) {
    memset(sgl, 0, sizeof(*sgl) * nents);
    if (nents > 0) sg_mark_end(&sgl[nents - 1]);
}
static inline void sg_init_one(struct scatterlist *sg, const void *buf, unsigned int buflen) {
    sg_init_table(sg, 1);
    sg_set_buf(sg, buf, buflen);
}
static inline void sg_chain(struct scatterlist *prv, unsigned int prv_nents, struct scatterlist *sgl) {
    if (prv && prv_nents > 0) {
        prv[prv_nents - 1].offset = 0;
        prv[prv_nents - 1].length = 0;
        prv[prv_nents - 1].page_link = ((unsigned long)sgl | SG_CHAIN) & ~SG_END;
    }
}
static inline struct scatterlist *sg_next(struct scatterlist *sg) {
    if (!sg || sg_is_last(sg)) return NULL;
    sg++;
    if (sg_is_chain(sg)) sg = sg_chain_ptr(sg);
    return sg;
}
static inline int sg_nents(struct scatterlist *sg) {
    int n = 0;
    for (; sg; sg = sg_next(sg)) n++;
    return n;
}
#define for_each_sg(sglist, sg, nr, __i) \
    for (__i = 0, (sg) = (sglist); __i < (nr) && (sg); __i++, (sg) = sg_next(sg))
#define for_each_sgtable_dma_sg(sgt, sg, i) \
    for ((i) = 0, (sg) = (sgt)->sgl; (i) < (sgt)->nents && (sg); (i)++, (sg) = sg_next(sg))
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
static inline unsigned int jiffies_to_usecs(const unsigned long j) { return (unsigned int)(j * 1000u); }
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

static inline void hrtimer_init(struct hrtimer *timer, int clock_id, enum hrtimer_mode mode) {
    (void)clock_id; (void)mode;
    memset(timer, 0, sizeof(*timer));
}
static inline ktime_t ms_to_ktime(u64 ms) { return (ktime_t)(ms * 1000000ULL); }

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

#define TIMER_DEFERRABLE 0x00080000U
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
static inline bool disable_work(struct work_struct *work) { return cancel_work_sync(work); }
static inline bool disable_work_sync(struct work_struct *work) { return cancel_work_sync(work); }
static inline bool enable_work(struct work_struct *work) { (void)work; return true; }
bool cancel_delayed_work(struct delayed_work *dwork);
bool cancel_delayed_work_sync(struct delayed_work *dwork);
static inline bool work_pending(const struct work_struct *work) { return work && work->pending; }
static inline bool delayed_work_pending(const struct delayed_work *dwork) {
    return dwork && (dwork->delayed_pending || dwork->work.pending);
}
static inline bool disable_delayed_work_sync(struct delayed_work *dwork) { return cancel_delayed_work_sync(dwork); }
static inline bool enable_delayed_work(struct delayed_work *dwork) { (void)dwork; return true; }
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
static inline bool flush_work(struct work_struct *work) { (void)work; flush_scheduled_work(); return false; }
static inline void flush_delayed_work(struct delayed_work *dwork) { (void)dwork; flush_scheduled_work(); }
static inline bool mod_delayed_work(struct workqueue_struct *wq, struct delayed_work *dwork, unsigned long delay) {
    (void)wq; cancel_delayed_work(dwork); return schedule_delayed_work(dwork, delay);
}

/* --------------------------------------------------------------------------
 * Generic device, DMA, PCI
 * -------------------------------------------------------------------------- */
struct device_node;
struct bus_type { const char *name; };
struct kset;
struct kobject { int dummy; struct kset *kset; };
#define KOBJ_CHANGE 2
static inline int kobject_uevent_env(struct kobject *kobj, int action, char *envp[]) {
    (void)kobj; (void)action; (void)envp; return 0;
}
struct device_driver;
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
    struct device_driver *driver;
    void (*release)(struct device *dev);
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
static inline int dev_set_name(struct device *dev, const char *fmt, ...) { (void)dev; (void)fmt; return 0; }
struct ida { int next; };
#define DEFINE_IDA(name) struct ida name = { 0 }
static inline void ida_init(struct ida *ida) { if (ida) ida->next = 0; }
static inline void ida_destroy(struct ida *ida) { (void)ida; }
static inline int  ida_alloc(struct ida *ida, gfp_t gfp) { (void)gfp; return ida ? ida->next++ : 0; }
static inline int  ida_alloc_range(struct ida *ida, unsigned int min, unsigned int max, gfp_t gfp) {
    (void)max; (void)gfp; if (!ida) return (int)min;
    int id = ida->next < (int)min ? (int)min : ida->next;
    ida->next = id + 1;
    return id;
}
static inline void ida_free(struct ida *ida, unsigned int id) { (void)ida; (void)id; }

static inline bool zalloc_cpumask_var(cpumask_var_t *mask, gfp_t flags) { (void)flags; if (mask) (*mask)[0].bits[0] = 0; return true; }
static inline bool alloc_cpumask_var(cpumask_var_t *mask, gfp_t flags) { return zalloc_cpumask_var(mask, flags); }
static inline void free_cpumask_var(cpumask_var_t mask) { (void)mask; }
static inline void cpumask_copy(struct cpumask *dstp, const struct cpumask *srcp) { if (dstp && srcp) *dstp = *srcp; }
static inline unsigned long *cpumask_bits(struct cpumask *maskp) { return maskp ? maskp->bits : NULL; }
static inline int  irq_set_affinity_and_hint(unsigned int irq, const struct cpumask *m) { (void)irq; (void)m; return 0; }
static inline int  irq_update_affinity_hint(unsigned int irq, const struct cpumask *m) { (void)irq; (void)m; return 0; }
static inline void cpumask_set_cpu(unsigned int cpu, struct cpumask *dstp) { if (dstp && cpu < 64) dstp->bits[0] |= (1UL << cpu); }
static inline void cpumask_clear(struct cpumask *dstp) { if (dstp) dstp->bits[0] = 0; }
static inline bool cpumask_test_cpu(int cpu, const struct cpumask *cpumask) { return cpumask && cpu >= 0 && cpu < 64 && ((cpumask->bits[0] >> cpu) & 1UL); }
static inline unsigned int cpumask_first(const struct cpumask *srcp) { return srcp && srcp->bits[0] ? (unsigned int)__ffs(srcp->bits[0]) : 1; }
static inline unsigned int cpumask_weight(const struct cpumask *srcp) { return srcp ? (unsigned int)hweight_long(srcp->bits[0]) : 0; }
static inline const struct cpumask *cpumask_of(int cpu) { static const struct cpumask m = { { 1UL } }; (void)cpu; return &m; }
struct irq_affinity {
    unsigned int pre_vectors;
    unsigned int post_vectors;
    unsigned int nr_sets;
    unsigned int set_size[4];
    void (*calc_sets)(struct irq_affinity *affd, unsigned int nvecs);
    void *priv;
};
#define dev_WARN_ONCE(dev, cond, fmt, ...) WARN_ONCE(cond, fmt, ##__VA_ARGS__)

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
struct net_device;
static inline int of_get_ethdev_address(struct device_node *np, struct net_device *dev) {
    (void)np; (void)dev; return -ENOENT;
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
static inline int dev_err_probe(const struct device *dev, int err, const char *fmt, ...) {
    (void)dev; (void)fmt; return err;
}
struct clk { int dummy; };
static inline struct clk *devm_clk_get_optional_enabled(struct device *dev, const char *id) {
    (void)dev; (void)id; return NULL;
}
static inline int clk_prepare_enable(struct clk *clk) { (void)clk; return 0; }
static inline void clk_disable_unprepare(struct clk *clk) { (void)clk; }

/* DMA */
enum dma_data_direction {
    DMA_BIDIRECTIONAL = 0,
    DMA_TO_DEVICE = 1,
    DMA_FROM_DEVICE = 2,
    DMA_NONE = 3,
};

#define DMA_BIT_MASK(n) (((n) == 64) ? ~0ULL : ((1ULL << ((n) & 63)) - 1))
#define DMA_MAPPING_ERROR (~(dma_addr_t)0)
static inline size_t dma_max_mapping_size(struct device *dev) { (void)dev; return (size_t)1UL << 30; }
static inline bool dma_need_sync(struct device *dev, dma_addr_t dma_addr) { (void)dev; (void)dma_addr; return false; }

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
dma_addr_t dde_cpu_to_dma(const void *ptr);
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
        sg->dma_address = dde_cpu_to_dma((const void *)(uintptr_t)sg_phys(sg));
        sg->dma_length = sg->length;
    }
    sgt->nents = sgt->orig_nents;
    return 0;
}
static inline void dma_unmap_sgtable(struct device *dev, struct sg_table *sgt, enum dma_data_direction dir, unsigned long attrs) {
    (void)dev; (void)sgt; (void)dir; (void)attrs;
}
#define DMA_ATTR_WEAK_ORDERING  (1UL << 1)
#define DMA_ATTR_SKIP_CPU_SYNC  (1UL << 5)
static inline void dma_unmap_page_attrs(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir, unsigned long attrs) {
    (void)attrs; dma_unmap_page(dev, addr, size, dir);
}
static inline int dma_mapping_error(struct device *dev, dma_addr_t addr) { (void)dev; return addr == 0; }
static inline void dma_sync_single_for_cpu(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)addr; (void)size; (void)dir; rmb();
}
static inline void dma_sync_single_for_device(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)addr; (void)size; (void)dir; wmb();
}
static inline void dma_sync_single_range_for_cpu(struct device *dev, dma_addr_t addr, unsigned long offset, size_t size, enum dma_data_direction dir) {
    dma_sync_single_for_cpu(dev, addr + offset, size, dir);
}
static inline void dma_sync_single_range_for_device(struct device *dev, dma_addr_t addr, unsigned long offset, size_t size, enum dma_data_direction dir) {
    dma_sync_single_for_device(dev, addr + offset, size, dir);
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

#define DEFINE_DMA_UNMAP_ADDR(ADDR_NAME) dma_addr_t ADDR_NAME
#define DEFINE_DMA_UNMAP_LEN(LEN_NAME)   __u32 LEN_NAME
#define dma_unmap_addr(PTR, ADDR_NAME)   ((PTR)->ADDR_NAME)
#define dma_unmap_addr_set(PTR, ADDR_NAME, VAL) (((PTR)->ADDR_NAME) = (VAL))
#define dma_unmap_len(PTR, LEN_NAME)     ((PTR)->LEN_NAME)
#define dma_unmap_len_set(PTR, LEN_NAME, VAL) (((PTR)->LEN_NAME) = (VAL))

/* u64_stats_sync (single-core cooperative) */
struct u64_stats_sync { unsigned int seq; };
typedef struct { u64 v; } u64_stats_t;
static inline void u64_stats_init(struct u64_stats_sync *syncp) { if (syncp) syncp->seq = 0; }
static inline void u64_stats_update_begin(struct u64_stats_sync *syncp) { (void)syncp; }
static inline void u64_stats_update_end(struct u64_stats_sync *syncp) { (void)syncp; }
static inline unsigned long u64_stats_update_begin_irqsave(struct u64_stats_sync *syncp) { (void)syncp; return 0; }
static inline void u64_stats_update_end_irqrestore(struct u64_stats_sync *syncp, unsigned long flags) { (void)syncp; (void)flags; }
static inline unsigned int u64_stats_fetch_begin(const struct u64_stats_sync *syncp) { (void)syncp; return 0; }
static inline bool u64_stats_fetch_retry(const struct u64_stats_sync *syncp, unsigned int start) { (void)syncp; (void)start; return false; }
static inline u64 u64_stats_read(const u64_stats_t *p) { return p->v; }
static inline void u64_stats_set(u64_stats_t *p, u64 val) { p->v = val; }
static inline void u64_stats_add(u64_stats_t *p, unsigned long val) { p->v += val; }
static inline void u64_stats_inc(u64_stats_t *p) { p->v++; }

/* PTP / timecounter / I2C minimal structs */
static inline struct timespec64 ns_to_timespec64(s64 nsec) {
    struct timespec64 ts;
    ts.tv_sec = nsec / NSEC_PER_SEC;
    ts.tv_nsec = (long)(nsec % NSEC_PER_SEC);
    return ts;
}
static inline struct timespec64 ktime_to_timespec64(ktime_t kt) { return ns_to_timespec64((s64)kt); }
static inline s64 timespec64_to_ns(const struct timespec64 *ts) { return ts->tv_sec * NSEC_PER_SEC + ts->tv_nsec; }
static inline struct timespec64 timespec64_add(struct timespec64 lhs, struct timespec64 rhs) {
    return ns_to_timespec64(timespec64_to_ns(&lhs) + timespec64_to_ns(&rhs));
}
static inline int timespec64_compare(const struct timespec64 *lhs, const struct timespec64 *rhs) {
    if (lhs->tv_sec < rhs->tv_sec) return -1;
    if (lhs->tv_sec > rhs->tv_sec) return 1;
    return (lhs->tv_nsec < rhs->tv_nsec) ? -1 : (lhs->tv_nsec > rhs->tv_nsec ? 1 : 0);
}
enum ptp_pin_function { PTP_PF_NONE = 0, PTP_PF_EXTTS = 1, PTP_PF_PEROUT = 2, PTP_PF_PHYSYNC = 3 };
enum ptp_clock_events { PTP_CLOCK_ALARM = 0, PTP_CLOCK_EXTTS = 1, PTP_CLOCK_PPS = 2, PTP_CLOCK_PPSUSR = 3 };
struct ptp_clock_event { int type; int index; u64 timestamp; };
struct ptp_clock;
static inline void ptp_clock_event(struct ptp_clock *ptp, struct ptp_clock_event *event) { (void)ptp; (void)event; }
static inline int  ptp_find_pin(struct ptp_clock *ptp, enum ptp_pin_function func, unsigned int chan) {
    (void)ptp; (void)func; (void)chan; return -1;
}
struct cyclecounter {
    u64 (*read)(struct cyclecounter *cc);
    u64 mask;
    u32 mult;
    u32 shift;
};
#define CYCLECOUNTER_MASK(bits) ((bits) < 64 ? ((1ULL << (bits)) - 1) : ~0ULL)
struct timecounter {
    const struct cyclecounter *cc;
    u64 cycle_last;
    u64 nsec;
    u64 mask;
    u64 frac;
};
static inline void timecounter_init(struct timecounter *tc, const struct cyclecounter *cc, u64 start_tstamp) {
    tc->cc = cc; tc->cycle_last = 0; tc->nsec = start_tstamp; tc->mask = cc ? cc->mask : ~0ULL; tc->frac = 0;
}
static inline u64 timecounter_read(struct timecounter *tc) { return tc ? tc->nsec : 0; }
static inline u64 timecounter_cyc2time(const struct timecounter *tc, u64 cycle_tstamp) {
    (void)tc; return cycle_tstamp;
}
struct ptp_system_timestamp { struct timespec64 pre_ts; struct timespec64 post_ts; };
static inline void ptp_read_system_prets(struct ptp_system_timestamp *sts) { (void)sts; }
static inline void ptp_read_system_postts(struct ptp_system_timestamp *sts) { (void)sts; }
struct ptp_clock { int dummy; };
struct ptp_pin_desc {
    char name[64];
    unsigned int index;
    unsigned int func;
    unsigned int chan;
    unsigned int rsv[5];
};
struct ptp_clock_info {
    void *owner;
    char name[32];
    s32 max_adj;
    int n_alarm;
    int n_ext_ts;
    int n_per_out;
    int n_pins;
    int pps;
    struct ptp_pin_desc *pin_config;
    int (*adjfine)(struct ptp_clock_info *ptp, long scaled_ppm);
    int (*adjtime)(struct ptp_clock_info *ptp, s64 delta);
    int (*getcrosststamp)(struct ptp_clock_info *ptp, void *cts);
    int (*gettime64)(struct ptp_clock_info *ptp, struct timespec64 *ts);
    int (*settime64)(struct ptp_clock_info *ptp, const struct timespec64 *ts);
};
enum hwtstamp_tx_types {
    HWTSTAMP_TX_OFF = 0,
    HWTSTAMP_TX_ON = 1,
    HWTSTAMP_TX_ONESTEP_SYNC = 2,
    HWTSTAMP_TX_ONESTEP_P2P = 3,
};
enum hwtstamp_rx_filters {
    HWTSTAMP_FILTER_NONE = 0,
    HWTSTAMP_FILTER_ALL,
    HWTSTAMP_FILTER_SOME,
    HWTSTAMP_FILTER_PTP_V1_L4_EVENT,
    HWTSTAMP_FILTER_PTP_V1_L4_SYNC,
    HWTSTAMP_FILTER_PTP_V1_L4_DELAY_REQ,
    HWTSTAMP_FILTER_PTP_V2_L4_EVENT,
    HWTSTAMP_FILTER_PTP_V2_L4_SYNC,
    HWTSTAMP_FILTER_PTP_V2_L4_DELAY_REQ,
    HWTSTAMP_FILTER_PTP_V2_L2_EVENT,
    HWTSTAMP_FILTER_PTP_V2_L2_SYNC,
    HWTSTAMP_FILTER_PTP_V2_L2_DELAY_REQ,
    HWTSTAMP_FILTER_PTP_V2_EVENT,
    HWTSTAMP_FILTER_PTP_V2_SYNC,
    HWTSTAMP_FILTER_PTP_V2_DELAY_REQ,
    HWTSTAMP_FILTER_NTP_ALL,
};
#define PTP_EV_PORT 319
#define ETH_P_1588  0x88F7
struct skb_shared_hwtstamps {
    ktime_t hwtstamp;
    void *netdev_data;
};
#define SKBTX_HW_TSTAMP        (1 << 0)
#define SKBTX_IN_PROGRESS      (1 << 2)
#define SKBTX_HW_TSTAMP_NETDEV (1 << 7)
#define SOF_TIMESTAMPING_BIND_PHC (1 << 15)
#define NL_SET_ERR_MSG(extack, msg) do { (void)(extack); (void)(msg); } while (0)
#define NL_SET_ERR_MSG_MOD(extack, msg) do { (void)(extack); (void)(msg); } while (0)
#define NL_SET_ERR_MSG_FMT_MOD(extack, fmt, ...) do { (void)(extack); (void)(fmt); } while (0)
struct kernel_hwtstamp_config {
    int flags;
    int tx_type;
    int rx_filter;
};
struct hwtstamp_config {
    int flags;
    int tx_type;
    int rx_filter;
};
struct msix_entry {
    u32 vector;
    u16 entry;
};
struct i2c_algo_bit_data {
    void *data;
    void (*setsda)(void *data, int state);
    void (*setscl)(void *data, int state);
    int  (*getsda)(void *data);
    int  (*getscl)(void *data);
    int  udelay;
    int  timeout;
};
struct i2c_adapter {
    void *owner;
    unsigned int class;
    const void *algo;
    void *algo_data;
    struct device dev;
    char name[48];
};
struct i2c_client { struct device dev; };
static inline int i2c_bit_add_bus(struct i2c_adapter *adap) { (void)adap; return 0; }
static inline void i2c_del_adapter(struct i2c_adapter *adap) { (void)adap; }
static inline s32 i2c_smbus_read_byte_data(const struct i2c_client *client, u8 command) { (void)client; (void)command; return -EOPNOTSUPP; }
static inline s32 i2c_smbus_write_byte_data(const struct i2c_client *client, u8 command, u8 value) { (void)client; (void)command; (void)value; return -EOPNOTSUPP; }

/* XDP / BPF / XSK / TC / Flow Dissector minimal stubs */
struct bpf_prog_aux { bool xdp_has_frags; };
struct bpf_prog { struct bpf_prog_aux *aux; int dummy; };
struct xsk_buff_pool { struct xdp_desc *tx_descs; int dummy; };
static inline struct bpf_prog *bpf_prog_add(struct bpf_prog *prog, int i) { (void)i; return prog; }
static inline void bpf_prog_sub(struct bpf_prog *prog, int i) { (void)prog; (void)i; }
struct xdp_rxq_info {
    struct net_device *dev;
    u32 queue_index;
    u32 reg_state;
    u32 frag_size;
};
struct xdp_buff {
    void *data;
    void *data_end;
    void *data_meta;
    void *data_hard_start;
    struct xdp_rxq_info *rxq;
    u32 frame_sz;
    u32 flags;
};
struct xdp_frame {
    void *data;
    u16 len;
    u16 headroom;
    u32 metasize:8;
    u32 frame_sz:24;
    u32 flags;
};
struct xdp_frame_bulk {
    int count;
    void *xa;
    struct xdp_frame *q[16];
};
struct netlink_ext_ack;
struct netdev_bpf {
    int command;
    struct bpf_prog *prog;
    u32 queue_id;
    struct netlink_ext_ack *extack;
    struct {
        struct xsk_buff_pool *pool;
        u16 queue_id;
    } xsk;
};
#define XDP_XMIT_FLAGS_MASK 0x01
static inline void xdp_init_buff(struct xdp_buff *xdp, u32 frame_sz, struct xdp_rxq_info *rxq) {
    memset(xdp, 0, sizeof(*xdp)); xdp->frame_sz = frame_sz; xdp->rxq = rxq;
}
static inline void xdp_prepare_buff(struct xdp_buff *xdp, unsigned char *hard_start, int headroom, int data_len, const bool meta_valid) {
    (void)meta_valid;
    xdp->data_hard_start = hard_start;
    xdp->data = hard_start + headroom;
    xdp->data_end = xdp->data + data_len;
    xdp->data_meta = xdp->data;
}
static inline void xdp_buff_clear_frags_flag(struct xdp_buff *xdp) { (void)xdp; }
static inline void xdp_buff_set_frags_flag(struct xdp_buff *xdp) { (void)xdp; }
static inline bool xdp_buff_has_frags(const struct xdp_buff *xdp) { (void)xdp; return false; }
static inline void xdp_buff_set_frag_pfmemalloc(struct xdp_buff *xdp) { (void)xdp; }
static inline unsigned int xdp_buff_get_skb_flags(const struct xdp_buff *xdp) { (void)xdp; return 0; }
static inline u32 xsk_buff_alloc_batch(struct xsk_buff_pool *pool, struct xdp_buff **xdp, u32 max) { (void)pool; (void)xdp; (void)max; return 0; }
static inline void xsk_buff_set_size(struct xdp_buff *xdp, u32 size) { if (xdp) xdp->data_end = (u8 *)xdp->data + size; }
static inline int xsk_pool_dma_map(struct xsk_buff_pool *pool, struct device *dev, unsigned long attrs) { (void)pool; (void)dev; (void)attrs; return 0; }
static inline void xsk_pool_dma_unmap(struct xsk_buff_pool *pool, unsigned long attrs) { (void)pool; (void)attrs; }
static inline u32 xsk_pool_get_headroom(struct xsk_buff_pool *pool) { (void)pool; return 0; }
static inline u32 xsk_tx_peek_release_desc_batch(struct xsk_buff_pool *pool, u32 max) { (void)pool; (void)max; return 0; }
static inline bool xdp_frame_has_frags(const struct xdp_frame *frame) { (void)frame; return false; }
static inline unsigned int xdp_get_frame_len(const struct xdp_frame *frame) { return frame ? frame->len : 0; }
static inline struct skb_shared_info *xdp_get_shared_info_from_frame(struct xdp_frame *frame) { (void)frame; return NULL; }
static inline struct xdp_frame *xdp_convert_buff_to_frame(struct xdp_buff *xdp) { (void)xdp; return NULL; }
static inline u32 bpf_prog_run_xdp(const struct bpf_prog *prog, struct xdp_buff *xdp) { (void)prog; (void)xdp; return 2; }
static inline int xdp_do_redirect(struct net_device *dev, struct xdp_buff *xdp, struct bpf_prog *prog) { (void)dev; (void)xdp; (void)prog; return -EOPNOTSUPP; }
static inline void bpf_warn_invalid_xdp_action(struct net_device *dev, struct bpf_prog *prog, u32 act) { (void)dev; (void)prog; (void)act; }
static inline void trace_xdp_exception(const struct net_device *dev, const struct bpf_prog *prog, u32 act) { (void)dev; (void)prog; (void)act; }
static inline void xdp_features_set_redirect_target(struct net_device *dev, bool support_sg) { (void)dev; (void)support_sg; }
static inline void xdp_features_clear_redirect_target(struct net_device *dev) { (void)dev; }
static inline u32  xsk_pool_get_rx_frame_size(struct xsk_buff_pool *pool) { (void)pool; return 2048; }
static inline void xsk_pool_set_rxq_info(struct xsk_buff_pool *pool, struct xdp_rxq_info *rxq) { (void)pool; (void)rxq; }
static inline bool xsk_uses_need_wakeup(struct xsk_buff_pool *pool) { (void)pool; return false; }
static inline void xsk_set_tx_need_wakeup(struct xsk_buff_pool *pool) { (void)pool; }
static inline void xsk_tx_completed(struct xsk_buff_pool *pool, u32 nb_entries) { (void)pool; (void)nb_entries; }
struct xdp_desc { u64 addr; u32 len; u32 options; };
struct xsk_tx_metadata_compl { u64 *tx_timestamp; };
struct xsk_tx_metadata {
    u64 flags;
    union {
        struct { u16 csum_start; u16 csum_offset; u64 launch_time; } request;
        struct { u64 tx_timestamp; } completion;
    };
};
struct xsk_tx_metadata_ops {
    void (*tmo_request_timestamp)(void *priv);
    u64  (*tmo_fill_timestamp)(void *priv);
    void (*tmo_request_checksum)(u16 csum_start, u16 csum_offset, void *priv);
    void (*tmo_request_launch_time)(u64 launch_time, void *priv);
};
enum xdp_rss_hash_type {
    XDP_RSS_TYPE_NONE = 0,
    XDP_RSS_TYPE_L2,
    XDP_RSS_TYPE_L3_IPV4,
    XDP_RSS_TYPE_L3_IPV6,
    XDP_RSS_TYPE_L3_IPV6_EX,
    XDP_RSS_TYPE_L4_IPV4_TCP,
    XDP_RSS_TYPE_L4_IPV4_UDP,
    XDP_RSS_TYPE_L4_IPV6_TCP,
    XDP_RSS_TYPE_L4_IPV6_UDP,
    XDP_RSS_TYPE_L4_IPV6_TCP_EX,
    XDP_RSS_TYPE_L4_IPV6_UDP_EX,
};
struct xdp_md { u32 data; u32 data_end; };
struct xdp_metadata_ops {
    int (*xmo_rx_timestamp)(const struct xdp_md *ctx, u64 *timestamp);
    int (*xmo_rx_hash)(const struct xdp_md *ctx, u32 *hash, enum xdp_rss_hash_type *rss_type);
};
#define XSK_CHECK_PRIV_TYPE(t) do {} while (0)
static inline struct xdp_buff *xsk_buff_alloc(struct xsk_buff_pool *pool) { (void)pool; return NULL; }
static inline void xsk_buff_free(struct xdp_buff *xdp) { (void)xdp; }
static inline dma_addr_t xsk_buff_xdp_get_dma(struct xdp_buff *xdp) { (void)xdp; return 0; }
static inline void xsk_buff_dma_sync_for_cpu(struct xdp_buff *xdp) { (void)xdp; }
static inline dma_addr_t xsk_buff_raw_get_dma(struct xsk_buff_pool *pool, u64 addr) { (void)pool; (void)addr; return 0; }
static inline void xsk_buff_raw_dma_sync_for_device(struct xsk_buff_pool *pool, dma_addr_t dma, size_t size) { (void)pool; (void)dma; (void)size; }
static inline struct xsk_tx_metadata *xsk_buff_get_metadata(struct xsk_buff_pool *pool, u64 addr) { (void)pool; (void)addr; return NULL; }
static inline void xsk_tx_metadata_request(const struct xsk_tx_metadata *meta, const struct xsk_tx_metadata_ops *ops, void *priv) { (void)meta; (void)ops; (void)priv; }
static inline void xsk_tx_metadata_to_compl(struct xsk_tx_metadata *meta, struct xsk_tx_metadata_compl *compl) { (void)meta; (void)compl; }
static inline bool xsk_tx_peek_desc(struct xsk_buff_pool *pool, struct xdp_desc *desc) { (void)pool; (void)desc; return false; }
static inline void xsk_tx_release(struct xsk_buff_pool *pool) { (void)pool; }
static inline void xsk_set_rx_need_wakeup(struct xsk_buff_pool *pool) { (void)pool; }
static inline void xsk_clear_rx_need_wakeup(struct xsk_buff_pool *pool) { (void)pool; }
static inline struct xsk_buff_pool *xsk_get_pool_from_qid(struct net_device *dev, u16 qid) { (void)dev; (void)qid; return NULL; }

struct tc_mqprio_caps { bool validate_queue_counts; };
struct tc_mqprio_qopt { u8 num_tc; u8 prio_tc_map[16]; u8 hw; u16 count[16]; u16 offset[16]; };
struct tc_mqprio_qopt_offload {
    struct tc_mqprio_qopt qopt;
    u16 mode;
    u16 shaper;
    u32 flags;
    u32 preemptible_tcs;
    u64 min_rate[16];
    u64 max_rate[16];
    struct netlink_ext_ack *extack;
};
#define TC_MQPRIO_HW_OFFLOAD_TCS 1
enum tc_taprio_qopt_cmd { TAPRIO_CMD_REPLACE = 0, TAPRIO_CMD_DESTROY, TAPRIO_CMD_STATS, TAPRIO_CMD_QUEUE_STATS };
#define TC_TAPRIO_CMD_SET_GATES 0
struct tc_taprio_sched_entry { u8 command; u32 gate_mask; u32 interval; };
struct tc_taprio_qopt_stats { u64 window_drops; u64 tx_overruns; };
struct tc_taprio_qopt_queue_stats { int queue; struct tc_taprio_qopt_stats stats; };
struct tc_taprio_qopt_offload {
    enum tc_taprio_qopt_cmd cmd;
    struct tc_mqprio_qopt_offload mqprio;
    struct netlink_ext_ack *extack;
    ktime_t base_time;
    u64 cycle_time;
    u64 cycle_time_extension;
    u32 max_sdu[16];
    size_t num_entries;
    union {
        struct tc_taprio_qopt_stats stats;
        struct tc_taprio_qopt_queue_stats queue_stats;
    };
    struct tc_taprio_sched_entry entries[];
};

struct ethtool_mmsv { struct net_device *dev; bool pmac_enabled; };
enum ethtool_mmsv_event {
    ETHTOOL_MMSV_LD_SENT_VERIFY_MPACKET = 0,
    ETHTOOL_MMSV_LP_SENT_VERIFY_MPACKET,
    ETHTOOL_MMSV_LP_SENT_RESPONSE_MPACKET,
};
static inline void ethtool_mmsv_event_handle(struct ethtool_mmsv *mmsv, enum ethtool_mmsv_event event) { (void)mmsv; (void)event; }
static inline void ethtool_mmsv_link_state_handle(struct ethtool_mmsv *mmsv, bool up) { (void)mmsv; (void)up; }
static inline void ethtool_mmsv_stop(struct ethtool_mmsv *mmsv) { (void)mmsv; }

enum tc_setup_type {
    TC_QUERY_CAPS = 0,
    TC_SETUP_QDISC_MQPRIO,
    TC_SETUP_CLSU32,
    TC_SETUP_CLSFLOWER,
    TC_SETUP_CLSMATCHALL,
    TC_SETUP_CLSBPF,
    TC_SETUP_BLOCK,
    TC_SETUP_QDISC_CBS,
    TC_SETUP_QDISC_RED,
    TC_SETUP_QDISC_PRIO,
    TC_SETUP_QDISC_MQ,
    TC_SETUP_QDISC_ETF,
    TC_SETUP_QDISC_TAPRIO,
    TC_SETUP_QDISC_ETS,
    TC_SETUP_QDISC_GRED,
    TC_SETUP_QDISC_TBF,
    TC_SETUP_QDISC_FIFO,
    TC_SETUP_QDISC_HTB,
};
enum flow_cls_command { FLOW_CLS_REPLACE = 0, FLOW_CLS_DESTROY, FLOW_CLS_STATS };
enum flow_dissector_key_id {
    FLOW_DISSECTOR_KEY_CONTROL = 0,
    FLOW_DISSECTOR_KEY_BASIC,
    FLOW_DISSECTOR_KEY_ETH_ADDRS,
    FLOW_DISSECTOR_KEY_VLAN,
    FLOW_DISSECTOR_KEY_IPV4_ADDRS,
    FLOW_DISSECTOR_KEY_IPV6_ADDRS,
    FLOW_DISSECTOR_KEY_PORTS,
};
struct flow_dissector { u64 used_keys; };
struct flow_match { struct flow_dissector *dissector; void *mask; void *key; };
struct flow_rule { struct flow_match match; };
struct flow_cls_common_offload { u32 chain_index; u16 protocol; u32 prio; struct netlink_ext_ack *extack; };
struct flow_cls_offload {
    struct flow_cls_common_offload common;
    enum flow_cls_command command;
    unsigned long cookie;
    struct flow_rule *rule;
    u32 classid;
};
struct flow_dissector_key_eth_addrs { u8 dst[6]; u8 src[6]; };
struct flow_match_eth_addrs { struct flow_dissector_key_eth_addrs *key, *mask; };
struct flow_dissector_key_basic { __be16 n_proto; u8 ip_proto; u8 padding; };
struct flow_match_basic { struct flow_dissector_key_basic *key, *mask; };
struct flow_dissector_key_vlan { u16 vlan_id:12, vlan_dei:1, vlan_priority:3; __be16 vlan_tpid; };
struct flow_match_vlan { struct flow_dissector_key_vlan *key, *mask; };
static inline struct flow_rule *flow_cls_offload_flow_rule(struct flow_cls_offload *f) { return f->rule; }
static inline bool flow_rule_match_key(const struct flow_rule *rule, enum flow_dissector_key_id key) { (void)rule; (void)key; return false; }
static inline bool flow_rule_match_has_control_flags(struct flow_rule *rule, struct netlink_ext_ack *extack) { (void)rule; (void)extack; return false; }
static inline void flow_rule_match_eth_addrs(const struct flow_rule *rule, struct flow_match_eth_addrs *out) { (void)rule; memset(out, 0, sizeof(*out)); }
static inline void flow_rule_match_basic(const struct flow_rule *rule, struct flow_match_basic *out) { (void)rule; memset(out, 0, sizeof(*out)); }
static inline void flow_rule_match_vlan(const struct flow_rule *rule, struct flow_match_vlan *out) { (void)rule; memset(out, 0, sizeof(*out)); }
static inline bool tc_cls_can_offload_and_chain0(const struct net_device *dev, struct flow_cls_common_offload *common) { (void)dev; (void)common; return false; }
static inline int  tc_classid_to_hwtc(struct net_device *dev, u32 classid) { (void)dev; (void)classid; return -EINVAL; }
typedef int flow_setup_cb_t(enum tc_setup_type type, void *type_data, void *cb_priv);
static inline int  flow_block_cb_setup_simple(void *f, struct list_head *driver_list, flow_setup_cb_t *cb, void *cb_ident, void *cb_priv, bool ingress_only) {
    (void)f; (void)driver_list; (void)cb; (void)cb_ident; (void)cb_priv; (void)ingress_only; return -EOPNOTSUPP;
}
struct tc_cbs_qopt_offload { bool enable; s32 queue; s32 hicredit; s32 locredit; s32 idleslope; s32 sendslope; };
struct tc_etf_qopt_offload { bool enable; s32 queue; };
struct tc_query_caps_base { enum tc_setup_type type; void *caps; };
struct tc_taprio_caps { bool supports_queue_max_sdu; bool gate_mask_per_txq; bool broken_mqprio; };
struct ifla_vf_info { u32 vf; u8 mac[32]; u32 vlan; u32 qos; u32 spoofchk; u32 linkstate; u32 min_tx_rate; u32 max_tx_rate; u32 trusted; __be16 vlan_proto; };
struct ndmsg;
struct nlattr;
struct sctphdr { __be16 source; __be16 dest; __be32 vtag; __le32 checksum; } __packed;
static inline void xdp_frame_bulk_init(struct xdp_frame_bulk *bq) { if (bq) bq->count = 0; }
static inline void xdp_return_frame_bulk(struct xdp_frame *xdpf, struct xdp_frame_bulk *bq) { (void)xdpf; (void)bq; }
static inline void xdp_flush_frame_bulk(struct xdp_frame_bulk *bq) { (void)bq; }
static inline void xdp_return_frame(struct xdp_frame *xdpf) { (void)xdpf; }
static inline void xdp_return_frame_rx_napi(struct xdp_frame *xdpf) { (void)xdpf; }
static inline void xdp_do_flush(void) {}
static inline bool xdp_rxq_info_is_reg(struct xdp_rxq_info *xdp_rxq) { (void)xdp_rxq; return false; }
static inline int  xdp_rxq_info_reg(struct xdp_rxq_info *xdp_rxq, struct net_device *dev, u32 qidx, unsigned int napi_id) {
    (void)xdp_rxq; (void)dev; (void)qidx; (void)napi_id; return 0;
}
static inline void xdp_rxq_info_unreg(struct xdp_rxq_info *xdp_rxq) { (void)xdp_rxq; }
static inline int  xdp_rxq_info_reg_mem_model(struct xdp_rxq_info *xdp_rxq, int type, void *allocator) {
    (void)xdp_rxq; (void)type; (void)allocator; return 0;
}
static inline void xdp_rxq_info_unreg_mem_model(struct xdp_rxq_info *xdp_rxq) { (void)xdp_rxq; }
static inline void xdp_rxq_info_attach_page_pool(struct xdp_rxq_info *xdp_rxq, struct page_pool *pool) {
    (void)xdp_rxq; (void)pool;
}
static inline void xdp_rxq_info_detach_mem_model(struct xdp_rxq_info *xdp_rxq) { (void)xdp_rxq; }
static inline void bpf_prog_put(struct bpf_prog *prog) { (void)prog; }
#define MEM_TYPE_PAGE_SHARED 0
#define MEM_TYPE_PAGE_ORDER0 1
#define MEM_TYPE_PAGE_POOL   2
#define MEM_TYPE_XSK_BUFF_POOL 3
#define XDP_PACKET_HEADROOM  256
#define XDP_PASS 2
#define XDP_DROP 1
#define XDP_TX   3
#define XDP_REDIRECT 4
#define XDP_ABORTED 0
#define XDP_XMIT_FLUSH 0x01
#define XDP_SETUP_PROG 0
#define XDP_SETUP_XSK_POOL 2
#define NETDEV_XDP_ACT_BASIC BIT(0)
#define NETDEV_XDP_ACT_REDIRECT BIT(1)
#define NETDEV_XDP_ACT_NDO_XMIT BIT(2)
#define NETDEV_XDP_ACT_XSK_ZEROCOPY BIT(3)
#define NETDEV_XDP_ACT_RX_SG BIT(5)
#define NETDEV_XDP_ACT_NDO_XMIT_SG BIT(6)

/* PCI constants & structures */
#define PCI_STD_NUM_BARS        6
#define DEVICE_COUNT_RESOURCE   11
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
#define PCI_VENDOR_ID_AMD       0x1022
#define PCI_VENDOR_ID_TRIDENT   0x1023
#define PCI_VENDOR_ID_TTTECH    0x0357
#define PCI_VENDOR_ID_DLINK     0x1186
#define PCI_VENDOR_ID_AT        0x1259
#define PCI_VENDOR_ID_LINKSYS   0x1737
#define PCI_VENDOR_ID_NVIDIA    0x10de
#define PCI_VENDOR_ID_MARVELL   0x11ab
#define PCI_VENDOR_ID_SYSKONNECT 0x1148
#define PCI_VENDOR_ID_ATTANSIC  0x1969
#define PCI_VENDOR_ID_REDHAT_QUMRANET 0x1af4
#define PCI_VENDOR_ID_VIA       0x1106
#define PCI_VENDOR_ID_COMPEX    0x11f6
#define PCI_VENDOR_ID_KTI       0x8e2e
#define PCI_VENDOR_ID_NETVIN    0x4a14
#define PCI_VENDOR_ID_WINBOND2  0x1050
#define PCI_VENDOR_ID_SURECOM   0x10bd
#define PCI_VENDOR_ID_HOLTEK    0x12c3
#define PCI_VENDOR_ID_PROLAN    0x12c3
#define PCI_VENDOR_ID_DELL      0x1028
#define PCI_VENDOR_ID_HP        0x103c
#define PCI_VENDOR_ID_GIGABYTE  0x1458
#define PCI_VENDOR_ID_NCUBE     0x10ff
#define PCI_VENDOR_ID_USR       0x16ec
#define PCI_VENDOR_ID_ADAPTEC2  0x9005
#define PCI_VENDOR_ID_LINKSYS_EG1032 0x1737
#define PCIBIOS_SUCCESSFUL      0
#define PCI_SLOT(devfn)         (((devfn) >> 3) & 0x1f)
#define PCI_FUNC(devfn)         ((devfn) & 0x07)

#define PCI_DEVICE_ID_AMD_LANCE      0x2000
#define PCI_DEVICE_ID_AMD_LANCE_HOME 0x2001
#define PCI_DEVICE_ID_REALTEK_8139   0x8139
#define PCI_DEVICE_ID_REALTEK_8129   0x8129
#define PCI_DEVICE_ID_REALTEK_8169   0x8169
#define PCI_DEVICE_ID_VMWARE_VMXNET3 0x07b0
#define PCI_DEVICE_ID_TTTECH_MC322   0x000a
#define PCI_SUBDEVICE_ID_AT_2700FX   0x2701
#define PCI_SUBDEVICE_ID_AT_2701FX   0x2703

#define PCI_CLASS_NETWORK_ETHERNET 0x0200
#define PCI_CLASS_NETWORK_OTHER    0x0280
#define PCI_BASE_CLASS_NETWORK     0x02

#define PCI_DEVICE_SUB(vend, dev, subvend, subdev) \
    .vendor = (vend), .device = (dev), \
    .subvendor = (subvend), .subdevice = (subdev)
#define PCI_VDEVICE(vend, dev) \
    .vendor = PCI_VENDOR_ID_##vend, .device = (dev), \
    .subvendor = PCI_ANY_ID, .subdevice = PCI_ANY_ID

#define PCI_COMMAND             0x04
#define PCI_COMMAND_IO          0x0001
#define PCI_COMMAND_MEMORY      0x0002
#define PCI_COMMAND_MASTER      0x0004
#define PCI_COMMAND_INVALIDATE  0x0010
#define PCI_COMMAND_SERR        0x0100
#define PCI_COMMAND_INTX_DISABLE 0x0400
#define PCI_STATUS              0x06
#define PCI_STATUS_ERROR_BITS   0xf900
#define PCI_CLASS_REVISION      0x08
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
#define PCI_CAP_ID_VNDR         0x09
#define PCI_CAP_ID_EXP          0x10
#define PCI_X_CMD               2
#define PCI_X_CMD_MAX_READ      0x000c
#define PCI_X_CMD_MAX_SPLIT     0x0070
#define PCI_X_CMD_DPERR_E       0x0001
#define PCI_EXP_DEVCTL          8
#define PCI_EXP_DEVCTL_CERE     0x0001
#define PCI_EXP_DEVCTL_NFERE    0x0002
#define PCI_EXP_DEVCTL_FERE     0x0004
#define PCI_EXP_DEVCTL_URRE     0x0008
#define PCI_EXP_DEVCTL_READRQ   0x7000
#define PCI_EXP_DEVCTL_NOSNOOP_EN 0x0800
#define PCI_EXP_DEVSTA          10
#define PCI_EXP_DEVSTA_CED      0x0001
#define PCI_EXP_DEVSTA_NFED     0x0002
#define PCI_EXP_DEVSTA_FED      0x0004
#define PCI_EXP_DEVSTA_URD      0x0008
#define PCI_EXT_CAP_ID_ERR      0x01
#define PCI_EXT_CAP_ID_SRIOV    0x10
#define PCI_ERR_UNCOR_STATUS    4
#define PCI_ERR_UNCOR_SEVER     12
#define PCI_ERR_UNC_DLP         0x00000010
#define PCI_ERR_UNC_FCP         0x00002000
#define PCI_MSIX_ENTRY_SIZE     16
#define PCI_MSIX_ENTRY_VECTOR_CTRL 12
#define PCI_MSIX_ENTRY_CTRL_MASKBIT 1
#define PCI_DEV_FLAGS_MSI_INTX_DISABLE_BUG (1 << 0)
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
#define PCI_LTR_VALUE_MASK      0x000003ff
#define PCI_LTR_SCALE_SHIFT     10
#define PCI_LTR_SCALE_MASK      0x00001c00

#define PM_QOS_DEFAULT_VALUE (-1)
#define PM_QOS_CPU_LATENCY_DEFAULT_VALUE (2000 * USEC_PER_SEC)
static inline void cpu_latency_qos_update_request(struct pm_qos_request *req, s32 new_value) { (void)req; (void)new_value; }

#define IORESOURCE_IO           0x00000100
#define IORESOURCE_MEM          0x00000200
#define IORESOURCE_MEM_64       0x00100000

#define PCI_D0                  0
#define PCI_D3hot               3
#define PCI_D3cold              4
#define PCI_UNKNOWN             5
#define PCI_ERS_RESULT_CAN_RECOVER 1
#define PCI_ERS_RESULT_NEED_RESET  2
#define PCI_ERS_RESULT_RECOVERED   3
#define PCI_ERS_RESULT_DISCONNECT  4
#define pci_channel_io_normal       0
#define pci_channel_io_frozen       1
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
    u8            pm_cap;
    unsigned int  d3hot_delay;
    bool          is_pcie;
    bool          pme_poll;
    bool          msi_enabled;
    bool          msix_enabled;
    bool          is_virtfn;
    bool          multifunction;
    int           cfg_size;
    struct pci_resource resource[6];
};

struct pci_error_handlers {
    pci_ers_result_t (*error_detected)(struct pci_dev *dev, pci_channel_state_t error);
    pci_ers_result_t (*mmio_enabled)(struct pci_dev *dev);
    pci_ers_result_t (*slot_reset)(struct pci_dev *dev);
    void (*reset_prepare)(struct pci_dev *dev);
    void (*reset_done)(struct pci_dev *dev);
    void (*resume)(struct pci_dev *dev);
};

struct dev_pm_ops {
    int (*prepare)(struct device *dev);
    void (*complete)(struct device *dev);
    int (*suspend)(struct device *dev);
    int (*resume)(struct device *dev);
    int (*freeze)(struct device *dev);
    int (*thaw)(struct device *dev);
    int (*poweroff)(struct device *dev);
    int (*restore)(struct device *dev);
    int (*runtime_suspend)(struct device *dev);
    int (*runtime_resume)(struct device *dev);
    int (*runtime_idle)(struct device *dev);
};
#define DEFINE_SIMPLE_DEV_PM_OPS(name, suspend_fn, resume_fn) \
    const struct dev_pm_ops name __maybe_unused = { 0 }
#define SIMPLE_DEV_PM_OPS(name, suspend_fn, resume_fn) \
    const struct dev_pm_ops name __maybe_unused = { 0 }
#define pm_sleep_ptr(ptr) NULL
static inline bool dev_is_pci(const struct device *dev) { (void)dev; return true; }
static inline pci_power_t pci_choose_state(struct pci_dev *dev, pm_message_t state) {
    (void)dev; (void)state; return PCI_D3hot;
}
#define _DEFINE_DEV_PM_OPS(name, s, r, rs, rr, ri) \
    const struct dev_pm_ops name __maybe_unused = { .suspend = (s), .resume = (r) }
#define DEFINE_RUNTIME_DEV_PM_OPS(name, s, r, i) \
    const struct dev_pm_ops name __maybe_unused = { .runtime_suspend = (s), .runtime_resume = (r), .runtime_idle = (i) }
#define RUNTIME_PM_OPS(s, r, i) .runtime_suspend = (s), .runtime_resume = (r), .runtime_idle = (i),
#define SET_RUNTIME_PM_OPS(s, r, i) .runtime_suspend = (s), .runtime_resume = (r), .runtime_idle = (i),
#define SET_SYSTEM_SLEEP_PM_OPS(s, r) .suspend = (s), .resume = (r),
#define SYSTEM_SLEEP_PM_OPS(s, r) .suspend = (s), .resume = (r),
#define NOIRQ_SYSTEM_SLEEP_PM_OPS(s, r) .suspend = (s), .resume = (r),
#define pm_ptr(ptr) NULL
#define DPM_FLAG_SMART_PREPARE BIT(1)
#define DPM_FLAG_NO_DIRECT_COMPLETE BIT(0)
static inline void dev_pm_set_driver_flags(struct device *dev, u32 flags) { (void)dev; (void)flags; }
struct device_driver {
    const char *name;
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
    int  (*sriov_configure)(struct pci_dev *dev, int num_vfs);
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
static inline int pci_request_selected_regions_exclusive(struct pci_dev *dev, int bars, const char *res_name) {
    return pci_request_selected_regions(dev, bars, res_name);
}
void pci_release_selected_regions(struct pci_dev *dev, int bars);
int  pci_request_regions(struct pci_dev *dev, const char *res_name);
void pci_release_regions(struct pci_dev *dev);
static inline int  pci_request_region(struct pci_dev *pdev, int bar, const char *res_name) {
    (void)pdev; (void)bar; (void)res_name; return 0;
}
static inline void pci_release_region(struct pci_dev *pdev, int bar) { (void)pdev; (void)bar; }
static inline int pci_request_mem_regions(struct pci_dev *pdev, const char *name) { return pci_request_regions(pdev, name); }
static inline void pci_release_mem_regions(struct pci_dev *pdev) { pci_release_regions(pdev); }
void __iomem *pci_ioremap_bar(struct pci_dev *pdev, int bar);
void __iomem *pci_iomap(struct pci_dev *pdev, int bar, unsigned long maxlen);
void pci_iounmap(struct pci_dev *pdev, void __iomem *addr);
static inline void __iomem *pci_iomap_range(struct pci_dev *pdev, int bar, unsigned long offset, unsigned long maxlen) {
    void __iomem *base = pci_iomap(pdev, bar, maxlen);
    return base ? (void __iomem *)((u8 __iomem *)base + offset) : NULL;
}
int  pci_read_config_byte(const struct pci_dev *dev, int where, u8 *val);
int  pci_read_config_word(const struct pci_dev *dev, int where, u16 *val);
int  pci_read_config_dword(const struct pci_dev *dev, int where, u32 *val);
int  pci_write_config_byte(const struct pci_dev *dev, int where, u8 val);
int  pci_write_config_word(const struct pci_dev *dev, int where, u16 val);
int  pci_write_config_dword(const struct pci_dev *dev, int where, u32 val);
int  pci_find_capability(struct pci_dev *dev, int cap);
int  pci_find_next_capability(struct pci_dev *dev, u8 pos, int cap);
static inline bool pci_is_enabled(struct pci_dev *pdev) { (void)pdev; return true; }
static inline int  pci_enable_sriov(struct pci_dev *dev, int nr_virtfn) { (void)dev; (void)nr_virtfn; return -EOPNOTSUPP; }
static inline void pci_disable_sriov(struct pci_dev *dev) { (void)dev; }
static inline int  pci_vfs_assigned(struct pci_dev *dev) { (void)dev; return 0; }
static inline int  pci_iov_vf_id(struct pci_dev *dev) { (void)dev; return -EINVAL; }
static inline void *pci_iov_get_pf_drvdata(struct pci_dev *dev, struct pci_driver *driver) { (void)dev; (void)driver; return ERR_PTR(-ENODEV); }
static inline const struct cpumask *pci_irq_get_affinity(struct pci_dev *pdev, int vec) { (void)pdev; (void)vec; return cpumask_of(0); }
static inline int  pci_alloc_irq_vectors_affinity(struct pci_dev *dev, unsigned int min_v, unsigned int max_v, unsigned int flags, struct irq_affinity *affd) {
    (void)affd;
    (void)dev; (void)min_v; (void)max_v;
    return (flags & (1 << 0)) ? 1 : -ENOSPC;
}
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
static inline struct pci_dev *pci_upstream_bridge(struct pci_dev *dev) { (void)dev; return NULL; }
static inline int pci_find_ext_capability(struct pci_dev *dev, int cap) { (void)dev; (void)cap; return 0; }
static inline int pci_assign_resource(struct pci_dev *dev, int i) { (void)dev; (void)i; return 0; }
static inline int pcim_request_all_regions(struct pci_dev *pdev, const char *name) { (void)pdev; (void)name; return 0; }
static inline void __iomem *pcim_iomap(struct pci_dev *pdev, int bar, unsigned long maxlen) {
    return pci_iomap(pdev, bar, maxlen);
}
static inline struct pci_dev *pcie_find_root_port(struct pci_dev *dev) { (void)dev; return NULL; }
static inline bool pci_pme_capable(struct pci_dev *dev, pci_power_t state) { (void)dev; (void)state; return false; }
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
static inline int pcie_set_readrq(struct pci_dev *dev, int rq) { (void)dev; (void)rq; return 0; }
static inline int pcie_get_readrq(struct pci_dev *dev) { (void)dev; return 512; }
static inline ssize_t pci_read_vpd_any(struct pci_dev *dev, unsigned int pos, unsigned int count, void *buf) {
    (void)dev; (void)pos; (void)count; (void)buf; return -ENODEV;
}
static inline ssize_t pci_write_vpd_any(struct pci_dev *dev, unsigned int pos, unsigned int count, const void *buf) {
    (void)dev; (void)pos; (void)count; (void)buf; return -ENODEV;
}
static inline int pci_reset_bus(struct pci_dev *dev) { (void)dev; return 0; }
static inline u16 pci_status_get_and_clear_errors(struct pci_dev *pdev) { (void)pdev; return 0; }
static inline int pci_domain_nr(struct pci_bus *bus) { (void)bus; return 0; }
static inline u16 pci_dev_id(struct pci_dev *dev) { return (u16)(((u16)(dev->bus ? dev->bus->number : 0) << 8) | (dev->devfn & 0xff)); }
static inline int pcim_set_mwi(struct pci_dev *pdev) { return pci_set_mwi(pdev); }
static inline void __iomem *pcim_iomap_region(struct pci_dev *pdev, int bar, const char *name) {
    (void)name;
    void __iomem *p = pci_iomap(pdev, bar, 0);
    return p ? p : ERR_PTR(-ENOMEM);
}
static inline bool pci_dev_msi_enabled(struct pci_dev *pci_dev) { (void)pci_dev; return false; }
#define PCIE_LINK_STATE_L0S   BIT(0)
#define PCIE_LINK_STATE_L1    BIT(1)
#define PCIE_LINK_STATE_CLKPM BIT(2)
#define PCIE_LINK_STATE_L1_1  BIT(3)
#define PCIE_LINK_STATE_L1_2  BIT(4)
static inline int pci_disable_link_state(struct pci_dev *pdev, int state) {
    (void)pdev; (void)state; return 0;
}
static inline int pci_disable_link_state_locked(struct pci_dev *pdev, int state) {
    (void)pdev; (void)state; return 0;
}
static inline int  pci_enable_ptm(struct pci_dev *dev, u8 *granularity) { (void)dev; if (granularity) *granularity = 0; return -EOPNOTSUPP; }
static inline void pci_disable_ptm(struct pci_dev *dev) { (void)dev; }
static inline void pcie_print_link_status(struct pci_dev *dev) { (void)dev; }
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
static inline int   pci_pcie_cap(struct pci_dev *dev) { return dev ? (int)dev->pcie_cap : 0; }
static inline int   pci_enable_msi(struct pci_dev *dev) { (void)dev; return -ENOSPC; }
static inline void  pci_disable_msi(struct pci_dev *dev) { (void)dev; }
static inline int   pci_msi_enabled(void) { return 0; }
static inline int   pci_enable_msix_range(struct pci_dev *dev, struct msix_entry *entries, int minvec, int maxvec) {
    (void)dev; (void)entries; (void)minvec; (void)maxvec; return -ENOSPC;
}
static inline int   pci_enable_msix_exact(struct pci_dev *dev, struct msix_entry *entries, int nvec) {
    (void)dev; (void)entries; (void)nvec; return -ENOSPC;
}
static inline void  pci_disable_msix(struct pci_dev *dev) { (void)dev; }
static inline int   pci_prepare_to_sleep(struct pci_dev *dev) { (void)dev; return 0; }
static inline bool  pm_suspend_via_firmware(void) { return false; }
static inline bool  pm_runtime_suspended(struct device *dev) { (void)dev; return false; }
static inline int   pm_runtime_get_sync(struct device *dev) { (void)dev; return 0; }
static inline int   pm_runtime_get_noresume(struct device *dev) { (void)dev; return 0; }
static inline int   pm_runtime_put(struct device *dev) { (void)dev; return 0; }
static inline int   pm_runtime_put_sync(struct device *dev) { (void)dev; return 0; }
static inline int   pm_runtime_put_noidle(struct device *dev) { (void)dev; return 0; }
static inline int   pm_runtime_resume(struct device *dev) { (void)dev; return 0; }
static inline int   pm_runtime_resume_and_get(struct device *dev) { (void)dev; return 0; }
static inline int   pm_runtime_idle(struct device *dev) { (void)dev; return 0; }
static inline bool  pm_runtime_active(struct device *dev) { (void)dev; return true; }
static inline int   pm_request_resume(struct device *dev) { (void)dev; return 0; }
static inline int   pm_schedule_suspend(struct device *dev, unsigned int delay) { (void)dev; (void)delay; return 0; }
static inline void  pm_runtime_allow(struct device *dev) { (void)dev; }
static inline void  pm_runtime_forbid(struct device *dev) { (void)dev; }
static inline void  pm_runtime_set_active(struct device *dev) { (void)dev; }
static inline void  pm_runtime_enable(struct device *dev) { (void)dev; }
static inline void  pm_runtime_disable(struct device *dev) { (void)dev; }
static inline void  pm_runtime_mark_last_busy(struct device *dev) { (void)dev; }
static inline void  pm_runtime_put_autosuspend(struct device *dev) { (void)dev; }
static inline void  pm_runtime_set_autosuspend_delay(struct device *dev, int delay) { (void)dev; (void)delay; }
static inline void  pm_runtime_use_autosuspend(struct device *dev) { (void)dev; }
static inline void  pm_runtime_dont_use_autosuspend(struct device *dev) { (void)dev; }
#define to_pci_dev(n) container_of(n, struct pci_dev, dev)
static inline int pci_wake_from_d3(struct pci_dev *dev, bool enable) { (void)dev; (void)enable; return 0; }
enum system_states { SYSTEM_BOOTING = 0, SYSTEM_RUNNING = 1, SYSTEM_POWER_OFF = 2 };
static const enum system_states system_state = SYSTEM_RUNNING;
static inline const char *pci_name(const struct pci_dev *pdev) { return dev_name(&pdev->dev); }
static inline int pci_dev_run_wake(struct pci_dev *dev) { (void)dev; return 0; }
static inline void device_set_wakeup_enable(struct device *dev, bool enable) { (void)dev; (void)enable; }
static inline int  device_wakeup_enable(struct device *dev) { (void)dev; return 0; }
static inline void device_init_wakeup(struct device *dev, bool val) { (void)dev; (void)val; }
static inline bool pci_device_is_present(struct pci_dev *pdev) { (void)pdev; return true; }
static inline bool device_can_wakeup(struct device *dev) { (void)dev; return false; }
static inline bool device_may_wakeup(struct device *dev) { (void)dev; return false; }

/* --------------------------------------------------------------------------
 * Interrupts (polled IRQ dispatch in UEFI)
 * -------------------------------------------------------------------------- */
#define IRQ_NONE        0
#define IRQ_HANDLED     1
#define IRQ_WAKE_THREAD 2
#define IRQF_SHARED     0x00000080
#define IRQF_ONESHOT    0x00002000
#define IRQ_NONE     0
#define IRQ_HANDLED  1
#define IRQ_RETVAL(x) ((x) ? IRQ_HANDLED : IRQ_NONE)
#define IRQF_NO_THREAD  0x00010000

typedef irqreturn_t (*irq_handler_t)(int irq, void *dev_id);

int  request_irq(unsigned int irq, irq_handler_t handler, unsigned long flags, const char *name, void *dev);
int  request_threaded_irq(unsigned int irq, irq_handler_t handler, irq_handler_t thread_fn,
                          unsigned long flags, const char *name, void *dev);
void free_irq(unsigned int irq, void *dev_id);
void synchronize_irq(unsigned int irq);
void disable_irq(unsigned int irq);
void enable_irq(unsigned int irq);
static inline void disable_irq_nosync(unsigned int irq) { disable_irq(irq); }
static inline void disable_irq_nosync_lockdep(unsigned int irq) { disable_irq(irq); }
static inline void enable_irq_lockdep(unsigned int irq) { enable_irq(irq); }
static inline void disable_irq_nosync_lockdep_irqsave(unsigned int irq, unsigned long *flags) {
    *flags = 0; disable_irq(irq);
}
static inline void enable_irq_lockdep_irqrestore(unsigned int irq, unsigned long *flags) {
    (void)flags; enable_irq(irq);
}
static inline unsigned long probe_irq_on(void) { return 0; }
static inline int probe_irq_off(unsigned long val) { (void)val; return 11; }

/* --------------------------------------------------------------------------
 * Module / param / reboot / capability stubs
 * -------------------------------------------------------------------------- */
typedef int (*dde_initcall_t)(void);
typedef void (*dde_exitcall_t)(void);

#define module_init(fn) \
    static const dde_initcall_t __dde_init_##fn \
        __attribute__((used, section("dde_initcalls"), aligned(8))) = (fn);

#define module_exit(fn) \
    static const dde_exitcall_t __dde_exit_##fn \
        __attribute__((used, section("dde_exitcalls"), aligned(8))) = (fn);

#define subsys_initcall(fn) module_init(fn)
#define core_initcall(fn)   module_init(fn)
#define late_initcall(fn)   module_init(fn)

#define __stringify_1(x...) #x
#define __stringify(x...)   __stringify_1(x)
#define __MODULE_STRING(s)  __stringify(s)
#define MODULE_AUTHOR(x)
#define MODULE_DESCRIPTION(x)
#define MODULE_LICENSE(x)
#define MODULE_INFO(tag, info)
#define MODULE_VERSION(x)
#define MODULE_DEVICE_TABLE(type, name)
#define MODULE_PARM_DESC(parm, desc)
#define module_param(name, type, perm)
#define module_param_named(name, value, type, perm)
#define module_param_array(name, type, nump, perm)
#define module_param_array_named(name, array, type, nump, perm)
#define MODULE_FIRMWARE(fw)
#define MODULE_IMPORT_NS(ns)
#define MODULE_SOFTDEP(dep)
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
#define ETH_TLEN         2
#define ETH_HLEN         14
#define ETH_ZLEN         60
#define ETH_DATA_LEN     1500
#define ETH_FRAME_LEN    1514
#define ETH_FCS_LEN      4
#define ETH_MIN_MTU      68
#define ETH_MAX_MTU      0xFFFFU
#define IP_MAX_MTU       0xFFFFU
#define UDP_MAX_SEGMENTS 64
#define NETDEV_RSS_KEY_LEN 40
#define GSO_BY_FRAGS     0xFFFF
#define IFF_LIVE_ADDR_CHANGE 0x100000
#define IFF_TX_SKB_NO_LINEAR 0x200000
#define XPS_CPUS         0
#define VLAN_HLEN        4
#define VLAN_ETH_HLEN    18
#define VLAN_ETH_FRAME_LEN 1518
#define VLAN_N_VID       4096
#define VLAN_VID_MASK    0x0fff
#define VLAN_PRIO_MASK   0xe000
#define VLAN_PRIO_SHIFT  13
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
#define IPPROTO_RAW      255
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
#define PACKET_HOST      0
#define PACKET_BROADCAST 1
#define PACKET_MULTICAST 2
#define PACKET_OTHERHOST 3
#define NET_ADDR_PERM    0
#define NET_ADDR_RANDOM  1
#define NET_ADDR_STOLEN  2
#define NET_ADDR_SET     3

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
#define NETIF_F_LRO                 BIT_ULL(15)
#define NETIF_F_TSO                 BIT_ULL(16)
#define NETIF_F_TSO_ECN             BIT_ULL(17)
#define NETIF_F_TSO6                BIT_ULL(18)
#define NETIF_F_ALL_TSO             (NETIF_F_TSO | NETIF_F_TSO_ECN | NETIF_F_TSO6)
#define NETIF_F_CSUM_MASK           (NETIF_F_IP_CSUM | NETIF_F_IPV6_CSUM | NETIF_F_HW_CSUM)
#define NETIF_F_GSO_UDP_TUNNEL      BIT_ULL(20)
#define NETIF_F_GSO_UDP_TUNNEL_CSUM BIT_ULL(21)
#define NETIF_F_GSO_GRE             BIT_ULL(22)
#define NETIF_F_GSO_GRE_CSUM        BIT_ULL(23)
#define NETIF_F_GSO_IPXIP4          BIT_ULL(24)
#define NETIF_F_RXHASH              BIT_ULL(25)
#define NETIF_F_RXFCS               BIT_ULL(26)
#define NETIF_F_RXALL               BIT_ULL(27)
#define NETIF_F_GSO_IPXIP6          BIT_ULL(28)
#define NETIF_F_GSO_PARTIAL         BIT_ULL(29)
#define NETIF_F_GSO_UDP_L4          BIT_ULL(30)
#define NETIF_F_SCTP_CRC            BIT_ULL(31)
#define NETIF_F_NTUPLE              BIT_ULL(32)
#define NETIF_F_TSO_MANGLEID        BIT_ULL(33)
#define NETIF_F_HW_TC               BIT_ULL(34)
#define NETIF_F_LOOPBACK            BIT_ULL(35)
#define AF_UNSPEC                   0
#define NAPI_POLL_WEIGHT            64
#define SKB_GSO_TCPV4               (1 << 0)
#define SKB_GSO_TCPV6               (1 << 4)
#define SKB_GSO_UDP_TUNNEL          (1 << 10)
#define SKB_GSO_UDP_TUNNEL_CSUM     (1 << 11)
#define SKB_GSO_UDP_L4              (1 << 12)
#define NETIF_F_GSO                 BIT_ULL(11)
#define NETIF_F_GRO                 BIT_ULL(14)
#define NETIF_F_GRO_HW              BIT_ULL(36)
#define NETIF_F_GSO_ROBUST          BIT_ULL(37)
#define SKB_GSO_DODGY               (1 << 1)
#define SKB_GSO_TCP_ECN             (1 << 2)
#define SKB_GSO_UDP                 (1 << 5)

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
#define netif_msg_pktdata(p) 0
#define netif_msg_hw(p)      0
#define netif_msg_wol(p)     0

#define netdev_printk(level, dev, fmt, ...) printk("NET: " fmt, ##__VA_ARGS__)
#define netdev_err(dev, fmt, ...)    printk("NET ERR: " fmt, ##__VA_ARGS__)
#define netdev_warn(dev, fmt, ...)   printk("NET WRN: " fmt, ##__VA_ARGS__)
#define netdev_warn_once(dev, fmt, ...) netdev_warn(dev, fmt, ##__VA_ARGS__)
#define netdev_err_once(dev, fmt, ...)  netdev_err(dev, fmt, ##__VA_ARGS__)
#define netdev_notice(dev, fmt, ...) printk("NET NTC: " fmt, ##__VA_ARGS__)
#define netdev_notice_once(dev, fmt, ...) netdev_notice(dev, fmt, ##__VA_ARGS__)
#define netdev_info(dev, fmt, ...)   printk("NET INF: " fmt, ##__VA_ARGS__)
#define netdev_dbg(dev, fmt, ...)    do { if (0) printk(fmt, ##__VA_ARGS__); } while (0)
#define net_err_ratelimited(fmt, ...) printk("NET ERR: " fmt, ##__VA_ARGS__)
#define net_warn_ratelimited(fmt, ...) printk("NET WRN: " fmt, ##__VA_ARGS__)
#define netdev_WARN(dev, fmt, ...)   ({ printk("NET WARN: " fmt, ##__VA_ARGS__); 1; })
#define netdev_WARN_ONCE(dev, fmt, ...) netdev_WARN(dev, fmt, ##__VA_ARGS__)
#define netif_err(p, t, d, fmt, ...)  netdev_err(d, fmt, ##__VA_ARGS__)
#define netif_warn(p, t, d, fmt, ...) netdev_warn(d, fmt, ##__VA_ARGS__)
#define netif_notice(p, t, d, fmt, ...) netdev_notice(d, fmt, ##__VA_ARGS__)
#define netif_info(p, t, d, fmt, ...) netdev_info(d, fmt, ##__VA_ARGS__)
#define netif_dbg(p, t, d, fmt, ...)  netdev_dbg(d, fmt, ##__VA_ARGS__)
#define netif_printk(priv, type, level, dev, fmt, ...) do { (void)(priv); (void)(dev); if (0) printk(fmt, ##__VA_ARGS__); } while (0)

struct ethhdr {
    unsigned char h_dest[ETH_ALEN];
    unsigned char h_source[ETH_ALEN];
    __be16        h_proto;
} __packed;

struct vlan_ethhdr {
    unsigned char h_dest[ETH_ALEN];
    unsigned char h_source[ETH_ALEN];
    __be16        h_vlan_proto;
    __be16        h_vlan_TCI;
    __be16        h_vlan_encapsulated_proto;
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
    unsigned int   xdp_frags_size;
    u8             tx_flags;
    struct skb_shared_hwtstamps hwtstamps;
    struct sk_buff *frag_list;
    skb_frag_t     frags[MAX_SKB_FRAGS];
};

struct net_device;

struct sock { u32 sk_tsflags; };
struct sk_buff {
    union {
        struct {
            struct sk_buff *next;
            struct sk_buff *prev;
        };
        struct list_head list;
    };
    struct net_device *dev;
    struct sock       *sk;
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
    u8                 csum_level;
    u8                 pkt_type;
    bool               encapsulation;
    __wsum             csum;
    u16                csum_start;
    u16                csum_offset;
    u16                network_header;
    u16                transport_header;
    u16                mac_header;
    u16                inner_mac_header;
    u16                inner_network_header;
    u16                inner_transport_header;
    u16                vlan_tci;
    __be16             vlan_proto;
    bool               vlan_present;
    bool               no_fcs;
    ktime_t            tstamp;
    atomic_t           users;
    char               cb[64] __aligned(8);
    struct skb_shared_info shinfo;
};

static inline struct sk_buff *skb_get(struct sk_buff *skb) {
    if (skb) atomic_inc(&skb->users);
    return skb;
}
static inline void *xdp_data_hard_end(const struct xdp_buff *xdp) {
    return (u8 *)xdp->data_hard_start + xdp->frame_sz - SKB_DATA_ALIGN(sizeof(struct skb_shared_info));
}
static inline struct skb_shared_info *xdp_get_shared_info_from_buff(const struct xdp_buff *xdp) {
    return (struct skb_shared_info *)xdp_data_hard_end(xdp);
}
static inline void xdp_update_skb_frags_info(struct sk_buff *skb, u8 nr_frags, unsigned int size, unsigned int truesize, unsigned int flags) {
    (void)flags; skb->shinfo.nr_frags = nr_frags; skb->data_len += size; skb->len += size; skb->truesize += truesize;
}

static inline struct skb_shared_info *skb_shinfo(const struct sk_buff *skb) {
    return (struct skb_shared_info *)&skb->shinfo;
}
static inline unsigned int skb_headlen(const struct sk_buff *skb) { return skb->len - skb->data_len; }
static inline bool skb_is_nonlinear(const struct sk_buff *skb) { return skb->data_len != 0; }
static inline bool skb_is_gso(const struct sk_buff *skb) { return skb->shinfo.gso_size != 0; }
static inline bool skb_is_gso_v6(const struct sk_buff *skb) { (void)skb; return false; }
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
static inline void skb_frag_size_set(skb_frag_t *frag, unsigned int size) { frag->size = size; }
static inline void __skb_frag_unref(skb_frag_t *frag, bool recycle) { (void)recycle; if (frag && frag->page) put_page(frag->page); }
static inline struct page *skb_frag_page(const skb_frag_t *frag) { return frag->page; }
static inline u32 skb_frag_off(const skb_frag_t *frag) { return frag->offset; }
static inline void *skb_frag_address(const skb_frag_t *frag) {
    return (u8 *)page_address(frag->page) + frag->offset;
}
static inline bool skb_has_frag_list(const struct sk_buff *skb) { return skb->shinfo.frag_list != NULL; }
static inline void skb_mark_not_on_list(struct sk_buff *skb) { skb->next = NULL; }
int skb_to_sgvec(struct sk_buff *skb, struct scatterlist *sg, int offset, int len);
static inline void ip_send_check(struct iphdr *iph) { (void)iph; }
static inline void *skb_frag_address_safe(const skb_frag_t *frag) {
    return skb_frag_address(frag);
}
static inline dma_addr_t skb_frag_dma_map(struct device *dev, const skb_frag_t *f, size_t offset, size_t size, enum dma_data_direction dir) {
    return dma_map_page(dev, f->page, f->offset + offset, size, dir);
}
static inline void skb_frag_fill_page_desc(skb_frag_t *frag, struct page *page, int off, int size) {
    frag->page = page;
    frag->offset = (u32)off;
    frag->size = (u32)size;
}
static inline void skb_fill_page_desc(struct sk_buff *skb, int i, struct page *page, int off, int size) {
    skb_frag_fill_page_desc(&skb->shinfo.frags[i], page, off, size);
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
static inline void skb_set_transport_header(struct sk_buff *skb, const int offset) {
    skb->transport_header = (u16)((skb->data - skb->head) + offset);
}
static inline void skb_set_inner_protocol(struct sk_buff *skb, __be16 proto) { (void)skb; (void)proto; }
static inline unsigned int skb_headroom(const struct sk_buff *skb) { return (unsigned int)(skb->data - skb->head); }
static inline void skb_orphan(struct sk_buff *skb) { (void)skb; }
static inline void skb_dst_drop(struct sk_buff *skb) { (void)skb; }
static inline void nf_reset_ct(struct sk_buff *skb) { (void)skb; }
static inline bool skb_partial_csum_set(struct sk_buff *skb, u16 start, u16 off) {
    skb->ip_summed = CHECKSUM_PARTIAL;
    skb->csum_start = (u16)(skb_headroom(skb) + start);
    skb->csum_offset = off;
    return true;
}
static inline bool skb_can_coalesce(struct sk_buff *skb, int i, const struct page *page, int off) {
    (void)skb; (void)i; (void)page; (void)off; return false;
}
static inline void skb_coalesce_rx_frag(struct sk_buff *skb, int i, int size, unsigned int truesize) {
    skb->shinfo.frags[i].size += (u32)size;
    skb->len += (unsigned int)size;
    skb->data_len += (unsigned int)size;
    skb->truesize += truesize;
}
static inline __be16 dev_parse_header_protocol(const struct sk_buff *skb) { return skb->protocol; }
struct flow_keys_basic {
    struct { u16 n_proto; u8 ip_proto; } basic;
    struct { u16 thoff; } control;
};
static inline bool skb_flow_dissect_flow_keys_basic(const void *net, const struct sk_buff *skb,
                                                    struct flow_keys_basic *flow, const void *data,
                                                    __be16 proto, int nhoff, int hlen, unsigned int flags) {
    (void)net; (void)skb; (void)data; (void)nhoff; (void)hlen; (void)flags;
    if (flow) { memset(flow, 0, sizeof(*flow)); flow->basic.n_proto = proto; }
    return false;
}
struct scatterlist;
int  skb_to_sgvec(struct sk_buff *skb, struct scatterlist *sg, int offset, int len);
bool skb_page_frag_refill(unsigned int sz, struct page_frag *pfrag, gfp_t gfp);
static inline void *napi_alloc_frag(unsigned int fragsz) { return kmalloc(fragsz, GFP_ATOMIC | __GFP_ZERO); }
static inline struct ethhdr *eth_hdr(const struct sk_buff *skb) { return (struct ethhdr *)skb_mac_header(skb); }
static inline void *skb_pull(struct sk_buff *skb, unsigned int len) {
    skb->len -= len;
    return skb->data += len;
}
static inline void *__skb_pull(struct sk_buff *skb, unsigned int len) { return skb_pull(skb, len); }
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
static inline unsigned char *skb_end_pointer(const struct sk_buff *skb) { return skb->end; }
static inline void skb_clear_hash(struct sk_buff *skb) { (void)skb; }
static inline void skb_copy_hash(struct sk_buff *to, const struct sk_buff *from) { (void)to; (void)from; }
static inline void __vlan_hwaccel_clear_tag(struct sk_buff *skb) { skb->vlan_present = false; skb->vlan_tci = 0; }
static inline void __vlan_hwaccel_copy_tag(struct sk_buff *dst, const struct sk_buff *src) {
    dst->vlan_present = src->vlan_present; dst->vlan_tci = src->vlan_tci; dst->vlan_proto = src->vlan_proto;
}
static inline void skb_copy_to_linear_data_offset(struct sk_buff *skb, const int offset, const void *from, const unsigned int len) {
    memcpy(skb->data + offset, from, len);
}
static inline int skb_tailroom(const struct sk_buff *skb) {
    return skb_is_nonlinear(skb) ? 0 : (int)(skb->end - skb->tail);
}
static inline struct skb_shared_hwtstamps *skb_hwtstamps(struct sk_buff *skb) {
    return &skb->shinfo.hwtstamps;
}
static inline void skb_tstamp_tx(struct sk_buff *orig_skb, struct skb_shared_hwtstamps *hwtstamps) {
    (void)orig_skb; (void)hwtstamps;
}
enum pkt_hash_types {
    PKT_HASH_TYPE_NONE = 0,
    PKT_HASH_TYPE_L2,
    PKT_HASH_TYPE_L3,
    PKT_HASH_TYPE_L4,
};
static inline void skb_set_hash(struct sk_buff *skb, u32 hash, enum pkt_hash_types type) {
    (void)skb; (void)hash; (void)type;
}
static inline void netdev_rss_key_fill(void *buffer, size_t len) {
    u8 *b = (u8 *)buffer;
    for (size_t i = 0; i < len; i++) b[i] = (u8)(0x6d ^ (i * 37));
}
static inline int skb_put_padto(struct sk_buff *skb, unsigned int len) {
    if (skb->len < len) {
        unsigned int pad = len - skb->len;
        void *p = skb_put(skb, pad);
        memset(p, 0, pad);
    }
    return 0;
}
static inline int __skb_put_padto(struct sk_buff *skb, unsigned int len, bool free_on_error) {
    (void)free_on_error; return skb_put_padto(skb, len);
}
static inline int skb_padto(struct sk_buff *skb, unsigned int len) {
    return skb_put_padto(skb, len);
}
static inline void *skb_header_pointer(const struct sk_buff *skb, int offset, int len, void *buffer) {
    (void)buffer;
    if (offset < 0 || (unsigned int)(offset + len) > skb_headlen(skb)) return NULL;
    return skb->data + offset;
}
static inline bool skb_transport_header_was_set(const struct sk_buff *skb) { return skb->transport_header != 0; }
static inline int skb_pad(struct sk_buff *skb, int pad) {
    if (pad > 0) memset(skb->tail, 0, (size_t)pad);
    return 0;
}
static inline int eth_skb_pad(struct sk_buff *skb) { return skb_put_padto(skb, ETH_ZLEN); }
static inline int skb_cow_head(struct sk_buff *skb, unsigned int headroom) { (void)skb; (void)headroom; return 0; }
static inline int skb_checksum_start_offset(const struct sk_buff *skb) { return skb->csum_start; }
static inline unsigned char *skb_checksum_start(const struct sk_buff *skb) { return skb->head + skb->csum_start; }
static inline bool skb_csum_is_sctp(const struct sk_buff *skb) { (void)skb; return false; }
static inline int skb_checksum_help(struct sk_buff *skb) { (void)skb; return 0; }
static inline void skb_metadata_set(struct sk_buff *skb, u8 metasize) { (void)skb; (void)metasize; }
static inline void skb_txtime_consumed(struct sk_buff *skb) { (void)skb; }
static inline void csum_replace_by_diff(__sum16 *sum, __wsum diff) { (void)sum; (void)diff; }
static inline unsigned char *skb_network_header(const struct sk_buff *skb) { return skb->head + skb->network_header; }
static inline unsigned char *skb_transport_header(const struct sk_buff *skb) { return skb->head + skb->transport_header; }
static inline unsigned char *skb_inner_network_header(const struct sk_buff *skb) { return skb->head + skb->inner_network_header; }
static inline unsigned char *skb_inner_transport_header(const struct sk_buff *skb) { return skb->head + skb->inner_transport_header; }
static inline int skb_network_offset(const struct sk_buff *skb) { return (int)(skb_network_header(skb) - skb->data); }
static inline int skb_transport_offset(const struct sk_buff *skb) { return (int)(skb_transport_header(skb) - skb->data); }
static inline int skb_inner_transport_offset(const struct sk_buff *skb) { return (int)(skb_inner_transport_header(skb) - skb->data); }
static inline int skb_network_header_len(const struct sk_buff *skb) { return skb->transport_header - skb->network_header; }
static inline struct iphdr *ip_hdr(const struct sk_buff *skb) { return (struct iphdr *)skb_network_header(skb); }
static inline struct iphdr *inner_ip_hdr(const struct sk_buff *skb) { return (struct iphdr *)skb_inner_network_header(skb); }
static inline struct ipv6hdr *ipv6_hdr(const struct sk_buff *skb) { return (struct ipv6hdr *)skb_network_header(skb); }
static inline struct ipv6hdr *inner_ipv6_hdr(const struct sk_buff *skb) { return (struct ipv6hdr *)skb_inner_network_header(skb); }
static inline struct tcphdr *tcp_hdr(const struct sk_buff *skb) { return (struct tcphdr *)skb_transport_header(skb); }
static inline struct udphdr *udp_hdr(const struct sk_buff *skb) { return (struct udphdr *)skb_transport_header(skb); }
static inline struct tcphdr *inner_tcp_hdr(const struct sk_buff *skb) { return (struct tcphdr *)skb_inner_transport_header(skb); }
static inline unsigned int ip_hdrlen(const struct sk_buff *skb) { return ip_hdr(skb)->ihl * 4; }
static inline unsigned int tcp_hdrlen(const struct sk_buff *skb) { return tcp_hdr(skb)->doff * 4; }
static inline unsigned int inner_tcp_hdrlen(const struct sk_buff *skb) { return inner_tcp_hdr(skb)->doff * 4; }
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
static inline bool skb_defer_rx_timestamp(struct sk_buff *skb) { (void)skb; return false; }
static inline unsigned long schedule_timeout_uninterruptible(signed long timeout) {
    if (timeout > 0) msleep((unsigned int)jiffies_to_msecs((unsigned long)timeout));
    return 0;
}
static inline unsigned long schedule_timeout_interruptible(signed long timeout) {
    return schedule_timeout_uninterruptible(timeout);
}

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
static inline struct sk_buff *__netdev_alloc_skb_ip_align(struct net_device *dev, unsigned int length, gfp_t gfp) {
    (void)gfp; return netdev_alloc_skb_ip_align(dev, length);
}
static inline struct sk_buff *__netdev_alloc_skb(struct net_device *dev, unsigned int length, gfp_t gfp) {
    (void)gfp; return netdev_alloc_skb(dev, length);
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
static inline void dev_consume_skb_any(struct sk_buff *skb) { dev_kfree_skb(skb); }
static inline void dev_consume_skb_irq(struct sk_buff *skb) { dev_kfree_skb(skb); }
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
    unsigned int       napi_id;
    bool               enabled;
    bool               scheduled;
};

void netif_napi_add_weight(struct net_device *dev, struct napi_struct *napi, int (*poll)(struct napi_struct *, int), int weight);
#define netif_napi_add(dev, napi, poll) netif_napi_add_weight((dev), (napi), (poll), 64)
#define netif_napi_add_tx(dev, napi, poll) netif_napi_add_weight((dev), (napi), (poll), 64)
#define netif_napi_add_tx_weight(dev, napi, poll, w) netif_napi_add_weight((dev), (napi), (poll), (w))
#define netif_napi_add_config(dev, napi, poll, idx) netif_napi_add_weight((dev), (napi), (poll), 64)
void netif_napi_del(struct napi_struct *napi);
static inline void __netif_napi_del(struct napi_struct *napi) { netif_napi_del(napi); }
static inline void netif_napi_set_irq(struct napi_struct *napi, int irq) { (void)napi; (void)irq; }
static inline void napi_free_frags(struct napi_struct *napi) { (void)napi; }
void napi_enable(struct napi_struct *n);
static inline void napi_enable_locked(struct napi_struct *n) { napi_enable(n); }
void napi_disable(struct napi_struct *n);
static inline void napi_synchronize(const struct napi_struct *n) { (void)n; }
static inline bool napi_is_scheduled(struct napi_struct *n) { return n && n->scheduled; }
bool napi_schedule(struct napi_struct *n);
static inline void napi_disable_locked(struct napi_struct *n) { napi_disable(n); }
static inline void napi_schedule_irqoff(struct napi_struct *n) { napi_schedule(n); }
bool napi_schedule_prep(struct napi_struct *n);
void __napi_schedule(struct napi_struct *n);
static inline void __napi_schedule_irqoff(struct napi_struct *n) { __napi_schedule(n); }
bool napi_complete_done(struct napi_struct *n, int work_done);
static inline bool napi_complete(struct napi_struct *n) { return napi_complete_done(n, 0); }
static inline bool napi_if_scheduled_mark_missed(struct napi_struct *n) { return n ? n->scheduled : false; }
enum netdev_queue_type { NETDEV_QUEUE_TYPE_RX = 0, NETDEV_QUEUE_TYPE_TX = 1 };
static inline void netif_queue_set_napi(struct net_device *dev, unsigned int queue_index,
                                        enum netdev_queue_type type, struct napi_struct *napi) {
    (void)dev; (void)queue_index; (void)type; (void)napi;
}
int  netif_receive_skb(struct sk_buff *skb);
static inline int netif_rx(struct sk_buff *skb) { return netif_receive_skb(skb); }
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
#define netdev_uc_empty(dev) (netdev_uc_count(dev) == 0)
#define netdev_for_each_uc_addr(ha, dev) list_for_each_entry(ha, &(dev)->uc.list, list)
#define netdev_hw_addr_list_count(l) ((l)->count)
#define netdev_hw_addr_list_for_each(ha, l) list_for_each_entry(ha, &(l)->list, list)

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

struct rtnl_link_stats64 {
    u64 rx_packets, tx_packets, rx_bytes, tx_bytes;
    u64 rx_errors, tx_errors, rx_dropped, tx_dropped;
    u64 multicast, collisions;
    u64 rx_length_errors, rx_over_errors, rx_crc_errors;
    u64 rx_frame_errors, rx_fifo_errors, rx_missed_errors;
    u64 tx_aborted_errors, tx_carrier_errors, tx_fifo_errors;
    u64 tx_heartbeat_errors, tx_window_errors;
    u64 rx_compressed, tx_compressed, rx_nohandler;
};

struct netlink_ext_ack;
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
    struct net_device_stats *(*ndo_get_stats)(struct net_device *dev);
    void       (*ndo_get_stats64)(struct net_device *dev, struct rtnl_link_stats64 *storage);
    int        (*ndo_vlan_rx_add_vid)(struct net_device *dev, __be16 proto, u16 vid);
    int        (*ndo_vlan_rx_kill_vid)(struct net_device *dev, __be16 proto, u16 vid);
    netdev_features_t (*ndo_fix_features)(struct net_device *dev, netdev_features_t features);
    int        (*ndo_set_features)(struct net_device *dev, netdev_features_t features);
    netdev_features_t (*ndo_features_check)(struct sk_buff *skb, struct net_device *dev, netdev_features_t features);
    void       (*ndo_poll_controller)(struct net_device *dev);
    int        (*ndo_set_vf_mac)(struct net_device *dev, int queue, u8 *mac);
    int        (*ndo_set_vf_vlan)(struct net_device *dev, int queue, u16 vlan, u8 qos, __be16 proto);
    int        (*ndo_set_vf_rate)(struct net_device *dev, int vf, int min_tx_rate, int max_tx_rate);
    int        (*ndo_set_vf_spoofchk)(struct net_device *dev, int vf, bool setting);
    int        (*ndo_set_vf_trust)(struct net_device *dev, int vf, bool setting);
    int        (*ndo_get_vf_config)(struct net_device *dev, int vf, struct ifla_vf_info *ivf);
    int        (*ndo_fdb_add)(struct ndmsg *ndm, struct nlattr *tb[], struct net_device *dev, const unsigned char *addr, u16 vid, u16 flags, bool *added_by_user, struct netlink_ext_ack *extack);
    int        (*ndo_setup_tc)(struct net_device *dev, enum tc_setup_type type, void *type_data);
    int        (*ndo_bpf)(struct net_device *dev, struct netdev_bpf *bpf);
    int        (*ndo_xdp_xmit)(struct net_device *dev, int n, struct xdp_frame **xdp, u32 flags);
    int        (*ndo_xsk_wakeup)(struct net_device *dev, u32 queue_id, u32 flags);
    int        (*ndo_hwtstamp_get)(struct net_device *dev, struct kernel_hwtstamp_config *config);
    int        (*ndo_hwtstamp_set)(struct net_device *dev, struct kernel_hwtstamp_config *config, struct netlink_ext_ack *extack);
    ktime_t    (*ndo_get_tstamp)(struct net_device *dev, const struct skb_shared_hwtstamps *hwtstamps, bool cycles);
    int        (*ndo_get_phys_port_name)(struct net_device *dev, char *name, size_t len);
};

struct netdev_queue_stats_rx {
    u64 bytes, packets, alloc_fail, hw_drops, hw_drop_overruns, hw_drop_ratelimits, csum_unnecessary, csum_none, csum_bad, hw_gro_packets, hw_gro_bytes, hw_gro_wire_packets, hw_gro_wire_bytes;
};
struct netdev_queue_stats_tx {
    u64 bytes, packets, hw_drops, hw_drop_errors, hw_drop_ratelimits, stop, wake, csum_none, needs_csum, hw_gso_packets, hw_gso_bytes, hw_gso_wire_packets, hw_gso_wire_bytes;
};
struct netdev_stat_ops {
    void (*get_queue_stats_rx)(struct net_device *dev, int idx, struct netdev_queue_stats_rx *stats);
    void (*get_queue_stats_tx)(struct net_device *dev, int idx, struct netdev_queue_stats_tx *stats);
    void (*get_base_stats)(struct net_device *dev, struct netdev_queue_stats_rx *rx, struct netdev_queue_stats_tx *tx);
};
static inline void netdev_stat_queue_sum(struct net_device *dev, int rx_start, int rx_end,
                                         struct netdev_queue_stats_rx *rx, int tx_start, int tx_end,
                                         struct netdev_queue_stats_tx *tx) {
    (void)dev; (void)rx_start; (void)rx_end; (void)rx; (void)tx_start; (void)tx_end; (void)tx;
}
#define DEV_STATS_INC(dev, field) do { if (dev) (dev)->stats.field++; } while (0)
#define DEV_STATS_READ(dev, field) ((dev) ? (dev)->stats.field : 0UL)
#define rtnl_dereference(p) (p)
static inline int register_netdevice(struct net_device *dev) { extern int register_netdev(struct net_device *); return register_netdev(dev); }
struct failover { int dummy; };
static inline struct failover *net_failover_create(struct net_device *standby_dev) { (void)standby_dev; return NULL; }
static inline void net_failover_destroy(struct failover *failover) { (void)failover; }
static inline void netdev_notify_peers(struct net_device *dev) { (void)dev; }
static inline bool netif_is_rxfh_configured(const struct net_device *dev) { (void)dev; return false; }
static inline int  __netif_set_xps_queue(struct net_device *dev, const unsigned long *mask, u16 index, int type) {
    (void)dev; (void)mask; (void)index; (void)type; return 0;
}

struct ethtool_ops;

struct netdev_queue {
    struct net_device *dev;
    spinlock_t _xmit_lock;
    unsigned long trans_start;
    bool stopped;
};

struct net_device {
    char name[IFNAMSIZ];
    unsigned long state;
    unsigned int flags;
    unsigned int priv_flags;
    unsigned int mtu;
    unsigned int min_mtu;
    unsigned int max_mtu;
    unsigned char dev_addr[MAX_ADDR_LEN];
    unsigned char addr_assign_type;
    unsigned char addr_len;
    unsigned short hard_header_len;
    unsigned short needed_headroom;
    unsigned char perm_addr[MAX_ADDR_LEN];
    netdev_features_t features;
    netdev_features_t hw_features;
    netdev_features_t vlan_features;
    netdev_features_t hw_enc_features;
    netdev_features_t gso_partial_features;
    netdev_features_t mpls_features;
    u64 xdp_features;
    bool dismantle;
    unsigned int num_tx_queues;
    unsigned int real_num_tx_queues;
    unsigned int num_rx_queues;
    unsigned int real_num_rx_queues;
    int watchdog_timeo;
    unsigned long mem_start;
    unsigned long mem_end;
    unsigned long base_addr;
    unsigned int irq;
    unsigned int gso_max_size;
    unsigned short gso_max_segs;
    const struct net_device_ops *netdev_ops;
    const struct ethtool_ops *ethtool_ops;
    const struct netdev_stat_ops *stat_ops;
    const struct xdp_metadata_ops *xdp_metadata_ops;
    const struct xsk_tx_metadata_ops *xsk_tx_metadata_ops;
    struct { unsigned int wol_enabled:1; } ethtool_storage, *ethtool;
    struct device dev;
    struct net_device_stats stats;
    int pcpu_stat_type;
    void *tstats;
    struct netdev_hw_addr_list mc;
    struct netdev_hw_addr_list uc;
    struct netdev_queue txq;
    bool carrier_on;
    bool queue_stopped;
    bool running;
    bool present;
    bool threaded;
    void *priv;
};

#define NET_NAME_UNKNOWN 0
struct net_device *alloc_etherdev_mqs(int sizeof_priv, unsigned int txqs, unsigned int rxqs);
#define alloc_etherdev(sizeof_priv) alloc_etherdev_mqs((sizeof_priv), 1, 1)
#define alloc_etherdev_mq(sizeof_priv, count) alloc_etherdev_mqs((sizeof_priv), (count), (count))
static inline struct net_device *devm_alloc_etherdev(struct device *dev, int sizeof_priv) {
    (void)dev; return alloc_etherdev(sizeof_priv);
}
#define NETDEV_PCPU_STAT_TSTATS 1
static inline void dev_sw_netstats_rx_add(struct net_device *dev, unsigned int len) {
    if (dev) { dev->stats.rx_packets++; dev->stats.rx_bytes += len; }
}
static inline void dev_sw_netstats_tx_add(struct net_device *dev, unsigned int packets, unsigned int len) {
    if (dev) { dev->stats.tx_packets += packets; dev->stats.tx_bytes += len; }
}
static inline void dev_fetch_sw_netstats(struct rtnl_link_stats64 *s, const void *tstats) { (void)s; (void)tstats; }
static inline void netdev_stats_to_stats64(struct rtnl_link_stats64 *stats64, const struct net_device_stats *netdev_stats) {
    if (!stats64 || !netdev_stats) return;
    stats64->rx_packets = netdev_stats->rx_packets;
    stats64->tx_packets = netdev_stats->tx_packets;
    stats64->rx_bytes = netdev_stats->rx_bytes;
    stats64->tx_bytes = netdev_stats->tx_bytes;
    stats64->rx_errors = netdev_stats->rx_errors;
    stats64->tx_errors = netdev_stats->tx_errors;
    stats64->rx_dropped = netdev_stats->rx_dropped;
    stats64->tx_dropped = netdev_stats->tx_dropped;
    stats64->multicast = netdev_stats->multicast;
    stats64->collisions = netdev_stats->collisions;
}
static inline void netdev_sw_irq_coalesce_default_on(struct net_device *dev) { (void)dev; }
static inline void netdev_update_features(struct net_device *dev) { (void)dev; }
static inline void netif_set_tso_max_size(struct net_device *dev, unsigned int size) { if (dev) dev->gso_max_size = size; }
static inline void netif_set_tso_max_segs(struct net_device *dev, unsigned int segs) { if (dev) dev->gso_max_segs = (unsigned short)segs; }
static inline bool __netdev_sent_queue(struct net_device *dev, unsigned int bytes, bool xmit_more) {
    (void)dev; (void)bytes; return !xmit_more;
}
#define netif_subqueue_maybe_stop(dev, idx, get_desc, stop_th, start_th) \
    (((get_desc) < (stop_th)) ? (netif_stop_subqueue((dev), (idx)), 0) : 1)
#define netif_subqueue_completed_wake(dev, idx, pkts, bytes, get_desc, wake_th) \
    do { (void)(pkts); (void)(bytes); if ((get_desc) >= (wake_th)) netif_wake_subqueue((dev), (idx)); } while (0)
static inline const char *netdev_name(const struct net_device *dev) { return dev ? dev->name : "eth0"; }
static inline void ether_setup(struct net_device *dev) {
    dev->mtu = ETH_DATA_LEN;
    dev->min_mtu = 68;
    dev->max_mtu = 1500;
    dev->addr_len = ETH_ALEN;
    dev->flags = IFF_BROADCAST | IFF_MULTICAST;
}
static inline struct net_device *alloc_netdev(int sizeof_priv, const char *name,
                                              unsigned char name_assign_type,
                                              void (*setup)(struct net_device *)) {
    (void)name; (void)name_assign_type;
    struct net_device *dev = alloc_etherdev(sizeof_priv);
    if (dev && setup) setup(dev);
    return dev;
}
static inline struct net_device *alloc_netdev_dummy(int sizeof_priv) { return alloc_etherdev(sizeof_priv); }
static inline unsigned long dev_trans_start(struct net_device *dev) { (void)dev; return dde_jiffies(); }
void free_netdev(struct net_device *dev);
int  register_netdev(struct net_device *dev);
void unregister_netdev(struct net_device *dev);
static inline void *netdev_priv(const struct net_device *dev) { return dev->priv; }
#define SET_NETDEV_DEV(net, pdev) do { (void)(net); (void)(pdev); } while (0)
static inline void eth_hw_addr_set(struct net_device *dev, const u8 *addr) { memcpy(dev->dev_addr, addr, ETH_ALEN); }
static inline void dev_addr_set(struct net_device *dev, const u8 *addr) { memcpy(dev->dev_addr, addr, dev->addr_len ? dev->addr_len : ETH_ALEN); }
static inline void dev_close(struct net_device *dev) {
    if (dev && dev->running && dev->netdev_ops && dev->netdev_ops->ndo_stop) {
        dev->running = false;
        dev->flags &= ~IFF_UP;
        dev->netdev_ops->ndo_stop(dev);
    }
}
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
static inline bool is_link_local_ether_addr(const u8 *addr) {
    return addr[0] == 0x01 && addr[1] == 0x80 && addr[2] == 0xc2 && addr[3] == 0x00 && addr[4] == 0x00 && (addr[5] & 0xf0) == 0x00;
}
static inline u32 eth_get_headlen(const struct net_device *dev, const void *data, unsigned int len) {
    (void)dev; (void)data; return len < ETH_HLEN ? len : ETH_HLEN;
}
static inline int eth_platform_get_mac_address(struct device *dev, u8 *mac_addr) { (void)dev; (void)mac_addr; return -ENODEV; }
static inline int __dev_uc_sync(struct net_device *dev, int (*sync)(struct net_device *, const unsigned char *), int (*unsync)(struct net_device *, const unsigned char *)) {
    (void)dev; (void)sync; (void)unsync; return 0;
}
static inline void __dev_uc_unsync(struct net_device *dev, int (*unsync)(struct net_device *, const unsigned char *)) {
    (void)dev; (void)unsync;
}
static inline int ndo_dflt_fdb_add(struct ndmsg *ndm, struct nlattr *tb[], struct net_device *dev, const unsigned char *addr, u16 vid, u16 flags) {
    (void)ndm; (void)tb; (void)dev; (void)addr; (void)vid; (void)flags; return -EOPNOTSUPP;
}
static inline void txq_trans_cond_update(struct netdev_queue *txq) { if (txq) txq->trans_start = dde_jiffies(); }
static inline void eth_random_addr(u8 *addr) {
    addr[0] = 0x52; addr[1] = 0x54; addr[2] = 0x00; addr[3] = 0x12; addr[4] = 0x34; addr[5] = 0x56;
}
static inline void eth_hw_addr_random(struct net_device *dev) {
    eth_random_addr(dev->dev_addr);
    dev->addr_assign_type = NET_ADDR_RANDOM;
}
static inline void get_random_mask_addr(u8 *buf, const u8 *addr, const u8 *mask) {
    for (int i = 0; i < ETH_ALEN; i++) buf[i] = addr[i];
    (void)mask;
}
static inline int eth_validate_addr(struct net_device *dev) {
    return is_valid_ether_addr(dev->dev_addr) ? 0 : -EADDRNOTAVAIL;
}
static inline int eth_prepare_mac_addr_change(struct net_device *dev, void *p) {
    (void)dev;
    struct sockaddr *addr = (struct sockaddr *)p;
    return is_valid_ether_addr((const u8 *)addr->sa_data) ? 0 : -EADDRNOTAVAIL;
}
static inline void eth_commit_mac_addr_change(struct net_device *dev, void *p) {
    struct sockaddr *addr = (struct sockaddr *)p;
    eth_hw_addr_set(dev, (const u8 *)addr->sa_data);
}
static inline int eth_mac_addr(struct net_device *dev, void *p) {
    struct sockaddr *addr = (struct sockaddr *)p;
    if (!is_valid_ether_addr((const u8 *)addr->sa_data)) return -EADDRNOTAVAIL;
    eth_hw_addr_set(dev, (const u8 *)addr->sa_data);
    return 0;
}
u32 ether_crc(int length, unsigned char *data);
static inline u32 eth_hw_addr_crc(struct netdev_hw_addr *ha) {
    return ether_crc(ETH_ALEN, ha->addr);
}
static inline void netdev_lock(struct net_device *dev) { (void)dev; }
static inline void netdev_unlock(struct net_device *dev) { (void)dev; }
static inline netdev_features_t vlan_features_check(const struct sk_buff *skb, netdev_features_t features) {
    (void)skb; return features;
}
static inline netdev_features_t passthru_features_check(struct sk_buff *skb, struct net_device *dev, netdev_features_t features) {
    (void)skb; (void)dev; return features;
}
static inline void netif_carrier_on(struct net_device *dev)  { dev->carrier_on = true; }
static inline void netif_carrier_off(struct net_device *dev) { dev->carrier_on = false; }
static inline bool netif_carrier_ok(const struct net_device *dev) { return dev->carrier_on; }
static inline void netif_start_queue(struct net_device *dev) { dev->queue_stopped = false; dev->txq.stopped = false; }
static inline void netif_wake_queue(struct net_device *dev)  { dev->queue_stopped = false; dev->txq.stopped = false; }
static inline void netif_stop_queue(struct net_device *dev)  { dev->queue_stopped = true; dev->txq.stopped = true; }
static inline bool netif_queue_stopped(const struct net_device *dev) { return dev->queue_stopped; }
static inline struct netdev_queue *netdev_get_tx_queue(struct net_device *dev, unsigned int idx) {
    (void)idx; dev->txq.dev = dev; return &dev->txq;
}
static inline void netif_tx_start_queue(struct netdev_queue *q) { if (q) { q->stopped = false; if (q->dev) q->dev->queue_stopped = false; } }
static inline void netif_tx_wake_queue(struct netdev_queue *q)  { if (q) { q->stopped = false; if (q->dev) q->dev->queue_stopped = false; } }
static inline void netif_tx_stop_queue(struct netdev_queue *q)  { if (q) { q->stopped = true; if (q->dev) q->dev->queue_stopped = true; } }
static inline bool netif_xmit_stopped(const struct netdev_queue *q) { return q ? q->stopped : false; }
static inline bool netif_tx_queue_stopped(const struct netdev_queue *q) { return netif_xmit_stopped(q); }
static inline void netif_start_subqueue(struct net_device *dev, u16 idx) { (void)idx; netif_start_queue(dev); }
static inline void netif_wake_subqueue(struct net_device *dev, u16 idx)  { (void)idx; netif_wake_queue(dev); }
static inline void netif_stop_subqueue(struct net_device *dev, u16 idx)  { (void)idx; netif_stop_queue(dev); }
static inline bool __netif_subqueue_stopped(const struct net_device *dev, u16 idx) { (void)idx; return dev->queue_stopped; }
static inline void __netif_tx_lock(struct netdev_queue *txq, int cpu) { (void)cpu; if (txq) spin_lock(&txq->_xmit_lock); }
static inline void __netif_tx_unlock(struct netdev_queue *txq) { if (txq) spin_unlock(&txq->_xmit_lock); }
static inline void __netif_tx_lock_bh(struct netdev_queue *txq) { if (txq) spin_lock(&txq->_xmit_lock); }
static inline void __netif_tx_unlock_bh(struct netdev_queue *txq) { if (txq) spin_unlock(&txq->_xmit_lock); }
static inline bool __netif_tx_trylock(struct netdev_queue *txq) { return txq ? (spin_trylock(&txq->_xmit_lock) != 0) : true; }
static inline void __netif_tx_acquire(struct netdev_queue *txq) { (void)txq; }
static inline void __netif_tx_release(struct netdev_queue *txq) { (void)txq; }
static inline void netif_addr_lock_bh(struct net_device *dev) { (void)dev; }
static inline void netif_addr_unlock_bh(struct net_device *dev) { (void)dev; }
static inline void netdev_tx_sent_queue(struct netdev_queue *q, unsigned int bytes) { (void)q; (void)bytes; }
static inline bool __netdev_tx_sent_queue(struct netdev_queue *q, unsigned int bytes, bool xmit_more) { (void)q; (void)bytes; return !xmit_more; }
static inline void netdev_tx_completed_queue(struct netdev_queue *q, unsigned int pkts, unsigned int bytes) { (void)q; (void)pkts; (void)bytes; }
static inline void netdev_tx_reset_queue(struct netdev_queue *q) { (void)q; }
static inline void netif_tx_lock(struct net_device *dev) { (void)dev; }
static inline void netif_tx_unlock(struct net_device *dev) { (void)dev; }
static inline void netif_tx_lock_bh(struct net_device *dev) { (void)dev; }
static inline void netif_tx_unlock_bh(struct net_device *dev) { (void)dev; }
static inline void netif_addr_lock(struct net_device *dev) { (void)dev; }
static inline void netif_addr_unlock(struct net_device *dev) { (void)dev; }
static inline int  netif_threaded_enable(struct net_device *dev) { if (dev) dev->threaded = true; return 0; }
static inline int  netif_set_real_num_tx_queues(struct net_device *dev, unsigned int txq) { dev->real_num_tx_queues = txq; return 0; }
static inline int  netif_set_real_num_rx_queues(struct net_device *dev, unsigned int rxq) { dev->real_num_rx_queues = rxq; return 0; }
static inline int  netif_set_real_num_queues(struct net_device *dev, unsigned int txq, unsigned int rxq) {
    dev->real_num_tx_queues = txq; dev->real_num_rx_queues = rxq; return 0;
}
static inline void netdev_reset_tc(struct net_device *dev) { (void)dev; }
static inline int  netdev_set_num_tc(struct net_device *dev, u8 num_tc) { (void)dev; (void)num_tc; return 0; }
static inline int  netdev_set_tc_queue(struct net_device *dev, u8 tc, u16 count, u16 offset) { (void)dev; (void)tc; (void)count; (void)offset; return 0; }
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

/* MII / ethtool definitions */
#define MII_BMCR      0x00
#define MII_BMSR      0x01
#define MII_PHYSID1   0x02
#define MII_PHYSID2   0x03
#define MII_ADVERTISE 0x04
#define MII_LPA       0x05
#define MII_EXPANSION 0x06
#define EXPANSION_NWAY        0x0001
#define EXPANSION_ENABLENPAGE 0x0004
#define MII_CTRL1000  0x09
#define MII_STAT1000  0x0a
#define MII_ESTATUS   0x0f
#define MII_SREVISION 0x16
#define MII_RESV1     0x17
#define ESTATUS_1000_TFULL    0x2000
#define ESTATUS_1000_THALF    0x1000
#define MII_NCONFIG   0x1c
#define BMCR_RESV     0x003f
#define BMCR_SPEED1000 0x0040
#define BMCR_CTST     0x0080
#define BMCR_FULLDPLX 0x0100
#define BMCR_ANRESTART 0x0200
#define BMCR_ISOLATE  0x0400
#define BMCR_PDOWN    0x0800
#define BMCR_ANENABLE 0x1000
#define BMCR_SPEED100 0x2000
#define BMCR_LOOPBACK 0x4000
#define BMCR_RESET    0x8000
#define BMSR_ERCAP    0x0001
#define BMSR_JCD      0x0002
#define BMSR_LSTATUS  0x0004
#define BMSR_ANEGCAPABLE 0x0008
#define BMSR_RFAULT   0x0010
#define BMSR_ANEGCOMPLETE 0x0020
#define BMSR_RESV     0x00c0
#define BMSR_ESTATEN  0x0100
#define BMSR_100HALF2 0x0200
#define BMSR_100FULL2 0x0400
#define BMSR_10HALF   0x0800
#define BMSR_10FULL   0x1000
#define BMSR_100HALF  0x2000
#define BMSR_100FULL  0x4000
#define BMSR_100BASE4 0x8000
#define ADVERTISE_SLCT     0x001f
#define ADVERTISE_CSMA     0x0001
#define ADVERTISE_10HALF   0x0020
#define ADVERTISE_10FULL   0x0040
#define ADVERTISE_100HALF  0x0080
#define ADVERTISE_100FULL  0x0100
#define ADVERTISE_100BASE4 0x0200
#define ADVERTISE_PAUSE_CAP 0x0400
#define ADVERTISE_PAUSE_ASYM 0x0800
#define ADVERTISE_ALL      (ADVERTISE_10HALF | ADVERTISE_10FULL | ADVERTISE_100HALF | ADVERTISE_100FULL)
#define LPA_10HALF    0x0020
#define LPA_10FULL    0x0040
#define LPA_100HALF   0x0080
#define LPA_100FULL   0x0100
#define LPA_100BASE4  0x0200
#define LPA_PAUSE_CAP 0x0400
#define LPA_PAUSE_ASYM 0x0800
#define LPA_LPACK     0x4000
#define ADVERTISE_1000FULL    0x0200
#define ADVERTISE_1000HALF    0x0100
#define ADVERTISE_1000XPAUSE  0x0080
#define ADVERTISE_1000XPSE_ASYM 0x0100
#define CTL1000_AS_MASTER     0x0800
#define CTL1000_ENABLE_MASTER 0x1000
#define LPA_1000FULL          0x0800
#define LPA_1000HALF          0x0400
#define LPA_1000XPAUSE        0x0080
#define LPA_1000XPAUSE_ASYM   0x0100
#define LPA_1000LOCALRXOK     0x2000
#define LPA_1000REMRXOK       0x1000
#define MDIO_DEVAD_NONE       (-1)
#define MDIO_DEVS1            5
#define MDIO_DEVS2            6
#define MDIO_SUPPORTS_C22     1
#define MDIO_SUPPORTS_C45     2
#define MDIO_EMULATE_C22      4
struct mdio_if_info {
    int prtad;
    int mmds;
    unsigned int mode_support;
    struct net_device *dev;
    int (*mdio_read)(struct net_device *dev, int prtad, int devad, u16 addr);
    int (*mdio_write)(struct net_device *dev, int prtad, int devad, u16 addr, u16 val);
};
static inline int mdio_mii_ioctl(const struct mdio_if_info *mdio, struct mii_ioctl_data *mii_data, int cmd) {
    (void)mdio; (void)mii_data; (void)cmd; return -EOPNOTSUPP;
}
static inline u32 ethtool_adv_to_mii_adv_t(u32 ethadv) {
    u32 r = 0;
    if (ethadv & BIT(0)) r |= ADVERTISE_10HALF;
    if (ethadv & BIT(1)) r |= ADVERTISE_10FULL;
    if (ethadv & BIT(2)) r |= ADVERTISE_100HALF;
    if (ethadv & BIT(3)) r |= ADVERTISE_100FULL;
    return r;
}
static inline u32 ethtool_adv_to_mii_ctrl1000_t(u32 ethadv) {
    u32 r = 0;
    if (ethadv & BIT(4)) r |= ADVERTISE_1000HALF;
    if (ethadv & BIT(5)) r |= ADVERTISE_1000FULL;
    return r;
}
#define MDIO_EEE_100TX     0x0002
#define MDIO_EEE_1000T     0x0004
#define MDIO_EEE_2_5GT     0x0001
#define MDIO_EEE_5GT       0x0002
#define MDIO_EEE_10GT      0x0008
#define SIOCGMIIPHY   0x8947
#define SIOCGMIIREG   0x8948
#define SIOCSMIIREG   0x8949

#define SPEED_10      10
#define SPEED_100     100
#define SPEED_1000    1000
#define SPEED_2500    2500
#define SPEED_5000    5000
#define SPEED_10000   10000
#define SPEED_UNKNOWN -1
#define DUPLEX_HALF   0x00
#define DUPLEX_FULL   0x01
#define DUPLEX_UNKNOWN 0xff
#define AUTONEG_DISABLE 0x00
#define AUTONEG_ENABLE  0x01
#define PORT_TP       0x00
#define PORT_AUI      0x01
#define PORT_MII      0x02
#define PORT_FIBRE    0x03
#define PORT_BNC      0x04
#define PORT_DA       0x05
#define PORT_NONE     0xef
#define PORT_OTHER    0xff
#define XCVR_INTERNAL 0x00
#define XCVR_EXTERNAL 0x01
#define WAKE_PHY      (1 << 0)
#define WAKE_UCAST    (1 << 1)
#define WAKE_MCAST    (1 << 2)
#define WAKE_BCAST    (1 << 3)
#define WAKE_ARP      (1 << 4)
#define WAKE_MAGIC    (1 << 5)
#define WAKE_MAGICSECURE (1 << 6)
#define ETH_GSTRING_LEN 32
#define ETH_SS_STATS    1
#define ETHTOOL_FWVERS_LEN 32
#define ETH_SS_TEST   0
#define ETH_SS_STATS  1
#define ETH_SS_PRIV_FLAGS 2
#define ETH_TEST_FL_OFFLINE (1 << 0)
#define ETH_TEST_FL_FAILED  (1 << 1)
#define ETH_TEST_FL_EXTERNAL_LB (1 << 2)
#define ETH_TEST_FL_EXTERNAL_LB_DONE (1 << 3)
#define ETH_RESET_ALL 0xffffffffu
#define ETHTOOL_BUSINFO_LEN 32
#define SOPASS_MAX    6

enum ethtool_link_mode_bit_indices {
    ETHTOOL_LINK_MODE_10baseT_Half_BIT = 0,
    ETHTOOL_LINK_MODE_10baseT_Full_BIT = 1,
    ETHTOOL_LINK_MODE_100baseT_Half_BIT = 2,
    ETHTOOL_LINK_MODE_100baseT_Full_BIT = 3,
    ETHTOOL_LINK_MODE_1000baseT_Half_BIT = 4,
    ETHTOOL_LINK_MODE_1000baseT_Full_BIT = 5,
    ETHTOOL_LINK_MODE_Autoneg_BIT = 6,
    ETHTOOL_LINK_MODE_TP_BIT = 7,
    ETHTOOL_LINK_MODE_AUI_BIT = 8,
    ETHTOOL_LINK_MODE_MII_BIT = 9,
    ETHTOOL_LINK_MODE_FIBRE_BIT = 10,
    ETHTOOL_LINK_MODE_BNC_BIT = 11,
    ETHTOOL_LINK_MODE_10000baseT_Full_BIT = 12,
    ETHTOOL_LINK_MODE_Pause_BIT = 13,
    ETHTOOL_LINK_MODE_Asym_Pause_BIT = 14,
    ETHTOOL_LINK_MODE_2500baseX_Full_BIT = 15,
    ETHTOOL_LINK_MODE_2500baseT_Full_BIT = 47,
    ETHTOOL_LINK_MODE_5000baseT_Full_BIT = 48,
    __ETHTOOL_LINK_MODE_MASK_NBITS = 128,
};
#define __ETHTOOL_DECLARE_LINK_MODE_MASK(name) DECLARE_BITMAP(name, __ETHTOOL_LINK_MODE_MASK_NBITS)
#define SUPPORTED_10baseT_Half   BIT(0)
#define SUPPORTED_10baseT_Full   BIT(1)
#define SUPPORTED_100baseT_Half  BIT(2)
#define SUPPORTED_100baseT_Full  BIT(3)
#define SUPPORTED_1000baseT_Half BIT(4)
#define SUPPORTED_1000baseT_Full BIT(5)
#define SUPPORTED_Autoneg        BIT(6)
#define SUPPORTED_TP             BIT(7)
#define SUPPORTED_AUI            BIT(8)
#define SUPPORTED_MII            BIT(9)
#define SUPPORTED_FIBRE          BIT(10)
#define SUPPORTED_BNC            BIT(11)
#define SUPPORTED_Pause          BIT(13)
#define SUPPORTED_Asym_Pause     BIT(14)
#define ADVERTISED_10baseT_Half  SUPPORTED_10baseT_Half
#define ADVERTISED_10baseT_Full  SUPPORTED_10baseT_Full
#define ADVERTISED_100baseT_Half SUPPORTED_100baseT_Half
#define ADVERTISED_100baseT_Full  SUPPORTED_100baseT_Full
#define ADVERTISED_1000baseT_Half SUPPORTED_1000baseT_Half
#define ADVERTISED_1000baseT_Full SUPPORTED_1000baseT_Full
#define ADVERTISED_Autoneg       SUPPORTED_Autoneg
#define ADVERTISED_TP            SUPPORTED_TP
#define ADVERTISED_AUI           SUPPORTED_AUI
#define ADVERTISED_MII           SUPPORTED_MII
#define ADVERTISED_FIBRE         SUPPORTED_FIBRE
#define ADVERTISED_Pause         SUPPORTED_Pause
#define ADVERTISED_Asym_Pause    SUPPORTED_Asym_Pause

static inline void ethtool_convert_legacy_u32_to_link_mode(unsigned long *dst, u32 legacy_u32) {
    bitmap_zero(dst, __ETHTOOL_LINK_MODE_MASK_NBITS);
    dst[0] = legacy_u32;
}
static inline bool ethtool_convert_link_mode_to_legacy_u32(u32 *legacy_u32, const unsigned long *src) {
    *legacy_u32 = (u32)src[0];
    return true;
}

struct ethtool_link_settings {
    u32 cmd;
    u32 speed;
    u8  duplex;
    u8  port;
    u8  phy_address;
    u8  autoneg;
    u8  mdio_support;
    u8  eth_tp_mdix;
    u8  eth_tp_mdix_ctrl;
    s8  link_mode_masks_nwords;
    u8  transceiver;
};

struct ethtool_link_ksettings {
    struct ethtool_link_settings base;
    struct {
        __ETHTOOL_DECLARE_LINK_MODE_MASK(supported);
        __ETHTOOL_DECLARE_LINK_MODE_MASK(advertising);
        __ETHTOOL_DECLARE_LINK_MODE_MASK(lp_advertising);
    } link_modes;
};

#define ethtool_link_ksettings_zero_link_mode(ptr, name) \
    bitmap_zero((ptr)->link_modes.name, __ETHTOOL_LINK_MODE_MASK_NBITS)
#define ethtool_link_ksettings_add_link_mode(ptr, name, mode) \
    __set_bit(ETHTOOL_LINK_MODE_##mode##_BIT, (ptr)->link_modes.name)
#define ethtool_link_ksettings_del_link_mode(ptr, name, mode) \
    __clear_bit(ETHTOOL_LINK_MODE_##mode##_BIT, (ptr)->link_modes.name)
#define ethtool_link_ksettings_test_link_mode(ptr, name, mode) \
    test_bit(ETHTOOL_LINK_MODE_##mode##_BIT, (ptr)->link_modes.name)

struct ethtool_drvinfo {
    u32 cmd;
    char driver[32];
    char version[32];
    char fw_version[ETHTOOL_FWVERS_LEN];
    char bus_info[ETHTOOL_BUSINFO_LEN];
    u32 n_priv_flags;
    u32 n_stats;
    u32 testinfo_len;
    u32 eedump_len;
    u32 regdump_len;
};
struct ethtool_wolinfo {
    u32 cmd;
    u32 supported;
    u32 wolopts;
    u8  sopass[SOPASS_MAX];
};
struct ethtool_regs {
    u32 cmd;
    u32 version;
    u32 len;
    u8  data[];
};
struct ethtool_test {
    u32 cmd;
    u32 flags;
    u32 reserved;
    u32 len;
    u64 data[];
};
struct ethtool_ringparam {
    u32 cmd;
    u32 rx_max_pending;
    u32 rx_mini_max_pending;
    u32 rx_jumbo_max_pending;
    u32 tx_max_pending;
    u32 rx_pending;
    u32 rx_mini_pending;
    u32 rx_jumbo_pending;
    u32 tx_pending;
};
struct kernel_ethtool_ringparam {
    u32 rx_buf_len;
    u8  tcp_data_split;
    u32 cqe_size;
    u8  tx_push;
};
struct ethtool_coalesce {
    u32 cmd;
    u32 rx_coalesce_usecs;
    u32 rx_max_coalesced_frames;
    u32 rx_coalesce_usecs_irq;
    u32 rx_max_coalesced_frames_irq;
    u32 tx_coalesce_usecs;
    u32 tx_max_coalesced_frames;
    u32 tx_coalesce_usecs_irq;
    u32 tx_max_coalesced_frames_irq;
    u32 use_adaptive_rx_coalesce;
    u32 use_adaptive_tx_coalesce;
};
struct kernel_ethtool_coalesce { int dummy; };
#define ETHTOOL_COALESCE_RX_USECS BIT(0)
#define ETHTOOL_COALESCE_RX_MAX_FRAMES BIT(1)
#define ETHTOOL_COALESCE_RX_USECS_IRQ BIT(2)
#define ETHTOOL_COALESCE_RX_MAX_FRAMES_IRQ BIT(3)
#define ETHTOOL_COALESCE_USE_ADAPTIVE_RX   BIT(8)
#define ETHTOOL_COALESCE_USE_ADAPTIVE_TX   BIT(9)
#define ETH_RSS_HASH_TOP       1
#define ETH_RSS_HASH_NO_CHANGE 0
#define TCP_V4_FLOW 0x01
#define UDP_V4_FLOW 0x02
#define TCP_V6_FLOW 0x05
#define UDP_V6_FLOW 0x06
#define IPV4_FLOW   0x10
#define IPV6_FLOW   0x11
#define RXH_L4_B_0_1 (1 << 6)
#define RXH_L4_B_2_3 (1 << 7)
#define RXH_IP_SRC   (1 << 4)
#define RXH_IP_DST   (1 << 5)
#define RXH_DISCARD  (1 << 31)
struct ethtool_rxfh_param {
    u8 hfunc;
    u32 indir_size;
    u32 *indir;
    u32 key_size;
    u8 *key;
    u32 rxfh_context;
    u8 input_xfrm;
};
struct ethtool_rxfh_fields {
    u32 flow_type;
    u32 data;
};
static inline u32 ethtool_rxfh_indir_default(u32 index, u32 n_rx_rings) { return n_rx_rings ? (index % n_rx_rings) : 0; }
static inline int ethtool_validate_speed(u32 speed) { return speed <= 400000; }
static inline int ethtool_validate_duplex(u8 duplex) { return duplex == DUPLEX_HALF || duplex == DUPLEX_FULL || duplex == DUPLEX_UNKNOWN; }
static inline int ethtool_virtdev_set_link_ksettings(struct net_device *dev, const struct ethtool_link_ksettings *cmd, u32 *dev_speed, u8 *dev_duplex) {
    (void)dev;
    if (dev_speed) *dev_speed = cmd->base.speed;
    if (dev_duplex) *dev_duplex = cmd->base.duplex;
    return 0;
}
static inline void ethtool_sprintf(u8 **data, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf((char *)(*data), ETH_GSTRING_LEN, fmt, ap);
    va_end(ap);
    *data += ETH_GSTRING_LEN;
}
#define ETHTOOL_COALESCE_TX_USECS BIT(4)
#define ETHTOOL_COALESCE_TX_MAX_FRAMES BIT(5)
#define ETHTOOL_COALESCE_USECS (ETHTOOL_COALESCE_RX_USECS | ETHTOOL_COALESCE_TX_USECS)
#define ETHTOOL_COALESCE_MAX_FRAMES (ETHTOOL_COALESCE_RX_MAX_FRAMES | ETHTOOL_COALESCE_TX_MAX_FRAMES)
struct ethtool_keee {
    __ETHTOOL_DECLARE_LINK_MODE_MASK(supported);
    __ETHTOOL_DECLARE_LINK_MODE_MASK(advertised);
    __ETHTOOL_DECLARE_LINK_MODE_MASK(lp_advertised);
    u32 tx_lpi_timer;
    bool tx_lpi_enabled;
    bool eee_active;
    bool eee_enabled;
};
struct ethtool_pause_stats {
    u64 tx_pause_frames;
    u64 rx_pause_frames;
};
struct ethtool_eth_mac_stats {
    u64 FramesTransmittedOK;
    u64 SingleCollisionFrames;
    u64 MultipleCollisionFrames;
    u64 FramesReceivedOK;
    u64 FrameCheckSequenceErrors;
    u64 AlignmentErrors;
    u64 OctetsTransmittedOK;
    u64 FramesWithDeferredXmissions;
    u64 LateCollisions;
    u64 FramesAbortedDueToXSColls;
    u64 FramesLostDueToIntMACXmitError;
    u64 CarrierSenseErrors;
    u64 OctetsReceivedOK;
    u64 FramesLostDueToIntMACRcvError;
    u64 MulticastFramesXmittedOK;
    u64 BroadcastFramesXmittedOK;
    u64 FramesWithExcessiveDeferral;
    u64 MulticastFramesReceivedOK;
    u64 BroadcastFramesReceivedOK;
    u64 InRangeLengthErrors;
    u64 OutOfRangeLengthField;
    u64 FrameTooLongErrors;
};
struct ethtool_eth_ctrl_stats {
    u64 MACControlFramesTransmitted;
    u64 MACControlFramesReceived;
    u64 UnsupportedOpcodesReceived;
};
struct kernel_ethtool_ts_info {
    u32 cmd;
    u32 so_timestamping;
    int phc_index;
    u32 tx_types;
    u32 rx_filters;
};
static inline int ethtool_op_get_ts_info(struct net_device *dev, struct kernel_ethtool_ts_info *info) {
    (void)dev; if (info) memset(info, 0, sizeof(*info)); return 0;
}
struct ethtool_pauseparam {
    u32 cmd;
    u32 autoneg;
    u32 rx_pause;
    u32 tx_pause;
};
struct ethtool_channels {
    u32 cmd;
    u32 max_rx, max_tx, max_other, max_combined;
    u32 rx_count, tx_count, other_count, combined_count;
};
struct ethtool_stats { u32 cmd; u32 n_stats; };
struct ethtool_eeprom {
    u32 cmd;
    u32 magic;
    u32 offset;
    u32 len;
};
struct netlink_ext_ack { const char *_msg; };
enum ethtool_phys_id_state {
    ETHTOOL_ID_INACTIVE,
    ETHTOOL_ID_ACTIVE,
    ETHTOOL_ID_ON,
    ETHTOOL_ID_OFF,
};
struct ethtool_ops {
    u32 supported_coalesce_params;
    u32 supported_ring_params;
    void (*get_drvinfo)(struct net_device *dev, struct ethtool_drvinfo *info);
    int  (*get_regs_len)(struct net_device *dev);
    void (*get_regs)(struct net_device *dev, struct ethtool_regs *regs, void *p);
    void (*get_wol)(struct net_device *dev, struct ethtool_wolinfo *wol);
    int  (*set_wol)(struct net_device *dev, struct ethtool_wolinfo *wol);
    u32  (*get_msglevel)(struct net_device *dev);
    void (*set_msglevel)(struct net_device *dev, u32 value);
    int  (*nway_reset)(struct net_device *dev);
    u32  (*get_link)(struct net_device *dev);
    int  (*get_eeprom_len)(struct net_device *dev);
    int  (*get_eeprom)(struct net_device *dev, struct ethtool_eeprom *eeprom, u8 *bytes);
    int  (*set_eeprom)(struct net_device *dev, struct ethtool_eeprom *eeprom, u8 *bytes);
    int  (*get_coalesce)(struct net_device *dev, struct ethtool_coalesce *ec, struct kernel_ethtool_coalesce *kec, struct netlink_ext_ack *extack);
    int  (*set_coalesce)(struct net_device *dev, struct ethtool_coalesce *ec, struct kernel_ethtool_coalesce *kec, struct netlink_ext_ack *extack);
    int  (*get_per_queue_coalesce)(struct net_device *dev, u32 queue, struct ethtool_coalesce *ec);
    int  (*set_per_queue_coalesce)(struct net_device *dev, u32 queue, struct ethtool_coalesce *ec);
    u32  (*get_rx_ring_count)(struct net_device *dev);
    u32  (*get_rxfh_key_size)(struct net_device *dev);
    u32  (*get_rxfh_indir_size)(struct net_device *dev);
    int  (*get_rxfh)(struct net_device *dev, struct ethtool_rxfh_param *rxfh);
    int  (*set_rxfh)(struct net_device *dev, struct ethtool_rxfh_param *rxfh, struct netlink_ext_ack *extack);
    int  (*get_rxfh_fields)(struct net_device *dev, struct ethtool_rxfh_fields *info);
    int  (*set_rxfh_fields)(struct net_device *dev, const struct ethtool_rxfh_fields *info, struct netlink_ext_ack *extack);
    void (*get_ringparam)(struct net_device *dev, struct ethtool_ringparam *ring, struct kernel_ethtool_ringparam *kring, struct netlink_ext_ack *extack);
    int  (*set_ringparam)(struct net_device *dev, struct ethtool_ringparam *ring, struct kernel_ethtool_ringparam *kring, struct netlink_ext_ack *extack);
    void (*get_pauseparam)(struct net_device *dev, struct ethtool_pauseparam *pause);
    int  (*set_pauseparam)(struct net_device *dev, struct ethtool_pauseparam *pause);
    void (*self_test)(struct net_device *dev, struct ethtool_test *test, u64 *data);
    void (*get_strings)(struct net_device *dev, u32 stringset, u8 *data);
    int  (*set_phys_id)(struct net_device *dev, enum ethtool_phys_id_state state);
    void (*get_ethtool_stats)(struct net_device *dev, struct ethtool_stats *stats, u64 *data);
    int  (*get_sset_count)(struct net_device *dev, int sset);
    void (*get_channels)(struct net_device *dev, struct ethtool_channels *ch);
    int  (*set_channels)(struct net_device *dev, struct ethtool_channels *ch);
    int  (*get_link_ksettings)(struct net_device *dev, struct ethtool_link_ksettings *cmd);
    int  (*set_link_ksettings)(struct net_device *dev, const struct ethtool_link_ksettings *cmd);
    int  (*get_eee)(struct net_device *dev, struct ethtool_keee *eee);
    int  (*set_eee)(struct net_device *dev, struct ethtool_keee *eee);
    int  (*get_ts_info)(struct net_device *dev, struct kernel_ethtool_ts_info *info);
    void (*get_pause_stats)(struct net_device *dev, struct ethtool_pause_stats *pause_stats);
    void (*get_eth_mac_stats)(struct net_device *dev, struct ethtool_eth_mac_stats *mac_stats);
    void (*get_eth_ctrl_stats)(struct net_device *dev, struct ethtool_eth_ctrl_stats *ctrl_stats);
    int  (*reset)(struct net_device *dev, u32 *flags);
};
static inline u32 ethtool_op_get_link(struct net_device *dev) { return netif_carrier_ok(dev) ? 1 : 0; }
static inline void ethtool_puts(u8 **data, const char *str) {
    strscpy_pad((char *)(*data), str, ETH_GSTRING_LEN);
    *data += ETH_GSTRING_LEN;
}

/* MII helper library */
struct mii_if_info {
    int phy_id;
    int advertising;
    int phy_id_mask;
    int reg_num_mask;
    unsigned int full_duplex : 1;
    unsigned int force_media : 1;
    unsigned int supports_gmii : 1;
    struct net_device *dev;
    int (*mdio_read)(struct net_device *dev, int phy_id, int location);
    void (*mdio_write)(struct net_device *dev, int phy_id, int location, int val);
};

int mii_link_ok(struct mii_if_info *mii);
int mii_nway_restart(struct mii_if_info *mii);
void mii_check_link(struct mii_if_info *mii);
unsigned int mii_check_media(struct mii_if_info *mii, unsigned int ok_to_print, unsigned int init_media);
int generic_mii_ioctl(struct mii_if_info *mii_if, struct mii_ioctl_data *mii_data, int cmd, unsigned int *duplex_changed);
void mii_ethtool_get_link_ksettings(struct mii_if_info *mii, struct ethtool_link_ksettings *cmd);
int  mii_ethtool_set_link_ksettings(struct mii_if_info *mii, const struct ethtool_link_ksettings *cmd);
#define ETHTOOL_GSET  0x00000001
struct ethtool_cmd {
    u32 cmd;
    u32 supported;
    u32 advertising;
    u16 speed;
    u8  duplex;
    u8  port;
    u8  phy_address;
    u8  transceiver;
    u8  autoneg;
    u16 speed_hi;
};
static inline void ethtool_cmd_speed_set(struct ethtool_cmd *ep, u32 speed) {
    ep->speed = (u16)speed;
    ep->speed_hi = (u16)(speed >> 16);
}
static inline u32 ethtool_cmd_speed(const struct ethtool_cmd *ep) {
    return ((u32)ep->speed_hi << 16) | ep->speed;
}
static inline int mii_ethtool_gset(struct mii_if_info *mii, struct ethtool_cmd *ecmd) {
    if (!ecmd) return -EINVAL;
    ethtool_cmd_speed_set(ecmd, SPEED_100);
    ecmd->duplex = (mii && mii->full_duplex) ? DUPLEX_FULL : DUPLEX_HALF;
    ecmd->port = PORT_MII;
    ecmd->autoneg = AUTONEG_ENABLE;
    return 0;
}
static inline int mii_ethtool_sset(struct mii_if_info *mii, struct ethtool_cmd *ecmd) {
    (void)mii; (void)ecmd; return 0;
}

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
typedef struct wait_queue_head { int dummy; spinlock_t lock; } wait_queue_head_t;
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
    (void)wait_for_completion_timeout(x, 5 * HZ);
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
#define PCI_IRQ_AFFINITY  (1 << 3)
#define PCI_IRQ_ALL_TYPES (PCI_IRQ_LEGACY | PCI_IRQ_MSI | PCI_IRQ_MSIX)
static inline int  pcim_enable_device(struct pci_dev *pdev) { return pci_enable_device(pdev); }
static inline int  pcim_iomap_regions(struct pci_dev *pdev, int mask, const char *name) {
    (void)pdev; (void)mask; (void)name; return 0;
}
void __iomem * const *pcim_iomap_table(struct pci_dev *pdev);
static inline int  pci_alloc_irq_vectors(struct pci_dev *dev, unsigned int min_v, unsigned int max_v, unsigned int flags) {
    (void)dev; (void)min_v; (void)max_v;
    return (flags & PCI_IRQ_LEGACY) ? 1 : -ENOSPC;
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
u32 ether_crc(int length, unsigned char *data);
u32 crc32_be(u32 crc, unsigned char const *p, size_t len);

#endif /* UEFI_DRIVERS_LINUX_COMPAT_H */
