#include "dde_host.h"
#include "dde_linux_compat.h"
#include "dde_mac80211.h"
#include <linux/scatterlist.h>

/* --------------------------------------------------------------------------
 * Global DDE runtime state (single-threaded UEFI Boot Services environment)
 * -------------------------------------------------------------------------- */
static const struct dde_host_ops *g_ops = NULL;

static const dde_initcall_t __dde_init_sentinel
    __attribute__((used, section("dde_initcalls"), aligned(8))) = NULL;
static const dde_exitcall_t __dde_exit_sentinel
    __attribute__((used, section("dde_exitcalls"), aligned(8))) = NULL;

extern const dde_initcall_t __start_dde_initcalls[] __attribute__((visibility("hidden")));
extern const dde_initcall_t __stop_dde_initcalls[]  __attribute__((visibility("hidden")));
extern const dde_exitcall_t __start_dde_exitcalls[] __attribute__((visibility("hidden")));
extern const dde_exitcall_t __stop_dde_exitcalls[]  __attribute__((visibility("hidden")));

#define MAX_PCI_DRIVERS 8
#define MAX_IRQ_SLOTS   8
#define MAX_TIMERS      32
#define MAX_WORKS       64
#define MAX_NAPIS       8
#define MAX_TASKLETS    16
#define MAX_KTHREADS      8
#define MAX_TRACKED_PAGES 8192
#define PAGE_HASH_BITS    14
#define PAGE_HASH_SIZE    (1u << PAGE_HASH_BITS)
#define PAGE_HASH_MASK    (PAGE_HASH_SIZE - 1u)

volatile unsigned long jiffies = 0;

extern void dde_fiber_switch(void **from_sp, void *to_sp);
extern void dde_fiber_trampoline(void);

static struct task_struct *g_kthreads[MAX_KTHREADS];
static void *g_main_sp = NULL;
static struct task_struct *g_current_kthread = NULL;

struct dde_page_hash_slot {
    uintptr_t    pfn;
    struct page *pg;
};
static struct dde_page_hash_slot g_page_hash[PAGE_HASH_SIZE];
static size_t g_num_tracked_pages = 0;

static inline size_t dde_pfn_hash(uintptr_t pfn) {
    return (size_t)(((uint64_t)pfn * 0x9e3779b97f4a7c15ULL) >> (64 - PAGE_HASH_BITS));
}

static void page_hash_insert(uintptr_t pfn, struct page *pg) {
    size_t idx = dde_pfn_hash(pfn);
    while (g_page_hash[idx].pg != NULL) {
        if (g_page_hash[idx].pfn == pfn) {
            g_page_hash[idx].pg = pg;
            return;
        }
        idx = (idx + 1u) & PAGE_HASH_MASK;
    }
    g_page_hash[idx].pfn = pfn;
    g_page_hash[idx].pg = pg;
    g_num_tracked_pages++;
}

static void page_hash_remove(uintptr_t pfn, const struct page *pg) {
    size_t idx = dde_pfn_hash(pfn);
    while (g_page_hash[idx].pg != NULL) {
        if (g_page_hash[idx].pfn == pfn && g_page_hash[idx].pg == pg) {
            g_page_hash[idx].pg = NULL;
            g_page_hash[idx].pfn = 0;
            if (g_num_tracked_pages > 0) g_num_tracked_pages--;
            size_t hole = idx;
            size_t j = (hole + 1u) & PAGE_HASH_MASK;
            while (g_page_hash[j].pg != NULL) {
                size_t k = dde_pfn_hash(g_page_hash[j].pfn);
                if (((j - k) & PAGE_HASH_MASK) >= ((j - hole) & PAGE_HASH_MASK)) {
                    g_page_hash[hole] = g_page_hash[j];
                    g_page_hash[j].pg = NULL;
                    g_page_hash[j].pfn = 0;
                    hole = j;
                }
                j = (j + 1u) & PAGE_HASH_MASK;
            }
            return;
        }
        idx = (idx + 1u) & PAGE_HASH_MASK;
    }
}

static struct tasklet_struct *g_tasklets[MAX_TASKLETS];
static void __iomem *g_pcim_iomap[6];

static struct pci_driver *g_pci_drivers[MAX_PCI_DRIVERS];

struct dde_irq_slot {
    bool          used;
    unsigned int  irq;
    irq_handler_t handler;
    irq_handler_t thread_fn;
    void         *dev_id;
    bool          disabled;
};
static struct dde_irq_slot g_irqs[MAX_IRQ_SLOTS];

static struct timer_list *g_timers[MAX_TIMERS];

static struct work_struct *g_works[MAX_WORKS];
static int g_num_works = 0;

static struct napi_struct *g_napis[MAX_NAPIS];

static struct pci_dev    g_active_pdev;
static struct pci_driver *g_active_drv = NULL;
static struct net_device *g_active_netdev = NULL;
static bool g_probed = false;
static bool (*g_rx_interceptor)(const uint8_t *frame, size_t len) = NULL;

/* Optional mac80211 + sim80211 weak defaults (overridden strongly when linked into Wi-Fi .rdrv).
 * Defining weak defaults here keeps e1000.rdrv 100% free of R_X86_64_GLOB_DAT relocations. */
__attribute__((weak)) bool    dde_is_wifi_module(void) { return false; }
__attribute__((weak)) bool    dde_mac80211_has_hw(void) { return false; }
__attribute__((weak)) int32_t dde_mac80211_open(void) { return -ENODEV; }
__attribute__((weak)) void    dde_mac80211_close(void) {}
__attribute__((weak)) int32_t dde_mac80211_get_mac(uint8_t out_mac[6]) { (void)out_mac; return -ENODEV; }
__attribute__((weak)) int32_t dde_mac80211_link_up(void) { return 0; }
__attribute__((weak)) int32_t dde_mac80211_tx_eth(const uint8_t *f, size_t l) { (void)f; (void)l; return -ENODEV; }
__attribute__((weak)) int32_t dde_mac80211_scan(struct dde_wifi_bss *o, size_t m) { (void)o; (void)m; return -EOPNOTSUPP; }
__attribute__((weak)) int32_t dde_mac80211_connect(const uint8_t *s, size_t sl, const uint8_t *p, size_t pl) {
    (void)s; (void)sl; (void)p; (void)pl; return -EOPNOTSUPP;
}
__attribute__((weak)) int32_t dde_mac80211_disconnect(void) { return -EOPNOTSUPP; }
__attribute__((weak)) int32_t dde_mac80211_status(struct dde_wifi_status *o) { (void)o; return -EOPNOTSUPP; }
__attribute__((weak)) int     dde_post_probe_attach_sim80211(const u8 mac[6]) { (void)mac; return 0; }

/* Optional VFS weak defaults (overridden strongly when linked into filesystem .udrv). */
__attribute__((weak)) bool        dde_is_fs_module(void) { return false; }
__attribute__((weak)) const char *dde_vfs_fs_name(void) { return ""; }
__attribute__((weak)) int32_t     dde_vfs_mount(uint32_t flags) { (void)flags; return -EOPNOTSUPP; }
__attribute__((weak)) void        dde_vfs_unmount(void) {}
__attribute__((weak)) int32_t     dde_vfs_stat(const char *p, struct dde_fs_stat *s) { (void)p; (void)s; return -EOPNOTSUPP; }
__attribute__((weak)) int32_t     dde_vfs_readdir(const char *p, struct dde_fs_dirent *e, size_t m, size_t o) {
    (void)p; (void)e; (void)m; (void)o; return -EOPNOTSUPP;
}
__attribute__((weak)) int64_t     dde_vfs_read(const char *p, uint64_t o, void *b, size_t l) {
    (void)p; (void)o; (void)b; (void)l; return -EOPNOTSUPP;
}
__attribute__((weak)) int32_t     dde_vfs_readlink(const char *p, char *b, size_t c) {
    (void)p; (void)b; (void)c; return -EOPNOTSUPP;
}

int32_t dde_host_block_info(uint64_t *out_byte_size, uint32_t *out_block_size) {
    if (!g_ops || !(g_ops->flags & DDE_HOST_FLAG_BLOCK_IO) || !g_ops->block_info) {
        return -ENODEV;
    }
    return g_ops->block_info(g_ops->ctx, out_byte_size, out_block_size);
}

int32_t dde_host_block_read(uint64_t byte_offset, void *buf, size_t len) {
    if (!g_ops || !(g_ops->flags & DDE_HOST_FLAG_BLOCK_IO) || !g_ops->block_read) {
        return -ENODEV;
    }
    return g_ops->block_read(g_ops->ctx, byte_offset, buf, len);
}

int32_t dde_host_block_write(uint64_t byte_offset, const void *buf, size_t len) {
    if (!g_ops || !(g_ops->flags & DDE_HOST_FLAG_BLOCK_IO) || !g_ops->block_write) {
        return -EROFS;
    }
    return g_ops->block_write(g_ops->ctx, byte_offset, buf, len);
}

void dde_core_set_rx_interceptor(bool (*fn)(const uint8_t *frame, size_t len)) {
    g_rx_interceptor = fn;
}

void dde_host_deliver_rx(const uint8_t *frame, size_t len) {
    if (g_ops && g_ops->rx_packet && frame && len >= ETH_HLEN) {
        g_ops->rx_packet(g_ops->ctx, frame, len);
    }
}

static void dde_log_raw(uint32_t level, const char *s, size_t len) {
    if (g_ops && g_ops->log && len > 0) {
        g_ops->log(g_ops->ctx, level, s, len);
    }
}

void dde_bug(const char *file, int line) {
    printk("DDE BUG at %s:%d\n", file ? file : "?", line);
}

void dde_warn(const char *file, int line) {
    printk("DDE WARN at %s:%d\n", file ? file : "?", line);
}

/* --------------------------------------------------------------------------
 * Standard freestanding memory/string/formatting functions
 * -------------------------------------------------------------------------- */
void *memcpy(void *dst, const void *src, size_t n) {
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    while (n--) *d++ = *s++;
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    u8 *d = (u8 *)dst;
    const u8 *s = (const u8 *)src;
    if (d < s) {
        while (n--) *d++ = *s++;
    } else if (d > s) {
        d += n;
        s += n;
        while (n--) *--d = *--s;
    }
    return dst;
}

void *memset(void *dst, int c, size_t n) {
    u8 *d = (u8 *)dst;
    while (n--) *d++ = (u8)c;
    return dst;
}

int memcmp(const void *a, const void *b, size_t n) {
    const u8 *pa = (const u8 *)a;
    const u8 *pb = (const u8 *)b;
    while (n--) {
        if (*pa != *pb) return (int)*pa - (int)*pb;
        pa++;
        pb++;
    }
    return 0;
}

size_t strlen(const char *s) {
    size_t n = 0;
    while (s && s[n]) n++;
    return n;
}

size_t strnlen(const char *s, size_t maxlen) {
    size_t n = 0;
    while (s && n < maxlen && s[n]) n++;
    return n;
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

int strncmp(const char *a, const char *b, size_t n) {
    while (n && *a && *a == *b) { a++; b++; n--; }
    return n ? (int)(unsigned char)*a - (int)(unsigned char)*b : 0;
}

char *strcpy(char *dst, const char *src) {
    char *r = dst;
    while ((*dst++ = *src++) != 0) {}
    return r;
}

char *strncpy(char *dst, const char *src, size_t n) {
    char *r = dst;
    while (n && (*dst = *src)) { dst++; src++; n--; }
    while (n--) *dst++ = '\0';
    return r;
}

ssize_t strscpy(char *dst, const char *src, size_t count) {
    if (count == 0) return -E2BIG;
    size_t i = 0;
    while (i + 1 < count && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
    return src[i] ? -E2BIG : (ssize_t)i;
}

ssize_t strscpy_pad(char *dst, const char *src, size_t count) {
    ssize_t r = strscpy(dst, src, count);
    if (r >= 0 && (size_t)r + 1 < count) {
        memset(dst + r + 1, 0, count - (size_t)r - 1);
    }
    return r;
}

char *strchr(const char *s, int c) {
    while (*s) {
        if (*s == (char)c) return (char *)s;
        s++;
    }
    return c == 0 ? (char *)s : NULL;
}

static void fmt_put(char *buf, size_t size, size_t *pos, char ch) {
    if (*pos + 1 < size) buf[*pos] = ch;
    (*pos)++;
}

static void fmt_str(char *buf, size_t size, size_t *pos, const char *s) {
    if (!s) s = "(null)";
    while (*s) fmt_put(buf, size, pos, *s++);
}

#define DDE_FMT_MAX_WIDTH 4096

static void fmt_uint_sign(char *buf, size_t size, size_t *pos, u64 v, int base,
                          bool upper, int width, char pad, bool neg) {
    char tmp[32];
    const char *digits = upper ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;
    if (width > DDE_FMT_MAX_WIDTH) width = DDE_FMT_MAX_WIDTH;
    if (v == 0) {
        tmp[n++] = '0';
    } else {
        while (v && n < (int)sizeof(tmp)) {
            tmp[n++] = digits[v % (u64)base];
            v /= (u64)base;
        }
    }
    int total = n + (neg ? 1 : 0);
    if (neg && pad == '0') fmt_put(buf, size, pos, '-');
    for (int p = total; p < width; p++) fmt_put(buf, size, pos, pad);
    if (neg && pad != '0') fmt_put(buf, size, pos, '-');
    while (n--) fmt_put(buf, size, pos, tmp[n]);
}

static void fmt_uint(char *buf, size_t size, size_t *pos, u64 v, int base, bool upper, int width, char pad) {
    fmt_uint_sign(buf, size, pos, v, base, upper, width, pad, false);
}

static void fmt_mac(char *buf, size_t size, size_t *pos, const u8 m[6]) {
    for (int i = 0; i < 6; i++) {
        if (i) fmt_put(buf, size, pos, ':');
        fmt_uint(buf, size, pos, m[i], 16, false, 2, '0');
    }
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    size_t pos = 0;
    if (!fmt) return 0;
    while (*fmt) {
        if (*fmt != '%') { fmt_put(buf, size, &pos, *fmt++); continue; }
        fmt++;
        char pad = ' ';
        int width = 0, prec = -1, lcnt = 0;
        while (*fmt == '0' || *fmt == '-' || *fmt == '+' || *fmt == ' ' || *fmt == '#') {
            if (*fmt++ == '0') pad = '0';
        }
        if (*fmt == '*') {
            width = va_arg(ap, int);
            if (width < 0) width = 0;
            if (width > DDE_FMT_MAX_WIDTH) width = DDE_FMT_MAX_WIDTH;
            fmt++;
        } else {
            while (*fmt >= '0' && *fmt <= '9') {
                int d = *fmt++ - '0';
                if (width < DDE_FMT_MAX_WIDTH) {
                    width = width * 10 + d;
                    if (width > DDE_FMT_MAX_WIDTH) width = DDE_FMT_MAX_WIDTH;
                }
            }
        }
        if (*fmt == '.') {
            fmt++;
            if (*fmt == '*') {
                prec = va_arg(ap, int);
                if (prec < 0) prec = 0;
                if (prec > DDE_FMT_MAX_WIDTH) prec = DDE_FMT_MAX_WIDTH;
                fmt++;
            } else {
                prec = 0;
                while (*fmt >= '0' && *fmt <= '9') {
                    int d = *fmt++ - '0';
                    if (prec < DDE_FMT_MAX_WIDTH) {
                        prec = prec * 10 + d;
                        if (prec > DDE_FMT_MAX_WIDTH) prec = DDE_FMT_MAX_WIDTH;
                    }
                }
            }
        }
        while (*fmt == 'l' || *fmt == 'h' || *fmt == 'z') {
            if (*fmt == 'l' || *fmt == 'z') lcnt++;
            fmt++;
        }
        char spec = *fmt ? *fmt++ : '\0';
        switch (spec) {
        case '%': fmt_put(buf, size, &pos, '%'); break;
        case 'c': fmt_put(buf, size, &pos, (char)va_arg(ap, int)); break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            if (prec >= 0) {
                for (int k = 0; k < prec && s[k]; k++) fmt_put(buf, size, &pos, s[k]);
            } else {
                fmt_str(buf, size, &pos, s);
            }
            break;
        }
        case 'd': case 'i': {
            s64 v = (lcnt >= 2) ? (s64)va_arg(ap, long long)
                  : (lcnt == 1) ? (s64)va_arg(ap, long)
                  : (s64)va_arg(ap, int);
            bool neg = (v < 0);
            u64 uv = neg ? ((u64)(-(v + 1)) + 1ULL) : (u64)v;
            fmt_uint_sign(buf, size, &pos, uv, 10, false, width, pad, neg);
            break;
        }
        case 'u': case 'x': case 'X': {
            u64 v = (lcnt >= 2) ? (u64)va_arg(ap, unsigned long long)
                  : (lcnt == 1) ? (u64)va_arg(ap, unsigned long)
                  : (u64)va_arg(ap, unsigned int);
            fmt_uint(buf, size, &pos, v, spec == 'u' ? 10 : 16, spec == 'X', width, pad);
            break;
        }
        case 'p': {
            const void *ptr = va_arg(ap, const void *);
            if (*fmt == 'M') {
                fmt++;
                if (!ptr) fmt_str(buf, size, &pos, "(null)");
                else fmt_mac(buf, size, &pos, (const u8 *)ptr);
            } else if (*fmt == 'V') {
                fmt++;
                if (!ptr) {
                    fmt_str(buf, size, &pos, "(null)");
                } else {
                    const struct va_format *vaf = (const struct va_format *)ptr;
                    if (vaf->fmt && vaf->va) {
                        char tmp[256];
                        va_list cp;
                        va_copy(cp, *vaf->va);
                        vsnprintf(tmp, sizeof(tmp), vaf->fmt, cp);
                        va_end(cp);
                        fmt_str(buf, size, &pos, tmp);
                    }
                }
            } else if (*fmt == 'h') {
                fmt++;
                char sep = ' ';
                if (*fmt == 'N') { sep = 0; fmt++; }
                else if (*fmt == 'C') { sep = ':'; fmt++; }
                else if (*fmt == 'D') { sep = '-'; fmt++; }
                int n = width > 0 ? width : 1;
                if (n > 64) n = 64;
                if (!ptr) { fmt_str(buf, size, &pos, "(null)"); }
                else {
                    const u8 *bytes = (const u8 *)ptr;
                    for (int bi = 0; bi < n; bi++) {
                        if (bi && sep) fmt_put(buf, size, &pos, sep);
                        fmt_uint(buf, size, &pos, bytes[bi], 16, false, 2, '0');
                    }
                }
            } else if (*fmt == 'U') {
                fmt++;
                if (*fmt == 'b' || *fmt == 'l' || *fmt == 'B' || *fmt == 'L') fmt++;
                if (!ptr) { fmt_str(buf, size, &pos, "(null)"); }
                else {
                    const u8 *u = (const u8 *)ptr;
                    for (int bi = 0; bi < 16; bi++) {
                        if (bi == 4 || bi == 6 || bi == 8 || bi == 10) fmt_put(buf, size, &pos, '-');
                        fmt_uint(buf, size, &pos, u[bi], 16, false, 2, '0');
                    }
                }
            } else if (*fmt == 'g') {
                fmt++;
                fmt_str(buf, size, &pos, ptr ? "/dev/uefi0" : "(null)");
            } else if (*fmt == 'I' && fmt[1] == '4') {
                fmt += 2;
                if (!ptr) { fmt_str(buf, size, &pos, "(null)"); }
                else {
                    const u8 *ip = (const u8 *)ptr;
                    for (int bi = 0; bi < 4; bi++) {
                        if (bi) fmt_put(buf, size, &pos, '.');
                        fmt_uint(buf, size, &pos, ip[bi], 10, false, 0, '0');
                    }
                }
            } else {
                if (*fmt == 's' || *fmt == 'S' || *fmt == 'B' || *fmt == 'f' || *fmt == 'F') fmt++;
                fmt_str(buf, size, &pos, "0x");
                fmt_uint(buf, size, &pos, (u64)(uintptr_t)ptr, 16, false, 0, '0');
            }
            break;
        }
        default:
            fmt_put(buf, size, &pos, '%');
            if (spec) fmt_put(buf, size, &pos, spec);
            break;
        }
    }
    if (size > 0) buf[pos < size ? pos : size - 1] = '\0';
    return (int)pos;
}

int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return r;
}

int scnprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    if (size == 0) return 0;
    return r >= (int)size ? (int)size - 1 : r;
}

int sprintf(char *buf, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(buf, 4096, fmt, ap);
    va_end(ap);
    return r;
}

int printk(const char *fmt, ...) {
    char line[256];
    va_list ap;
    va_start(ap, fmt);
    int r = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    size_t len = (r < 0) ? 0 : ((size_t)r < sizeof(line) ? (size_t)r : sizeof(line) - 1);
    dde_log_raw(DDE_LOG_INFO, line, len);
    return r;
}

/* --------------------------------------------------------------------------
 * Allocators (kmalloc / vmalloc / pages / DMA)
 * -------------------------------------------------------------------------- */
struct dde_alloc_hdr {
    void  *raw;
    size_t size;
    size_t magic;
};
#define DDE_ALLOC_MAGIC 0x444445414c4c4f43ULL

void *kmalloc(size_t size, gfp_t flags) {
    if (!g_ops || !g_ops->alloc_pool) return NULL;
    if (size == 0) size = 16;
    size_t align = 64;
    if (size > 64 && size <= PAGE_SIZE && (size & (size - 1)) == 0) {
        align = size;
    }
    if (size > SIZE_MAX - align - sizeof(struct dde_alloc_hdr)) return NULL;
    size_t total = size + align + sizeof(struct dde_alloc_hdr);
    void *raw = g_ops->alloc_pool(g_ops->ctx, total, align);
    if (!raw) return NULL;
    uintptr_t p_addr = ((uintptr_t)raw + sizeof(struct dde_alloc_hdr) + align - 1u) & ~(align - 1u);
    void *p = (void *)p_addr;
    struct dde_alloc_hdr *hdr = ((struct dde_alloc_hdr *)p) - 1;
    hdr->raw = raw;
    hdr->size = size;
    hdr->magic = DDE_ALLOC_MAGIC;
    if (flags & __GFP_ZERO) memset(p, 0, size);
    return p;
}

void *kzalloc(size_t size, gfp_t flags) { return kmalloc(size, flags | __GFP_ZERO); }
void *kcalloc(size_t n, size_t size, gfp_t flags) {
    if (n != 0 && size > SIZE_MAX / n) return NULL;
    return kzalloc(n * size, flags);
}
void *kmalloc_array(size_t n, size_t size, gfp_t flags) {
    if (n != 0 && size > SIZE_MAX / n) return NULL;
    return kmalloc(n * size, flags);
}

void *krealloc(const void *p, size_t new_size, gfp_t flags) {
    if (!p) return kmalloc(new_size, flags);
    if (new_size == 0) { kfree(p); return NULL; }
    const struct dde_alloc_hdr *hdr = ((const struct dde_alloc_hdr *)p) - 1;
    if (hdr->magic != DDE_ALLOC_MAGIC) return NULL;
    void *np = kmalloc(new_size, flags);
    if (!np) return NULL;
    size_t copy_len = hdr->size < new_size ? hdr->size : new_size;
    memcpy(np, p, copy_len);
    kfree(p);
    return np;
}

void kfree(const void *ptr) {
    if (!ptr || !g_ops || !g_ops->free_pool) return;
    struct dde_alloc_hdr *hdr = ((struct dde_alloc_hdr *)ptr) - 1;
    if (hdr->magic == DDE_ALLOC_MAGIC) {
        void *raw = hdr->raw;
        hdr->magic = 0;
        g_ops->free_pool(g_ops->ctx, raw);
    }
}

size_t ksize(const void *ptr) {
    if (!ptr) return 0;
    const struct dde_alloc_hdr *hdr = ((const struct dde_alloc_hdr *)ptr) - 1;
    return hdr->magic == DDE_ALLOC_MAGIC ? hdr->size : 0;
}

void *vmalloc(unsigned long size) { return kmalloc((size_t)size, GFP_KERNEL); }
void *vzalloc(unsigned long size) { return kzalloc((size_t)size, GFP_KERNEL); }
void *kvcalloc(size_t n, size_t size, gfp_t flags) { return kcalloc(n, size, flags); }
void *kvzalloc(size_t size, gfp_t flags) { return kzalloc(size, flags); }
void  vfree(const void *addr) { kfree(addr); }
void  kvfree(const void *addr) { kfree(addr); }

struct page *alloc_pages(gfp_t gfp_mask, unsigned int order) {
    if (!g_ops || !g_ops->alloc_pages) return NULL;
    size_t npages = (size_t)1u << order;
    if (g_num_tracked_pages + npages > MAX_TRACKED_PAGES) return NULL;
    void *mem = g_ops->alloc_pages(g_ops->ctx, npages);
    if (!mem) return NULL;
    struct page *pg = (struct page *)kzalloc(sizeof(*pg), gfp_mask);
    if (!pg) {
        g_ops->free_pages(g_ops->ctx, mem, npages);
        return NULL;
    }
    pg->virt_addr = mem;
    pg->order = order;
    atomic_set(&pg->_refcount, 1);
    uintptr_t base_pfn = (uintptr_t)mem >> PAGE_SHIFT;
    for (size_t k = 0; k < npages; k++) {
        page_hash_insert(base_pfn + k, pg);
    }
    return pg;
}

void __free_pages(struct page *page, unsigned int order) {
    if (!page) return;
    if (page->virt_addr) {
        size_t npages = (size_t)1u << order;
        uintptr_t base_pfn = (uintptr_t)page->virt_addr >> PAGE_SHIFT;
        for (size_t k = 0; k < npages; k++) {
            page_hash_remove(base_pfn + k, page);
        }
        if (g_ops && g_ops->free_pages) {
            g_ops->free_pages(g_ops->ctx, page->virt_addr, npages);
        }
    }
    kfree(page);
}

void *alloc_pages_exact(size_t size, gfp_t gfp_mask) {
    if (!g_ops || !g_ops->alloc_pages) return NULL;
    size_t npages = DIV_ROUND_UP(size, PAGE_SIZE);
    if (npages == 0) npages = 1;
    void *mem = g_ops->alloc_pages(g_ops->ctx, npages);
    if (mem && (gfp_mask & __GFP_ZERO)) memset(mem, 0, npages * PAGE_SIZE);
    return mem;
}

void free_pages_exact(void *virt, size_t size) {
    if (!virt || !g_ops || !g_ops->free_pages) return;
    size_t npages = DIV_ROUND_UP(size, PAGE_SIZE);
    if (npages == 0) npages = 1;
    g_ops->free_pages(g_ops->ctx, virt, npages);
}

struct page *virt_to_head_page(const void *x) {
    if (!x) return NULL;
    uintptr_t pfn = (uintptr_t)x >> PAGE_SHIFT;
    size_t idx = dde_pfn_hash(pfn);
    while (g_page_hash[idx].pg != NULL) {
        if (g_page_hash[idx].pfn == pfn) return g_page_hash[idx].pg;
        idx = (idx + 1u) & PAGE_HASH_MASK;
    }
    return NULL;
}

struct page *page_pool_dev_alloc_frag(struct page_pool *pool, u32 *offset, u32 size) {
    unsigned int order = get_order(size > PAGE_SIZE ? size : PAGE_SIZE);
    struct page *pg = alloc_pages(GFP_ATOMIC, order);
    if (!pg) return NULL;
    pg->pp = pool;
    if (offset) *offset = 0;
    return pg;
}

void page_pool_put_full_page(struct page_pool *pool, struct page *page, bool allow_direct) {
    (void)pool; (void)allow_direct;
    if (page) put_page(page);
}

void page_pool_destroy(struct page_pool *pool) {
    if (pool) kfree(pool);
}

/* IDR (integer ID -> pointer table) */
void idr_init(struct idr *idr) {
    if (!idr) return;
    idr->slots = NULL;
    idr->cap = 0;
}

void idr_destroy(struct idr *idr) {
    if (!idr) return;
    if (idr->slots) kfree(idr->slots);
    idr->slots = NULL;
    idr->cap = 0;
}

int idr_alloc(struct idr *idr, void *ptr, int start, int end, gfp_t gfp) {
    if (!idr || start < 0) return -EINVAL;
    int limit = (end > 0) ? end : 4096;
    if (limit > 8192) limit = 8192;
    if (!idr->slots || idr->cap < limit) {
        int new_cap = limit < 256 ? 256 : limit;
        void **ns = (void **)kcalloc((size_t)new_cap, sizeof(void *), gfp);
        if (!ns) return -ENOMEM;
        if (idr->slots) {
            memcpy(ns, idr->slots, (size_t)idr->cap * sizeof(void *));
            kfree(idr->slots);
        }
        idr->slots = ns;
        idr->cap = new_cap;
    }
    for (int i = start; i < limit; i++) {
        if (!idr->slots[i]) {
            idr->slots[i] = ptr ? ptr : (void *)1;
            return i;
        }
    }
    return -ENOSPC;
}

static inline void *idr_decode(void *p) {
    return p == (void *)1 ? NULL : p;
}

void *idr_remove(struct idr *idr, unsigned long id) {
    if (!idr || !idr->slots || id >= (unsigned long)idr->cap) return NULL;
    void *old = idr->slots[id];
    idr->slots[id] = NULL;
    return idr_decode(old);
}

void *idr_find(const struct idr *idr, unsigned long id) {
    if (!idr || !idr->slots || id >= (unsigned long)idr->cap) return NULL;
    return idr_decode(idr->slots[id]);
}

void *idr_get_next(struct idr *idr, int *nextid) {
    if (!idr || !idr->slots || !nextid) return NULL;
    int start = *nextid < 0 ? 0 : *nextid;
    for (int i = start; i < idr->cap; i++) {
        if (idr->slots[i]) {
            *nextid = i;
            return idr_decode(idr->slots[i]);
        }
    }
    return NULL;
}

/* Cooperative kthreads backed by dde_fiber.S */
static void dde_kthread_exit(int rc) {
    if (g_current_kthread) {
        g_current_kthread->ret = rc;
        g_current_kthread->running = false;
        g_current_kthread->woken = false;
        dde_fiber_switch(&g_current_kthread->sp, g_main_sp);
    }
}

struct task_struct *kthread_run(int (*threadfn)(void *data), void *data, const char *namefmt, ...) {
    (void)namefmt;
    if (!threadfn) return ERR_PTR(-EINVAL);
    int slot = -1;
    for (int i = 0; i < MAX_KTHREADS; i++) {
        if (!g_kthreads[i]) { slot = i; break; }
    }
    if (slot < 0) return ERR_PTR(-ENOMEM);
    struct task_struct *kt = (struct task_struct *)kzalloc(sizeof(*kt), GFP_KERNEL);
    if (!kt) return ERR_PTR(-ENOMEM);
    const size_t stack_sz = 32768;
    void *stack = kmalloc(stack_sz, GFP_KERNEL | __GFP_ZERO);
    if (!stack) {
        kfree(kt);
        return ERR_PTR(-ENOMEM);
    }
    kt->fn = threadfn;
    kt->data = data;
    kt->stack_base = stack;
    kt->ret = 0;
    kt->running = true;
    kt->parked = false;
    kt->should_stop = false;
    kt->woken = true;

    uintptr_t top = ((uintptr_t)stack + stack_sz) & ~(uintptr_t)15;
    uint64_t *sp = (uint64_t *)top;
    *(--sp) = (uint64_t)(uintptr_t)dde_fiber_trampoline; /* ret target */
    *(--sp) = 0;                                         /* rbp */
    *(--sp) = 0;                                         /* rbx */
    *(--sp) = (uint64_t)(uintptr_t)threadfn;             /* r12 */
    *(--sp) = (uint64_t)(uintptr_t)data;                 /* r13 */
    *(--sp) = (uint64_t)(uintptr_t)dde_kthread_exit;     /* r14 */
    *(--sp) = 0;                                         /* r15 */
    kt->sp = sp;

    g_kthreads[slot] = kt;
    return kt;
}

int wake_up_process(struct task_struct *p) {
    if (!p || !p->running) return 0;
    int was = p->woken ? 0 : 1;
    p->woken = true;
    return was;
}

int kthread_park(struct task_struct *k) {
    if (!k) return 0;
    k->parked = true;
    return 0;
}

void kthread_unpark(struct task_struct *k) {
    if (!k) return;
    k->parked = false;
    k->woken = true;
}

static void run_kthread(struct task_struct *kt) {
    struct task_struct *prev_kt = g_current_kthread;
    void *saved_main_sp = g_main_sp;
    g_current_kthread = kt;
    dde_fiber_switch(&g_main_sp, kt->sp);
    g_main_sp = saved_main_sp;
    g_current_kthread = prev_kt;
}

int kthread_stop(struct task_struct *k) {
    if (!k) return 0;
    k->should_stop = true;
    k->parked = false;
    k->woken = true;
    for (int i = 0; i < 64 && k->running; i++) run_kthread(k);
    int ret = k->ret;
    for (int i = 0; i < MAX_KTHREADS; i++) {
        if (g_kthreads[i] == k) g_kthreads[i] = NULL;
    }
    if (k->stack_base) kfree(k->stack_base);
    kfree(k);
    return ret;
}

bool kthread_should_stop(void) {
    return g_current_kthread ? g_current_kthread->should_stop : true;
}

bool kthread_should_park(void) {
    return g_current_kthread ? g_current_kthread->parked : false;
}

void kthread_parkme(void) {
    if (g_current_kthread) {
        g_current_kthread->parked = true;
        dde_fiber_switch(&g_current_kthread->sp, g_main_sp);
    }
}

void schedule(void) {
    if (g_current_kthread) {
        dde_fiber_switch(&g_current_kthread->sp, g_main_sp);
    } else {
        dde_core_poll_once();
    }
}

void get_page(struct page *page) { if (page) atomic_inc(&page->_refcount); }
void put_page(struct page *page) {
    if (page && atomic_dec_and_test(&page->_refcount)) {
        __free_pages(page, page->order);
    }
}

/* DMA (translates CPU addresses through host IOMMU DeviceAddress when active) */
dma_addr_t dde_cpu_to_dma(const void *ptr) {
    if (!ptr) return 0;
    if (g_ops && (g_ops->flags & DDE_HOST_FLAG_DMA_ADDR) && g_ops->dma_addr) {
        return (dma_addr_t)g_ops->dma_addr(g_ops->ctx, ptr);
    }
    return (dma_addr_t)(uintptr_t)ptr;
}

void *dma_alloc_coherent(struct device *dev, size_t size, dma_addr_t *dma_handle, gfp_t gfp) {
    (void)dev; (void)gfp;
    void *mem = alloc_pages_exact(size, GFP_KERNEL | __GFP_ZERO);
    if (!mem) return NULL;
    if (dma_handle) *dma_handle = dde_cpu_to_dma(mem);
    wmb();
    return mem;
}

void dma_free_coherent(struct device *dev, size_t size, void *cpu_addr, dma_addr_t dma_handle) {
    (void)dev; (void)dma_handle;
    free_pages_exact(cpu_addr, size);
}

dma_addr_t dma_map_single(struct device *dev, void *ptr, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)size; (void)dir;
    wmb();
    return dde_cpu_to_dma(ptr);
}

void dma_unmap_single(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)addr; (void)size; (void)dir;
    rmb();
}

dma_addr_t dma_map_page(struct device *dev, struct page *page, size_t offset, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)size; (void)dir;
    wmb();
    return dde_cpu_to_dma((const u8 *)page_address(page) + offset);
}

void dma_unmap_page(struct device *dev, dma_addr_t addr, size_t size, enum dma_data_direction dir) {
    (void)dev; (void)addr; (void)size; (void)dir;
    rmb();
}

/* --------------------------------------------------------------------------
 * Time, delays, timers, workqueues
 * -------------------------------------------------------------------------- */
unsigned long dde_jiffies(void) {
    if (!g_ops || !g_ops->time_us) return jiffies;
    unsigned long now = (unsigned long)(g_ops->time_us(g_ops->ctx) / 1000ULL);
    jiffies = now;
    return now;
}

void udelay(unsigned long usecs) {
    if (g_ops && g_ops->stall_us && usecs > 0) g_ops->stall_us(g_ops->ctx, usecs);
    (void)dde_jiffies();
}

void mdelay(unsigned long msecs) {
    while (msecs--) udelay(1000);
}

void usleep_range(unsigned long min_us, unsigned long max_us) {
    (void)max_us;
    udelay(min_us);
}

void msleep(unsigned int msecs) {
    mdelay(msecs);
}

unsigned long msleep_interruptible(unsigned int msecs) {
    mdelay(msecs);
    return 0;
}

void timer_setup(struct timer_list *timer, void (*callback)(struct timer_list *), unsigned int flags) {
    memset(timer, 0, sizeof(*timer));
    timer->function = callback;
    timer->flags = flags;
    timer->active = false;
}

int mod_timer(struct timer_list *timer, unsigned long expires) {
    if (!timer) return 0;
    int was_active = timer->active ? 1 : 0;
    timer->expires = expires;
    timer->active = true;
    int free_slot = -1;
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (g_timers[i] == timer) return was_active;
        if (!g_timers[i] && free_slot < 0) free_slot = i;
    }
    if (free_slot >= 0) {
        g_timers[free_slot] = timer;
    }
    return was_active;
}

int del_timer(struct timer_list *timer) {
    if (!timer) return 0;
    int was_active = timer->active ? 1 : 0;
    timer->active = false;
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (g_timers[i] == timer) g_timers[i] = NULL;
    }
    return was_active;
}
int del_timer_sync(struct timer_list *timer) { return del_timer(timer); }
int timer_delete_sync(struct timer_list *timer) { return del_timer(timer); }
int timer_shutdown_sync(struct timer_list *timer) { return del_timer(timer); }

static void delayed_work_timer_fn(struct timer_list *t) {
    struct delayed_work *dw = container_of(t, struct delayed_work, timer);
    dw->delayed_pending = false;
    schedule_work(&dw->work);
}

bool schedule_work(struct work_struct *work) {
    if (!work || !work->func) return false;
    if (work->pending) return false;
    for (int i = 0; i < g_num_works; i++) {
        if (g_works[i] == work) return false;
    }
    if (g_num_works < MAX_WORKS) {
        work->pending = true;
        g_works[g_num_works++] = work;
        return true;
    }
    return false;
}

bool schedule_delayed_work(struct delayed_work *dwork, unsigned long delay) {
    if (!dwork) return false;
    if (delay == 0) {
        del_timer_sync(&dwork->timer);
        dwork->delayed_pending = false;
        return schedule_work(&dwork->work);
    }
    dwork->delayed_pending = true;
    dwork->timer.function = delayed_work_timer_fn;
    mod_timer(&dwork->timer, dde_jiffies() + delay);
    return true;
}

bool cancel_work_sync(struct work_struct *work) {
    if (!work) return false;
    bool was = work->pending;
    work->pending = false;
    for (int i = 0; i < g_num_works; ) {
        if (g_works[i] == work) {
            for (int j = i + 1; j < g_num_works; j++) g_works[j - 1] = g_works[j];
            g_works[--g_num_works] = NULL;
            was = true;
        } else {
            i++;
        }
    }
    return was;
}

bool cancel_delayed_work(struct delayed_work *dwork) {
    if (!dwork) return false;
    bool was = dwork->delayed_pending || dwork->work.pending;
    if (del_timer_sync(&dwork->timer)) was = true;
    dwork->delayed_pending = false;
    if (cancel_work_sync(&dwork->work)) was = true;
    return was;
}

bool cancel_delayed_work_sync(struct delayed_work *dwork) { return cancel_delayed_work(dwork); }

void flush_scheduled_work(void) {
    int budget = MAX_WORKS * 4;
    while (g_num_works > 0 && budget-- > 0) {
        struct work_struct *w = g_works[0];
        for (int j = 1; j < g_num_works; j++) g_works[j - 1] = g_works[j];
        g_works[--g_num_works] = NULL;
        if (w && w->pending && w->func) {
            w->pending = false;
            w->func(w);
        }
    }
}

/* --------------------------------------------------------------------------
 * PCI bus emulation backed by UEFI EFI_PCI_IO_PROTOCOL
 * -------------------------------------------------------------------------- */
int pci_register_driver(struct pci_driver *drv) {
    if (!drv) return -EINVAL;
    int free_slot = -1;
    for (int i = 0; i < MAX_PCI_DRIVERS; i++) {
        if (g_pci_drivers[i] == drv) return 0;
        if (!g_pci_drivers[i] && free_slot < 0) free_slot = i;
    }
    if (free_slot < 0) return -ENOMEM;
    g_pci_drivers[free_slot] = drv;
    return 0;
}

void pci_unregister_driver(struct pci_driver *drv) {
    for (int i = 0; i < MAX_PCI_DRIVERS; i++) {
        if (g_pci_drivers[i] == drv) g_pci_drivers[i] = NULL;
    }
}

int pci_enable_device(struct pci_dev *dev) {
    if (!g_ops || !g_ops->pci_enable_io_mem_bm || !dev) return 0;
    return g_ops->pci_enable_io_mem_bm(dev->uefi_pci_handle);
}
int pci_enable_device_mem(struct pci_dev *dev) { return pci_enable_device(dev); }
void pci_disable_device(struct pci_dev *dev) { (void)dev; }

void pci_set_master(struct pci_dev *dev) {
    u16 cmd = 0;
    pci_read_config_word(dev, PCI_COMMAND, &cmd);
    cmd |= PCI_COMMAND_MASTER | PCI_COMMAND_MEMORY | PCI_COMMAND_IO;
    pci_write_config_word(dev, PCI_COMMAND, cmd);
}

void pci_clear_master(struct pci_dev *dev) {
    u16 cmd = 0;
    pci_read_config_word(dev, PCI_COMMAND, &cmd);
    cmd &= (u16)~PCI_COMMAND_MASTER;
    pci_write_config_word(dev, PCI_COMMAND, cmd);
}

int pci_select_bars(struct pci_dev *dev, unsigned long flags) {
    int bars = 0;
    for (int i = 0; i < 6; i++) {
        if ((dev->resource[i].flags & flags) && pci_resource_len(dev, i) > 0) {
            bars |= (1 << i);
        }
    }
    return bars;
}

int pci_request_selected_regions(struct pci_dev *dev, int bars, const char *res_name) {
    (void)dev; (void)bars; (void)res_name;
    return 0;
}
void pci_release_selected_regions(struct pci_dev *dev, int bars) { (void)dev; (void)bars; }
int pci_request_regions(struct pci_dev *dev, const char *res_name) { (void)dev; (void)res_name; return 0; }
void pci_release_regions(struct pci_dev *dev) { (void)dev; }

void __iomem *pci_ioremap_bar(struct pci_dev *pdev, int bar) {
    if (!pdev || bar < 0 || bar >= 6) return NULL;
    return ioremap(pdev->resource[bar].start, (size_t)pci_resource_len(pdev, bar));
}

void __iomem *pci_iomap(struct pci_dev *pdev, int bar, unsigned long maxlen) {
    (void)maxlen;
    if (!pdev || bar < 0 || bar >= 6) return NULL;
    resource_size_t start = pci_resource_start(pdev, bar);
    resource_size_t len = pci_resource_len(pdev, bar);
    unsigned long flags = pci_resource_flags(pdev, bar);
    if (!len) return NULL;
    if (flags & IORESOURCE_IO) return ioport_map((unsigned long)start, (unsigned int)len);
    if (flags & IORESOURCE_MEM) return ioremap(start, (size_t)len);
    return NULL;
}

void pci_iounmap(struct pci_dev *pdev, void __iomem *addr) {
    (void)pdev;
    (void)addr;
}

static int pci_cfg_read(const struct pci_dev *dev, int where, u32 width, u32 *out) {
    if (!g_ops || !g_ops->pci_read_cfg || !dev) { *out = 0; return -ENODEV; }
    *out = g_ops->pci_read_cfg(dev->uefi_pci_handle, (u32)where, width);
    return 0;
}

static int pci_cfg_write(const struct pci_dev *dev, int where, u32 width, u32 val) {
    if (!g_ops || !g_ops->pci_write_cfg || !dev) return -ENODEV;
    g_ops->pci_write_cfg(dev->uefi_pci_handle, (u32)where, width, val);
    return 0;
}

int pci_read_config_byte(const struct pci_dev *dev, int where, u8 *val) {
    u32 v; int rc = pci_cfg_read(dev, where, 1, &v); *val = (u8)v; return rc;
}
int pci_read_config_word(const struct pci_dev *dev, int where, u16 *val) {
    u32 v; int rc = pci_cfg_read(dev, where, 2, &v); *val = (u16)v; return rc;
}
int pci_read_config_dword(const struct pci_dev *dev, int where, u32 *val) {
    return pci_cfg_read(dev, where, 4, val);
}
int pci_write_config_byte(const struct pci_dev *dev, int where, u8 val) {
    return pci_cfg_write(dev, where, 1, val);
}
int pci_write_config_word(const struct pci_dev *dev, int where, u16 val) {
    return pci_cfg_write(dev, where, 2, val);
}
int pci_write_config_dword(const struct pci_dev *dev, int where, u32 val) {
    return pci_cfg_write(dev, where, 4, val);
}

static int pci_walk_cap(struct pci_dev *dev, u8 pos, int cap) {
    pos &= 0xfc;
    for (int ttl = 48; pos >= 0x40 && ttl-- > 0; ) {
        u8 id = 0, next = 0;
        pci_read_config_byte(dev, pos, &id);
        if (id == (u8)cap) return pos;
        pci_read_config_byte(dev, pos + 1, &next);
        pos = next & 0xfc;
    }
    return 0;
}

int pci_find_next_capability(struct pci_dev *dev, u8 pos, int cap) {
    u8 next = 0;
    if (pos < 0x40) return 0;
    pci_read_config_byte(dev, pos + 1, &next);
    return pci_walk_cap(dev, next, cap);
}

int pci_find_capability(struct pci_dev *dev, int cap) {
    u16 status = 0;
    u8 pos = 0;
    pci_read_config_word(dev, PCI_STATUS, &status);
    if (!(status & 0x10)) return 0;
    pci_read_config_byte(dev, PCI_CAPABILITY_LIST, &pos);
    return pci_walk_cap(dev, pos, cap);
}

int pci_set_mwi(struct pci_dev *dev) { (void)dev; return 0; }
void pci_clear_mwi(struct pci_dev *dev) { (void)dev; }
int pci_save_state(struct pci_dev *dev) { (void)dev; return 0; }
void pci_restore_state(struct pci_dev *dev) { (void)dev; }
int pci_set_power_state(struct pci_dev *dev, pci_power_t state) { (void)dev; (void)state; return 0; }
int pci_enable_wake(struct pci_dev *dev, pci_power_t state, bool enable) { (void)dev; (void)state; (void)enable; return 0; }
bool pci_channel_offline(const struct pci_dev *pdev) { (void)pdev; return false; }
void pci_disable_pcie_error_reporting(struct pci_dev *dev) { (void)dev; }
int pci_enable_pcie_error_reporting(struct pci_dev *dev) { (void)dev; return 0; }
int pcie_capability_read_word(struct pci_dev *dev, int pos, u16 *val) {
    if (!dev || !dev->pcie_cap) { *val = 0; return -EINVAL; }
    return pci_read_config_word(dev, dev->pcie_cap + pos, val);
}
int pcie_capability_write_word(struct pci_dev *dev, int pos, u16 val) {
    if (!dev || !dev->pcie_cap) return -EINVAL;
    return pci_write_config_word(dev, dev->pcie_cap + pos, val);
}

/* --------------------------------------------------------------------------
 * Polled IRQ management
 * -------------------------------------------------------------------------- */
int request_threaded_irq(unsigned int irq, irq_handler_t handler, irq_handler_t thread_fn,
                         unsigned long flags, const char *name, void *dev) {
    (void)flags; (void)name;
    for (int i = 0; i < MAX_IRQ_SLOTS; i++) {
        if (!g_irqs[i].used) {
            g_irqs[i].used = true;
            g_irqs[i].irq = irq;
            g_irqs[i].handler = handler;
            g_irqs[i].thread_fn = thread_fn;
            g_irqs[i].dev_id = dev;
            g_irqs[i].disabled = false;
            return 0;
        }
    }
    return -ENOMEM;
}

int request_irq(unsigned int irq, irq_handler_t handler, unsigned long flags, const char *name, void *dev) {
    return request_threaded_irq(irq, handler, NULL, flags, name, dev);
}

void free_irq(unsigned int irq, void *dev_id) {
    for (int i = 0; i < MAX_IRQ_SLOTS; i++) {
        if (g_irqs[i].used && g_irqs[i].irq == irq && g_irqs[i].dev_id == dev_id) {
            g_irqs[i].used = false;
            g_irqs[i].handler = NULL;
        }
    }
}

static void irq_set_disabled(unsigned int irq, bool disabled) {
    for (int i = 0; i < MAX_IRQ_SLOTS; i++) {
        if (g_irqs[i].used && g_irqs[i].irq == irq) g_irqs[i].disabled = disabled;
    }
}

void synchronize_irq(unsigned int irq) { (void)irq; }
void disable_irq(unsigned int irq) { irq_set_disabled(irq, true); }
void enable_irq(unsigned int irq)  { irq_set_disabled(irq, false); }

static void tasklet_register(struct tasklet_struct *t) {
    int free_slot = -1;
    for (int i = 0; i < MAX_TASKLETS; i++) {
        if (g_tasklets[i] == t) return;
        if (!g_tasklets[i] && free_slot < 0) free_slot = i;
    }
    if (free_slot >= 0) g_tasklets[free_slot] = t;
}

void tasklet_init(struct tasklet_struct *t, void (*func)(unsigned long), unsigned long data) {
    if (!t) return;
    t->func = func;
    t->callback = NULL;
    t->data = data;
    t->use_callback = false;
    t->scheduled = false;
    t->enabled = true;
    tasklet_register(t);
}

void tasklet_setup(struct tasklet_struct *t, void (*callback)(struct tasklet_struct *t)) {
    if (!t) return;
    t->func = NULL;
    t->callback = callback;
    t->data = 0;
    t->use_callback = true;
    t->scheduled = false;
    t->enabled = true;
    tasklet_register(t);
}

void tasklet_schedule(struct tasklet_struct *t) {
    if (!t || !t->enabled) return;
    tasklet_register(t);
    t->scheduled = true;
}

void tasklet_kill(struct tasklet_struct *t) {
    if (!t) return;
    t->scheduled = false;
    t->enabled = false;
    for (int i = 0; i < MAX_TASKLETS; i++) {
        if (g_tasklets[i] == t) g_tasklets[i] = NULL;
    }
}

int request_firmware(const struct firmware **fw_out, const char *name, struct device *device) {
    (void)device;
    if (!fw_out || !name || !g_ops || !g_ops->read_firmware) return -ENOENT;
    uint8_t *data = NULL;
    size_t len = 0;
    int32_t rc = g_ops->read_firmware(g_ops->ctx, name, &data, &len);
    if (rc != 0) return rc;
    struct firmware *fw = (struct firmware *)kzalloc(sizeof(*fw), GFP_KERNEL);
    if (!fw) {
        if (data && g_ops->free_pool) g_ops->free_pool(g_ops->ctx, data);
        return -ENOMEM;
    }
    fw->data = data;
    fw->size = len;
    *fw_out = fw;
    return 0;
}

int firmware_request_nowarn(const struct firmware **fw_out, const char *name, struct device *device) {
    return request_firmware(fw_out, name, device);
}

void release_firmware(const struct firmware *fw) {
    if (!fw) return;
    if (fw->data && g_ops && g_ops->free_pool) g_ops->free_pool(g_ops->ctx, (void *)fw->data);
    kfree(fw);
}

void __iomem * const *pcim_iomap_table(struct pci_dev *pdev) {
    for (int i = 0; i < 6; i++) {
        g_pcim_iomap[i] = pdev ? pci_ioremap_bar(pdev, i) : NULL;
    }
    return g_pcim_iomap;
}

static void skb_list_insert(struct sk_buff *newsk, struct sk_buff *prev,
                            struct sk_buff *next, struct sk_buff_head *list) {
    newsk->next = next;
    newsk->prev = prev;
    next->prev = prev->next = newsk;
    list->qlen++;
}

static struct sk_buff *skb_list_unlink(struct sk_buff *skb, struct sk_buff_head *list) {
    skb->prev->next = skb->next;
    skb->next->prev = skb->prev;
    skb->next = skb->prev = NULL;
    list->qlen--;
    return skb;
}

void skb_queue_head_init(struct sk_buff_head *list) {
    list->next = list->prev = (struct sk_buff *)list;
    list->qlen = 0;
    spin_lock_init(&list->lock);
}

void __skb_queue_tail(struct sk_buff_head *list, struct sk_buff *newsk) {
    skb_list_insert(newsk, list->prev, (struct sk_buff *)list, list);
}

void __skb_queue_head(struct sk_buff_head *list, struct sk_buff *newsk) {
    skb_list_insert(newsk, (struct sk_buff *)list, list->next, list);
}

void skb_queue_tail(struct sk_buff_head *list, struct sk_buff *newsk) {
    __skb_queue_tail(list, newsk);
}

struct sk_buff *__skb_dequeue(struct sk_buff_head *list) {
    return list->qlen ? skb_list_unlink(list->next, list) : NULL;
}

struct sk_buff *skb_dequeue(struct sk_buff_head *list) {
    return __skb_dequeue(list);
}

struct sk_buff *skb_dequeue_tail(struct sk_buff_head *list) {
    return list->qlen ? skb_list_unlink(list->prev, list) : NULL;
}

void skb_queue_purge(struct sk_buff_head *list) {
    struct sk_buff *skb;
    while ((skb = skb_dequeue(list)) != NULL) dev_kfree_skb(skb);
}

/* --------------------------------------------------------------------------
 * sk_buff + net_device + NAPI
 * -------------------------------------------------------------------------- */
struct sk_buff *build_skb(void *data, unsigned int frag_size) {
    if (!data) return NULL;
    struct sk_buff *skb = (struct sk_buff *)kzalloc(sizeof(*skb), GFP_ATOMIC);
    if (!skb) return NULL;
    skb->head = skb->data = skb->tail = (unsigned char *)data;
    skb->end = (unsigned char *)data + frag_size;
    skb->truesize = frag_size + (unsigned int)sizeof(*skb);
    atomic_set(&skb->users, 1);
    return skb;
}

struct sk_buff *__alloc_skb(unsigned int size, gfp_t gfp_mask, int flags, int node) {
    (void)flags; (void)node;
    unsigned int alloc_sz = ALIGN(size + 64, 64);
    void *buf = kmalloc(alloc_sz, gfp_mask | __GFP_ZERO);
    if (!buf) return NULL;
    struct sk_buff *skb = build_skb(buf, alloc_sz);
    if (!skb) kfree(buf);
    return skb;
}

struct sk_buff *alloc_skb(unsigned int size, gfp_t priority) {
    return __alloc_skb(size, priority, 0, 0);
}

struct sk_buff *netdev_alloc_skb(struct net_device *dev, unsigned int length) {
    struct sk_buff *skb = alloc_skb(length + 64, GFP_ATOMIC);
    if (skb) skb->dev = dev;
    return skb;
}

struct sk_buff *netdev_alloc_skb_ip_align(struct net_device *dev, unsigned int length) {
    struct sk_buff *skb = netdev_alloc_skb(dev, length + NET_IP_ALIGN);
    if (skb) skb_reserve(skb, NET_IP_ALIGN);
    return skb;
}

struct sk_buff *napi_alloc_skb(void *napi, unsigned int length) {
    struct napi_struct *n = (struct napi_struct *)napi;
    return netdev_alloc_skb_ip_align(n ? n->dev : NULL, length);
}

void *netdev_alloc_frag(unsigned int fragsz) {
    return kmalloc(fragsz, GFP_ATOMIC | __GFP_ZERO);
}

void skb_free_frag(void *addr) {
    if (!addr) return;
    struct page *pg = virt_to_head_page(addr);
    if (pg) put_page(pg);
    else kfree(addr);
}

int skb_linearize(struct sk_buff *skb) {
    if (!skb) return -EINVAL;
    if (!skb_is_nonlinear(skb)) return 0;
    if (!skb->head || !skb->data || skb->data < skb->head || skb->data > skb->end) return -EINVAL;
    if (skb->data_len > skb->len) return -EINVAL;
    unsigned short nr_frags = skb->shinfo.nr_frags;
    if (nr_frags > MAX_SKB_FRAGS) return -EINVAL;

    size_t headlen = (size_t)(skb->len - skb->data_len);
    if (headlen > (size_t)(skb->end - skb->data)) return -EINVAL;
    size_t headroom = (size_t)(skb->data - skb->head);
    if (headroom > 65536u || (size_t)skb->len > (16u * 1024u * 1024u)) return -EINVAL;

    size_t frag_total = 0;
    for (unsigned short i = 0; i < nr_frags; i++) {
        const skb_frag_t *f = &skb->shinfo.frags[i];
        if (!f->page || !page_address(f->page) || f->page->order > 12u) return -EINVAL;
        size_t pg_bytes = PAGE_SIZE << f->page->order;
        if ((size_t)f->offset > pg_bytes || (size_t)f->size > pg_bytes - (size_t)f->offset) {
            return -EINVAL;
        }
        if ((size_t)f->size > (size_t)skb->data_len - frag_total) return -EINVAL;
        frag_total += (size_t)f->size;
    }
    if (frag_total != (size_t)skb->data_len) return -EINVAL;

    size_t alloc_sz = ALIGN(headroom + (size_t)skb->len + 64u, 64u);
    u8 *new_head = (u8 *)kmalloc(alloc_sz, GFP_ATOMIC);
    if (!new_head) return -ENOMEM;

    if (headroom > 0) memcpy(new_head, skb->head, headroom);
    u8 *dst = new_head + headroom;
    if (headlen > 0) memcpy(dst, skb->data, headlen);
    size_t off = headlen;
    for (unsigned short i = 0; i < nr_frags; i++) {
        const skb_frag_t *f = &skb->shinfo.frags[i];
        if (f->size > 0) {
            memcpy(dst + off, skb_frag_address(f), f->size);
            off += f->size;
        }
    }

    for (unsigned short i = 0; i < nr_frags; i++) {
        if (skb->shinfo.frags[i].page) put_page(skb->shinfo.frags[i].page);
        skb->shinfo.frags[i].page = NULL;
        skb->shinfo.frags[i].offset = 0;
        skb->shinfo.frags[i].size = 0;
    }
    skb->shinfo.nr_frags = 0;

    struct page *old_pg = virt_to_head_page(skb->head);
    if (old_pg) put_page(old_pg);
    else kfree(skb->head);

    skb->head = new_head;
    skb->data = new_head + headroom;
    skb->tail = skb->data + skb->len;
    skb->end  = new_head + alloc_sz;
    skb->data_len = 0;
    skb->truesize = (unsigned int)(alloc_sz + sizeof(*skb));
    return 0;
}

int skb_to_sgvec(struct sk_buff *skb, struct scatterlist *sg, int offset, int len) {
    if (!skb || !sg || offset < 0 || len < 0) return -EINVAL;
    if (len == 0) return 0;
    if (skb->data_len > skb->len) return -EINVAL;
    size_t uoff = (size_t)offset;
    size_t ulen = (size_t)len;
    if (uoff > (size_t)skb->len || ulen > (size_t)skb->len - uoff) return -EINVAL;

    int elt = 0;
    size_t start = (size_t)skb_headlen(skb);
    if (uoff < start) {
        size_t copy = start - uoff;
        if (copy > ulen) copy = ulen;
        sg_set_buf(&sg[elt], skb->data + uoff, (unsigned int)copy);
        elt++;
        ulen -= copy;
        uoff = 0;
    } else {
        uoff -= start;
    }
    unsigned short nr_frags = skb_shinfo(skb)->nr_frags;
    if (nr_frags > MAX_SKB_FRAGS) return -EINVAL;
    for (unsigned short i = 0; i < nr_frags && ulen > 0; i++) {
        skb_frag_t *f = &skb_shinfo(skb)->frags[i];
        size_t flen = (size_t)skb_frag_size(f);
        if (uoff >= flen) {
            uoff -= flen;
            continue;
        }
        size_t copy = flen - uoff;
        if (copy > ulen) copy = ulen;
        if (!skb_frag_page(f)) return -EINVAL;
        sg_set_page(&sg[elt], skb_frag_page(f), (unsigned int)copy,
                    skb_frag_off(f) + (unsigned int)uoff);
        elt++;
        ulen -= copy;
        uoff = 0;
    }
    if (ulen > 0) return -EINVAL;
    if (elt > 0) sg_mark_end(&sg[elt - 1]);
    return elt;
}

bool skb_page_frag_refill(unsigned int sz, struct page_frag *pfrag, gfp_t gfp) {
    if (!pfrag || sz == 0 || sz > (PAGE_SIZE * 8u)) return false;
    if (pfrag->page && pfrag->offset <= pfrag->size && sz <= pfrag->size - pfrag->offset) {
        return true;
    }
    if (pfrag->page) {
        put_page(pfrag->page);
        pfrag->page = NULL;
        pfrag->offset = 0;
        pfrag->size = 0;
    }
    unsigned int req = sz > (PAGE_SIZE * 2u) ? sz : (PAGE_SIZE * 2u);
    unsigned int order = get_order(req);
    struct page *pg = alloc_pages(gfp, order);
    if (!pg) return false;
    pfrag->page = pg;
    pfrag->offset = 0;
    pfrag->size = (u32)(PAGE_SIZE << order);
    return true;
}

void dev_kfree_skb(struct sk_buff *skb) {
    if (!skb) return;
    if (atomic_read(&skb->users) > 0 && !atomic_dec_and_test(&skb->users)) return;
    for (unsigned short i = 0; i < skb->shinfo.nr_frags; i++) {
        if (skb->shinfo.frags[i].page) put_page(skb->shinfo.frags[i].page);
    }
    if (skb->head) {
        struct page *pg = virt_to_head_page(skb->head);
        if (pg) put_page(pg);
        else kfree(skb->head);
    }
    kfree(skb);
}
void dev_kfree_skb_any(struct sk_buff *skb) { dev_kfree_skb(skb); }
void dev_kfree_skb_irq(struct sk_buff *skb) { dev_kfree_skb(skb); }
void consume_skb(struct sk_buff *skb) { dev_kfree_skb(skb); }
void kfree_skb(struct sk_buff *skb) { dev_kfree_skb(skb); }

__be16 eth_type_trans(struct sk_buff *skb, struct net_device *dev) {
    skb->dev = dev;
    skb->mac_header = (u16)(skb->data - skb->head);
    if (skb->len >= ETH_HLEN) {
        const struct ethhdr *eth = (const struct ethhdr *)skb->data;
        skb->protocol = eth->h_proto;
        skb_pull(skb, ETH_HLEN);
        skb->network_header = (u16)(skb->data - skb->head);
        return eth->h_proto;
    }
    return 0;
}

__wsum csum_partial(const void *buff, int len, __wsum wsum) {
    const u8 *p = (const u8 *)buff;
    u64 sum = (u32)wsum;
    while (len >= 2) {
        u16 w = (u16)p[0] | ((u16)p[1] << 8);
        sum += w;
        p += 2;
        len -= 2;
    }
    if (len == 1) sum += p[0];
    while (sum >> 16) sum = (sum & 0xffff) + (sum >> 16);
    return (__wsum)sum;
}

void sort(void *base, size_t num, size_t size,
          int (*cmp_func)(const void *, const void *),
          void (*swap_func)(void *, void *, int size)) {
    u8 *b = (u8 *)base;
    if (!b || num < 2 || size == 0 || !cmp_func) return;
    for (size_t i = 1; i < num; i++) {
        for (size_t j = i; j > 0; j--) {
            u8 *p1 = b + (j - 1) * size;
            u8 *p2 = b + j * size;
            if (cmp_func(p1, p2) <= 0) break;
            if (swap_func) {
                swap_func(p1, p2, (int)size);
            } else {
                for (size_t k = 0; k < size; k++) {
                    u8 t = p1[k]; p1[k] = p2[k]; p2[k] = t;
                }
            }
        }
    }
}

void *bsearch(const void *key, const void *base, size_t num, size_t size,
              int (*cmp)(const void *key, const void *elt)) {
    const u8 *b = (const u8 *)base;
    size_t lo = 0, hi = num;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        int r = cmp(key, b + mid * size);
        if (r == 0) return (void *)(b + mid * size);
        if (r < 0) hi = mid;
        else lo = mid + 1;
    }
    return NULL;
}

u32 crc32_le(u32 crc, unsigned char const *p, size_t len) {
    while (len--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++)
            crc = (crc >> 1) ^ ((crc & 1) ? 0xedb88320u : 0u);
    }
    return crc;
}

u32 crc32_be(u32 crc, unsigned char const *p, size_t len) {
    while (len--) {
        crc ^= (u32)(*p++) << 24;
        for (int i = 0; i < 8; i++)
            crc = (crc << 1) ^ ((crc & 0x80000000u) ? 0x04c11db7u : 0u);
    }
    return crc;
}

u32 ether_crc_le(int length, unsigned char *data) {
    return crc32_le(~0u, data, (size_t)(length > 0 ? length : 0));
}

u32 ether_crc(int length, unsigned char *data) {
    return crc32_be(~0u, data, (size_t)(length > 0 ? length : 0));
}

int mii_link_ok(struct mii_if_info *mii) {
    if (!mii || !mii->mdio_read) return 1;
    (void)mii->mdio_read(mii->dev, mii->phy_id, MII_BMSR);
    int bmsr = mii->mdio_read(mii->dev, mii->phy_id, MII_BMSR);
    return (bmsr & BMSR_LSTATUS) ? 1 : 0;
}

int mii_nway_restart(struct mii_if_info *mii) {
    if (!mii || !mii->mdio_read || !mii->mdio_write) return 0;
    int bmcr = mii->mdio_read(mii->dev, mii->phy_id, MII_BMCR);
    if (bmcr & BMCR_ANENABLE) {
        bmcr |= BMCR_ANRESTART;
        mii->mdio_write(mii->dev, mii->phy_id, MII_BMCR, bmcr);
        return 0;
    }
    return -EINVAL;
}

void mii_check_link(struct mii_if_info *mii) {
    if (!mii || !mii->dev) return;
    int cur = mii_link_ok(mii);
    if (cur && !netif_carrier_ok(mii->dev)) netif_carrier_on(mii->dev);
    else if (!cur && netif_carrier_ok(mii->dev)) netif_carrier_off(mii->dev);
}

unsigned int mii_check_media(struct mii_if_info *mii, unsigned int ok_to_print, unsigned int init_media) {
    (void)ok_to_print;
    if (!mii || !mii->dev) return 0;
    int old_carrier = netif_carrier_ok(mii->dev) ? 1 : 0;
    int new_carrier = mii_link_ok(mii);
    if (new_carrier) netif_carrier_on(mii->dev);
    else netif_carrier_off(mii->dev);
    unsigned int old_duplex = mii->full_duplex;
    if (mii->mdio_read) {
        int adv = mii->mdio_read(mii->dev, mii->phy_id, MII_ADVERTISE);
        int lpa = mii->mdio_read(mii->dev, mii->phy_id, MII_LPA);
        int neg = adv & lpa;
        mii->full_duplex = (neg & (LPA_100FULL | LPA_10FULL)) ? 1 : 0;
    }
    return (init_media || old_carrier != new_carrier || old_duplex != mii->full_duplex) ? 1u : 0u;
}

int generic_mii_ioctl(struct mii_if_info *mii_if, struct mii_ioctl_data *mii_data, int cmd, unsigned int *duplex_changed) {
    if (duplex_changed) *duplex_changed = 0;
    if (!mii_if || !mii_data) return -EINVAL;
    switch (cmd) {
    case SIOCGMIIPHY:
        mii_data->phy_id = (u16)mii_if->phy_id;
        return 0;
    case SIOCGMIIREG:
        if (!mii_if->mdio_read) return -EOPNOTSUPP;
        mii_data->val_out = (u16)mii_if->mdio_read(mii_if->dev, mii_data->phy_id & mii_if->phy_id_mask, mii_data->reg_num & mii_if->reg_num_mask);
        return 0;
    case SIOCSMIIREG:
        if (!mii_if->mdio_write) return -EOPNOTSUPP;
        mii_if->mdio_write(mii_if->dev, mii_data->phy_id & mii_if->phy_id_mask, mii_data->reg_num & mii_if->reg_num_mask, mii_data->val_in);
        return 0;
    default:
        return -EOPNOTSUPP;
    }
}

void mii_ethtool_get_link_ksettings(struct mii_if_info *mii, struct ethtool_link_ksettings *cmd) {
    if (!cmd) return;
    memset(cmd, 0, sizeof(*cmd));
    cmd->base.speed = SPEED_100;
    cmd->base.duplex = (mii && mii->full_duplex) ? DUPLEX_FULL : DUPLEX_HALF;
    cmd->base.port = PORT_MII;
    cmd->base.autoneg = AUTONEG_ENABLE;
}

int mii_ethtool_set_link_ksettings(struct mii_if_info *mii, const struct ethtool_link_ksettings *cmd) {
    (void)mii; (void)cmd; return 0;
}

void netif_napi_add_weight(struct net_device *dev, struct napi_struct *napi, int (*poll)(struct napi_struct *, int), int weight) {
    if (!napi) return;
    memset(napi, 0, sizeof(*napi));
    napi->dev = dev;
    napi->poll = poll;
    napi->weight = weight > 0 ? weight : 64;
    int free_slot = -1;
    for (int i = 0; i < MAX_NAPIS; i++) {
        if (g_napis[i] == napi) return;
        if (!g_napis[i] && free_slot < 0) free_slot = i;
    }
    if (free_slot >= 0) g_napis[free_slot] = napi;
}

void netif_napi_del(struct napi_struct *napi) {
    if (!napi) return;
    napi->enabled = false;
    napi->scheduled = false;
    for (int i = 0; i < MAX_NAPIS; i++) {
        if (g_napis[i] == napi) g_napis[i] = NULL;
    }
}

void napi_enable(struct napi_struct *n)  { if (n) n->enabled = true; }
void napi_disable(struct napi_struct *n) { if (n) { n->enabled = false; n->scheduled = false; } }

bool napi_schedule_prep(struct napi_struct *n) {
    if (!n || !n->enabled || n->scheduled) return false;
    n->scheduled = true;
    return true;
}
void __napi_schedule(struct napi_struct *n) { if (n && n->enabled) n->scheduled = true; }
bool napi_schedule(struct napi_struct *n) {
    if (napi_schedule_prep(n)) { __napi_schedule(n); return true; }
    return false;
}
bool napi_complete_done(struct napi_struct *n, int work_done) {
    (void)work_done;
    if (n) n->scheduled = false;
    return true;
}

static void deliver_rx_frame(const u8 *data, size_t len) {
    if (!g_rx_interceptor || !g_rx_interceptor(data, len)) {
        dde_host_deliver_rx(data, len);
    }
}

int netif_receive_skb(struct sk_buff *skb) {
    if (!skb) return 0;
    if (!skb->head || !skb->data || skb->data < skb->head || skb->data > skb->end) {
        dev_kfree_skb(skb);
        return 0;
    }
    if ((size_t)skb->mac_header > (size_t)(skb->data - skb->head)) {
        dev_kfree_skb(skb);
        return 0;
    }
    if (skb_is_nonlinear(skb)) {
        if (skb->len > 16384u || skb_linearize(skb) != 0) {
            dev_kfree_skb(skb);
            return 0;
        }
    }
    if (skb->len > (size_t)(skb->end - skb->data)) {
        dev_kfree_skb(skb);
        return 0;
    }
    const u8 *head_frame = skb->head + skb->mac_header;
    size_t hdr_diff = (size_t)(skb->data - head_frame);
    size_t frame_len = hdr_diff + skb->len;
    if (frame_len >= ETH_HLEN) {
        deliver_rx_frame(head_frame, frame_len);
    }
    dev_kfree_skb(skb);
    return 0;
}

int napi_gro_receive(struct napi_struct *napi, struct sk_buff *skb) {
    (void)napi;
    return netif_receive_skb(skb);
}

static struct sk_buff *g_napi_frags_skb = NULL;
struct sk_buff *napi_get_frags(struct napi_struct *napi) {
    if (!g_napi_frags_skb) g_napi_frags_skb = netdev_alloc_skb(napi ? napi->dev : NULL, 2048);
    return g_napi_frags_skb;
}
int napi_gro_frags(struct napi_struct *napi) {
    (void)napi;
    if (g_napi_frags_skb) {
        struct sk_buff *s = g_napi_frags_skb;
        g_napi_frags_skb = NULL;
        return netif_receive_skb(s);
    }
    return 0;
}

struct net_device *alloc_etherdev_mqs(int sizeof_priv, unsigned int txqs, unsigned int rxqs) {
    struct net_device *dev = (struct net_device *)kzalloc(sizeof(*dev), GFP_KERNEL);
    if (!dev) return NULL;
    if (sizeof_priv > 0) {
        dev->priv = kzalloc((size_t)sizeof_priv, GFP_KERNEL);
        if (!dev->priv) { kfree(dev); return NULL; }
    }
    strcpy(dev->name, "eth0");
    dev->mtu = ETH_DATA_LEN;
    dev->min_mtu = 68;
    dev->max_mtu = 9000;
    dev->addr_len = ETH_ALEN;
    dev->flags = IFF_BROADCAST | IFF_MULTICAST;
    dev->num_tx_queues = txqs ? txqs : 1;
    dev->real_num_tx_queues = dev->num_tx_queues;
    dev->num_rx_queues = rxqs ? rxqs : 1;
    dev->real_num_rx_queues = dev->num_rx_queues;
    dev->txq.dev = dev;
    dev->ethtool = &dev->ethtool_storage;
    dev->carrier_on = true;
    dev->present = true;
    INIT_LIST_HEAD(&dev->mc.list);
    INIT_LIST_HEAD(&dev->uc.list);
    return dev;
}

void free_netdev(struct net_device *dev) {
    if (!dev) return;
    if (g_active_netdev == dev) g_active_netdev = NULL;
    if (dev->priv) kfree(dev->priv);
    kfree(dev);
}

int register_netdev(struct net_device *dev) {
    g_active_netdev = dev;
    return 0;
}

void unregister_netdev(struct net_device *dev) {
    if (g_active_netdev == dev) g_active_netdev = NULL;
}

/* --------------------------------------------------------------------------
 * Driver lifecycle & UEFI host bridge API
 * -------------------------------------------------------------------------- */
static const struct pci_device_id *match_pci_driver(struct pci_driver *drv, const struct pci_dev *pdev) {
    if (!drv || !drv->id_table) return NULL;
    for (const struct pci_device_id *id = drv->id_table; id->vendor || id->device || id->class_mask; id++) {
        if (id->vendor != PCI_ANY_ID && id->vendor != pdev->vendor) continue;
        if (id->device != PCI_ANY_ID && id->device != pdev->device) continue;
        if (id->subvendor != PCI_ANY_ID && id->subvendor != pdev->subsystem_vendor) continue;
        if (id->subdevice != PCI_ANY_ID && id->subdevice != pdev->subsystem_device) continue;
        if (id->class_mask && ((id->class ^ pdev->class) & id->class_mask)) continue;
        return id;
    }
    return NULL;
}

static void poll_irqs_and_tasklets(void) {
    for (int i = 0; i < MAX_IRQ_SLOTS; i++) {
        if (!g_irqs[i].used || g_irqs[i].disabled) continue;
        if (g_irqs[i].handler) {
            irqreturn_t r = g_irqs[i].handler((int)g_irqs[i].irq, g_irqs[i].dev_id);
            if (r == IRQ_WAKE_THREAD && g_irqs[i].thread_fn) {
                g_irqs[i].thread_fn((int)g_irqs[i].irq, g_irqs[i].dev_id);
            }
        } else if (g_irqs[i].thread_fn) {
            g_irqs[i].thread_fn((int)g_irqs[i].irq, g_irqs[i].dev_id);
        }
    }
    for (int i = 0; i < MAX_TASKLETS; i++) {
        struct tasklet_struct *t = g_tasklets[i];
        if (t && t->enabled && t->scheduled) {
            t->scheduled = false;
            if (t->use_callback && t->callback) t->callback(t);
            else if (t->func) t->func(t->data);
        }
    }
}

static int32_t dde_poll_impl(void) {
    static bool g_in_napi_poll = false;
    unsigned long now = dde_jiffies();
    for (int i = 0; i < MAX_TIMERS; i++) {
        struct timer_list *t = g_timers[i];
        if (t && t->active && time_after_eq(now, t->expires)) {
            t->active = false;
            g_timers[i] = NULL;
            if (t->function) t->function(t);
        }
    }
    flush_scheduled_work();
    poll_irqs_and_tasklets();
    if (!g_in_napi_poll) {
        g_in_napi_poll = true;
        for (int i = 0; i < MAX_NAPIS; i++) {
            struct napi_struct *n = g_napis[i];
            if (n && n->enabled && n->poll) n->poll(n, n->weight);
        }
        g_in_napi_poll = false;
    }
    if (!g_current_kthread) {
        for (int i = 0; i < MAX_KTHREADS; i++) {
            struct task_struct *kt = g_kthreads[i];
            if (kt && kt->running && kt->woken && !kt->parked) {
                kt->woken = false;
                run_kthread(kt);
            }
        }
    }
    return 0;
}

void dde_core_poll_once(void) {
    (void)dde_poll_impl();
}

int32_t dde_core_raw_eth_tx(const uint8_t *data, size_t len) {
    if (!g_active_netdev || !g_active_netdev->netdev_ops || !g_active_netdev->netdev_ops->ndo_start_xmit) {
        return -ENODEV;
    }
    if (!data || len == 0 || len > 2048) return -EINVAL;
    struct sk_buff *skb = netdev_alloc_skb(g_active_netdev, (unsigned int)len + 16);
    if (!skb) return -ENOMEM;
    skb_put_data(skb, data, (unsigned int)len);
    skb->mac_header = (u16)(skb->data - skb->head);
    skb->ip_summed = CHECKSUM_NONE;
    if (len >= ETH_HLEN) {
        const struct ethhdr *eth = (const struct ethhdr *)skb->data;
        skb->protocol = eth->h_proto;
        skb->network_header = (u16)(skb->mac_header + ETH_HLEN);
    }
    netdev_tx_t rc = g_active_netdev->netdev_ops->ndo_start_xmit(skb, g_active_netdev);
    if (rc != NETDEV_TX_OK) {
        dev_kfree_skb(skb);
        return -EBUSY;
    }
    return 0;
}

static void init_active_pdev(const struct dde_pci_desc *desc) {
    memset(&g_active_pdev, 0, sizeof(g_active_pdev));
    g_active_pdev.uefi_pci_handle = desc->pci_handle;
    g_active_pdev.vendor = desc->vendor;
    g_active_pdev.device = desc->device;
    g_active_pdev.subsystem_vendor = desc->subsys_vendor;
    g_active_pdev.subsystem_device = desc->subsys_device;
    g_active_pdev.revision = (u8)(desc->class_rev & 0xffu);
    g_active_pdev.class = desc->class_rev >> 8;
    g_active_pdev.bus_storage.number = desc->bus;
    g_active_pdev.bus = &g_active_pdev.bus_storage;
    g_active_pdev.devfn = desc->devfn;
    g_active_pdev.irq = 11;
    g_active_pdev.dev.name = "dde-pci0";
    g_active_pdev.dev.dma_mask = &g_active_pdev.dev.dma_mask_val;
    g_active_pdev.dev.dma_mask_val = DMA_BIT_MASK(64);
    g_active_pdev.dev.coherent_dma_mask = DMA_BIT_MASK(64);

    for (int i = 0; i < 6; i++) {
        g_active_pdev.resource[i].start = desc->bar_addr[i];
        g_active_pdev.resource[i].end = desc->bar_len[i] ? (desc->bar_addr[i] + desc->bar_len[i] - 1) : 0;
        g_active_pdev.resource[i].flags = desc->bar_flags[i];
    }
    int pcie = pci_find_capability(&g_active_pdev, PCI_CAP_ID_EXP);
    if (pcie > 0) {
        g_active_pdev.pcie_cap = (u8)pcie;
        g_active_pdev.is_pcie = true;
    }
}

static int bring_up_netdev(void) {
    if (!g_active_netdev || !g_active_netdev->netdev_ops || !g_active_netdev->netdev_ops->ndo_open) {
        return 0;
    }
    g_active_netdev->flags |= IFF_UP | IFF_ALLMULTI;
    g_active_netdev->running = true;
    int rc = g_active_netdev->netdev_ops->ndo_open(g_active_netdev);
    if (rc != 0) {
        printk("dde: ndo_open failed rc=%d\n", rc);
        return rc;
    }
    if (g_active_netdev->netdev_ops->ndo_set_rx_mode) {
        g_active_netdev->netdev_ops->ndo_set_rx_mode(g_active_netdev);
    }
    for (int p = 0; p < 2000 && !netif_carrier_ok(g_active_netdev); p++) {
        dde_poll_impl();
        udelay(1000);
    }
    return dde_post_probe_attach_sim80211(g_active_netdev->dev_addr);
}

static void unwind_active_device(void) {
    if (dde_mac80211_has_hw()) dde_mac80211_close();
    g_rx_interceptor = NULL;
    if (g_active_netdev && g_active_netdev->running &&
        g_active_netdev->netdev_ops && g_active_netdev->netdev_ops->ndo_stop) {
        g_active_netdev->running = false;
        g_active_netdev->flags &= ~IFF_UP;
        g_active_netdev->netdev_ops->ndo_stop(g_active_netdev);
    }
    if (g_probed && g_active_drv && g_active_drv->remove) {
        g_active_drv->remove(&g_active_pdev);
        g_probed = false;
    }
    g_probed = false;
    g_active_drv = NULL;
    g_active_netdev = NULL;
    for (int i = 0; i < MAX_KTHREADS; i++) {
        if (g_kthreads[i]) {
            struct task_struct *kt = g_kthreads[i];
            g_kthreads[i] = NULL;
            kthread_stop(kt);
        }
    }
    memset(g_timers, 0, sizeof(g_timers));
    memset(g_works, 0, sizeof(g_works));
    g_num_works = 0;
    memset(g_napis, 0, sizeof(g_napis));
    memset(g_tasklets, 0, sizeof(g_tasklets));
    memset(g_irqs, 0, sizeof(g_irqs));
}

static int32_t dde_probe_pci_impl(const struct dde_pci_desc *desc) {
    if (!desc) return -EINVAL;
    unwind_active_device();
    init_active_pdev(desc);

    for (int i = 0; i < MAX_PCI_DRIVERS; i++) {
        struct pci_driver *drv = g_pci_drivers[i];
        const struct pci_device_id *id = match_pci_driver(drv, &g_active_pdev);
        if (!id) continue;

        printk("dde: probing %04x:%04x with driver %s\n", desc->vendor, desc->device, drv->name ? drv->name : "?");
        int rc = drv->probe(&g_active_pdev, id);
        if (rc != 0) {
            printk("dde: probe failed rc=%d\n", rc);
            unwind_active_device();
            return rc;
        }
        g_active_drv = drv;
        g_probed = true;

        /* Drivers such as mt7921e defer firmware download and hw registration
         * to async workqueue items queued during probe(). Drain scheduled work
         * before checking for registered netdev / mac80211 hardware.
         */
        for (int p = 0; p < 500 && !g_active_netdev && !dde_mac80211_has_hw(); p++) {
            dde_poll_impl();
            if (g_active_netdev || dde_mac80211_has_hw()) break;
            bool pending = (g_num_works > 0);
            for (int t = 0; !pending && t < MAX_TIMERS; t++) {
                if (g_timers[t] && g_timers[t]->active) pending = true;
            }
            if (!pending) break;
            udelay(1000);
        }

        rc = bring_up_netdev();
        if (rc != 0) {
            unwind_active_device();
            return rc;
        }
        if (dde_mac80211_has_hw()) {
            rc = dde_mac80211_open();
            if (rc != 0) {
                printk("dde: mac80211_open failed rc=%d\n", rc);
                unwind_active_device();
            }
            return rc;
        }
        if (!g_active_netdev) {
            printk("dde: probe finished without netdev or mac80211 hw\n");
            unwind_active_device();
            return -ENODEV;
        }
        return 0;
    }
    return -ENODEV;
}

static int32_t dde_tx_packet_impl(const uint8_t *data, size_t len) {
    return dde_mac80211_has_hw() ? dde_mac80211_tx_eth(data, len)
                                 : dde_core_raw_eth_tx(data, len);
}

static int32_t dde_get_mac_impl(uint8_t out_mac[6]) {
    if (dde_mac80211_has_hw()) return dde_mac80211_get_mac(out_mac);
    if (!g_active_netdev || !out_mac) return -ENODEV;
    memcpy(out_mac, g_active_netdev->dev_addr, ETH_ALEN);
    return 0;
}

static int32_t dde_link_up_impl(void) {
    if (dde_mac80211_has_hw()) return dde_mac80211_link_up();
    return (g_active_netdev && netif_carrier_ok(g_active_netdev)) ? 1 : 0;
}

static void dde_shutdown_impl(void) {
    if (dde_is_fs_module()) dde_vfs_unmount();
    unwind_active_device();
    for (const dde_exitcall_t *fn = __stop_dde_exitcalls; fn > __start_dde_exitcalls; ) {
        --fn;
        if (*fn) (*fn)();
    }
}

__attribute__((visibility("default")))
int32_t dde_module_entry(const struct dde_host_ops *ops, struct dde_driver_api *api) {
    if (!ops || !api || ops->abi_version != UEFI_DRIVERS_ABI_VERSION) return -EINVAL;
    bool has_block_io = (ops->flags & DDE_HOST_FLAG_BLOCK_IO) != 0u;
    if (dde_is_fs_module() && !has_block_io) return -ENOSYS;
    g_ops = ops;
    memset(g_pci_drivers, 0, sizeof(g_pci_drivers));
    memset(g_timers, 0, sizeof(g_timers));
    memset(g_works, 0, sizeof(g_works));
    g_num_works = 0;
    memset(g_napis, 0, sizeof(g_napis));
    memset(g_tasklets, 0, sizeof(g_tasklets));
    memset(g_kthreads, 0, sizeof(g_kthreads));
    g_num_tracked_pages = 0;
    memset(g_page_hash, 0, sizeof(g_page_hash));
    g_current_kthread = NULL;
    g_rx_interceptor = NULL;
    (void)dde_jiffies();
    memset(g_irqs, 0, sizeof(g_irqs));

    bool ran_any = false;
    for (const dde_initcall_t *fn = __start_dde_initcalls; fn < __stop_dde_initcalls; fn++) {
        if (!*fn) continue;
        ran_any = true;
        int rc = (*fn)();
        if (rc != 0) return rc;
    }
    if (!ran_any) return -ENOENT;

    uint32_t drv_count = 0;
    for (int i = 0; i < MAX_PCI_DRIVERS; i++) {
        if (g_pci_drivers[i]) drv_count++;
    }

    /* Populate base v1 network/Wi-Fi API fields individually so pre-FS hosts
     * (without DDE_HOST_FLAG_BLOCK_IO) never receive writes past their buffer.
     */
    api->abi_version = UEFI_DRIVERS_ABI_VERSION;
    api->driver_count = drv_count;
    api->probe_pci = dde_probe_pci_impl;
    api->poll = dde_poll_impl;
    api->tx_packet = dde_tx_packet_impl;
    api->get_mac = dde_get_mac_impl;
    api->link_up = dde_link_up_impl;
    api->shutdown = dde_shutdown_impl;
    api->is_wifi = dde_is_wifi_module() ? 1u : 0u;
    api->reserved_wifi = 0u;
    api->wifi_scan = dde_mac80211_scan;
    api->wifi_connect = dde_mac80211_connect;
    api->wifi_disconnect = dde_mac80211_disconnect;
    api->wifi_status = dde_mac80211_status;

    if (has_block_io) {
        api->is_fs = dde_is_fs_module() ? 1u : 0u;
        api->fs_flags = DDE_FS_MOUNT_RDONLY;
        api->fs_name = dde_is_fs_module() ? dde_vfs_fs_name() : NULL;
        api->fs_mount = dde_vfs_mount;
        api->fs_unmount = dde_vfs_unmount;
        api->fs_stat = dde_vfs_stat;
        api->fs_readdir = dde_vfs_readdir;
        api->fs_read = dde_vfs_read;
        api->fs_readlink = dde_vfs_readlink;
    }
    return 0;
}
