/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Freestanding Linux 6.18.x VFS + buffer_head + bio + folio + fs_context + NLS
 * compatibility layer for read-only Linux filesystem (.udrv) drivers in UEFI.
 */
#ifndef UEFI_DRIVERS_DDE_VFS_H
#define UEFI_DRIVERS_DDE_VFS_H

#include "dde_linux_compat.h"
#include "dde_host.h"
#include "upstream_hdrs/uapi/linux/magic.h"
#ifdef DDE_BTRFS_MODULE
typedef unsigned int xa_mark_t;
#else
#include <linux/xarray.h>
#include <linux/radix-tree.h>
#endif
#include <linux/llist.h>

#ifndef TRACE_DEFINE_ENUM
#define TRACE_DEFINE_ENUM(x)
#endif

/* Forward declarations */
struct super_block;
struct inode;
struct dentry;
struct file;
struct file_system_type;
struct fs_context;
struct fs_parameter;
struct fs_parse_result;
struct fs_parameter_spec;
struct address_space;
struct address_space_operations;
struct buffer_head;
struct bio;
struct bio_set;
struct block_device;
struct bdev_handle;
struct kiocb;
struct iov_iter;
struct dir_context;
struct kstat;
struct kstatfs;
struct iattr;
struct seq_file;
struct vfsmount;
struct path;
struct nameidata;
struct delayed_call;
struct writeback_control;
struct readahead_control;
struct iomap_ops;
struct nls_table;
struct mnt_idmap;
struct user_namespace;
struct xattr_handler;
struct posix_acl;
struct fiemap_extent_info;
struct fileattr;
struct fid;
struct pipe_inode_info;
struct vm_area_desc;

/* ---- Core VFS scalar & UID/GID/stat types ---- */
typedef u32 dev_t;
typedef s64 loff_t;
typedef u64 sector_t;
typedef u32 blk_opf_t;
typedef u8  blk_status_t;
typedef u32 projid_t;
typedef struct { u32 val; } kprojid_t;
typedef u32 errseq_t;
typedef umode_t mode_t;
typedef unsigned long ino_t;
typedef unsigned long pgoff_t;
typedef struct { u32 val; } kuid_t;
typedef struct { u32 val; } kgid_t;
typedef struct { u32 val; } vfsuid_t;
typedef struct { u32 val; } vfsgid_t;
typedef struct { int val[2]; } __kernel_fsid_t;
typedef u32 unicode_t;

#ifndef __cold
#define __cold
#endif
#ifndef GFP_NOFS
#define GFP_NOFS GFP_KERNEL
#endif
#ifndef GFP_NOIO
#define GFP_NOIO GFP_KERNEL
#endif
#ifndef GFP_NOWAIT
#define GFP_NOWAIT GFP_ATOMIC
#endif
#ifndef __GFP_FS
#define __GFP_FS 0
#endif
#ifndef __GFP_NOFAIL
#define __GFP_NOFAIL 0
#endif
#ifndef __GFP_NOWARN
#define __GFP_NOWARN 0
#endif
#ifndef __GFP_MOVABLE
#define __GFP_MOVABLE 0
#endif
#ifndef BLOCK_SIZE
#define BLOCK_SIZE 1024
#endif
#ifndef ENOTBLK
#define ENOTBLK 15
#endif
#ifndef XATTR_SIZE_MAX
#define XATTR_SIZE_MAX 65536
#endif
#ifndef XATTR_NAME_MAX
#define XATTR_NAME_MAX 255
#endif
#ifndef XATTR_LIST_MAX
#define XATTR_LIST_MAX 65536
#endif
#ifndef MODULE_ALIAS
#define MODULE_ALIAS(x)
#endif
#define __dde_strscpy_pad_2(dst, src)    (strscpy_pad)((dst), (src), sizeof(dst))
#define __dde_strscpy_pad_3(dst, src, n) (strscpy_pad)((dst), (src), (n))
#define __dde_strscpy_pad_sel(_1, _2, _3, NAME, ...) NAME
#define strscpy_pad(...) __dde_strscpy_pad_sel(__VA_ARGS__, __dde_strscpy_pad_3, __dde_strscpy_pad_2)(__VA_ARGS__)
typedef u64 blkcnt_t;
typedef u32 errseq_t;
#define KUNIT_STATIC_STUB_REDIRECT(fn, ...) do { } while (0)
#ifndef KERN_CONT
#define KERN_CONT ""
#endif
#define KMEM_CACHE(__struct, __flags) \
    kmem_cache_create(#__struct, sizeof(struct __struct), 0, (__flags), NULL)
#define in_range(b, first, len) ((b) >= (first) && (b) - (first) < (len))
static inline size_t memweight(const void *ptr, size_t bytes) {
    const u8 *p = (const u8 *)ptr;
    size_t ret = 0;
    while (bytes--) {
        u8 v = *p++;
        while (v) { v &= (u8)(v - 1u); ret++; }
    }
    return ret;
}
typedef struct { size_t obj_size; } mempool_t;
static inline mempool_t *mempool_create_slab_pool(int min_nr, struct kmem_cache *kc) {
    (void)min_nr;
    mempool_t *p = (mempool_t *)kzalloc(sizeof(*p), GFP_KERNEL);
    if (p && kc) p->obj_size = kc->obj_size;
    return p;
}
static inline void mempool_destroy(mempool_t *pool) { kfree(pool); }
static inline void *mempool_alloc(mempool_t *pool, gfp_t gfp) {
    return pool && pool->obj_size ? kzalloc(pool->obj_size, gfp) : NULL;
}
static inline void mempool_free(void *element, mempool_t *pool) { (void)pool; kfree(element); }

struct shrink_control {
    gfp_t gfp_mask;
    unsigned long nr_to_scan;
    unsigned long nr_scanned;
};
struct shrinker {
    unsigned long (*count_objects)(struct shrinker *, struct shrink_control *sc);
    unsigned long (*scan_objects)(struct shrinker *, struct shrink_control *sc);
    long batch;
    int seeks;
    void *private_data;
};
static inline struct shrinker *shrinker_alloc(unsigned int flags, const char *fmt, ...) {
    (void)flags; (void)fmt;
    return (struct shrinker *)kzalloc(sizeof(struct shrinker), GFP_KERNEL);
}
static inline void shrinker_register(struct shrinker *s) { (void)s; }
static inline void shrinker_free(struct shrinker *s) { kfree(s); }

static inline bool fsverity_active(const struct inode *i) { (void)i; return false; }
static inline bool fsverity_verify_folio(struct folio *f) { (void)f; return true; }
static inline void fsverity_verify_bio(struct bio *b) { (void)b; }
static inline void fsverity_enqueue_verify_work(struct work_struct *w) { (void)w; }
static inline int  fsverity_file_open(struct inode *i, struct file *f) { (void)i; (void)f; return 0; }
static inline int  fsverity_prepare_setattr(struct dentry *d, struct iattr *a) { (void)d; (void)a; return 0; }
static inline void fsverity_cleanup_inode(struct inode *i) { (void)i; }
static inline void nd_terminate_link(void *name, loff_t len, int maxlen) {
    if (!name) return;
    if (len > maxlen) len = maxlen;
    ((char *)name)[len] = '\0';
}
static inline bool dir_relax_shared(struct inode *inode) { (void)inode; return true; }
static inline bool ra_has_index(struct file_ra_state *ra, pgoff_t index) {
    (void)ra; (void)index; return false;
}
#ifndef EMLINK
#define EMLINK 31
#endif
#ifndef CONFIG_NLS_DEFAULT
#define CONFIG_NLS_DEFAULT "utf8"
#endif
#ifndef XATTR_CREATE
#define XATTR_CREATE  0x1
#define XATTR_REPLACE 0x2
#endif
#ifndef BIT_WORD
#define BIT_WORD(nr) ((nr) / BITS_PER_LONG)
#endif
#ifndef BITMAP_FIRST_WORD_MASK
#define BITMAP_FIRST_WORD_MASK(start) (~0UL << ((start) & (BITS_PER_LONG - 1)))
#endif
#define __set_bit_le(nr, addr)   set_bit((nr), (unsigned long *)(addr))
#define __clear_bit_le(nr, addr) clear_bit((nr), (unsigned long *)(addr))
#define find_next_zero_bit_le(addr, size, offset) find_next_zero_bit((const unsigned long *)(addr), (size), (offset))
#define find_next_bit_le(addr, size, offset)      find_next_bit((const unsigned long *)(addr), (size), (offset))
static inline size_t size_add(size_t a, size_t b) { return (a > SIZE_MAX - b) ? SIZE_MAX : (a + b); }
static inline size_t size_mul(size_t a, size_t b) { return (a && b > SIZE_MAX / a) ? SIZE_MAX : (a * b); }
#define check_add_overflow(a, b, d) __builtin_add_overflow((a), (b), (d))
#define check_sub_overflow(a, b, d) __builtin_sub_overflow((a), (b), (d))
#define check_mul_overflow(a, b, d) __builtin_mul_overflow((a), (b), (d))
static inline void *kvmalloc(size_t size, gfp_t flags) { return kmalloc(size, flags); }
static inline void mutex_lock_nested(struct mutex *lock, unsigned int subclass) { (void)subclass; mutex_lock(lock); }
static inline void le64_add_cpu(__le64 *var, u64 val) { *var = cpu_to_le64(le64_to_cpu(*var) + val); }
static inline void __cpu_to_be16s(__u16 *p) { *p = (__u16)((*p >> 8) | (*p << 8)); }
static inline char *hex_byte_pack(char *buf, u8 byte) {
    static const char hex[] = "0123456789abcdef";
    *buf++ = hex[byte >> 4];
    *buf++ = hex[byte & 0xf];
    return buf;
}
static inline unsigned int blksize_bits(unsigned int size) {
    unsigned int bits = 8;
    do { bits++; size >>= 1; } while (size > 256);
    return bits;
}
static inline int blkdev_issue_zeroout(struct block_device *bdev, sector_t sector, sector_t nr_sects, gfp_t gfp, unsigned flags) {
    (void)bdev; (void)sector; (void)nr_sects; (void)gfp; (void)flags; return -EROFS;
}
#ifndef OFFSET_MAX
#define OFFSET_MAX 0x7fffffffffffffffLL
#endif
typedef u32 uid_t;
typedef u32 gid_t;
#define wait_event(wq, cond) do { (void)(wq); while (!(cond)) {} } while (0)
#define wait_event_interruptible(wq, cond) ({ (void)(wq); while (!(cond)) {} 0; })
static inline dev_t new_decode_dev(u32 dev) { return (dev_t)dev; }
static inline void memzero_page(struct page *page, size_t offset, size_t length) {
    if (page && page->virt_addr) memset((u8 *)page->virt_addr + offset, 0, length);
}
#ifndef WRITE
#define WRITE 1
#endif
#ifndef READ
#define READ 0
#endif
#ifndef EIOCBQUEUED
#define EIOCBQUEUED 529
#endif
#ifndef DEFAULT_RATELIMIT_INTERVAL
#define DEFAULT_RATELIMIT_INTERVAL (5 * HZ)
#define DEFAULT_RATELIMIT_BURST 10
#endif
#ifndef ERR_CAST
static inline void *ERR_CAST(const void *ptr) { return (void *)ptr; }
#endif
#ifndef ENOPARAM
#define ENOPARAM 519
#endif
#ifndef BITMAP_LAST_WORD_MASK
#define BITMAP_LAST_WORD_MASK(nbits) (~0UL >> (-(nbits) & (BITS_PER_LONG - 1)))
#endif
#define set_bit_le(nr, addr)   set_bit((nr), (unsigned long *)(addr))
#define clear_bit_le(nr, addr) clear_bit((nr), (unsigned long *)(addr))
#define test_bit_le(nr, addr)  test_bit((nr), (const unsigned long *)(addr))
static inline u32 hash_32(u32 val, unsigned int bits) {
    return (val * 0x61C88647u) >> (32u - bits);
}
static inline void *kvmalloc_array(size_t n, size_t size, gfp_t flags) {
    return kmalloc_array(n, size, flags);
}
static inline void rcu_barrier(void) {}
static inline void panic(const char *fmt, ...) { printk("PANIC: %s\n", fmt ? fmt : ""); }

struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon;
    long tm_year;
    int tm_wday, tm_yday;
};
static inline time64_t mktime64(const unsigned int year0, const unsigned int mon0,
                                const unsigned int day, const unsigned int hour,
                                const unsigned int min, const unsigned int sec) {
    unsigned int mon = mon0, year = year0;
    if (0 >= (int)(mon -= 2)) { mon += 12; year -= 1; }
    return ((((time64_t)(year / 4 - year / 100 + year / 400 + 367 * mon / 12 + day) +
              year * 365 - 719499) * 24 + hour) * 60 + min) * 60 + sec;
}
static inline void time64_to_tm(time64_t totalsecs, int offset, struct tm *result) {
    (void)totalsecs; (void)offset;
    if (result) memset(result, 0, sizeof(*result));
}

#ifndef SECTOR_SHIFT
#define SECTOR_SHIFT 9
#endif
#ifndef SECTOR_SIZE
#define SECTOR_SIZE (1U << SECTOR_SHIFT)
#endif
#ifndef PAGE_SECTORS
#define PAGE_SECTORS (PAGE_SIZE >> SECTOR_SHIFT)
#endif
#ifndef PAGE_MASK
#define PAGE_MASK (~(PAGE_SIZE - 1UL))
#endif
#ifndef MAX_LFS_FILESIZE
#define MAX_LFS_FILESIZE ((loff_t)0x7fffffffffffffffLL)
#endif
#ifndef PATH_MAX
#define PATH_MAX 4096
#endif
#ifndef NAME_MAX
#define NAME_MAX 255
#endif

/* File mode bits (POSIX S_IF* / S_I*) */
#define S_IFMT   00170000u
#define S_IFSOCK 0140000u
#define S_IFLNK  0120000u
#define S_IFREG  0100000u
#define S_IFBLK  0060000u
#define S_IFDIR  0040000u
#define S_IFCHR  0020000u
#define S_IFIFO  0010000u
#define S_ISUID  0004000u
#define S_ISGID  0002000u
#define S_ISVTX  0001000u
#define S_IRWXUGO 00777u
#define S_IALLUGO 07777u
#define S_IRUGO   00444u
#define S_IWUGO   00222u
#define S_IXUGO   00111u
#define S_IRWXU   00700u
#define S_IRUSR   00400u
#define S_IWUSR   00200u
#define S_IXUSR   00100u
#define S_IRWXG   00070u
#define S_IRGRP   00040u
#define S_IWGRP   00020u
#define S_IXGRP   00010u
#define S_IRWXO   00007u
#define S_IROTH   00004u
#define S_IWOTH   00002u
#define S_IXOTH   00001u

#define S_ISLNK(m)  (((m) & S_IFMT) == S_IFLNK)
#define S_ISREG(m)  (((m) & S_IFMT) == S_IFREG)
#define S_ISDIR(m)  (((m) & S_IFMT) == S_IFDIR)
#define S_ISCHR(m)  (((m) & S_IFMT) == S_IFCHR)
#define S_ISBLK(m)  (((m) & S_IFMT) == S_IFBLK)
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISSOCK(m) (((m) & S_IFMT) == S_IFSOCK)

/* Dirent DT_* constants */
#define DT_UNKNOWN 0
#define DT_FIFO    1
#define DT_CHR     2
#define DT_DIR     4
#define DT_BLK     6
#define DT_REG     8
#define DT_LNK     10
#define DT_SOCK    12
#define DT_WHT     14

static inline unsigned char fs_umode_to_dtype(umode_t mode) {
    if (S_ISREG(mode)) return DT_REG;
    if (S_ISDIR(mode)) return DT_DIR;
    if (S_ISLNK(mode)) return DT_LNK;
    if (S_ISCHR(mode)) return DT_CHR;
    if (S_ISBLK(mode)) return DT_BLK;
    if (S_ISFIFO(mode)) return DT_FIFO;
    if (S_ISSOCK(mode)) return DT_SOCK;
    return DT_UNKNOWN;
}

/* Open / fcntl / seek flags */
#define O_ACCMODE  00000003u
#define O_RDONLY   00000000u
#define O_WRONLY   00000001u
#define O_RDWR     00000002u
#define O_CREAT    00000100u
#define O_EXCL     00000200u
#define O_TRUNC    00001000u
#define O_APPEND   00002000u
#define O_NONBLOCK 00004000u
#define O_DSYNC    00010000u
#define O_DIRECT   00040000u
#define O_LARGEFILE 00100000u
#define O_DIRECTORY 00200000u
#define O_NOFOLLOW  00400000u
#define O_NOATIME   01000000u
#define O_SYNC      04010000u
#define SEEK_SET   0
#define SEEK_CUR   1
#define SEEK_END   2
#define SEEK_DATA  3
#define SEEK_HOLE  4

/* Superblock flags */
#define SB_RDONLY        (1UL << 0)
#define SB_NOSUID        (1UL << 1)
#define SB_NODEV         (1UL << 2)
#define SB_NOEXEC        (1UL << 3)
#define SB_SYNCHRONOUS   (1UL << 4)
#define SB_MANDLOCK      (1UL << 6)
#define SB_DIRSYNC       (1UL << 7)
#define SB_NOATIME       (1UL << 10)
#define SB_NODIRATIME    (1UL << 11)
#define SB_SILENT        (1UL << 15)
#define SB_POSIXACL      (1UL << 16)
#define SB_KERNMOUNT     (1UL << 22)
#define SB_I_VERSION     (1UL << 23)
#define SB_LAZYTIME      (1UL << 25)
#define SB_ACTIVE        (1UL << 30)
#define SB_BORN          (1UL << 29)
#define SB_NOSEC         (1UL << 28)
#define SB_FREEZE_WRITE  1
#define SB_FREEZE_PAGEFAULT 2
#define SB_FREEZE_FS     3

/* Inode flags / state */
#define S_SYNC        (1u << 0)
#define S_NOATIME     (1u << 1)
#define S_APPEND      (1u << 2)
#define S_IMMUTABLE   (1u << 3)
#define S_DEAD        (1u << 4)
#define S_NOQUOTA     (1u << 5)
#define S_DIRSYNC     (1u << 6)
#define S_NOCMTIME    (1u << 7)
#define S_PRIVATE     (1u << 9)
#define S_AUTOMOUNT   (1u << 11)
#define S_NOSEC       (1u << 12)
#define S_ENCRYPTED   (1u << 14)
#define S_CASEFOLD    (1u << 15)
#define S_VERITY      (1u << 16)

#define I_DIRTY_SYNC     (1UL << 0)
#define I_DIRTY_DATASYNC (1UL << 1)
#define I_DIRTY_PAGES    (1UL << 2)
#define I_NEW            (1UL << 3)
#define I_WILL_FREE      (1UL << 4)
#define I_FREEING        (1UL << 5)
#define I_CLEAR          (1UL << 6)
#define I_DIRTY_TIME     (1UL << 11)
#define I_DIRTY_INODE    (I_DIRTY_SYNC | I_DIRTY_DATASYNC)
#define I_DIRTY          (I_DIRTY_INODE | I_DIRTY_PAGES)

/* FS flags */
#define FS_REQUIRES_DEV   1
#define FS_BINARY_MOUNTDATA 2
#define FS_HAS_SUBTYPE    4
#define FS_USERNS_MOUNT   8
#define FS_ALLOW_IDMAP    32768

/* Block I/O op & status codes */
enum req_op {
    REQ_OP_READ    = 0,
    REQ_OP_WRITE   = 1,
    REQ_OP_FLUSH   = 2,
    REQ_OP_DISCARD = 3,
};
#define REQ_OP_MASK       0xffu
#define REQ_SYNC          (1u << 8)
#define REQ_META          (1u << 9)
#define REQ_PRIO          (1u << 10)
#define REQ_RAHEAD        (1u << 11)
#define REQ_FUA           (1u << 12)
#define REQ_PREFLUSH      (1u << 13)
#define REQ_IDLE          (1u << 14)

#define BLK_STS_OK        0u
#define BLK_STS_NOTSUPP   1u
#define BLK_STS_TIMEOUT   2u
#define BLK_STS_IOERR     10u
#define BLK_STS_RESOURCE  9u

/* Additional errno codes used by filesystems */
#ifndef EROFS
#define EROFS 30
#endif
#ifndef ENOTDIR
#define ENOTDIR 20
#endif
#ifndef EISDIR
#define EISDIR 21
#endif
#ifndef ENOTEMPTY
#define ENOTEMPTY 39
#endif
#ifndef ENAMETOOLONG
#define ENAMETOOLONG 36
#endif
#ifndef ELOOP
#define ELOOP 40
#endif
#ifndef EFBIG
#define EFBIG 27
#endif
#ifndef EXDEV
#define EXDEV 18
#endif
#ifndef EACCES
#define EACCES 13
#endif
#ifndef EPERM
#define EPERM 1
#endif
#ifndef ESTALE
#define ESTALE 116
#endif
#ifndef EUCLEAN
#define EUCLEAN 117
#endif
#ifndef EBADMSG
#define EBADMSG 74
#endif
#ifndef EOVERFLOW
#define EOVERFLOW 75
#endif
#ifndef EILSEQ
#define EILSEQ 84
#endif
#ifndef EDQUOT
#define EDQUOT 122
#endif
#ifndef ENODATA
#define ENODATA 61
#endif
#ifndef ENOKEY
#define ENOKEY 126
#endif
#ifndef ESHUTDOWN
#define ESHUTDOWN 108
#endif
#ifndef ERESTARTSYS
#define ERESTARTSYS 512
#endif

/* UID/GID/idmap helpers */
#define GLOBAL_ROOT_UID ((kuid_t){ 0 })
#define GLOBAL_ROOT_GID ((kgid_t){ 0 })
#define INVALID_UID     ((kuid_t){ ~0u })
#define INVALID_GID     ((kgid_t){ ~0u })

struct user_namespace { int dummy; };
struct mnt_idmap { int dummy; };
extern struct user_namespace init_user_ns;
extern struct mnt_idmap nop_mnt_idmap;

static inline kuid_t make_kuid(struct user_namespace *ns, u32 uid) { (void)ns; return (kuid_t){ uid }; }
static inline kgid_t make_kgid(struct user_namespace *ns, u32 gid) { (void)ns; return (kgid_t){ gid }; }
static inline u32 from_kuid(struct user_namespace *ns, kuid_t uid) { (void)ns; return uid.val; }
static inline u32 from_kgid(struct user_namespace *ns, kgid_t gid) { (void)ns; return gid.val; }
static inline u32 from_kuid_munged(struct user_namespace *ns, kuid_t uid) { (void)ns; return uid.val; }
static inline u32 from_kgid_munged(struct user_namespace *ns, kgid_t gid) { (void)ns; return gid.val; }
static inline bool uid_eq(kuid_t a, kuid_t b) { return a.val == b.val; }
static inline bool gid_eq(kgid_t a, kgid_t b) { return a.val == b.val; }
static inline bool uid_valid(kuid_t a) { return a.val != ~0u; }
static inline bool gid_valid(kgid_t a) { return a.val != ~0u; }
static inline kuid_t current_fsuid(void) { return GLOBAL_ROOT_UID; }
static inline kgid_t current_fsgid(void) { return GLOBAL_ROOT_GID; }
static inline kuid_t current_uid(void) { return GLOBAL_ROOT_UID; }
static inline kgid_t current_gid(void) { return GLOBAL_ROOT_GID; }
static inline u16 current_umask(void) { return 0022u; }
static inline vfsuid_t i_uid_into_vfsuid(struct mnt_idmap *idmap, const struct inode *inode) {
    (void)idmap; (void)inode; return (vfsuid_t){ 0 };
}
static inline vfsgid_t i_gid_into_vfsgid(struct mnt_idmap *idmap, const struct inode *inode) {
    (void)idmap; (void)inode; return (vfsgid_t){ 0 };
}
static inline bool vfsuid_eq_kuid(vfsuid_t a, kuid_t b) { return a.val == b.val; }
static inline bool vfsgid_in_group_p(vfsgid_t g) { (void)g; return true; }
static inline kuid_t from_vfsuid(struct mnt_idmap *idmap, struct user_namespace *ns, vfsuid_t u) {
    (void)idmap; (void)ns; return (kuid_t){ u.val };
}
static inline kgid_t from_vfsgid(struct mnt_idmap *idmap, struct user_namespace *ns, vfsgid_t g) {
    (void)idmap; (void)ns; return (kgid_t){ g.val };
}
static inline struct user_namespace *i_user_ns(const struct inode *inode) {
    (void)inode; return &init_user_ns;
}
static inline struct mnt_idmap *file_mnt_idmap(const struct file *file) {
    (void)file; return &nop_mnt_idmap;
}
static inline bool inode_owner_or_capable(struct mnt_idmap *idmap, const struct inode *inode) {
    (void)idmap; (void)inode; return true;
}

#define CAP_SYS_ADMIN       21
#define CAP_FOWNER          3
#define CAP_DAC_OVERRIDE    1
#define CAP_LINUX_IMMUTABLE 9
#define CAP_SYS_RESOURCE    24
#define MAY_EXEC            0x00000001
#define MAY_WRITE           0x00000002
#define MAY_READ            0x00000004

struct fs_struct { int umask; };
struct io_context { unsigned short ioprio; };
struct task_struct {
    struct fs_struct *fs;
    char comm[16];
    unsigned int flags;
    void *journal_info;
    int pid;
    struct io_context *io_context;
};
struct dde_current_task {
    struct fs_struct *fs;
    char comm[16];
    unsigned int flags;
    void *journal_info;
    int pid;
    struct io_context *io_context;
};
extern struct dde_current_task *dde_current_ptr(void);
#ifndef current
#define current (dde_current_ptr())
#endif
#define PF_MEMALLOC      0x00000800u
#define PF_MEMALLOC_NOFS 0x00040000u
static inline int task_pid_nr(void *tsk) { (void)tsk; return 1; }
static inline int in_group_p(kgid_t grp) { (void)grp; return 1; }
static inline kprojid_t make_kprojid(struct user_namespace *ns, u32 id) { (void)ns; return (kprojid_t){ id }; }
static inline u32 from_kprojid(struct user_namespace *ns, kprojid_t id) { (void)ns; return id.val; }
static inline bool projid_eq(kprojid_t a, kprojid_t b) { return a.val == b.val; }
static inline u16 fs_high2lowuid(u32 uid) { return (u16)(uid & 0xffffu); }
static inline u16 fs_high2lowgid(u32 gid) { return (u16)(gid & 0xffffu); }
static inline u16 low_16_bits(u32 x) { return (u16)(x & 0xffffu); }
static inline u16 high_16_bits(u32 x) { return (u16)((x >> 16) & 0xffffu); }
static inline unsigned int MAJOR(dev_t dev) { return (unsigned int)((dev >> 20) & 0xfffu); }
static inline unsigned int MINOR(dev_t dev) { return (unsigned int)(dev & 0xfffffu); }
static inline bool old_valid_dev(dev_t dev) { return MAJOR(dev) < 256 && MINOR(dev) < 256; }
static inline u16 old_encode_dev(dev_t dev) { return (u16)((MAJOR(dev) << 8) | MINOR(dev)); }
static inline dev_t old_decode_dev(u16 val) { return ((dev_t)(val >> 8) << 20) | (val & 0xffu); }
static inline u32 new_encode_dev(dev_t dev) {
    unsigned maj = MAJOR(dev), min = MINOR(dev);
    return (min & 0xffu) | (maj << 8) | ((min & ~0xffu) << 12);
}
static inline __kernel_fsid_t uuid_to_fsid(const u8 *uuid) {
    __kernel_fsid_t f;
    f.val[0] = (int)((u32)uuid[0] | ((u32)uuid[1] << 8) | ((u32)uuid[2] << 16) | ((u32)uuid[3] << 24));
    f.val[1] = (int)((u32)uuid[4] | ((u32)uuid[5] << 8) | ((u32)uuid[6] << 16) | ((u32)uuid[7] << 24));
    return f;
}
#define WHITEOUT_DEV  0
#define WHITEOUT_MODE 0
#define SYSTEM_HALT    2
#define SYSTEM_RESTART 3
#define IOPRIO_CLASS_BE 2
#define IOPRIO_PRIO_VALUE(c, d) (((c) << 13) | (d))
static inline int set_task_ioprio(void *task, int ioprio) { (void)task; (void)ioprio; return 0; }
static inline void set_freezable(void) {}
static inline bool try_to_freeze(void) { return false; }
static inline void schedule(void) {}
static inline struct task_struct *kthread_run_stub(int (*fn)(void *), void *data, const char *fmt, ...) {
    (void)fn; (void)data; (void)fmt; return ERR_PTR(-EOPNOTSUPP);
}
#define kthread_run(fn, data, fmt, ...) kthread_run_stub((fn), (data), (fmt), ##__VA_ARGS__)
static inline bool kthread_should_stop(void) { return true; }
static inline int kthread_stop(struct task_struct *k) { (void)k; return 0; }
static inline int fatal_signal_pending(void *p) { (void)p; return 0; }

/* ---- Timezone / time helpers ---- */
struct timezone {
    int tz_minuteswest;
    int tz_dsttime;
};
extern struct timezone sys_tz;

static inline struct timespec64 current_time(struct inode *inode) {
    (void)inode;
    struct timespec64 ts = { 0, 0 };
    return ts;
}

/* ---- Dev encoding & kstatfs ---- */
static inline u64 huge_encode_dev(dev_t dev) { return (u64)dev; }
static inline __kernel_fsid_t u64_to_fsid(u64 v) {
    __kernel_fsid_t f;
    f.val[0] = (int)(v & 0xffffffffu);
    f.val[1] = (int)(v >> 32);
    return f;
}
struct kstatfs {
    long f_type;
    long f_bsize;
    u64  f_blocks;
    u64  f_bfree;
    u64  f_bavail;
    u64  f_files;
    u64  f_ffree;
    __kernel_fsid_t f_fsid;
    long f_namelen;
    long f_frsize;
    long f_flags;
    long f_spare[4];
};

/* ---- Sync primitives (single-threaded UEFI no-ops) ---- */
typedef struct { int locked; } rw_semaphore_t;
struct rw_semaphore { int locked; };
static inline void init_rwsem(struct rw_semaphore *s) { if (s) s->locked = 0; }
static inline void down_read(struct rw_semaphore *s) { (void)s; }
static inline void up_read(struct rw_semaphore *s) { (void)s; }
static inline int  down_read_trylock(struct rw_semaphore *s) { (void)s; return 1; }
static inline void down_write(struct rw_semaphore *s) { (void)s; }
static inline void up_write(struct rw_semaphore *s) { (void)s; }
static inline int  down_write_trylock(struct rw_semaphore *s) { (void)s; return 1; }
static inline void downgrade_write(struct rw_semaphore *s) { (void)s; }
static inline void down_read_nested(struct rw_semaphore *s, int sub) { (void)s; (void)sub; }
static inline void down_write_nested(struct rw_semaphore *s, int sub) { (void)s; (void)sub; }
static inline int rwsem_is_locked(struct rw_semaphore *s) { (void)s; return 1; }
#define lockdep_assert_held_read(l)  do { (void)(l); } while (0)
#define lockdep_assert_held_write(l) do { (void)(l); } while (0)
static inline bool percpu_counter_initialized(struct percpu_counter *fbc) { return fbc != NULL; }
static inline int ___ratelimit(struct ratelimit_state *rs, const char *func) { (void)rs; (void)func; return 1; }
#define printk_once(fmt, ...) printk(fmt, ##__VA_ARGS__)
#define SEQ_START_TOKEN ((void *)1)
static inline bool list_empty_careful(const struct list_head *head) { return list_empty(head); }
static inline void atomic64_add(s64 i, atomic64_t *v) { if (v) v->counter += i; }
static inline u64 ktime_get_ns(void) { return (u64)ktime_to_ns(ktime_get()); }
static inline time64_t ktime_get_real_seconds(void) { return (time64_t)(ktime_get_ns() / 1000000000ULL); }
static inline unsigned long nsecs_to_jiffies(u64 n) { return (unsigned long)(n / 1000000ULL); }
static inline u32 get_random_u32_below(u32 ceil) { return ceil ? (get_random_u32() % ceil) : 0; }
static inline int __test_and_set_bit_le(int nr, void *addr) {
    u8 *p = ((u8 *)addr) + (nr >> 3);
    u8 m = (u8)(1u << (nr & 7));
    int old = (*p & m) != 0;
    *p |= m;
    return old;
}
#define try_cmpxchg(ptr, oldp, newv) ({ \
    typeof(*(ptr)) __cur = *(ptr); \
    bool __ok = (__cur == *(oldp)); \
    if (__ok) *(ptr) = (newv); \
    else *(oldp) = __cur; \
    __ok; \
})
static inline unsigned long get_zeroed_page(gfp_t gfp) {
    return (unsigned long)kzalloc(PAGE_SIZE, gfp);
}
static inline void free_page(unsigned long addr) { kfree((void *)addr); }
static inline void memalloc_retry_wait(gfp_t gfp) { (void)gfp; }
static inline void kobject_put(void *kobj) { (void)kobj; }
char *kmemdup_nul(const char *s, size_t len, gfp_t gfp);
char *strsep(char **s, const char *ct);
char *strreplace(char *s, char old_c, char new_c);
#define strtomem_pad(dest, src, pad) do { \
    size_t __dl = sizeof(dest); \
    size_t __sl = strlen(src); \
    if (__sl > __dl) __sl = __dl; \
    memcpy((dest), (src), __sl); \
    if (__sl < __dl) memset((char *)(dest) + __sl, (pad), __dl - __sl); \
} while (0)
#define DECLARE_RWSEM(name) struct rw_semaphore name = { 0 }
#define DEFINE_MUTEX(name) struct mutex name = { 0 }
#define DEFINE_SPINLOCK(name) spinlock_t name = { 0 }

typedef struct { int locked; } rwlock_t;
static inline void rwlock_init(rwlock_t *l) { if (l) l->locked = 0; }
static inline void read_lock(rwlock_t *l) { (void)l; }
static inline void read_unlock(rwlock_t *l) { (void)l; }
static inline void write_lock(rwlock_t *l) { (void)l; }
static inline void write_unlock(rwlock_t *l) { (void)l; }
static inline int  write_trylock(rwlock_t *l) { (void)l; return 1; }
static inline int  read_trylock(rwlock_t *l) { (void)l; return 1; }
static inline void read_lock_irqsave(rwlock_t *l, unsigned long flags) { (void)l; (void)flags; }
static inline void read_unlock_irqrestore(rwlock_t *l, unsigned long flags) { (void)l; (void)flags; }
static inline void write_lock_irqsave(rwlock_t *l, unsigned long flags) { (void)l; (void)flags; }
static inline void write_unlock_irqrestore(rwlock_t *l, unsigned long flags) { (void)l; (void)flags; }

struct percpu_counter {
    s64 count;
};
static inline int percpu_counter_init(struct percpu_counter *fbc, s64 amount, gfp_t gfp) {
    (void)gfp; if (fbc) fbc->count = amount; return 0;
}
static inline void percpu_counter_destroy(struct percpu_counter *fbc) { (void)fbc; }
static inline void percpu_counter_add(struct percpu_counter *fbc, s64 amount) { if (fbc) fbc->count += amount; }
static inline void percpu_counter_sub(struct percpu_counter *fbc, s64 amount) { if (fbc) fbc->count -= amount; }
static inline void percpu_counter_inc(struct percpu_counter *fbc) { percpu_counter_add(fbc, 1); }
static inline void percpu_counter_dec(struct percpu_counter *fbc) { percpu_counter_sub(fbc, 1); }
static inline void percpu_counter_set(struct percpu_counter *fbc, s64 amount) { if (fbc) fbc->count = amount; }
static inline s64  percpu_counter_read(struct percpu_counter *fbc) { return fbc ? fbc->count : 0; }
static inline s64  percpu_counter_read_positive(struct percpu_counter *fbc) { return (fbc && fbc->count > 0) ? fbc->count : 0; }
static inline s64  percpu_counter_sum(struct percpu_counter *fbc) { return fbc ? fbc->count : 0; }
static inline s64  percpu_counter_sum_positive(struct percpu_counter *fbc) { return (fbc && fbc->count > 0) ? fbc->count : 0; }
static inline int  percpu_counter_compare(struct percpu_counter *fbc, s64 rhs) {
    s64 c = percpu_counter_sum(fbc);
    return (c > rhs) ? 1 : (c < rhs ? -1 : 0);
}

struct percpu_rw_semaphore { int locked; };
static inline int  percpu_init_rwsem(struct percpu_rw_semaphore *s) { if (s) s->locked = 0; return 0; }
static inline void percpu_free_rwsem(struct percpu_rw_semaphore *s) { (void)s; }
static inline void percpu_down_read(struct percpu_rw_semaphore *s) { (void)s; }
static inline void percpu_up_read(struct percpu_rw_semaphore *s) { (void)s; }
static inline void percpu_down_write(struct percpu_rw_semaphore *s) { (void)s; }
static inline void percpu_up_write(struct percpu_rw_semaphore *s) { (void)s; }

static inline unsigned int memalloc_nofs_save(void) { return 0; }
static inline void memalloc_nofs_restore(unsigned int flags) { (void)flags; }
static inline unsigned int memalloc_noio_save(void) { return 0; }
static inline void memalloc_noio_restore(unsigned int flags) { (void)flags; }

typedef struct { int dummy; } local_lock_t;
#define INIT_LOCAL_LOCK(x) { 0 }
#define local_lock(l) do { (void)(l); } while (0)
#define local_unlock(l) do { (void)(l); } while (0)

typedef struct { unsigned int sequence; } seqlock_t;
typedef struct { unsigned int sequence; } seqcount_t;
static inline void seqlock_init(seqlock_t *s) { if (s) s->sequence = 0; }
static inline unsigned int read_seqbegin(const seqlock_t *s) { return s ? s->sequence : 0; }
static inline int read_seqretry(const seqlock_t *s, unsigned int start) { (void)s; (void)start; return 0; }
static inline void write_seqlock(seqlock_t *s) { if (s) s->sequence++; }
static inline void write_sequnlock(seqlock_t *s) { if (s) s->sequence++; }

struct ratelimit_state {
    int interval;
    int burst;
    int printed;
    int missed;
    unsigned long begin;
};
#define DEFINE_RATELIMIT_STATE(name, interval_init, burst_init) \
    struct ratelimit_state name = { .interval = (interval_init), .burst = (burst_init) }
static inline void ratelimit_state_init(struct ratelimit_state *rs, int interval, int burst) {
    if (!rs) return;
    memset(rs, 0, sizeof(*rs));
    rs->interval = interval;
    rs->burst = burst;
}
static inline int __ratelimit(struct ratelimit_state *rs) { (void)rs; return 1; }
#define pr_err_ratelimited(fmt, ...)  printk("ERR: " fmt, ##__VA_ARGS__)
#define pr_warn_ratelimited(fmt, ...) printk("WRN: " fmt, ##__VA_ARGS__)
#define pr_info_ratelimited(fmt, ...) printk("INF: " fmt, ##__VA_ARGS__)
#define printk_ratelimited(fmt, ...)  printk(fmt, ##__VA_ARGS__)

#define MODULE_ALIAS_FS(name)
#define MODULE_SOFTDEP(dep)

/* ---- seq_file stubs ---- */
struct seq_file {
    char *buf;
    size_t size;
    size_t count;
    void *private;
};
static inline void seq_puts(struct seq_file *m, const char *s) { (void)m; (void)s; }
static inline void seq_putc(struct seq_file *m, char c) { (void)m; (void)c; }
static inline void seq_printf(struct seq_file *m, const char *fmt, ...) { (void)m; (void)fmt; }
static inline void seq_escape(struct seq_file *m, const char *s, const char *esc) { (void)m; (void)s; (void)esc; }

/* ---- qstr & dentry ---- */
struct qstr {
    union {
        struct {
            u32 hash;
            u32 len;
        };
        u64 hash_len;
    };
    const unsigned char *name;
};
#define QSTR_INIT(n, l) { { { .len = (l) } }, .name = (const unsigned char *)(n) }
#define QSTR(n)         QSTR_INIT((n), strlen(n))
#define QSTR_LEN(n, l)  QSTR_INIT((n), (l))

static inline u64 hashlen_string(const void *salt, const char *name) {
    (void)salt;
    u32 h = 0, len = 0;
    while (name && name[len]) { h = h * 31u + (u8)name[len]; len++; }
    return ((u64)len << 32) | h;
}
static inline u32 full_name_hash(const void *salt, const char *name, unsigned int len) {
    (void)salt;
    u32 h = 0;
    for (unsigned int i = 0; i < len; i++) h = h * 31u + (u8)name[i];
    return h;
}
static inline unsigned long init_name_hash(const void *salt) { (void)salt; return 0; }
static inline unsigned long partial_name_hash(unsigned long c, unsigned long prevhash) {
    return (prevhash * 31UL) + c;
}
static inline unsigned long end_name_hash(unsigned long hash) { return hash & 0xffffffffUL; }

#define DCACHE_DISCONNECTED 0x00000020u

typedef s64 qsize_t;
#define no_printk(fmt, ...) ({ if (0) printk(fmt, ##__VA_ARGS__); 0; })
static inline u32 rol32(u32 word, unsigned int shift) {
    return (word << (shift & 31)) | (word >> ((-shift) & 31));
}
static inline u32 ror32(u32 word, unsigned int shift) {
    return (word >> (shift & 31)) | (word << ((-shift) & 31));
}
struct name_snapshot {
    struct qstr name;
    unsigned char inline_name[64];
};
struct blockgroup_lock {
    spinlock_t locks[4];
};
static inline spinlock_t *bgl_lock_ptr(struct blockgroup_lock *bgl, unsigned int block_group) {
    return &bgl->locks[block_group & 3u];
}
static inline void bgl_lock_init(struct blockgroup_lock *bgl) {
    if (bgl) memset(bgl, 0, sizeof(*bgl));
}

struct dentry_operations {
    int (*d_revalidate)(struct inode *, const struct qstr *, struct dentry *, unsigned int);
    int (*d_hash)(const struct dentry *, struct qstr *);
    int (*d_compare)(const struct dentry *, unsigned int, const char *, const struct qstr *);
    int (*d_delete)(const struct dentry *);
    void (*d_release)(struct dentry *);
    void (*d_iput)(struct dentry *, struct inode *);
};

struct dentry {
    unsigned int d_flags;
    struct dentry *d_parent;
    struct qstr d_name;
    struct inode *d_inode;
    unsigned char d_iname[64];
    const struct dentry_operations *d_op;
    struct super_block *d_sb;
    void *d_fsdata;
    struct list_head d_subdirs;
    struct list_head d_child;
    atomic_t d_refcount;
};

static inline struct inode *d_inode(const struct dentry *d) { return d ? d->d_inode : NULL; }
static inline struct inode *d_backing_inode(const struct dentry *d) { return d ? d->d_inode : NULL; }
static inline bool d_really_is_positive(const struct dentry *d) { return d && d->d_inode != NULL; }
static inline bool d_really_is_negative(const struct dentry *d) { return !d || d->d_inode == NULL; }
static inline bool d_is_dir(const struct dentry *d);
static inline bool d_is_symlink(const struct dentry *d);
static inline bool d_unhashed(const struct dentry *d) { (void)d; return false; }
static inline bool IS_ROOT(const struct dentry *d) { return d && d == d->d_parent; }

/* ---- Folio & page cache helpers ---- */
#define PG_locked    0
#define PG_uptodate  1
#define PG_dirty     2
#define PG_private   3
#define PG_error     4
#define PG_writeback 5

struct folio {
    union {
        struct {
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
        struct page page;
    };
};

#define folio_page(folio, n)  (&(folio)->page)
static inline struct folio *page_folio(struct page *page) { return (struct folio *)page; }
static inline void *folio_address(const struct folio *f) { return f ? f->page.virt_addr : NULL; }
static inline unsigned long folio_index(const struct folio *f) { return f ? f->page.index : 0; }
static inline loff_t folio_pos(const struct folio *f) { return f ? ((loff_t)f->page.index << PAGE_SHIFT) : 0; }
static inline size_t folio_size(const struct folio *f) { return f ? (PAGE_SIZE << f->page.order) : PAGE_SIZE; }
static inline unsigned int folio_order(const struct folio *f) { return f ? f->page.order : 0; }
static inline unsigned long folio_nr_pages(const struct folio *f) { return f ? (1UL << f->page.order) : 1UL; }
static inline struct address_space *folio_mapping(const struct folio *f) { return f ? f->page.mapping : NULL; }
static inline void *folio_get_private(const struct folio *f) { return f ? (void *)f->page.private : NULL; }
static inline struct buffer_head *folio_buffers(struct folio *f) {
    return (struct buffer_head *)folio_get_private(f);
}
#define offset_in_folio(folio, p) ((size_t)((uintptr_t)(p) & (folio_size(folio) - 1u)))
static inline void folio_attach_private(struct folio *f, void *data) {
    if (!f) return;
    get_page(&f->page);
    f->page.private = (unsigned long)data;
    f->page.flags |= (1UL << PG_private);
}
static inline void *folio_detach_private(struct folio *f) {
    if (!f) return NULL;
    void *d = (void *)f->page.private;
    bool had_priv = (f->page.flags & (1UL << PG_private)) != 0;
    f->page.private = 0;
    f->page.flags &= ~(1UL << PG_private);
    if (had_priv) put_page(&f->page);
    return d;
}
static inline bool folio_test_uptodate(const struct folio *f) { return f && (f->page.flags & (1UL << PG_uptodate)); }
static inline void folio_mark_uptodate(struct folio *f) { if (f) f->page.flags |= (1UL << PG_uptodate); }
static inline void folio_clear_uptodate(struct folio *f) { if (f) f->page.flags &= ~(1UL << PG_uptodate); }
static inline bool folio_test_locked(const struct folio *f) { return f && (f->page.flags & (1UL << PG_locked)); }
static inline void folio_lock(struct folio *f) { if (f) f->page.flags |= (1UL << PG_locked); }
static inline void folio_unlock(struct folio *f) { if (f) f->page.flags &= ~(1UL << PG_locked); }
static inline void folio_mark_dirty(struct folio *f) { if (f) f->page.flags |= (1UL << PG_dirty); }
static inline void folio_set_mappedtodisk(struct folio *f) { (void)f; }
static inline void folio_clear_dirty(struct folio *f) { if (f) f->page.flags &= ~(1UL << PG_dirty); }
static inline bool folio_test_dirty(const struct folio *f) { return f && (f->page.flags & (1UL << PG_dirty)); }
static inline void folio_end_read(struct folio *f, bool success) {
    if (!f) return;
    if (success) folio_mark_uptodate(f);
    else f->page.flags |= (1UL << PG_error);
    folio_unlock(f);
}
static inline void folio_zero_segment(struct folio *f, size_t start, size_t end) {
    if (!f || !f->page.virt_addr) return;
    size_t sz = folio_size(f);
    if (end > sz) end = sz;
    if (start < end) memset((u8 *)f->page.virt_addr + start, 0, end - start);
}
static inline void folio_zero_range(struct folio *f, size_t start, size_t len) {
    folio_zero_segment(f, start, start + len);
}
static inline void *kmap_local_folio(struct folio *f, size_t offset) {
    return f && f->page.virt_addr ? ((u8 *)f->page.virt_addr + offset) : NULL;
}
static inline void *kmap(struct page *p) { return p ? p->virt_addr : NULL; }
static inline void kunmap(struct page *p) { (void)p; }
static inline void flush_dcache_folio(struct folio *f) { (void)f; }
static inline void flush_dcache_page(struct page *p) { (void)p; }
static inline void folio_get(struct folio *f) { if (f) get_page(&f->page); }
static inline void folio_put(struct folio *f) { if (f) put_page(&f->page); }
static inline struct folio *folio_alloc(gfp_t gfp, unsigned int order) {
    struct page *p = alloc_pages(gfp, order);
    return p ? (struct folio *)p : NULL;
}
static inline void SetPageUptodate(struct page *p) { if (p) p->flags |= (1UL << PG_uptodate); }
static inline int  PageUptodate(struct page *p) { return p && (p->flags & (1UL << PG_uptodate)) ? 1 : 0; }
static inline void ClearPageUptodate(struct page *p) { if (p) p->flags &= ~(1UL << PG_uptodate); }
static inline void unlock_page(struct page *p) { if (p) p->flags &= ~(1UL << PG_locked); }
static inline void SetPageError(struct page *p) { if (p) p->flags |= (1UL << PG_error); }
static inline void lock_page(struct page *p) { if (p) p->flags |= (1UL << PG_locked); }
static inline void __SetPageLocked(struct page *p) { lock_page(p); }
#define VM_MAP         0x00000004u
#define PAGE_KERNEL    0u
#define PAGE_KERNEL_RO 0u
void *vmap(struct page **pages, unsigned int count, unsigned long flags, unsigned long prot);
void  vunmap(const void *addr);
static inline struct page *folio_file_page(struct folio *f, pgoff_t idx) { (void)idx; return f ? &f->page : NULL; }
static inline void memcpy_from_folio(char *to, struct folio *folio, size_t offset, size_t len) {
    if (to && folio && folio->page.virt_addr) memcpy(to, (const u8 *)folio->page.virt_addr + offset, len);
}
static inline void folio_fill_tail(struct folio *folio, size_t offset, const char *from, size_t len) {
    if (!folio || !folio->page.virt_addr) return;
    if (from && len > 0) memcpy((u8 *)folio->page.virt_addr + offset, from, len);
    size_t sz = folio_size(folio);
    if (offset + len < sz) memset((u8 *)folio->page.virt_addr + offset + len, 0, sz - (offset + len));
}
static inline struct buffer_head *create_empty_buffers(struct folio *folio, unsigned long blocksize, unsigned long b_state) {
    (void)folio; (void)blocksize; (void)b_state; return NULL;
}

/* ---- Buffer head ---- */
enum bh_state_bits {
    BH_Uptodate = 0,
    BH_Dirty,
    BH_Lock,
    BH_Req,
    BH_Mapped,
    BH_New,
    BH_Async_Read,
    BH_Async_Write,
    BH_Delay,
    BH_Boundary,
    BH_Write_EIO,
    BH_Unwritten,
    BH_Quiet,
    BH_Meta,
    BH_Prio,
    BH_Verified,
    BH_Defer_Completion,
    BH_PrivateStart,
    BH_JBDPrivateStart = BH_PrivateStart + 8,
};

typedef void (bh_end_io_t)(struct buffer_head *bh, int uptodate);

struct buffer_head {
    unsigned long b_state;
    struct buffer_head *b_this_page;
    struct folio *b_folio;
    sector_t b_blocknr;
    size_t b_size;
    char *b_data;
    struct block_device *b_bdev;
    void (*b_end_io)(struct buffer_head *bh, int uptodate);
    void *b_private;
    struct list_head b_assoc_buffers;
    struct address_space *b_assoc_map;
    spinlock_t b_uptodate_lock;
    atomic_t b_count;
};

#define BUFFER_FNS(bit, name) \
static inline void set_buffer_##name(struct buffer_head *bh) { if (bh) bh->b_state |= (1UL << BH_##bit); } \
static inline void clear_buffer_##name(struct buffer_head *bh) { if (bh) bh->b_state &= ~(1UL << BH_##bit); } \
static inline int buffer_##name(const struct buffer_head *bh) { return bh && (bh->b_state & (1UL << BH_##bit)) ? 1 : 0; }

BUFFER_FNS(Uptodate, uptodate)
BUFFER_FNS(Dirty, dirty)
BUFFER_FNS(Lock, locked)
BUFFER_FNS(Req, req)
BUFFER_FNS(Mapped, mapped)
BUFFER_FNS(New, new)
BUFFER_FNS(Async_Write, async_write)
BUFFER_FNS(Delay, delay)
BUFFER_FNS(Boundary, boundary)
BUFFER_FNS(Write_EIO, write_io_error)
BUFFER_FNS(Unwritten, unwritten)
BUFFER_FNS(Meta, meta)
BUFFER_FNS(Prio, prio)
BUFFER_FNS(Verified, verified)
static inline int buffer_freed(const struct buffer_head *bh) { (void)bh; return 0; }
static inline int trylock_buffer(struct buffer_head *bh) {
    if (!bh || buffer_locked(bh)) return 0;
    set_buffer_locked(bh);
    return 1;
}
static inline unsigned long bh_offset(const struct buffer_head *bh) {
    return bh ? ((unsigned long)(uintptr_t)bh->b_data & (PAGE_SIZE - 1u)) : 0;
}
void end_buffer_read_sync(struct buffer_head *bh, int uptodate);
void end_buffer_write_sync(struct buffer_head *bh, int uptodate);
int  submit_bh(blk_opf_t opf, struct buffer_head *bh);
static inline void __bforget(struct buffer_head *bh) { extern void bforget(struct buffer_head *); bforget(bh); }
static inline void mark_buffer_dirty_inode(struct buffer_head *bh, struct inode *inode) {
    (void)inode; set_buffer_dirty(bh);
}
static inline int bh_uptodate_or_lock(struct buffer_head *bh) {
    if (buffer_uptodate(bh)) return 1;
    set_buffer_locked(bh);
    return 0;
}

static inline void get_bh(struct buffer_head *bh) { if (bh) atomic_inc(&bh->b_count); }
static inline void put_bh(struct buffer_head *bh) { extern void __brelse(struct buffer_head *); __brelse(bh); }
static inline void lock_buffer(struct buffer_head *bh) { set_buffer_locked(bh); }
static inline void unlock_buffer(struct buffer_head *bh) { clear_buffer_locked(bh); }
static inline void wait_on_buffer(struct buffer_head *bh) { (void)bh; }
static inline void __wait_on_buffer(struct buffer_head *bh) { (void)bh; }
static inline void set_bh_page(struct buffer_head *bh, struct page *page, unsigned long offset) {
    bh->b_folio = page_folio(page);
    bh->b_data = (char *)page_address(page) + offset;
}
static inline void folio_set_bh(struct buffer_head *bh, struct folio *folio, unsigned long offset) {
    if (!bh || !folio) return;
    bh->b_folio = folio;
    bh->b_data = (char *)folio_address(folio) + offset;
}
static inline void map_bh(struct buffer_head *bh, struct super_block *sb, sector_t block);

/* ---- Block device & bio ---- */
struct gendisk {
    char disk_name[32];
};

struct block_device {
    dev_t bd_dev;
    u64 bd_nr_sectors;
    u32 bd_block_size;
    u32 bd_logical_block_size;
    struct gendisk *bd_disk;
    struct super_block *bd_super;
    struct inode *bd_inode;
    struct address_space *bd_mapping;
    bool bd_read_only;
};
#define BLK_OPEN_READ            (1u << 0)
#define BLK_OPEN_WRITE           (1u << 1)
#define BLK_OPEN_RESTRICT_WRITES (1u << 2)
#define STAT_WRITE 1
struct blk_holder_ops { int dummy; };
extern const struct blk_holder_ops fs_holder_ops;
static inline struct file *bdev_file_open_by_dev(dev_t dev, unsigned int mode, void *holder, const struct blk_holder_ops *ops) {
    (void)dev; (void)mode; (void)holder; (void)ops; return ERR_PTR(-EOPNOTSUPP);
}
static inline void bdev_fput(struct file *file) { (void)file; }
static inline struct block_device *file_bdev(struct file *file);
static inline int set_blocksize(struct file *file, int size) { (void)file; (void)size; return 0; }
static inline unsigned int bdev_dma_alignment(const struct block_device *bdev) { (void)bdev; return 511u; }
static inline bool bdev_can_atomic_write(const struct block_device *bdev) { (void)bdev; return false; }
static inline unsigned int bdev_atomic_write_unit_min_bytes(const struct block_device *bdev) { (void)bdev; return 0; }
static inline unsigned int bdev_atomic_write_unit_max_bytes(const struct block_device *bdev) { (void)bdev; return 0; }
static inline u64 bdev_write_zeroes_unmap_sectors(const struct block_device *bdev) { (void)bdev; return 0; }
#define part_stat_read(bdev, field) ((void)(bdev), 0UL)
static inline int sb_issue_zeroout(struct super_block *sb, sector_t block, sector_t nr_blocks, gfp_t gfp) {
    (void)sb; (void)block; (void)nr_blocks; (void)gfp; return -EOPNOTSUPP;
}
struct dax_device { int dummy; };
static inline struct dax_device *fs_dax_get_by_bdev(struct block_device *bdev, u64 *start_off, void *holder, const void *ops) {
    (void)bdev; (void)start_off; (void)holder; (void)ops; return NULL;
}
static inline void fs_put_dax(struct dax_device *dax_dev, void *holder) { (void)dax_dev; (void)holder; }
static inline bool daxdev_mapping_supported(unsigned long vm_flags, struct inode *inode, struct dax_device *dax_dev) {
    (void)vm_flags; (void)inode; (void)dax_dev; return false;
}
static inline int dax_break_layout_inode(struct inode *inode, void *fn) { (void)inode; (void)fn; return 0; }
static inline void dax_break_layout_final(struct inode *inode) { (void)inode; }
static inline int dax_writeback_mapping_range(struct address_space *m, struct dax_device *d, struct writeback_control *wbc) {
    (void)m; (void)d; (void)wbc; return 0;
}
static inline int dax_zero_range(struct inode *i, loff_t pos, loff_t len, bool *did_zero, const struct iomap_ops *ops) {
    (void)i; (void)pos; (void)len; (void)did_zero; (void)ops; return -EOPNOTSUPP;
}

struct bdev_handle {
    struct block_device *bdev;
};

static inline sector_t bdev_nr_sectors(const struct block_device *bdev) { return bdev ? bdev->bd_nr_sectors : 0; }
static inline loff_t bdev_nr_bytes(const struct block_device *bdev) { return (loff_t)bdev_nr_sectors(bdev) << SECTOR_SHIFT; }
static inline unsigned int bdev_logical_block_size(const struct block_device *bdev) {
    return (bdev && bdev->bd_logical_block_size) ? bdev->bd_logical_block_size : SECTOR_SIZE;
}
static inline unsigned int bdev_physical_block_size(const struct block_device *bdev) {
    return bdev_logical_block_size(bdev);
}
static inline bool bdev_read_only(const struct block_device *bdev) { return !bdev || bdev->bd_read_only; }
static inline unsigned int bdev_max_discard_sectors(const struct block_device *bdev) { (void)bdev; return 0; }
static inline unsigned int bdev_discard_granularity(const struct block_device *bdev) { (void)bdev; return 0; }
static inline int blkdev_issue_flush(struct block_device *bdev) { (void)bdev; return 0; }
static inline int bdev_freeze(struct block_device *bdev) { (void)bdev; return 0; }
static inline int bdev_thaw(struct block_device *bdev) { (void)bdev; return 0; }
static inline int blkdev_issue_discard(struct block_device *bdev, sector_t sector, sector_t nr_sects, gfp_t gfp) {
    (void)bdev; (void)sector; (void)nr_sects; (void)gfp; return -EOPNOTSUPP;
}
static inline int sync_blockdev(struct block_device *bdev) { (void)bdev; return 0; }
static inline int sync_blockdev_nowait(struct block_device *bdev) { (void)bdev; return 0; }
static inline int sync_blockdev_range(struct block_device *bdev, loff_t lstart, loff_t lend) {
    (void)bdev; (void)lstart; (void)lend; return 0;
}
static inline int invalidate_bdev(struct block_device *bdev) { (void)bdev; return 0; }

struct backing_dev_info {
    unsigned long ra_pages;
    unsigned long io_pages;
};
struct blk_plug { int dummy; };
static inline void blk_start_plug(struct blk_plug *p) { (void)p; }
static inline void blk_finish_plug(struct blk_plug *p) { (void)p; }
struct fstrim_range {
    u64 start;
    u64 len;
    u64 minlen;
};

struct bio_vec {
    struct page *bv_page;
    unsigned int bv_len;
    unsigned int bv_offset;
    void *bv_virt;
};

struct bvec_iter {
    sector_t bi_sector;
    unsigned int bi_size;
    unsigned int bi_idx;
    unsigned int bi_bvec_done;
};

struct bio_set { unsigned int front_pad; };

struct bio {
    struct bio *bi_next;
    struct block_device *bi_bdev;
    blk_opf_t bi_opf;
    unsigned short bi_flags;
    blk_status_t bi_status;
    u8 bi_write_hint;
    struct bvec_iter bi_iter;
    void (*bi_end_io)(struct bio *);
    void *bi_private;
    unsigned short bi_vcnt;
    unsigned short bi_max_vecs;
    struct bio_vec *bi_io_vec;
    atomic_t __bi_cnt;
    struct bio_set *bi_pool;
    struct bio_vec bi_inline_vecs[];
};

#define BIO_MAX_VECS 256u
static inline unsigned int bio_max_segs(unsigned int nr_segs) {
    return nr_segs < BIO_MAX_VECS ? nr_segs : BIO_MAX_VECS;
}
static inline unsigned int bio_sectors(const struct bio *bio) {
    return bio ? (bio->bi_iter.bi_size >> 9) : 0;
}
struct bvec_iter_all {
    struct bio_vec bv;
    unsigned int idx;
};
#define bio_for_each_segment_all(bvl, bio, iter_all) \
    for ((iter_all).idx = 0; (iter_all).idx < (bio)->bi_vcnt && (((bvl) = &(bio)->bi_io_vec[(iter_all).idx]), 1); (iter_all).idx++)

struct folio_iter {
    unsigned int idx;
    struct folio *folio;
    size_t offset;
    size_t length;
};

static inline void *bvec_virt(const struct bio_vec *bvec) {
    if (!bvec) return NULL;
    if (bvec->bv_virt) return (u8 *)bvec->bv_virt + bvec->bv_offset;
    return (bvec->bv_page && bvec->bv_page->virt_addr)
        ? ((u8 *)bvec->bv_page->virt_addr + bvec->bv_offset) : NULL;
}
static inline struct bio_vec *bvec_init_iter_all(struct bvec_iter_all *iter) {
    memset(iter, 0, sizeof(*iter));
    return &iter->bv;
}
static inline bool bio_next_segment(const struct bio *bio, struct bvec_iter_all *iter) {
    if (!bio || iter->idx >= bio->bi_vcnt) return false;
    iter->bv = bio->bi_io_vec[iter->idx++];
    return true;
}
static inline void bio_first_folio(struct folio_iter *fi, struct bio *bio, int i) {
    fi->idx = (unsigned int)i;
    if (bio && fi->idx < bio->bi_vcnt) {
        struct bio_vec *bv = &bio->bi_io_vec[fi->idx];
        fi->folio = page_folio(bv->bv_page);
        fi->offset = bv->bv_offset;
        fi->length = bv->bv_len;
    } else {
        fi->folio = NULL;
        fi->offset = 0;
        fi->length = 0;
    }
}
static inline void bio_next_folio(struct folio_iter *fi, struct bio *bio) {
    bio_first_folio(fi, bio, (int)fi->idx + 1);
}
#define bio_for_each_folio_all(fi, bio) \
    for (bio_first_folio(&(fi), (bio), 0); (fi).folio; bio_next_folio(&(fi), (bio)))

extern struct bio_set fs_bio_set;

static inline void bio_init_inline(struct bio *bio, struct block_device *bdev,
                                   unsigned short max_vecs, blk_opf_t opf) {
    memset(bio, 0, sizeof(*bio));
    bio->bi_bdev = bdev;
    bio->bi_opf = opf;
    bio->bi_max_vecs = max_vecs;
    bio->bi_io_vec = bio->bi_inline_vecs;
    atomic_set(&bio->__bi_cnt, 1);
}
static inline void bio_uninit(struct bio *bio) { (void)bio; }
static inline void bio_free_pages(struct bio *bio) {
    if (!bio) return;
    for (unsigned short i = 0; i < bio->bi_vcnt; i++) {
        if (bio->bi_io_vec[i].bv_page) __free_page(bio->bi_io_vec[i].bv_page);
    }
}
struct bio *bio_alloc_clone(struct block_device *bdev, struct bio *bio_src,
                            gfp_t gfp, struct bio_set *bs);
struct bio *bio_split(struct bio *bio, int sectors, gfp_t gfp, struct bio_set *bs);
void bio_trim(struct bio *bio, sector_t offset, sector_t size);
void bio_chain(struct bio *bio, struct bio *parent);
void bio_add_virt_nofail(struct bio *bio, void *vaddr, unsigned int len);
void bio_add_vmalloc(struct bio *bio, void *vaddr, unsigned int len);
unsigned int bio_add_vmalloc_chunk(struct bio *bio, void *vaddr, unsigned int len);
int bdev_rw_virt(struct block_device *bdev, sector_t sector, void *data,
                 unsigned int len, blk_opf_t opf);
static inline unsigned int bio_add_max_vecs(void *vaddr, unsigned int len) {
    (void)vaddr; (void)len;
    return 1u;
}
static inline sector_t bio_end_sector(const struct bio *bio) {
    return bio ? (bio->bi_iter.bi_sector + bio_sectors(bio)) : 0;
}

struct bio *bio_alloc_bioset(struct block_device *bdev, unsigned short nr_vecs,
                             blk_opf_t opf, gfp_t gfp_mask, struct bio_set *bs);
static inline struct bio *bio_alloc(struct block_device *bdev, unsigned short nr_vecs,
                                    blk_opf_t opf, gfp_t gfp_mask) {
    return bio_alloc_bioset(bdev, nr_vecs, opf, gfp_mask, NULL);
}
static inline struct bio *bio_kmalloc(unsigned short nr_vecs, gfp_t gfp_mask) {
    return bio_alloc_bioset(NULL, nr_vecs, 0, gfp_mask, NULL);
}
void bio_put(struct bio *bio);
static inline void bio_get(struct bio *bio) { if (bio) atomic_inc(&bio->__bi_cnt); }
int  bio_add_page(struct bio *bio, struct page *page, unsigned int len, unsigned int offset);
static inline void __bio_add_page(struct bio *bio, struct page *page, unsigned int len, unsigned int offset) {
    (void)bio_add_page(bio, page, len, offset);
}
bool bio_add_folio(struct bio *bio, struct folio *folio, size_t len, size_t off);
void submit_bio(struct bio *bio);
int  submit_bio_wait(struct bio *bio);
static inline void bio_set_dev(struct bio *bio, struct block_device *bdev) { if (bio) bio->bi_bdev = bdev; }
static inline int blk_status_to_errno(blk_status_t st) { return st == BLK_STS_OK ? 0 : -EIO; }

/* ---- dir_context & file ---- */
typedef bool (*filldir_t)(struct dir_context *, const char *, int, loff_t, u64, unsigned);
struct dir_context {
    filldir_t actor;
    loff_t pos;
};
static inline bool dir_emit(struct dir_context *ctx, const char *name, int namelen,
                            u64 ino, unsigned type) {
    return ctx->actor(ctx, name, namelen, ctx->pos, ino, type);
}
static inline bool dir_emit_dot(struct file *file, struct dir_context *ctx);
static inline bool dir_emit_dotdot(struct file *file, struct dir_context *ctx);
static inline bool dir_emit_dots(struct file *file, struct dir_context *ctx) {
    if (ctx->pos == 0) {
        if (!dir_emit_dot(file, ctx)) return false;
        ctx->pos = 1;
    }
    if (ctx->pos == 1) {
        if (!dir_emit_dotdot(file, ctx)) return false;
        ctx->pos = 2;
    }
    return true;
}

#define WRAP_DIR_ITER(x) \
    static int shared_##x(struct file *file, struct dir_context *ctx) { \
        return x(file, ctx); \
    }

struct path {
    struct vfsmount *mnt;
    struct dentry *dentry;
};

struct file_ra_state {
    unsigned long start;
    unsigned int size;
    unsigned int async_size;
    unsigned int ra_pages;
    unsigned int mmap_miss;
    loff_t prev_pos;
};

struct iov_iter {
    u8 iter_type;
    size_t count;
    void *buf;
    size_t offset;
};

struct kiocb {
    struct file *ki_filp;
    loff_t ki_pos;
    int ki_flags;
};

static inline size_t iov_iter_count(const struct iov_iter *i) { return i ? i->count : 0; }
static inline int iov_iter_rw(const struct iov_iter *i) { (void)i; return READ; }
static inline void iov_iter_revert(struct iov_iter *i, size_t unroll) {
    if (!i) return;
    if (unroll > i->offset) unroll = i->offset;
    i->offset -= unroll;
    i->count += unroll;
}
static inline size_t iov_iter_zero(size_t bytes, struct iov_iter *i) {
    if (!i || bytes == 0) return 0;
    size_t n = bytes < i->count ? bytes : i->count;
    memset((u8 *)i->buf + i->offset, 0, n);
    i->offset += n;
    i->count -= n;
    return n;
}
static inline size_t copy_to_iter(const void *addr, size_t bytes, struct iov_iter *i) {
    if (!i || !addr || bytes == 0) return 0;
    size_t n = bytes < i->count ? bytes : i->count;
    memcpy((u8 *)i->buf + i->offset, addr, n);
    i->offset += n;
    i->count -= n;
    return n;
}
static inline size_t copy_folio_to_iter(struct folio *f, size_t offset, size_t bytes, struct iov_iter *i) {
    return copy_to_iter((const u8 *)folio_address(f) + offset, bytes, i);
}
static inline size_t copy_folio_from_iter_atomic(struct folio *f, size_t offset, size_t bytes, struct iov_iter *i) {
    (void)f; (void)offset; (void)bytes; (void)i; return 0;
}
static inline size_t fault_in_iov_iter_readable(const struct iov_iter *i, size_t bytes) {
    (void)i; (void)bytes; return 0;
}
void kfree_link(void *p);

struct delayed_call {
    void (*fn)(void *);
    void *arg;
};
static inline void set_delayed_call(struct delayed_call *call, void (*fn)(void *), void *arg) {
    if (call) { call->fn = fn; call->arg = arg; }
}
static inline void do_delayed_call(struct delayed_call *call) {
    if (call && call->fn) { call->fn(call->arg); call->fn = NULL; }
}

/* ---- VFS Operations Tables ---- */
typedef int (get_block_t)(struct inode *inode, sector_t iblock,
                          struct buffer_head *bh_result, int create);

struct readahead_control {
    struct address_space *mapping;
    struct file *file;
    unsigned long _index;
    unsigned int _nr_pages;
    unsigned int _batch_count;
};
static inline struct folio *readahead_folio(struct readahead_control *rac) {
    (void)rac; return NULL;
}
static inline unsigned int readahead_count(struct readahead_control *rac) {
    return rac ? rac->_nr_pages : 0;
}
static inline loff_t readahead_pos(struct readahead_control *rac) {
    return rac ? ((loff_t)rac->_index << PAGE_SHIFT) : 0;
}
static inline size_t readahead_length(struct readahead_control *rac) {
    return rac ? ((size_t)rac->_nr_pages << PAGE_SHIFT) : 0;
}
static inline unsigned long readahead_index(struct readahead_control *rac) {
    return rac ? rac->_index : 0;
}
static inline void readahead_expand(struct readahead_control *rac, loff_t new_start, size_t new_len) {
    (void)rac; (void)new_start; (void)new_len;
}
static inline unsigned int __readahead_batch(struct readahead_control *rac, struct page **array, unsigned int array_sz) {
    (void)rac; (void)array; (void)array_sz; return 0;
}
static inline size_t readahead_batch_length(struct readahead_control *rac) {
    (void)rac; return 0;
}
static inline int generic_file_readonly_mmap_prepare(struct vm_area_desc *desc) {
    (void)desc; return -EOPNOTSUPP;
}
static inline int generic_file_mmap_prepare(struct vm_area_desc *desc) {
    (void)desc; return -EOPNOTSUPP;
}
static inline int filemap_fdatawrite_range(struct address_space *m, loff_t s, loff_t e) {
    (void)m; (void)s; (void)e; return 0;
}
static inline int filemap_fdatawait_range(struct address_space *m, loff_t s, loff_t e) {
    (void)m; (void)s; (void)e; return 0;
}
static inline int sync_mapping_buffers(struct address_space *m) { (void)m; return 0; }
static inline void inode_dio_wait(struct inode *i) { (void)i; }
static inline void filemap_invalidate_lock(struct address_space *m) { (void)m; }
static inline void filemap_invalidate_unlock(struct address_space *m) { (void)m; }
static inline void filemap_invalidate_lock_shared(struct address_space *m) { (void)m; }
static inline void filemap_invalidate_unlock_shared(struct address_space *m) { (void)m; }
static inline int file_remove_privs(struct file *f) { (void)f; return 0; }

struct address_space_operations {
    int (*writepage)(struct page *page, struct writeback_control *wbc);
    int (*read_folio)(struct file *, struct folio *);
    int (*writepages)(struct address_space *, struct writeback_control *);
    bool (*dirty_folio)(struct address_space *, struct folio *);
    void (*readahead)(struct readahead_control *);
    int (*write_begin)(const struct kiocb *, struct address_space *mapping,
                       loff_t pos, unsigned len, struct folio **foliop, void **fsdata);
    int (*write_end)(const struct kiocb *, struct address_space *mapping,
                     loff_t pos, unsigned len, unsigned copied,
                     struct folio *folio, void *fsdata);
    sector_t (*bmap)(struct address_space *, sector_t);
    void (*invalidate_folio)(struct folio *, size_t offset, size_t len);
    bool (*release_folio)(struct folio *, gfp_t);
    int (*migrate_folio)(struct address_space *, struct folio *, struct folio *, int);
    ssize_t (*direct_IO)(struct kiocb *, struct iov_iter *iter);
    int (*is_partially_uptodate)(struct folio *, size_t from, size_t count);
    int (*error_remove_folio)(struct address_space *, struct folio *);
    int (*launder_folio)(struct folio *);
    int (*swap_activate)(void *, struct file *, sector_t *);
    void (*swap_deactivate)(struct file *);
};
static inline int buffer_migrate_folio(struct address_space *m, struct folio *dst, struct folio *src, int mode) {
    (void)m; (void)dst; (void)src; (void)mode; return -EOPNOTSUPP;
}
static inline int buffer_migrate_folio_norefs(struct address_space *m, struct folio *dst, struct folio *src, int mode) {
    (void)m; (void)dst; (void)src; (void)mode; return -EOPNOTSUPP;
}
static inline int block_is_partially_uptodate(struct folio *f, size_t from, size_t count) {
    (void)f; (void)from; (void)count; return 0;
}
static inline bool noop_dirty_folio(struct address_space *m, struct folio *f) { (void)m; (void)f; return false; }

#ifdef DDE_BTRFS_MODULE
struct dde_xa_item {
    unsigned long index;
    void *entry;
    unsigned int marks;
};

struct xarray {
    spinlock_t xa_lock;
    gfp_t xa_flags;
    struct dde_xa_item *items;
    size_t count;
    size_t cap;
};
#endif

struct address_space {
    struct inode *host;
    unsigned long flags;
    const struct address_space_operations *a_ops;
    gfp_t gfp_mask;
    unsigned long nrpages;
    pgoff_t writeback_index;
    errseq_t wb_err;
    struct rw_semaphore invalidate_lock;
    spinlock_t i_private_lock;
    struct list_head i_private_list;
    struct xarray i_pages;
};

#define FOP_BUFFER_RASYNC      (1u << 0)
#define FOP_DIO_PARALLEL_WRITE (1u << 1)
#define FOP_DONTCACHE          (1u << 2)
#define FOP_MMAP_SYNC          (1u << 3)
static inline int iocb_bio_iopoll(struct kiocb *kiocb, void *iob, unsigned int flags) {
    (void)kiocb; (void)iob; (void)flags; return 0;
}
static inline unsigned long thp_get_unmapped_area(struct file *f, unsigned long a, unsigned long l, unsigned long p, unsigned long fl) {
    (void)f; (void)a; (void)l; (void)p; (void)fl; return 0;
}

struct file_operations {
    struct module *owner;
    unsigned int fop_flags;
    loff_t (*llseek)(struct file *, loff_t, int);
    ssize_t (*read)(struct file *, char *, size_t, loff_t *);
    ssize_t (*write)(struct file *, const char *, size_t, loff_t *);
    ssize_t (*read_iter)(struct kiocb *, struct iov_iter *);
    ssize_t (*write_iter)(struct kiocb *, struct iov_iter *);
    int (*iopoll)(struct kiocb *, void *, unsigned int);
    int (*iterate_shared)(struct file *, struct dir_context *);
    long (*unlocked_ioctl)(struct file *, unsigned int, unsigned long);
    long (*compat_ioctl)(struct file *, unsigned int, unsigned long);
    int (*mmap)(struct file *, void *);
    int (*mmap_prepare)(struct vm_area_desc *);
    unsigned long (*get_unmapped_area)(struct file *, unsigned long, unsigned long, unsigned long, unsigned long);
    int (*open)(struct inode *, struct file *);
    int (*flush)(struct file *, void *);
    int (*release)(struct inode *, struct file *);
    int (*fsync)(struct file *, loff_t, loff_t, int datasync);
    long (*fallocate)(struct file *, int mode, loff_t offset, loff_t len);
    int (*fadvise)(struct file *, loff_t, loff_t, int);
    loff_t (*remap_file_range)(struct file *, loff_t, struct file *, loff_t, loff_t, unsigned int);
    ssize_t (*splice_read)(struct file *, loff_t *, struct pipe_inode_info *, size_t, unsigned int);
    ssize_t (*splice_write)(struct pipe_inode_info *, struct file *, loff_t *, size_t, unsigned int);
    int (*uring_cmd)(void *, unsigned int);
};

struct inode_operations {
    struct dentry *(*lookup)(struct inode *, struct dentry *, unsigned int);
    const char *(*get_link)(struct dentry *, struct inode *, struct delayed_call *);
    int (*permission)(struct mnt_idmap *, struct inode *, int);
    int (*readlink)(struct dentry *, char *, int);
    int (*create)(struct mnt_idmap *, struct inode *, struct dentry *, umode_t, bool);
    int (*link)(struct dentry *, struct inode *, struct dentry *);
    int (*unlink)(struct inode *, struct dentry *);
    int (*symlink)(struct mnt_idmap *, struct inode *, struct dentry *, const char *);
    struct dentry *(*mkdir)(struct mnt_idmap *, struct inode *, struct dentry *, umode_t);
    int (*rmdir)(struct inode *, struct dentry *);
    int (*mknod)(struct mnt_idmap *, struct inode *, struct dentry *, umode_t, dev_t);
    int (*rename)(struct mnt_idmap *, struct inode *, struct dentry *,
                  struct inode *, struct dentry *, unsigned int);
    int (*setattr)(struct mnt_idmap *, struct dentry *, struct iattr *);
    int (*getattr)(struct mnt_idmap *, const struct path *, struct kstat *, u32, unsigned int);
    ssize_t (*listxattr)(struct dentry *, char *, size_t);
    int (*fiemap)(struct inode *, struct fiemap_extent_info *, u64 start, u64 len);
    int (*fileattr_get)(struct dentry *, struct fileattr *);
    int (*fileattr_set)(struct mnt_idmap *, struct dentry *, struct fileattr *);
    struct posix_acl *(*get_inode_acl)(struct inode *, int, bool);
    struct posix_acl *(*get_acl)(struct mnt_idmap *, struct dentry *, int);
    int (*set_acl)(struct mnt_idmap *, struct dentry *, struct posix_acl *, int);
    int (*tmpfile)(struct mnt_idmap *, struct inode *, struct file *, umode_t);
    int (*update_time)(struct inode *, int);
};

struct super_operations {
    struct inode *(*alloc_inode)(struct super_block *sb);
    void (*destroy_inode)(struct inode *);
    void (*free_inode)(struct inode *);
    void (*dirty_inode)(struct inode *, int flags);
    int (*write_inode)(struct inode *, struct writeback_control *wbc);
    int (*drop_inode)(struct inode *);
    void (*evict_inode)(struct inode *);
    void (*put_super)(struct super_block *);
    int (*sync_fs)(struct super_block *sb, int wait);
    int (*freeze_super)(struct super_block *);
    int (*freeze_fs)(struct super_block *);
    int (*thaw_super)(struct super_block *);
    int (*unfreeze_fs)(struct super_block *);
    int (*statfs)(struct dentry *, struct kstatfs *);
    int (*remount_fs)(struct super_block *, int *, char *);
    void (*umount_begin)(struct super_block *);
    int (*show_options)(struct seq_file *, struct dentry *);
    int (*show_stats)(struct seq_file *, struct dentry *);
    int (*show_devname)(struct seq_file *, struct dentry *);
    long (*nr_cached_objects)(struct super_block *, struct shrink_control *);
    long (*free_cached_objects)(struct super_block *, struct shrink_control *);
    void (*shutdown)(struct super_block *);
};

#define FILEID_INO32_GEN        1
#define FILEID_INO32_GEN_PARENT 2
struct fid {
    union {
        struct {
            u32 ino;
            u32 gen;
            u32 parent_ino;
            u32 parent_gen;
        } i32;
        u32 raw[0];
    };
};
static inline int generic_encode_ino32_fh(struct inode *inode, __u32 *fh, int *max_len, struct inode *parent) {
    (void)inode; (void)fh; (void)max_len; (void)parent; return 255;
}

struct export_operations {
    int (*encode_fh)(struct inode *inode, __u32 *fh, int *max_len, struct inode *parent);
    struct dentry *(*fh_to_dentry)(struct super_block *sb, struct fid *fid, int fh_len, int fh_type);
    struct dentry *(*fh_to_parent)(struct super_block *sb, struct fid *fid, int fh_len, int fh_type);
    struct dentry *(*get_parent)(struct dentry *child);
    int (*commit_metadata)(struct inode *inode);
};
static inline struct dentry *generic_fh_to_dentry(struct super_block *sb, struct fid *fid, int fh_len, int fh_type,
                                                  struct inode *(*get_inode)(struct super_block *, u64, u32)) {
    (void)sb; (void)fid; (void)fh_len; (void)fh_type; (void)get_inode; return NULL;
}
static inline struct dentry *generic_fh_to_parent(struct super_block *sb, struct fid *fid, int fh_len, int fh_type,
                                                  struct inode *(*get_inode)(struct super_block *, u64, u32)) {
    (void)sb; (void)fid; (void)fh_len; (void)fh_type; (void)get_inode; return NULL;
}

struct xattr_handler {
    const char *name;
    const char *prefix;
    int flags;
    bool (*list)(struct dentry *dentry);
    int (*get)(const struct xattr_handler *, struct dentry *dentry, struct inode *inode,
               const char *name, void *buffer, size_t size);
    int (*set)(const struct xattr_handler *, struct mnt_idmap *idmap, struct dentry *dentry,
               struct inode *inode, const char *name, const void *buffer, size_t size, int flags);
};

/* ---- Core VFS structs: inode, file, super_block ---- */
struct inode {
    umode_t i_mode;
    unsigned short i_opflags;
    kuid_t i_uid;
    kgid_t i_gid;
    unsigned int i_flags;
    const struct inode_operations *i_op;
    struct super_block *i_sb;
    struct address_space *i_mapping;
    unsigned long i_ino;
    unsigned int i_nlink;
    dev_t i_rdev;
    loff_t i_size;
    struct timespec64 __i_atime;
    struct timespec64 __i_mtime;
    struct timespec64 __i_ctime;
    spinlock_t i_lock;
    unsigned short i_bytes;
    u8 i_blkbits;
    u8 i_write_hint;
    u64 i_blocks;
    unsigned long i_state;
    struct rw_semaphore i_rwsem;
    u64 i_version;
    atomic_t i_count;
    atomic_t i_writecount;
    atomic_t i_dio_count;
    const struct file_operations *i_fop;
    struct address_space i_data;
    struct list_head i_sb_list;
    struct list_head i_io_list;
    struct hlist_head i_dentry;
    struct hlist_node i_hash;
    void *i_private;
    const char *i_link;
    u32 i_generation;
    struct rcu_head i_rcu;
};

struct file {
    struct path f_path;
    struct inode *f_inode;
    const struct file_operations *f_op;
    unsigned int f_flags;
    unsigned int f_mode;
    loff_t f_pos;
    struct address_space *f_mapping;
    struct file_ra_state f_ra;
    void *private_data;
    errseq_t f_wb_err;
    u64 f_version;
};

static inline struct block_device *file_bdev(struct file *file) {
    return file ? (struct block_device *)file->private_data : NULL;
}

struct sb_writers {
    int frozen;
};
#define SB_FREEZE_COMPLETE 4
#define SB_INLINECRYPT     (1UL << 27)
#define SB_I_CGROUPWB      0x00000001UL
#define SB_I_ALLOW_HSM     0x00000002UL
#define FS_MGTIME          64
#ifndef UUID_SIZE
#define UUID_SIZE 16
#endif

struct super_block {
    struct list_head s_list;
    dev_t s_dev;
    unsigned char s_blocksize_bits;
    unsigned long s_blocksize;
    loff_t s_maxbytes;
    struct file_system_type *s_type;
    const struct super_operations *s_op;
    const struct dentry_operations *s_d_op;
    const struct export_operations *s_export_op;
    const struct xattr_handler *const *s_xattr;
    unsigned long s_flags;
    unsigned long s_iflags;
    unsigned long s_magic;
    struct dentry *s_root;
    struct rw_semaphore s_umount;
    struct sb_writers s_writers;
    struct block_device *s_bdev;
    struct backing_dev_info *s_bdi;
    struct bdev_handle *s_bdev_handle;
    struct file *s_bdev_file;
    void *s_fs_info;
    u32 s_time_gran;
    time64_t s_time_min;
    time64_t s_time_max;
    char s_id[32];
    uuid_t s_uuid;
    struct list_head s_inodes;
    struct user_namespace *s_user_ns;
    struct shrinker *s_shrink;
    int s_max_links;
};

static inline bool d_is_dir(const struct dentry *d) { return d && d->d_inode && S_ISDIR(d->d_inode->i_mode); }
static inline bool d_is_symlink(const struct dentry *d) { return d && d->d_inode && S_ISLNK(d->d_inode->i_mode); }

static inline void map_bh(struct buffer_head *bh, struct super_block *sb, sector_t block) {
    set_buffer_mapped(bh);
    bh->b_bdev = sb->s_bdev;
    bh->b_blocknr = block;
    bh->b_size = sb->s_blocksize;
}

static inline bool sb_rdonly(const struct super_block *sb) { return !sb || (sb->s_flags & SB_RDONLY) != 0; }
static inline u64 sb_bdev_nr_blocks(struct super_block *sb) {
    return (sb && sb->s_bdev) ? (bdev_nr_bytes(sb->s_bdev) >> sb->s_blocksize_bits) : 0;
}
static inline bool sb_is_blkdev_sb(const struct super_block *sb) { (void)sb; return false; }
static inline struct inode *file_inode(const struct file *f) { return f ? f->f_inode : NULL; }
static inline struct dentry *file_dentry(const struct file *f) { return f ? f->f_path.dentry : NULL; }
static inline loff_t vfs_setpos(struct file *file, loff_t offset, loff_t maxsize) {
    if (offset < 0 || offset > maxsize) return -EINVAL;
    if (file) file->f_pos = offset;
    return offset;
}
static inline loff_t i_size_read(const struct inode *i) { return i ? i->i_size : 0; }
static inline void i_size_write(struct inode *i, loff_t s) { if (i) i->i_size = s; }
static inline void i_uid_write(struct inode *i, uid_t uid) { if (i) i->i_uid.val = uid; }
static inline void i_gid_write(struct inode *i, gid_t gid) { if (i) i->i_gid.val = gid; }
static inline uid_t i_uid_read(const struct inode *i) { return i ? i->i_uid.val : 0; }
static inline gid_t i_gid_read(const struct inode *i) { return i ? i->i_gid.val : 0; }
static inline loff_t inode_get_bytes(struct inode *i) { return i ? ((loff_t)i->i_blocks << 9) + i->i_bytes : 0; }
static inline void inode_set_bytes(struct inode *i, loff_t bytes) {
    if (!i) return;
    i->i_blocks = (u64)bytes >> 9;
    i->i_bytes = (unsigned short)(bytes & 511);
}
static inline void inode_init_owner(struct mnt_idmap *idmap, struct inode *inode, const struct inode *dir, umode_t mode) {
    (void)idmap; (void)dir;
    if (inode) inode->i_mode = mode;
}
static inline int insert_inode_locked(struct inode *inode) { (void)inode; return 0; }
static inline void discard_new_inode(struct inode *inode) { extern void iget_failed(struct inode *); iget_failed(inode); }
static inline char *dentry_path_raw(const struct dentry *dentry, char *buf, int buflen) {
    (void)dentry;
    if (buflen > 1) { buf[buflen - 2] = '/'; buf[buflen - 1] = '\0'; return buf + buflen - 2; }
    return ERR_PTR(-ENAMETOOLONG);
}
static inline struct user_namespace *seq_user_ns(struct seq_file *seq) { (void)seq; return &init_user_ns; }
static inline int posix_acl_chmod(struct mnt_idmap *idmap, struct dentry *dentry, umode_t mode) {
    (void)idmap; (void)dentry; (void)mode; return 0;
}
static inline void mapping_set_error(struct address_space *m, int err) { (void)m; (void)err; }
static inline gfp_t mapping_gfp_constraint(struct address_space *m, gfp_t gfp) { (void)m; return gfp; }
static inline struct folio *writeback_iter(struct address_space *m, struct writeback_control *wbc, struct folio *f, int *err) {
    (void)m; (void)wbc; (void)f; if (err) *err = 0; return NULL;
}
static inline struct buffer_head *__bread(struct block_device *bdev, sector_t block, unsigned size) {
    extern struct buffer_head *__bread_gfp(struct block_device *, sector_t, unsigned, gfp_t);
    return __bread_gfp(bdev, block, size, GFP_KERNEL);
}
static inline struct buffer_head *__getblk(struct block_device *bdev, sector_t block, unsigned size) {
    extern struct buffer_head *__getblk_gfp(struct block_device *, sector_t, unsigned, gfp_t);
    return __getblk_gfp(bdev, block, size, GFP_KERNEL);
}
static inline unsigned int i_blocksize(const struct inode *node) { return 1u << node->i_blkbits; }
static inline int inode_trylock(struct inode *i) { (void)i; return 1; }
static inline void folio_zero_new_buffers(struct folio *f, size_t from, size_t to) { (void)f; (void)from; (void)to; }
static inline void balance_dirty_pages_ratelimited(struct address_space *m) { (void)m; }
static inline ssize_t generic_write_checks(struct kiocb *iocb, struct iov_iter *from) { (void)iocb; (void)from; return -EROFS; }
static inline unsigned long iov_iter_alignment(const struct iov_iter *i) { (void)i; return 0; }
static inline ssize_t __generic_file_write_iter(struct kiocb *iocb, struct iov_iter *from) { (void)iocb; (void)from; return -EROFS; }
static inline ssize_t generic_write_sync(struct kiocb *iocb, ssize_t count) { (void)iocb; return count; }
static inline int __generic_file_fsync(struct file *file, loff_t start, loff_t end, int datasync) {
    (void)file; (void)start; (void)end; (void)datasync; return 0;
}

typedef unsigned int vm_fault_t;
#define VM_FAULT_RETRY   0x0400u
#define VM_FAULT_SIGBUS  0x0002u
#define VM_FAULT_NOPAGE  0x0100u
#define FAULT_FLAG_ALLOW_RETRY 0x04u
#define FAULT_FLAG_RETRY_NOWAIT 0x08u
struct vm_operations_struct;
struct vm_area_struct {
    unsigned long vm_start;
    unsigned long vm_end;
    unsigned long vm_flags;
    unsigned long vm_pgoff;
    struct file *vm_file;
    const struct vm_operations_struct *vm_ops;
};
#define VM_WRITE         0x00000002UL
struct vm_area_desc {
    struct file *file;
    const struct vm_operations_struct *vm_ops;
    unsigned long vm_flags;
    unsigned long start;
    unsigned long end;
    unsigned long pgoff;
};
struct vm_fault {
    struct vm_area_struct *vma;
    unsigned int flags;
    pgoff_t pgoff;
    struct page *page;
    struct page *cow_page;
    struct folio *folio;
};
struct vm_operations_struct {
    vm_fault_t (*fault)(struct vm_fault *vmf);
    vm_fault_t (*huge_fault)(struct vm_fault *vmf, unsigned int order);
    vm_fault_t (*page_mkwrite)(struct vm_fault *vmf);
    vm_fault_t (*pfn_mkwrite)(struct vm_fault *vmf);
    vm_fault_t (*map_pages)(struct vm_fault *vmf, pgoff_t start_pgoff, pgoff_t end_pgoff);
};
static inline vm_fault_t vmf_fs_error(int err) { (void)err; return VM_FAULT_SIGBUS; }
static inline vm_fault_t filemap_fault(struct vm_fault *vmf) { (void)vmf; return VM_FAULT_SIGBUS; }
static inline vm_fault_t filemap_page_mkwrite(struct vm_fault *vmf) { (void)vmf; return VM_FAULT_SIGBUS; }
static inline vm_fault_t filemap_map_pages(struct vm_fault *vmf, pgoff_t s, pgoff_t e) { (void)vmf; (void)s; (void)e; return 0; }
static inline vm_fault_t block_page_mkwrite(struct vm_area_struct *vma, struct vm_fault *vmf, get_block_t get_block) {
    (void)vma; (void)vmf; (void)get_block; return VM_FAULT_SIGBUS;
}
static inline void sb_start_pagefault(struct super_block *sb) { (void)sb; }
static inline void sb_end_pagefault(struct super_block *sb) { (void)sb; }
static inline int file_update_time(struct file *file) { (void)file; return 0; }
#ifndef FAT_IOCTL_GET_ATTRIBUTES
#define FAT_IOCTL_GET_ATTRIBUTES 0x80047210u
#define FAT_IOCTL_SET_ATTRIBUTES 0x40047211u
#endif
#ifndef FITRIM
#define FITRIM 0xC0185879u
#endif

static inline struct timespec64 inode_get_atime(const struct inode *i) { return i->__i_atime; }
static inline struct timespec64 inode_get_mtime(const struct inode *i) { return i->__i_mtime; }
static inline struct timespec64 inode_get_ctime(const struct inode *i) { return i->__i_ctime; }
static inline time64_t inode_get_atime_sec(const struct inode *i) { return i->__i_atime.tv_sec; }
static inline time64_t inode_get_mtime_sec(const struct inode *i) { return i->__i_mtime.tv_sec; }
static inline time64_t inode_get_ctime_sec(const struct inode *i) { return i->__i_ctime.tv_sec; }
static inline struct timespec64 inode_set_atime_to_ts(struct inode *i, struct timespec64 ts) { i->__i_atime = ts; return ts; }
static inline struct timespec64 inode_set_mtime_to_ts(struct inode *i, struct timespec64 ts) { i->__i_mtime = ts; return ts; }
static inline struct timespec64 inode_set_ctime_to_ts(struct inode *i, struct timespec64 ts) { i->__i_ctime = ts; return ts; }
static inline struct timespec64 inode_set_atime(struct inode *i, time64_t sec, long nsec) {
    i->__i_atime.tv_sec = sec; i->__i_atime.tv_nsec = nsec; return i->__i_atime;
}
static inline struct timespec64 inode_set_mtime(struct inode *i, time64_t sec, long nsec) {
    i->__i_mtime.tv_sec = sec; i->__i_mtime.tv_nsec = nsec; return i->__i_mtime;
}
static inline struct timespec64 inode_set_ctime(struct inode *i, time64_t sec, long nsec) {
    i->__i_ctime.tv_sec = sec; i->__i_ctime.tv_nsec = nsec; return i->__i_ctime;
}
static inline struct timespec64 simple_inode_init_ts(struct inode *i) {
    struct timespec64 ts = { 0, 0 };
    i->__i_atime = i->__i_mtime = i->__i_ctime = ts;
    return ts;
}
static inline struct timespec64 inode_set_ctime_current(struct inode *i) { return inode_set_ctime_to_ts(i, current_time(i)); }
static inline void inode_set_iversion(struct inode *i, u64 v) { if (i) i->i_version = v; }
static inline void inode_inc_iversion(struct inode *i) { if (i) i->i_version++; }
static inline u64  inode_peek_iversion(const struct inode *i) { return i ? i->i_version : 0; }
static inline u64  inode_peek_iversion_raw(const struct inode *i) { return i ? i->i_version : 0; }
static inline u64  inode_query_iversion(struct inode *i) { return i ? i->i_version : 0; }
static inline bool inode_eq_iversion(const struct inode *i, u64 old) { return i && i->i_version == old; }
static inline bool inode_needs_sync(struct inode *i) { (void)i; return false; }
static inline int  write_inode_now(struct inode *i, int sync) { (void)i; (void)sync; return 0; }
static inline int  inode_newsize_ok(const struct inode *i, loff_t offset) { (void)i; (void)offset; return 0; }
static inline struct inode *igrab(struct inode *i) { if (i) atomic_inc(&i->i_count); return i; }
static inline void invalidate_inode_buffers(struct inode *i) { (void)i; }
static inline void truncate_pagecache(struct inode *i, loff_t newsize) { (void)i; (void)newsize; }
static inline void set_default_d_op(struct super_block *sb, const struct dentry_operations *ops) {
    if (sb) sb->s_d_op = ops;
}
static inline int sync_filesystem(struct super_block *sb) { (void)sb; return 0; }
static inline int sb_issue_discard(struct super_block *sb, sector_t block, sector_t nr_blocks, gfp_t gfp, unsigned long flags) {
    (void)sb; (void)block; (void)nr_blocks; (void)gfp; (void)flags; return -EOPNOTSUPP;
}
static inline void sb_breadahead(struct super_block *sb, sector_t block) { (void)sb; (void)block; }
static inline struct buffer_head *sb_find_get_block(struct super_block *sb, sector_t block) {
    (void)sb; (void)block; return NULL;
}
static inline char *__getname(void) { return (char *)kzalloc(PATH_MAX, GFP_KERNEL); }
static inline void __putname(void *name) { kfree(name); }
static inline struct dentry *d_find_alias(struct inode *inode) { (void)inode; return NULL; }
static inline void d_rehash(struct dentry *entry) { (void)entry; }
static inline void d_move(struct dentry *dentry, struct dentry *target) { (void)dentry; (void)target; }
static inline void simple_rename_timestamp(struct inode *a, struct dentry *b, struct inode *c, struct dentry *d) {
    (void)a; (void)b; (void)c; (void)d;
}
static inline ssize_t blockdev_direct_IO(struct kiocb *iocb, struct inode *inode,
                                         struct iov_iter *iter, get_block_t get_block) {
    (void)iocb; (void)inode; (void)iter; (void)get_block; return -EINVAL;
}
static inline void set_nlink(struct inode *i, unsigned int nlink) { if (i) i->i_nlink = nlink; }
static inline void inc_nlink(struct inode *i) { if (i) i->i_nlink++; }
static inline void drop_nlink(struct inode *i) { if (i && i->i_nlink > 0) i->i_nlink--; }
static inline void clear_nlink(struct inode *i) { if (i) i->i_nlink = 0; }
static inline void inode_lock(struct inode *i) { down_write(&i->i_rwsem); }
static inline void inode_unlock(struct inode *i) { up_write(&i->i_rwsem); }
static inline void inode_lock_shared(struct inode *i) { down_read(&i->i_rwsem); }
static inline void inode_unlock_shared(struct inode *i) { up_read(&i->i_rwsem); }
static inline bool inode_is_locked(struct inode *i) { (void)i; return true; }
static inline bool is_bad_inode(struct inode *i) { return !i || (i->i_state & I_CLEAR); }
static inline void make_bad_inode(struct inode *i) { if (i) i->i_state |= I_CLEAR; }
static inline bool IS_RDONLY(const struct inode *i) { return !i || sb_rdonly(i->i_sb); }
static inline bool IS_DIRSYNC(const struct inode *i) { return i && (i->i_flags & S_DIRSYNC); }
static inline bool IS_SYNC(const struct inode *i) { return i && (i->i_flags & S_SYNC); }
static inline bool IS_CASEFOLDED(const struct inode *i) { return i && (i->i_flags & S_CASEFOLD); }
static inline bool IS_ENCRYPTED(const struct inode *i) { return i && (i->i_flags & S_ENCRYPTED); }
static inline bool IS_VERITY(const struct inode *i) { return i && (i->i_flags & S_VERITY); }
static inline bool IS_NOQUOTA(const struct inode *i) { (void)i; return true; }
static inline bool IS_IMMUTABLE(const struct inode *i) { return i && (i->i_flags & S_IMMUTABLE); }
static inline bool IS_APPEND(const struct inode *i) { return i && (i->i_flags & S_APPEND); }
static inline bool IS_DEADDIR(const struct inode *i) { return i && (i->i_flags & S_DEAD); }
static inline bool IS_AUTOMOUNT(const struct inode *i) { return i && (i->i_flags & S_AUTOMOUNT); }
static inline bool IS_SWAPFILE(const struct inode *i) { (void)i; return false; }
static inline void mark_inode_dirty(struct inode *i) { (void)i; }
static inline void mark_inode_dirty_sync(struct inode *i) { (void)i; }
static inline int  sync_inode_metadata(struct inode *i, int wait) { (void)i; (void)wait; return 0; }
static inline void file_accessed(struct file *f) { (void)f; }
static inline int  file_modified(struct file *f) { (void)f; return -EROFS; }
static inline void *alloc_inode_sb(struct super_block *sb, struct kmem_cache *cache, gfp_t gfp) {
    (void)sb;
    return kmem_cache_alloc(cache, gfp);
}
static inline void ihold(struct inode *i) { if (i) atomic_inc(&i->i_count); }

static inline bool dir_emit_dot(struct file *file, struct dir_context *ctx) {
    return ctx->actor(ctx, ".", 1, ctx->pos, file_inode(file)->i_ino, DT_DIR);
}
static inline bool dir_emit_dotdot(struct file *file, struct dir_context *ctx) {
    struct dentry *d = file_dentry(file);
    u64 pino = (d && d->d_parent && d->d_parent->d_inode) ? d->d_parent->d_inode->i_ino : file_inode(file)->i_ino;
    return ctx->actor(ctx, "..", 2, ctx->pos, pino, DT_DIR);
}

/* ---- fs_context & fs_parser ---- */
enum fs_context_purpose {
    FS_CONTEXT_FOR_MOUNT = 0,
    FS_CONTEXT_FOR_SUBMOUNT,
    FS_CONTEXT_FOR_RECONFIGURE,
};

struct fs_context_operations {
    void (*free)(struct fs_context *fc);
    int (*dup)(struct fs_context *fc, struct fs_context *src_fc);
    int (*parse_param)(struct fs_context *fc, struct fs_parameter *param);
    int (*parse_monolithic)(struct fs_context *fc, void *data);
    int (*get_tree)(struct fs_context *fc);
    int (*reconfigure)(struct fs_context *fc);
};

struct fs_context {
    const struct fs_context_operations *ops;
    struct file_system_type *fs_type;
    void *fs_private;
    void *s_fs_info;
    void *sget_key;
    struct dentry *root;
    struct user_namespace *user_ns;
    const char *source;
    unsigned int sb_flags;
    unsigned int sb_flags_mask;
    unsigned int lsm_flags;
    enum fs_context_purpose purpose;
    bool need_free;
};

struct constant_table {
    const char *name;
    int value;
};

struct fs_parameter_spec {
    const char *name;
    int (*type)(void);
    u8 opt;
    unsigned short flags;
    const void *data;
};

struct fs_parameter {
    const char *key;
    u8 type;
    union {
        char *string;
        void *blob;
        struct filename *name;
        struct file *file;
    };
    size_t size;
    int dirfd;
};

struct fs_parse_result {
    bool negated;
    union {
        bool boolean;
        int int_32;
        unsigned int uint_32;
        u64 uint_64;
        kuid_t uid;
        kgid_t gid;
    };
};

#define fsparam_flag(NAME, OPT)          { .name = (NAME), .opt = (OPT) }
#define fsparam_flag_no(NAME, OPT)       { .name = (NAME), .opt = (OPT) }
#define fsparam_bool(NAME, OPT)          { .name = (NAME), .opt = (OPT) }
#define fsparam_u32(NAME, OPT)           { .name = (NAME), .opt = (OPT) }
#define fsparam_u32oct(NAME, OPT)        { .name = (NAME), .opt = (OPT) }
#define fsparam_u32hex(NAME, OPT)        { .name = (NAME), .opt = (OPT) }
#define fsparam_s32(NAME, OPT)           { .name = (NAME), .opt = (OPT) }
#define fsparam_u64(NAME, OPT)           { .name = (NAME), .opt = (OPT) }
#define fsparam_string(NAME, OPT)        { .name = (NAME), .opt = (OPT) }
#define fsparam_string_empty(NAME, OPT)  { .name = (NAME), .opt = (OPT) }
#define fsparam_enum(NAME, OPT, ARRAY)   { .name = (NAME), .opt = (OPT), .data = (ARRAY) }
#define fsparam_uid(NAME, OPT)           { .name = (NAME), .opt = (OPT) }
#define fsparam_gid(NAME, OPT)           { .name = (NAME), .opt = (OPT) }
#define fsparam_bdev(NAME, OPT)          { .name = (NAME), .opt = (OPT) }
#define __fsparam(TYPE, NAME, OPT, FLAGS, DATA) { .name = (NAME), .opt = (OPT), .flags = (FLAGS), .data = (DATA) }
#define fs_param_is_flag   NULL
#define fs_param_is_u32    NULL
#define fs_param_is_s32    NULL
#define fs_param_is_u64    NULL
#define fs_param_is_string NULL
#define fs_param_is_enum   NULL
#define fs_param_is_bool   NULL
#define fs_param_is_uid    NULL
#define fs_param_is_gid    NULL
#define fs_param_deprecated 0x0004u

static inline int fs_parse(struct fs_context *fc, const struct fs_parameter_spec *desc,
                           struct fs_parameter *param, struct fs_parse_result *result) {
    (void)fc; (void)desc; (void)param;
    if (result) memset(result, 0, sizeof(*result));
    return -ENOPARAM;
}
#ifndef ENOPARAM
#define ENOPARAM 519
#endif
#define errorfc(fc, fmt, ...)   printk("ERR fs: " fmt "\n", ##__VA_ARGS__)
#define errorf(fc, fmt, ...)    printk("ERR fs: " fmt "\n", ##__VA_ARGS__)
#define warnfc(fc, fmt, ...)    printk("WRN fs: " fmt "\n", ##__VA_ARGS__)
#define infofc(fc, fmt, ...)    printk("INF fs: " fmt "\n", ##__VA_ARGS__)
#define invalfc(fc, fmt, ...)   ({ printk("ERR fs: " fmt "\n", ##__VA_ARGS__); -EINVAL; })
#define invalf(fc, fmt, ...)    ({ printk("ERR fs: " fmt "\n", ##__VA_ARGS__); -EINVAL; })
#define error_plog(l, fmt, ...) printk("ERR fs: " fmt "\n", ##__VA_ARGS__)

struct file_system_type {
    const char *name;
    int fs_flags;
    int (*init_fs_context)(struct fs_context *);
    const struct fs_parameter_spec *parameters;
    struct dentry *(*mount)(struct file_system_type *, int, const char *, void *);
    void (*kill_sb)(struct super_block *);
    struct module *owner;
    struct file_system_type *next;
    struct lock_class_key i_mutex_dir_key;
};

/* ---- NLS (Unicode UTF-8 <-> UTF-16) ---- */
#define NLS_MAX_CHARSET_SIZE 6
enum utf16_endian {
    UTF16_HOST_ENDIAN = 0,
    UTF16_LITTLE_ENDIAN,
    UTF16_BIG_ENDIAN,
};

struct nls_table {
    const char *charset;
    const char *alias;
    int (*uni2char)(wchar_t uni, unsigned char *out, int boundlen);
    int (*char2uni)(const unsigned char *rawstring, int boundlen, wchar_t *uni);
    const unsigned char *charset2lower;
    const unsigned char *charset2upper;
    struct module *owner;
};

struct nls_table *load_nls(const char *charset);
struct nls_table *load_nls_default(void);
void unload_nls(struct nls_table *nls);
int utf8s_to_utf16s(const u8 *s, int inlen, enum utf16_endian endian, wchar_t *pwcs, int maxout);
int utf16s_to_utf8s(const wchar_t *pwcs, int inlen, enum utf16_endian endian, u8 *s, int maxout);
int utf8_to_utf32(const u8 *s, int inlen, unicode_t *pu);
int utf32_to_utf8(unicode_t u, u8 *s, int maxout);

/* ---- RB-tree (used by ntfs3, ext4, btrfs, xfs) ---- */
struct rb_node {
    unsigned long __rb_parent_color;
    struct rb_node *rb_right;
    struct rb_node *rb_left;
};
struct rb_root {
    struct rb_node *rb_node;
};
struct rb_root_cached {
    struct rb_root rb_root;
    struct rb_node *rb_leftmost;
};
#define RB_ROOT        (struct rb_root){ NULL }
#define RB_ROOT_CACHED (struct rb_root_cached){ { NULL }, NULL }
#define RB_EMPTY_ROOT(root) ((root)->rb_node == NULL)
#define RB_EMPTY_NODE(node) ((node)->__rb_parent_color == (unsigned long)(node))
#define RB_CLEAR_NODE(node) ((node)->__rb_parent_color = (unsigned long)(node))
#define rb_entry(ptr, type, member) container_of(ptr, type, member)
#define rb_entry_safe(ptr, type, member) ({ typeof(ptr) ____ptr = (ptr); ____ptr ? rb_entry(____ptr, type, member) : NULL; })
#define rb_parent(r) ((struct rb_node *)((r)->__rb_parent_color & ~3UL))
static inline void rb_link_node(struct rb_node *node, struct rb_node *parent, struct rb_node **rb_link) {
    node->__rb_parent_color = (unsigned long)parent;
    node->rb_left = node->rb_right = NULL;
    *rb_link = node;
}
void rb_insert_color(struct rb_node *node, struct rb_root *root);
void rb_erase(struct rb_node *node, struct rb_root *root);
struct rb_node *rb_first(const struct rb_root *root);
struct rb_node *rb_last(const struct rb_root *root);
struct rb_node *rb_next(const struct rb_node *node);
struct rb_node *rb_prev(const struct rb_node *node);
struct rb_node *rb_first_postorder(const struct rb_root *root);
struct rb_node *rb_next_postorder(const struct rb_node *node);
void rb_replace_node(struct rb_node *victim, struct rb_node *new_node, struct rb_root *root);
static inline void rb_insert_color_cached(struct rb_node *node, struct rb_root_cached *root, bool leftmost) {
    if (leftmost) root->rb_leftmost = node;
    rb_insert_color(node, &root->rb_root);
}
static inline struct rb_node *rb_erase_cached(struct rb_node *node, struct rb_root_cached *root) {
    struct rb_node *rebalance = NULL;
    if (root->rb_leftmost == node) root->rb_leftmost = rb_next(node);
    rb_erase(node, &root->rb_root);
    return rebalance;
}
static inline struct rb_node *rb_first_cached(const struct rb_root_cached *root) {
    return root ? root->rb_leftmost : NULL;
}
#define rbtree_postorder_for_each_entry_safe(pos, n, root, field) \
    for (pos = rb_entry_safe(rb_first_postorder(root), typeof(*pos), field); \
         pos && ({ n = rb_entry_safe(rb_next_postorder(&pos->field), typeof(*pos), field); 1; }); \
         pos = n)

/* CRC32C (Castagnoli, used by ext4, btrfs, xfs) & CRC16 (ext4) & list_sort */
u32 crc32c(u32 crc, const void *address, unsigned int length);
u16 crc16(u16 crc, const u8 *buffer, size_t len);
typedef int (*list_cmp_func_t)(void *, const struct list_head *, const struct list_head *);
void list_sort(void *priv, struct list_head *head, list_cmp_func_t cmp);

/* ---- VFS & Buffer & Page Cache API ---- */
int  register_filesystem(struct file_system_type *fs);
int  unregister_filesystem(struct file_system_type *fs);
int  get_tree_bdev(struct fs_context *fc, int (*fill_super)(struct super_block *, struct fs_context *));
int  get_tree_bdev_flags(struct fs_context *fc, int (*fill_super)(struct super_block *, struct fs_context *), unsigned int flags);
void kill_block_super(struct super_block *sb);
int  sb_set_blocksize(struct super_block *sb, int size);
int  sb_min_blocksize(struct super_block *sb, int size);

void inode_init_once(struct inode *inode);
struct inode *new_inode(struct super_block *sb);
struct inode *iget_locked(struct super_block *sb, unsigned long ino);
struct inode *iget5_locked(struct super_block *sb, unsigned long hashval,
                           int (*test)(struct inode *, void *),
                           int (*set)(struct inode *, void *), void *data);
struct inode *ilookup(struct super_block *sb, unsigned long ino);
struct inode *ilookup5(struct super_block *sb, unsigned long hashval,
                       int (*test)(struct inode *, void *), void *data);
void unlock_new_inode(struct inode *inode);
void iget_failed(struct inode *inode);
void iput(struct inode *inode);
void clear_inode(struct inode *inode);
void init_special_inode(struct inode *inode, umode_t mode, dev_t rdev);
void insert_inode_hash(struct inode *inode);
void remove_inode_hash(struct inode *inode);
unsigned int iunique(struct super_block *sb, ino_t max_reserved);
int  generic_permission(struct mnt_idmap *idmap, struct inode *inode, int mask);
int  setattr_prepare(struct mnt_idmap *idmap, struct dentry *dentry, struct iattr *attr);
void setattr_copy(struct mnt_idmap *idmap, struct inode *inode, const struct iattr *attr);
void generic_fillattr(struct mnt_idmap *idmap, u32 request_mask, struct inode *inode, struct kstat *stat);
void truncate_inode_pages_final(struct address_space *mapping);
void truncate_inode_pages(struct address_space *mapping, loff_t lstart);
void truncate_setsize(struct inode *inode, loff_t newsize);
void inode_nohighmem(struct inode *inode);

struct dentry *d_make_root(struct inode *root_inode);
struct dentry *d_splice_alias(struct inode *inode, struct dentry *dentry);
void d_instantiate(struct dentry *dentry, struct inode *inode);
void d_add(struct dentry *dentry, struct inode *inode);
struct dentry *d_obtain_alias(struct inode *inode);
struct dentry *dde_vfs_lookup_rel(struct dentry *base, const char *path);
void dput(struct dentry *dentry);
struct dentry *dget(struct dentry *dentry);
void d_drop(struct dentry *dentry);
void d_invalidate(struct dentry *dentry);

/* Buffer head cache */
struct buffer_head *__bread_gfp(struct block_device *bdev, sector_t block, unsigned size, gfp_t gfp);
struct buffer_head *__getblk_gfp(struct block_device *bdev, sector_t block, unsigned size, gfp_t gfp);
struct buffer_head *sb_bread(struct super_block *sb, sector_t block);
struct buffer_head *sb_getblk(struct super_block *sb, sector_t block);
struct buffer_head *sb_bread_unmovable(struct super_block *sb, sector_t block);
int  bh_read(struct buffer_head *bh, blk_opf_t op_flags);
void bh_readahead_batch(int nr, struct buffer_head *bhs[], blk_opf_t op_flags);
void brelse(struct buffer_head *bh);
void bforget(struct buffer_head *bh);
void __brelse(struct buffer_head *bh);
static inline void mark_buffer_dirty(struct buffer_head *bh) { set_buffer_dirty(bh); }
static inline int  sync_dirty_buffer(struct buffer_head *bh) { (void)bh; return 0; }
static inline int  __sync_dirty_buffer(struct buffer_head *bh, blk_opf_t op_flags) { (void)bh; (void)op_flags; return 0; }
static inline int  write_dirty_buffer(struct buffer_head *bh, blk_opf_t op_flags) { (void)bh; (void)op_flags; return 0; }
static inline void clean_bdev_bh_alias(struct buffer_head *bh) { (void)bh; }
static inline void set_bh_write_io_error(struct buffer_head *bh) { set_buffer_write_io_error(bh); }

/* Folio / page reading */
int  block_read_full_folio(struct folio *folio, get_block_t *get_block);
int  mpage_read_folio(struct folio *folio, get_block_t *get_block);
void mpage_readahead(struct readahead_control *rac, get_block_t *get_block);
int  mpage_writepages(struct address_space *mapping, struct writeback_control *wbc, get_block_t *get_block);
int  block_write_begin(struct address_space *mapping, loff_t pos, unsigned len, struct folio **foliop, get_block_t *get_block);
int  generic_write_end(const struct kiocb *iocb, struct address_space *mapping, loff_t pos, unsigned len, unsigned copied, struct folio *folio, void *fsdata);
int  block_write_end(loff_t pos, unsigned len, unsigned copied, struct folio *folio);
sector_t generic_block_bmap(struct address_space *mapping, sector_t block, get_block_t *get_block);
#define FGP_ACCESSED 0x00000001u
#define FGP_LOCK     0x00000002u
#define FGP_CREAT    0x00000004u
#define FGP_WRITE    0x00000008u
#define FGP_NOFS     0x00000010u
#define FGP_NOWAIT     0x00000020u
#define FGP_WRITEBEGIN (FGP_LOCK | FGP_WRITE | FGP_CREAT)

int  filemap_add_folio(struct address_space *mapping, struct folio *folio, pgoff_t index, gfp_t gfp);
struct folio *__filemap_get_folio(struct address_space *mapping, pgoff_t index, unsigned int fgp_flags, gfp_t gfp);
struct page  *find_get_page(struct address_space *mapping, pgoff_t index);
struct folio *read_mapping_folio(struct address_space *mapping, pgoff_t index, struct file *file);
struct page  *read_mapping_page(struct address_space *mapping, pgoff_t index, struct file *file);
ssize_t generic_file_read_iter(struct kiocb *iocb, struct iov_iter *iter);
ssize_t generic_file_write_iter(struct kiocb *iocb, struct iov_iter *iter);
ssize_t filemap_read(struct kiocb *iocb, struct iov_iter *iter, ssize_t already_read);
loff_t  generic_file_llseek(struct file *file, loff_t offset, int whence);
loff_t  noop_llseek(struct file *file, loff_t offset, int whence);
int     generic_file_open(struct inode *inode, struct file *filp);
int     generic_file_fsync(struct file *file, loff_t start, loff_t end, int datasync);
ssize_t generic_read_dir(struct file *filp, char *buf, size_t siz, loff_t *ppos);
int     file_ra_state_init(struct file_ra_state *ra, struct address_space *mapping);
void    page_cache_sync_readahead(struct address_space *mapping, struct file_ra_state *ra,
                                  struct file *file, pgoff_t index, unsigned long req_count);
const char *page_get_link(struct dentry *dentry, struct inode *inode, struct delayed_call *callback);
const char *simple_get_link(struct dentry *dentry, struct inode *inode, struct delayed_call *callback);
int     page_readlink(struct dentry *dentry, char *buffer, int buflen);

extern const struct inode_operations page_symlink_inode_operations;
extern const struct inode_operations simple_symlink_inode_operations;

/* Misc kernel structs & stubs referenced by FS write/ioctl/stat/xattr paths */
struct kstat {
    u32 result_mask;
    umode_t mode;
    unsigned int nlink;
    u32 blksize;
    u64 attributes;
    u64 attributes_mask;
    u64 ino;
    dev_t dev;
    dev_t rdev;
    kuid_t uid;
    kgid_t gid;
    loff_t size;
    struct timespec64 atime;
    struct timespec64 mtime;
    struct timespec64 ctime;
    struct timespec64 btime;
    u64 blocks;
    u32 dio_mem_align;
    u32 dio_offset_align;
    u32 dio_read_offset_align;
    u32 atomic_write_unit_min;
    u32 atomic_write_unit_max;
    u32 atomic_write_segments_max;
    u64 subvol;
};
#define STATX_BASIC_STATS 0x000007ffu
#define STATX_BTIME       0x00000800u
#define STATX_DIOALIGN    0x00002000u
#define STATX_WRITE_ATOMIC 0x00010000u
#define STATX_ATTR_IMMUTABLE  0x00000010u
#define STATX_ATTR_APPEND     0x00000020u
#define STATX_ATTR_NODUMP     0x00000040u
#define STATX_ATTR_COMPRESSED 0x00000004u
#define STATX_ATTR_ENCRYPTED  0x00000800u
#define STATX_ATTR_VERITY     0x00100000u
#define FIEMAP_EXTENT_LAST           0x00000001u
#define FIEMAP_EXTENT_UNKNOWN        0x00000002u
#define FIEMAP_EXTENT_DELALLOC       0x00000004u
#define FIEMAP_EXTENT_ENCODED        0x00000008u
#define FIEMAP_EXTENT_DATA_ENCRYPTED 0x00000080u
#define FIEMAP_EXTENT_DATA_INLINE    0x00000200u
#define FIEMAP_EXTENT_UNWRITTEN      0x00000800u
#define FIEMAP_EXTENT_MERGED         0x00001000u
#define FIEMAP_FLAG_XATTR            0x00000002u
#define FIEMAP_FLAG_CACHE            0x00000004u
struct fiemap_extent_info {
    unsigned int fi_flags;
    unsigned int fi_extents_mapped;
    unsigned int fi_extents_max;
    void *fi_extents_start;
};
static inline int fiemap_prep(struct inode *inode, struct fiemap_extent_info *fieinfo,
                              u64 start, u64 *len, u32 supported_flags) {
    (void)inode; (void)fieinfo; (void)start; (void)len; (void)supported_flags; return -EOPNOTSUPP;
}
#define NR_FREE_PAGES 0
static inline unsigned long global_zone_page_state(int item) { (void)item; return 4096UL; }
static inline void clean_bdev_aliases(struct block_device *bdev, sector_t block, sector_t len) {
    (void)bdev; (void)block; (void)len;
}
static inline int fiemap_fill_next_extent(struct fiemap_extent_info *info, u64 logical, u64 phys, u64 len, u32 flags) {
    (void)info; (void)logical; (void)phys; (void)len; (void)flags; return -EOPNOTSUPP;
}

struct iattr {
    unsigned int ia_valid;
    umode_t ia_mode;
    kuid_t ia_uid;
    kgid_t ia_gid;
    vfsuid_t ia_vfsuid;
    vfsgid_t ia_vfsgid;
    loff_t ia_size;
    struct timespec64 ia_atime;
    struct timespec64 ia_mtime;
    struct timespec64 ia_ctime;
    struct file *ia_file;
};
#define ATTR_MODE  (1u << 0)
#define ATTR_UID   (1u << 1)
#define ATTR_GID   (1u << 2)
#define ATTR_SIZE  (1u << 3)
#define ATTR_ATIME (1u << 4)
#define ATTR_MTIME (1u << 5)
#define ATTR_CTIME (1u << 6)
#define ATTR_ATIME_SET (1u << 7)
#define ATTR_MTIME_SET (1u << 8)
#define ATTR_TIMES_SET (1u << 15)
#define ATTR_FORCE (1u << 9)
#define ATTR_KILL_SUID (1u << 11)
#define ATTR_KILL_SGID (1u << 12)

struct writeback_control {
    long nr_to_write;
    int sync_mode;
    loff_t range_start;
    loff_t range_end;
    unsigned for_sync:1;
    unsigned range_cyclic:1;
    unsigned tagged_writepages:1;
    unsigned for_reclaim:1;
    unsigned no_cgroup_owner:1;
};
#define WB_SYNC_NONE 0
#define WB_SYNC_ALL  1
#define WB_REASON_FS_FREE_SPACE 6
#define PAGECACHE_TAG_DIRTY   0u
#define PAGECACHE_TAG_TOWRITE 1u
#define MAX_PAGECACHE_ORDER   12u
#define S_DAX                 (1u << 13)
#define VM_FAULT_LOCKED       0x0200u
#define VM_HUGEPAGE           0x20000000UL
#define I_MUTEX_XATTR         5
#define QFMT_VFS_OLD          1
#define QFMT_VFS_V0           2
#define QFMT_VFS_V1           4
#define FMODE_NOWAIT          0x800000u
#define FMODE_CAN_ATOMIC_WRITE 0x1000000u
#define IOCB_ATOMIC           (1 << 9)
#define FALLOC_FL_ALLOCATE_RANGE 0x00
#define FALLOC_FL_WRITE_ZEROES   0x80
#define FALLOC_FL_MODE_MASK      0xff
#define LOOKUP_FOLLOW            0x0001u
#define fs_value_is_flag         1
#define fs_value_is_string       2
struct vfsmount {
    struct dentry *mnt_root;
    struct super_block *mnt_sb;
    int mnt_flags;
};
extern const struct qstr dotdot_name;

struct file_kattr;
struct fileattr {
    u32 flags;
    u32 fsx_xflags;
    u32 fsx_extsize;
    u32 fsx_nextents;
    u32 fsx_projid;
    u32 fsx_cowextsize;
    bool flags_valid;
    bool fsx_valid;
};
static inline void fileattr_fill_flags(struct fileattr *fa, u32 flags) {
    if (fa) { fa->flags = flags; fa->flags_valid = true; }
}
#define FS_IMMUTABLE_FL 0x00000010u
#define FS_APPEND_FL    0x00000020u
#define FS_NODUMP_FL    0x00000040u
#define FS_NOATIME_FL   0x00000080u
#define FS_SYNC_FL      0x00000008u
#define FS_DIRSYNC_FL   0x00010000u
#define FS_CASEFOLD_FL  0x40000000u
#define FS_IOC_GETFLAGS 0x80086601u
#define FS_IOC_SETFLAGS 0x40086602u
#define FS_IOC_GETFSLABEL 0x81009431u
#define FS_IOC_SETFSLABEL 0x41009432u
#define FSLABEL_MAX 256u
#define FMODE_READ        0x1u
#define FMODE_WRITE       0x2u
#define FMODE_32BITHASH   0x200u
#define FMODE_64BITHASH   0x400u
#define FMODE_CAN_ODIRECT 0x400000u
#define IOCB_DIRECT (1 << 2)
#define IOCB_NOWAIT (1 << 4)
#define FALLOC_FL_KEEP_SIZE      0x01
#define FALLOC_FL_PUNCH_HOLE     0x02
#define FALLOC_FL_COLLAPSE_RANGE 0x08
#define FALLOC_FL_ZERO_RANGE     0x10
#define FALLOC_FL_INSERT_RANGE   0x20
#define RENAME_NOREPLACE (1u << 0)
#define RENAME_EXCHANGE  (1u << 1)
#define RENAME_WHITEOUT  (1u << 2)
#define LOOKUP_CREATE 0x0200u
#define LOOKUP_RENAME_TARGET 0x0800u
#define LOOKUP_DIRECTORY 0x0002u
#define LOOKUP_RCU 0x0040u

/* Userspace copy & ioctl stubs (UEFI runs in single address space) */
static inline unsigned long copy_to_user(void *to, const void *from, unsigned long n) {
    memcpy(to, from, n); return 0;
}
static inline unsigned long copy_from_user(void *to, const void *from, unsigned long n) {
    memcpy(to, from, n); return 0;
}
#define get_user(x, ptr) ({ (x) = *(ptr); 0; })
#define put_user(x, ptr) ({ *(ptr) = (x); 0; })
static inline int fsnotify_move(struct inode *a, struct inode *b, const struct qstr *c, int d,
                                struct inode *e, struct dentry *f) {
    (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return 0;
}
static inline void fsnotify_create(struct inode *a, struct dentry *b) { (void)a; (void)b; }
static inline void fsnotify_unlink(struct inode *a, struct dentry *b) { (void)a; (void)b; }
static inline void fsnotify_mkdir(struct inode *a, struct dentry *b) { (void)a; (void)b; }
static inline void fsnotify_rmdir(struct inode *a, struct dentry *b) { (void)a; (void)b; }
static inline void fsnotify_change(struct dentry *a, unsigned int b) { (void)a; (void)b; }
static inline int security_inode_init_security(struct inode *a, struct inode *b, const struct qstr *c,
                                               void *d, void *e) {
    (void)a; (void)b; (void)c; (void)d; (void)e; return 0;
}
static inline int security_inode_setattr(struct mnt_idmap *idmap, struct dentry *dentry, struct iattr *attr) {
    (void)idmap; (void)dentry; (void)attr; return 0;
}
static inline int mnt_want_write_file(struct file *f) { (void)f; return -EROFS; }
static inline void mnt_drop_write_file(struct file *f) { (void)f; }
static inline int filemap_write_and_wait_range(struct address_space *m, loff_t s, loff_t e) {
    (void)m; (void)s; (void)e; return 0;
}
static inline int filemap_write_and_wait(struct address_space *m) { (void)m; return 0; }
static inline int file_write_and_wait_range(struct file *f, loff_t s, loff_t e) {
    (void)f; (void)s; (void)e; return 0;
}
static inline void invalidate_mapping_pages(struct address_space *m, pgoff_t s, pgoff_t e) {
    (void)m; (void)s; (void)e;
}
static inline int invalidate_inode_pages2(struct address_space *m) { (void)m; return 0; }
static inline void mapping_set_large_folios(struct address_space *m) { (void)m; }
static inline void mapping_set_gfp_mask(struct address_space *m, gfp_t g) { if (m) m->gfp_mask = g; }
static inline gfp_t mapping_gfp_mask(struct address_space *m) { return m ? m->gfp_mask : GFP_KERNEL; }
static inline int generic_file_mmap(struct file *f, void *vma) { (void)f; (void)vma; return -EOPNOTSUPP; }
static inline ssize_t filemap_splice_read(struct file *f, loff_t *p, struct pipe_inode_info *pipe, size_t l, unsigned int fl) {
    (void)f; (void)p; (void)pipe; (void)l; (void)fl; return -EOPNOTSUPP;
}
static inline ssize_t iter_file_splice_write(struct pipe_inode_info *pipe, struct file *f, loff_t *p, size_t l, unsigned int fl) {
    (void)pipe; (void)f; (void)p; (void)l; (void)fl; return -EOPNOTSUPP;
}
static inline int generic_check_addressable(unsigned blocksize_bits, u64 num_blocks) {
    (void)blocksize_bits; (void)num_blocks; return 0;
}
static inline void block_invalidate_folio(struct folio *f, size_t off, size_t len) { (void)f; (void)off; (void)len; }
static inline bool try_to_free_buffers(struct folio *f) { (void)f; return true; }
static inline bool block_dirty_folio(struct address_space *m, struct folio *f) { (void)m; (void)f; return false; }
static inline int  block_truncate_page(struct address_space *m, loff_t from, get_block_t *gb) {
    (void)m; (void)from; (void)gb; return -EROFS;
}
static inline int  cont_write_begin(struct file *f, struct address_space *m, loff_t pos, unsigned len,
                                    struct folio **fp, get_block_t *gb, loff_t *bytes) {
    (void)f; (void)m; (void)pos; (void)len; (void)fp; (void)gb; (void)bytes; return -EROFS;
}
static inline int  generic_cont_expand_simple(struct inode *i, loff_t sz) { (void)i; (void)sz; return -EROFS; }
static inline int  generic_error_remove_folio(struct address_space *m, struct folio *f) { (void)m; (void)f; return 0; }
static inline int  bdev_validate_blocksize(struct block_device *bdev, int size) {
    (void)bdev; return (size >= 512 && size <= (int)PAGE_SIZE && (size & (size - 1)) == 0) ? 0 : -EINVAL;
}

/* iomap read support (used by xfs, ext4, etc.) */
#define IOMAP_HOLE      0u
#define IOMAP_DELALLOC  1u
#define IOMAP_MAPPED    2u
#define IOMAP_UNWRITTEN 3u
#define IOMAP_INLINE    4u
#define IOMAP_NULL_ADDR ((u64)-1ULL)
#define IOMAP_WRITE     (1u << 0)
#define IOMAP_DIRECT    (1u << 5)
#define IOMAP_DAX       (1u << 6)
#define IOMAP_ATOMIC    (1u << 7)
#define IOMAP_F_NEW        (1u << 0)
#define IOMAP_F_DIRTY      (1u << 1)
#define IOMAP_F_MERGED     (1u << 3)
#define IOMAP_F_ATOMIC_BIO (1u << 7)
#define IOMAP_DIO_FORCE_WAIT (1u << 0)
#define IOMAP_DIO_UNWRITTEN  (1u << 1)

struct iomap {
    u64 addr;
    loff_t offset;
    u64 length;
    u16 type;
    u16 flags;
    struct block_device *bdev;
    struct dax_device *dax_dev;
    void *inline_data;
    u64 validity_cookie;
};

struct iomap_ops {
    int (*iomap_begin)(struct inode *inode, loff_t pos, loff_t length,
                       unsigned flags, struct iomap *iomap, struct iomap *srcmap);
    int (*iomap_end)(struct inode *inode, loff_t pos, loff_t length,
                     ssize_t written, unsigned flags, struct iomap *iomap);
};

struct iomap_dio_ops {
    int (*end_io)(struct kiocb *iocb, ssize_t size, int error, unsigned flags);
    void (*submit_io)(const void *iter, struct bio *bio, loff_t file_offset);
    struct bio_set *bio_set;
};

int iomap_read_folio(struct folio *folio, const struct iomap_ops *ops);
void iomap_readahead(struct readahead_control *rac, const struct iomap_ops *ops);
static inline ssize_t iomap_dio_rw(struct kiocb *iocb, struct iov_iter *iter,
                                   const struct iomap_ops *ops, const struct iomap_dio_ops *dops,
                                   unsigned int dio_flags, void *private_data, size_t done_before) {
    (void)iocb; (void)iter; (void)ops; (void)dops; (void)dio_flags; (void)private_data; (void)done_before;
    return -EOPNOTSUPP;
}
static inline sector_t iomap_bmap(struct address_space *m, sector_t bno, const struct iomap_ops *ops) {
    (void)m; (void)bno; (void)ops; return 0;
}
static inline int iomap_fiemap(struct inode *i, struct fiemap_extent_info *fi, u64 start, u64 len, const struct iomap_ops *ops) {
    (void)i; (void)fi; (void)start; (void)len; (void)ops; return -EOPNOTSUPP;
}
static inline loff_t iomap_seek_data(struct inode *i, loff_t pos, const struct iomap_ops *ops) {
    (void)i; (void)pos; (void)ops; return -ENXIO;
}
static inline loff_t iomap_seek_hole(struct inode *i, loff_t pos, const struct iomap_ops *ops) {
    (void)i; (void)pos; (void)ops; return i ? i->i_size : 0;
}
static inline int iomap_swapfile_activate(void *sis, struct file *f, sector_t *span, const struct iomap_ops *ops) {
    (void)sis; (void)f; (void)span; (void)ops; return -EOPNOTSUPP;
}

/* ---- Extra VFS/ext4/btrfs/xfs read-only helpers ---- */
static inline bool IS_DAX(const struct inode *i) { return i && (i->i_flags & S_DAX); }
static inline bool IS_NOSEC(const struct inode *i) { (void)i; return true; }
static inline int inode_trylock_shared(struct inode *i) { (void)i; return 1; }
static inline void inode_lock_nested(struct inode *i, unsigned subclass) { (void)i; (void)subclass; }
static inline void inode_set_flags(struct inode *i, unsigned int flags, unsigned int mask) {
    if (i) i->i_flags = (i->i_flags & ~mask) | (flags & mask);
}
static inline void inode_set_cached_link(struct inode *i, char *link, int linklen) {
    (void)linklen; if (i) i->i_link = link;
}
static inline void inode_set_iversion_raw(struct inode *i, u64 v) { if (i) i->i_version = v; }
static inline void inode_set_iversion_queried(struct inode *i, u64 v) { if (i) i->i_version = v; }
static inline bool inode_is_open_for_write(const struct inode *i) { (void)i; return false; }
static inline bool inode_is_dirtytime_only(struct inode *i) { (void)i; return false; }
static inline int inode_generic_drop(struct inode *i) { return !i || !i->i_nlink; }
static inline void inode_io_list_del(struct inode *i) { (void)i; }
static inline bool i_uid_needs_update(struct mnt_idmap *idmap, const struct iattr *attr, const struct inode *i) {
    (void)idmap; (void)attr; (void)i; return false;
}
static inline bool i_gid_needs_update(struct mnt_idmap *idmap, const struct iattr *attr, const struct inode *i) {
    (void)idmap; (void)attr; (void)i; return false;
}
static inline void i_uid_update(struct mnt_idmap *idmap, const struct iattr *attr, struct inode *i) {
    (void)idmap; (void)attr; (void)i;
}
static inline void i_gid_update(struct mnt_idmap *idmap, const struct iattr *attr, struct inode *i) {
    (void)idmap; (void)attr; (void)i;
}
static inline struct inode *find_inode_by_ino_rcu(struct super_block *sb, unsigned long ino) {
    return ilookup(sb, ino);
}
static inline void d_instantiate_new(struct dentry *d, struct inode *i) { d_instantiate(d, i); }
static inline void d_tmpfile(struct file *f, struct inode *i) { (void)f; (void)i; }
static inline char *d_path(const struct path *path, char *buf, int buflen) {
    (void)path;
    if (buflen > 1) { buf[0] = '/'; buf[1] = '\0'; return buf; }
    return ERR_PTR(-ENAMETOOLONG);
}
static inline char *file_path(struct file *filp, char *buf, int buflen) {
    return d_path(filp ? &filp->f_path : NULL, buf, buflen);
}
static inline void path_put(const struct path *path) { (void)path; }
static inline int finish_open_simple(struct file *file, int error) { (void)file; return error; }
static inline loff_t generic_file_llseek_size(struct file *file, loff_t offset, int whence, loff_t maxsize, loff_t eof) {
    (void)maxsize; (void)eof; return generic_file_llseek(file, offset, whence);
}
static inline void generic_set_sb_d_ops(struct super_block *sb) { (void)sb; }
static inline int generic_ci_validate_strict_name(struct inode *dir, struct qstr *d_name) { (void)dir; (void)d_name; return 0; }
static inline bool generic_atomic_write_valid(struct kiocb *iocb, struct iov_iter *iter) { (void)iocb; (void)iter; return false; }
static inline void generic_fill_statx_atomic_writes(struct kstat *stat, unsigned int umin, unsigned int umax, unsigned int segs) {
    (void)stat; (void)umin; (void)umax; (void)segs;
}
static inline ssize_t generic_perform_write(struct kiocb *iocb, struct iov_iter *i) { (void)iocb; (void)i; return -EROFS; }
static inline void iov_iter_truncate(struct iov_iter *i, u64 count) { if (i && i->count > count) i->count = (size_t)count; }
static inline bool mapping_large_folio_support(struct address_space *m) { (void)m; return false; }
static inline void mapping_set_folio_order_range(struct address_space *m, unsigned int min, unsigned int max) {
    (void)m; (void)min; (void)max;
}
static inline int mapping_tagged(struct address_space *m, xa_mark_t tag) { (void)m; (void)tag; return 0; }
static inline bool filemap_dirty_folio(struct address_space *m, struct folio *f) { (void)m; (void)f; return false; }
static inline int filemap_flush(struct address_space *m) { (void)m; return 0; }
static inline struct folio *filemap_get_folio(struct address_space *m, pgoff_t idx) {
    return __filemap_get_folio(m, idx, 0, GFP_KERNEL);
}
static inline struct folio *filemap_lock_folio(struct address_space *m, pgoff_t idx) {
    return __filemap_get_folio(m, idx, FGP_LOCK, GFP_KERNEL);
}
struct folio_batch {
    unsigned char nr;
    bool percpu_pvec_drained;
    struct folio *folios[15];
};
static inline void folio_batch_init(struct folio_batch *fb) { if (fb) memset(fb, 0, sizeof(*fb)); }
static inline void folio_batch_release(struct folio_batch *fb) { if (fb) fb->nr = 0; }
static inline unsigned filemap_get_folios(struct address_space *m, pgoff_t *start, pgoff_t end, struct folio_batch *fb) {
    (void)m; (void)start; (void)end; if (fb) fb->nr = 0; return 0;
}
static inline unsigned filemap_get_folios_tag(struct address_space *m, pgoff_t *start, pgoff_t end, xa_mark_t tag, struct folio_batch *fb) {
    (void)m; (void)start; (void)end; (void)tag; if (fb) fb->nr = 0; return 0;
}
static inline bool folio_test_writeback(const struct folio *f) { return f && (f->page.flags & (1UL << PG_writeback)); }
static inline void folio_wait_writeback(struct folio *f) { (void)f; }
static inline void folio_end_writeback(struct folio *f) { if (f) f->page.flags &= ~(1UL << PG_writeback); }
static inline void __folio_start_writeback(struct folio *f, bool keep_write) { (void)f; (void)keep_write; }
static inline void folio_wait_stable(struct folio *f) { (void)f; }
static inline bool folio_clear_dirty_for_io(struct folio *f) { folio_clear_dirty(f); return true; }
static inline void folio_redirty_for_writepage(struct writeback_control *wbc, struct folio *f) { (void)wbc; (void)f; }
static inline bool folio_test_checked(const struct folio *f) { (void)f; return false; }
static inline void folio_set_checked(struct folio *f) { (void)f; }
static inline void folio_clear_checked(struct folio *f) { (void)f; }
static inline bool folio_mapped(struct folio *f) { (void)f; return false; }
static inline bool folio_maybe_dma_pinned(struct folio *f) { (void)f; return false; }
static inline int folio_mkclean(struct folio *f) { (void)f; return 0; }
static inline pgoff_t folio_next_index(struct folio *f) { return f ? (f->page.index + folio_nr_pages(f)) : 0; }
static inline bool folio_contains(struct folio *f, pgoff_t idx) {
    return f && idx >= f->page.index && idx < folio_next_index(f);
}
static inline void folio_zero_segments(struct folio *f, size_t s1, size_t e1, size_t s2, size_t e2) {
    folio_zero_segment(f, s1, e1); folio_zero_segment(f, s2, e2);
}
static inline void *folio_zero_tail(struct folio *f, size_t offset, void *kaddr) {
    folio_zero_segment(f, offset, folio_size(f));
    return kaddr;
}
static inline void tag_pages_for_writeback(struct address_space *m, pgoff_t start, pgoff_t end) {
    (void)m; (void)start; (void)end;
}
static inline void truncate_pagecache_range(struct inode *i, loff_t lstart, loff_t lend) {
    (void)i; (void)lstart; (void)lend;
}
static inline void pagecache_isize_extended(struct inode *i, loff_t from, loff_t to) { (void)i; (void)from; (void)to; }
static inline struct folio *write_begin_get_folio(const struct kiocb *iocb, struct address_space *m, pgoff_t idx, unsigned len) {
    (void)iocb; (void)m; (void)idx; (void)len; return ERR_PTR(-EROFS);
}
static inline int block_commit_write(struct page *p, unsigned from, unsigned to) { (void)p; (void)from; (void)to; return 0; }
static inline void wbc_account_cgroup_owner(struct writeback_control *wbc, struct folio *f, size_t bytes) {
    (void)wbc; (void)f; (void)bytes;
}
static inline void wbc_init_bio(struct writeback_control *wbc, struct bio *bio) { (void)wbc; (void)bio; }
static inline int try_to_writeback_inodes_sb(struct super_block *sb, int reason) { (void)sb; (void)reason; return 0; }
static inline int errseq_check(errseq_t *eseq, errseq_t since) { (void)eseq; (void)since; return 0; }
static inline int errseq_check_and_advance(errseq_t *eseq, errseq_t *since) { (void)eseq; (void)since; return 0; }
static inline struct buffer_head *sb_getblk_gfp(struct super_block *sb, sector_t block, gfp_t gfp) {
    return sb ? __getblk_gfp(sb->s_bdev, block, (unsigned)sb->s_blocksize, gfp) : NULL;
}
static inline struct buffer_head *bdev_getblk(struct block_device *bdev, sector_t block, unsigned size, gfp_t gfp) {
    return __getblk_gfp(bdev, block, size, gfp);
}
static inline struct buffer_head *getblk_unmovable(struct block_device *bdev, sector_t block, unsigned size) {
    return __getblk_gfp(bdev, block, size, GFP_KERNEL);
}
static inline void sb_start_write(struct super_block *sb) { (void)sb; }
static inline int  sb_start_write_trylock(struct super_block *sb) { (void)sb; return 1; }
static inline void sb_end_write(struct super_block *sb) { (void)sb; }
static inline void sb_start_intwrite(struct super_block *sb) { (void)sb; }
static inline int  sb_start_intwrite_trylock(struct super_block *sb) { (void)sb; return 1; }
static inline void sb_end_intwrite(struct super_block *sb) { (void)sb; }
static inline void super_set_uuid(struct super_block *sb, const u8 *uuid, unsigned len) {
    if (sb && uuid) { if (len > 16) len = 16; memcpy(sb->s_uuid.b, uuid, len); }
}
static inline void super_set_sysfs_name_bdev(struct super_block *sb) { (void)sb; }
static inline bool sb_no_casefold_compat_fallback(const struct super_block *sb) { (void)sb; return true; }
static inline void fsnotify_sb_error(struct super_block *sb, struct inode *inode, int error) {
    (void)sb; (void)inode; (void)error;
}
static inline int fs_lookup_param(struct fs_context *fc, struct fs_parameter *param, bool want_bdev, unsigned int flags, struct path *path) {
    (void)fc; (void)param; (void)want_bdev; (void)flags; (void)path; return -EOPNOTSUPP;
}

/* xattr & mbcache stubs */
static inline bool xattr_handler_can_list(const struct xattr_handler *h, struct dentry *d) {
    return h && (!h->list || h->list(d));
}
static inline const char *xattr_prefix(const struct xattr_handler *h) {
    return h ? (h->prefix ? h->prefix : h->name) : NULL;
}
#define MBE_REUSABLE_B 0
struct mb_cache { int dummy; };
struct mb_cache_entry {
    unsigned long e_flags;
    u32 e_key;
    u64 e_value;
};
static inline struct mb_cache *mb_cache_create(int bucket_bits) {
    (void)bucket_bits;
    return (struct mb_cache *)kzalloc(sizeof(struct mb_cache), GFP_KERNEL);
}
static inline void mb_cache_destroy(struct mb_cache *cache) { kfree(cache); }
static inline int mb_cache_entry_create(struct mb_cache *c, gfp_t mask, u32 key, u64 value, bool reusable) {
    (void)c; (void)mask; (void)key; (void)value; (void)reusable; return 0;
}
static inline struct mb_cache_entry *mb_cache_entry_find_first(struct mb_cache *c, u32 key) { (void)c; (void)key; return NULL; }
static inline struct mb_cache_entry *mb_cache_entry_find_next(struct mb_cache *c, struct mb_cache_entry *e) { (void)c; (void)e; return NULL; }
static inline struct mb_cache_entry *mb_cache_entry_delete_or_get(struct mb_cache *c, u32 key, u64 value) {
    (void)c; (void)key; (void)value; return NULL;
}
static inline struct mb_cache_entry *mb_cache_entry_get(struct mb_cache *c, u32 key, u64 value) {
    (void)c; (void)key; (void)value; return NULL;
}
static inline void mb_cache_entry_put(struct mb_cache *c, struct mb_cache_entry *e) { (void)c; (void)e; }
static inline void mb_cache_entry_touch(struct mb_cache *c, struct mb_cache_entry *e) { (void)c; (void)e; }
static inline void mb_cache_entry_wait_unused(struct mb_cache_entry *e) { (void)e; }

/* quota no-op stubs (CONFIG_QUOTA disabled) */
static inline int  dquot_initialize(struct inode *i) { (void)i; return 0; }
static inline bool dquot_initialize_needed(struct inode *i) { (void)i; return false; }
static inline void dquot_drop(struct inode *i) { (void)i; }
static inline int  dquot_file_open(struct inode *i, struct file *f) { return generic_file_open(i, f); }
static inline int  dquot_alloc_inode(struct inode *i) { (void)i; return 0; }
static inline void dquot_free_inode(struct inode *i) { (void)i; }
static inline int  dquot_alloc_block(struct inode *i, qsize_t nr) { (void)i; (void)nr; return 0; }
static inline void dquot_alloc_block_nofail(struct inode *i, qsize_t nr) { (void)i; (void)nr; }
static inline void dquot_free_block(struct inode *i, qsize_t nr) { (void)i; (void)nr; }
static inline int  dquot_reserve_block(struct inode *i, qsize_t nr) { (void)i; (void)nr; return 0; }
static inline int  dquot_claim_block(struct inode *i, qsize_t nr) { (void)i; (void)nr; return 0; }
static inline void dquot_release_reservation_block(struct inode *i, qsize_t nr) { (void)i; (void)nr; }
static inline void dquot_reclaim_block(struct inode *i, qsize_t nr) { (void)i; (void)nr; }
static inline int  dquot_alloc_space_nodirty(struct inode *i, qsize_t nr) { (void)i; (void)nr; return 0; }
static inline void dquot_free_space_nodirty(struct inode *i, qsize_t nr) { (void)i; (void)nr; }
static inline int  dquot_transfer(struct mnt_idmap *idmap, struct inode *i, struct iattr *attr) {
    (void)idmap; (void)i; (void)attr; return 0;
}
static inline int  dquot_writeback_dquots(struct super_block *sb, int type) { (void)sb; (void)type; return 0; }
static inline int  dquot_suspend(struct super_block *sb, int flags) { (void)sb; (void)flags; return 0; }
static inline int  dquot_resume(struct super_block *sb, int flags) { (void)sb; (void)flags; return 0; }
static inline bool sb_any_quota_suspended(struct super_block *sb) { (void)sb; return false; }
static inline bool is_quota_modification(struct mnt_idmap *idmap, struct inode *i, struct iattr *attr) {
    (void)idmap; (void)i; (void)attr; return false;
}

/* Host block I/O bridge (implemented in dde_core.c) */
extern int32_t dde_host_block_info(uint64_t *out_byte_size, uint32_t *out_block_size);
extern int32_t dde_host_block_read(uint64_t byte_offset, void *buf, size_t len);
extern int32_t dde_host_block_write(uint64_t byte_offset, const void *buf, size_t len);

/* VFS module entry hooks exported to dde_core.c */
bool        dde_is_fs_module(void);
const char *dde_vfs_fs_name(void);
int32_t     dde_vfs_mount(uint32_t flags);
void        dde_vfs_unmount(void);
int32_t     dde_vfs_stat(const char *path, struct dde_fs_stat *out_stat);
int32_t     dde_vfs_readdir(const char *path, struct dde_fs_dirent *out_entries,
                            size_t max_entries, size_t offset);
int64_t     dde_vfs_read(const char *path, uint64_t offset, void *buf, size_t len);
int32_t     dde_vfs_readlink(const char *path, char *out_buf, size_t buf_cap);

#ifdef DDE_BTRFS_MODULE
#include "dde_btrfs_compat.h"
#endif

#endif /* UEFI_DRIVERS_DDE_VFS_H */
