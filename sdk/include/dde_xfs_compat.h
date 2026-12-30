/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * XFS-specific Linux 6.18.x compatibility helpers for UEFI DDE.
 * Included via <linux/rhashtable.h> when DDE_XFS_MODULE is defined.
 */
#ifndef UEFI_DRIVERS_DDE_XFS_COMPAT_H
#define UEFI_DRIVERS_DDE_XFS_COMPAT_H

#include "dde_vfs.h"

/* Types & constants */
typedef long __kernel_long_t;
typedef unsigned int blk_mode_t;
typedef struct { u64 val; } pfn_t;

struct kvec {
    void *iov_base;
    size_t iov_len;
};

struct xattr {
    const char *name;
    void *value;
    size_t value_len;
};

#ifndef _RET_IP_
#define _RET_IP_  ((unsigned long)__builtin_return_address(0))
#endif
#ifndef _THIS_IP_
#define _THIS_IP_ ({ __label__ __here; __here: (unsigned long)&&__here; })
#endif

#ifndef MKDEV
#define MKDEV(ma, mi) (((dev_t)(ma) << 20) | ((dev_t)(mi) & 0xfffffu))
#endif
static inline bool sysv_valid_dev(dev_t dev) {
    return MAJOR(dev) < (1u << 14) && MINOR(dev) < (1u << 18);
}
static inline unsigned int sysv_major(u32 dev) { return (dev >> 18) & 0x3fffu; }
static inline unsigned int sysv_minor(u32 dev) { return dev & 0x3ffffu; }
static inline u32 sysv_encode_dev(dev_t dev) {
    return ((u32)MAJOR(dev) << 18) | ((u32)MINOR(dev) & 0x3ffffu);
}

/* Errno & loglevel constants */
#ifndef ENOPROTOOPT
#define ENOPROTOOPT 92
#endif
#ifndef ECANCELED
#define ECANCELED 125
#endif
#ifndef LOGLEVEL_ERR
#define LOGLEVEL_ERR 3
#endif
#ifndef __O_SYNC
#define __O_SYNC 04000000u
#endif
#ifndef FS_LBS
#define FS_LBS 0
#endif
#ifndef PAGECACHE_TAG_WRITEBACK
#define PAGECACHE_TAG_WRITEBACK 2u
#endif
#ifndef I_LINKABLE
#define I_LINKABLE (1UL << 12)
#endif
#ifndef I_MUTEX_NONDIR2
#define I_MUTEX_NONDIR2 6
#endif
#ifndef IOP_XATTR
#define IOP_XATTR 0x0008u
#endif
#ifndef S_ATIME
#define S_ATIME   (1 << 0)
#define S_MTIME   (1 << 1)
#define S_CTIME   (1 << 2)
#define S_VERSION (1 << 3)
#endif
#ifndef STATX_DIO_READ_ALIGN
#define STATX_DIO_READ_ALIGN 0x00020000u
#endif
#ifndef ACL_TYPE_ACCESS
#define ACL_TYPE_ACCESS  0x8000
#define ACL_TYPE_DEFAULT 0x4000
#endif
#ifndef DEF_PRIORITY
#define DEF_PRIORITY 12
#endif
#ifndef SHRINKER_NONSLAB
#define SHRINKER_NONSLAB 0
#endif
#ifndef SHRINKER_NUMA_AWARE
#define SHRINKER_NUMA_AWARE 0
#endif
#ifndef SHRINK_STOP
#define SHRINK_STOP (~0UL)
#endif
#ifndef PF_KSWAPD
#define PF_KSWAPD 0x00020000u
#endif
#ifndef FOP_BUFFER_WASYNC
#define FOP_BUFFER_WASYNC (1u << 4)
#endif
#ifndef FAULT_FLAG_WRITE
#define FAULT_FLAG_WRITE 0x01u
#endif
#ifndef VM_SHARED
#define VM_SHARED 0x00000008UL
#endif
#ifndef VM_FAULT_FALLBACK
#define VM_FAULT_FALLBACK 0x0800u
#endif
#ifndef VM_FAULT_NEEDDSYNC
#define VM_FAULT_NEEDDSYNC 0x2000u
#endif
#ifndef FALLOC_FL_UNSHARE_RANGE
#define FALLOC_FL_UNSHARE_RANGE 0x40
#endif
#ifndef REMAP_FILE_DEDUP
#define REMAP_FILE_DEDUP        (1u << 0)
#define REMAP_FILE_CAN_SHORTEN  (1u << 1)
#define REMAP_FILE_ADVISORY     (1u << 2)
#endif

/* FS_XFLAG_* constants */
#ifndef FS_XFLAG_REALTIME
#define FS_XFLAG_REALTIME       0x00000001u
#define FS_XFLAG_PREALLOC       0x00000002u
#define FS_XFLAG_IMMUTABLE      0x00000008u
#define FS_XFLAG_APPEND         0x00000010u
#define FS_XFLAG_SYNC           0x00000020u
#define FS_XFLAG_NOATIME        0x00000040u
#define FS_XFLAG_NODUMP         0x00000080u
#define FS_XFLAG_RTINHERIT      0x00000100u
#define FS_XFLAG_PROJINHERIT    0x00000200u
#define FS_XFLAG_NOSYMLINKS     0x00000400u
#define FS_XFLAG_EXTSIZE        0x00000800u
#define FS_XFLAG_EXTSZINHERIT   0x00001000u
#define FS_XFLAG_NODEFRAG       0x00002000u
#define FS_XFLAG_FILESTREAM     0x00004000u
#define FS_XFLAG_DAX            0x00008000u
#define FS_XFLAG_COWEXTSIZE     0x00010000u
#define FS_XFLAG_HASATTR        0x80000000u
#endif

/* Extra iomap flags / structs for compiling xfs_iomap.c & xfs_file.c */
#ifndef IOMAP_ZERO
#define IOMAP_ZERO           (1u << 1)
#define IOMAP_REPORT         (1u << 2)
#define IOMAP_FAULT          (1u << 3)
#define IOMAP_NOWAIT         (1u << 4)
#define IOMAP_OVERWRITE_ONLY (1u << 8)
#define IOMAP_UNSHARE        (1u << 9)
#define IOMAP_F_SHARED       (1u << 2)
#define IOMAP_F_BOUNDARY     (1u << 4)
#define IOMAP_F_XATTR        (1u << 5)
#define IOMAP_DIO_OVERWRITE_ONLY (1u << 2)
#define IOMAP_DIO_COW        (1u << 3)
#define IOMAP_IOEND_DIRECT   (1u << 2)
#endif

struct iomap_iter {
    struct inode *inode;
    loff_t pos;
    u64 len;
    s64 processed;
    unsigned flags;
    struct iomap iomap;
    struct iomap srcmap;
    void *private;
};

struct iomap_write_ops {
    bool (*iomap_valid)(struct inode *inode, const struct iomap *iomap);
};

struct iomap_ioend {
    struct list_head io_list;
    u16 io_flags;
    struct inode *io_inode;
    size_t io_size;
    loff_t io_offset;
    sector_t io_sector;
    void *io_private;
    struct bio io_bio;
};

static struct bio_set iomap_ioend_bioset;

static inline struct iomap_ioend *iomap_init_ioend(struct inode *inode, struct bio *bio,
                                                   loff_t file_offset, u16 ioend_flags) {
    (void)inode; (void)bio; (void)file_offset; (void)ioend_flags; return NULL;
}
static inline ssize_t iomap_file_buffered_write(struct kiocb *iocb, struct iov_iter *i,
                                                const struct iomap_ops *ops,
                                                const struct iomap_write_ops *wops, void *priv) {
    (void)iocb; (void)i; (void)ops; (void)wops; (void)priv; return -EROFS;
}
static inline vm_fault_t iomap_page_mkwrite(struct vm_fault *vmf, const struct iomap_ops *ops, void *priv) {
    (void)vmf; (void)ops; (void)priv; return VM_FAULT_SIGBUS;
}
static inline int iomap_zero_range(struct inode *i, loff_t pos, loff_t len, bool *did_zero,
                                   const struct iomap_ops *ops, const struct iomap_write_ops *wops, void *priv) {
    (void)i; (void)pos; (void)len; (void)did_zero; (void)ops; (void)wops; (void)priv; return -EROFS;
}
static inline int iomap_truncate_page(struct inode *i, loff_t pos, bool *did_zero,
                                      const struct iomap_ops *ops, const struct iomap_write_ops *wops, void *priv) {
    (void)i; (void)pos; (void)did_zero; (void)ops; (void)wops; (void)priv; return -EROFS;
}
static inline void iomap_write_delalloc_release(struct inode *i, loff_t s, loff_t e, unsigned fl,
                                                struct iomap *im,
                                                int (*punch)(struct inode *, loff_t, loff_t)) {
    (void)i; (void)s; (void)e; (void)fl; (void)im; (void)punch;
}
static inline loff_t iomap_last_written_block(struct inode *i, loff_t pos, ssize_t written) {
    (void)i; return pos + written;
}
static inline ssize_t dax_iomap_rw(struct kiocb *iocb, struct iov_iter *iter, const struct iomap_ops *ops) {
    (void)iocb; (void)iter; (void)ops; return -EOPNOTSUPP;
}
static inline vm_fault_t dax_iomap_fault(struct vm_fault *vmf, unsigned int order, unsigned long *pfnp,
                                         int *errp, const struct iomap_ops *ops) {
    (void)vmf; (void)order; (void)pfnp; (void)errp; (void)ops; return VM_FAULT_SIGBUS;
}
static inline vm_fault_t dax_finish_sync_fault(struct vm_fault *vmf, unsigned int order, unsigned long pfn) {
    (void)vmf; (void)order; (void)pfn; return VM_FAULT_SIGBUS;
}
static inline int dax_truncate_page(struct inode *i, loff_t pos, bool *did_zero, const struct iomap_ops *ops) {
    (void)i; (void)pos; (void)did_zero; (void)ops; return -EROFS;
}
static inline int dax_break_layout(struct inode *i, loff_t start, loff_t end, void *cb) {
    (void)i; (void)start; (void)end; (void)cb; return 0;
}

/* Bit / endian / math / string / uuid helpers */
static inline int fls64(u64 x) {
    return x ? (64 - __builtin_clzll(x)) : 0;
}
static inline unsigned int hweight64(u64 w) {
    w -= (w >> 1) & 0x5555555555555555ULL;
    w = (w & 0x3333333333333333ULL) + ((w >> 2) & 0x3333333333333333ULL);
    w = (w + (w >> 4)) & 0x0f0f0f0f0f0f0f0fULL;
    return (unsigned int)((w * 0x0101010101010101ULL) >> 56);
}
static inline void be16_add_cpu(__be16 *var, u16 val) {
    *var = cpu_to_be16(be16_to_cpu(*var) + val);
}
static inline void be32_add_cpu(__be32 *var, u32 val) {
    *var = cpu_to_be32(be32_to_cpu(*var) + val);
}
static inline u64 get_unaligned_be64(const void *p) {
    u64 v;
    memcpy(&v, p, sizeof(v));
    return be64_to_cpu((__be64)v);
}
static inline void put_unaligned_be64(u64 val, void *p) {
    __be64 v = cpu_to_be64(val);
    memcpy(p, &v, sizeof(v));
}
static inline int cmp_int(int l, int r) { return (l > r) - (l < r); }
#define check_shl_overflow(a, s, d) ({ \
    typeof(a) __a = (a); \
    unsigned int __s = (s); \
    bool __ov = (__s >= sizeof(*(d)) * 8); \
    if (!__ov) { *(d) = (__a << __s); __ov = ((*(d) >> __s) != __a); } \
    __ov; \
})
static inline unsigned long max_pow_of_two_factor(unsigned long n) {
    return n & (~n + 1UL);
}
static inline void uuid_copy(uuid_t *dst, const uuid_t *src) {
    if (dst && src) memcpy(dst->b, src->b, 16);
}
static inline bool uuid_equal(const uuid_t *u1, const uuid_t *u2) {
    return u1 && u2 && memcmp(u1->b, u2->b, 16) == 0;
}
static inline bool uuid_is_null(const uuid_t *uu) {
    if (!uu) return true;
    for (int i = 0; i < 16; i++) if (uu->b[i]) return false;
    return true;
}
static inline void *memchr(const void *s, int c, size_t n) {
    const unsigned char *p = (const unsigned char *)s;
    for (size_t i = 0; i < n; i++) {
        if (p[i] == (unsigned char)c) return (void *)(p + i);
    }
    return NULL;
}
static inline char *kstrdup(const char *s, gfp_t gfp) {
    if (!s) return NULL;
    size_t len = strlen(s);
    char *p = (char *)kmalloc(len + 1, gfp);
    if (p) memcpy(p, s, len + 1);
    return p;
}
static inline int kstrtoull(const char *s, unsigned int base, unsigned long long *res) {
    unsigned long v = 0;
    int r = kstrtoul(s, base, &v);
    if (!r && res) *res = (unsigned long long)v;
    return r;
}

/* Wait queues, tasks, completions, workqueues */
#ifndef TASK_RUNNING
#define TASK_RUNNING         0
#define TASK_INTERRUPTIBLE   1
#define TASK_UNINTERRUPTIBLE 2
#endif
typedef struct wait_queue_entry {
    void *private;
} wait_queue_entry_t;
struct wait_bit_queue_entry {
    wait_queue_entry_t wq_entry;
};
#define DECLARE_WAITQUEUE(name, tsk) wait_queue_entry_t name = { .private = (tsk) }
#define DEFINE_WAIT_BIT(name, word, bit) struct wait_bit_queue_entry name = { .wq_entry = { .private = (void *)(word) } }
static inline wait_queue_head_t *bit_waitqueue(void *word, int bit) {
    (void)word; (void)bit;
    static wait_queue_head_t wq;
    return &wq;
}
static inline void add_wait_queue(wait_queue_head_t *wq, wait_queue_entry_t *w) { (void)wq; (void)w; }
static inline void add_wait_queue_exclusive(wait_queue_head_t *wq, wait_queue_entry_t *w) { (void)wq; (void)w; }
static inline void remove_wait_queue(wait_queue_head_t *wq, wait_queue_entry_t *w) { (void)wq; (void)w; }
static inline void prepare_to_wait(wait_queue_head_t *wq, wait_queue_entry_t *w, int state) {
    (void)wq; (void)w; (void)state;
}
static inline void finish_wait(wait_queue_head_t *wq, wait_queue_entry_t *w) { (void)wq; (void)w; }
static inline void __set_current_state(int state) { (void)state; }
static inline void set_current_state(int state) { (void)state; }
static inline void io_schedule(void) {}
static inline int wake_up_process(struct task_struct *tsk) { (void)tsk; return 0; }
static inline bool current_is_kswapd(void) { return false; }

#define wake_up_var(var)                    do { (void)(var); } while (0)
#define wait_var_event(var, cond)           do { (void)(var); while (!(cond)) {} } while (0)
#define wait_on_bit(word, bit, mode)        ({ (void)(word); (void)(bit); (void)(mode); 0; })
#define wake_up_bit(word, bit)              do { (void)(word); (void)(bit); } while (0)
#define clear_and_wake_up_bit(bit, word)    do { clear_bit((bit), (word)); } while (0)
#define might_sleep()                       do {} while (0)
#define cond_resched()                      do {} while (0)
#define schedule_timeout_uninterruptible(t) do { (void)(t); } while (0)

#define DECLARE_COMPLETION_ONSTACK(work) struct completion work = { .done = 0 }
static inline bool try_wait_for_completion(struct completion *x) {
    if (x && x->done > 0) {
        if (x->done != ~0u) x->done--;
        return true;
    }
    return false;
}
#define INIT_WORK_ONSTACK(w, f)   INIT_WORK((w), (f))
#define destroy_work_on_stack(w)  do { (void)(w); } while (0)
static inline bool mod_delayed_work_on(int cpu, struct workqueue_struct *wq,
                                       struct delayed_work *dw, unsigned long delay) {
    (void)cpu; return mod_delayed_work(wq, dw, delay);
}
static inline unsigned long secs_to_jiffies(unsigned int secs) { return (unsigned long)secs * HZ; }

/* CPU / percpu / atomic helpers */
static inline int get_cpu(void) { return 0; }
static inline void put_cpu(void) {}
static inline bool cpumask_test_and_set_cpu(int cpu, struct cpumask *m) {
    if (!m || cpu != 0) return false;
    bool prev = (m->bits[0] & 1UL) != 0;
    m->bits[0] |= 1UL;
    return prev;
}
static inline void cpumask_clear_cpu(int cpu, struct cpumask *m) {
    if (m && cpu == 0) m->bits[0] &= ~1UL;
}
#define for_each_cpu(cpu, mask) \
    for ((cpu) = 0; (cpu) < 1 && ((mask)->bits[0] & 1UL); (cpu)++)
static inline bool atomic_inc_not_zero(atomic_t *v) {
    if (!v || v->counter == 0) return false;
    v->counter++;
    return true;
}
static inline int __percpu_counter_compare(struct percpu_counter *fbc, s64 rhs, s32 batch) {
    (void)batch; return percpu_counter_compare(fbc, rhs);
}
static inline void percpu_counter_add_batch(struct percpu_counter *fbc, s64 amount, s32 batch) {
    (void)batch; percpu_counter_add(fbc, amount);
}

/* Memory / folio / vmalloc helpers */
static inline struct folio *virt_to_folio(const void *x) {
    struct page *p = virt_to_head_page(x);
    return p ? page_folio(p) : NULL;
}
static inline struct page *vmalloc_to_page(const void *addr) {
    return virt_to_head_page(addr);
}
static inline void *__vmalloc(unsigned long size, gfp_t gfp_mask) {
    return kmalloc((size_t)size, gfp_mask);
}
static inline void invalidate_kernel_vmap_range(void *vaddr, int size) { (void)vaddr; (void)size; }
static inline void flush_kernel_vmap_range(void *vaddr, int size) { (void)vaddr; (void)size; }
static inline void mm_account_reclaimed_pages(unsigned long pages) { (void)pages; }
static inline size_t mapping_max_folio_size_supported(void) { return PAGE_SIZE; }
#define kfree_rcu_mightsleep(ptr) kfree(ptr)

#ifndef __GFP_NOLOCKDEP
#define __GFP_NOLOCKDEP 0
#endif
#ifndef __GFP_DIRECT_RECLAIM
#define __GFP_DIRECT_RECLAIM 0
#endif
#ifndef __GFP_NORETRY
#define __GFP_NORETRY 0
#endif
#ifndef __GFP_RETRY_MAYFAIL
#define __GFP_RETRY_MAYFAIL 0
#endif
#ifndef SLAB_RECLAIM_ACCOUNT
#define SLAB_RECLAIM_ACCOUNT 0
#endif
#ifndef SLAB_ACCOUNT
#define SLAB_ACCOUNT 0
#endif

/* Kobject / kset / debugfs / printk stubs */
struct kobj_type {
    void (*release)(struct kobject *kobj);
    const void *sysfs_ops;
    const void *default_groups;
};
struct kset {
    struct kobject kobj;
};
static inline struct kset *kset_create_and_add(const char *name, const void *uevent_ops,
                                               struct kobject *parent_kobj) {
    (void)name; (void)uevent_ops; (void)parent_kobj;
    return (struct kset *)kzalloc(sizeof(struct kset), GFP_KERNEL);
}
static inline void kset_unregister(struct kset *k) { kfree(k); }
static inline int kobject_init_and_add(struct kobject *kobj, const struct kobj_type *ktype,
                                       struct kobject *parent, const char *fmt, ...) {
    (void)kobj; (void)ktype; (void)parent; (void)fmt; return 0;
}
static inline void kobject_del(struct kobject *kobj) { (void)kobj; }
static inline struct kobject *dde_fs_kobj(void) {
    static struct kobject k;
    return &k;
}
#define fs_kobj (dde_fs_kobj())
static inline struct dentry *debugfs_create_dir(const char *name, struct dentry *parent) {
    (void)name; (void)parent; return NULL;
}
static inline void debugfs_remove(struct dentry *dentry) { (void)dentry; }
#define printk_index_subsys_emit(prefix, level, fmt, ...) do {} while (0)
static int laptop_mode = 0;

/* VFS / inode / bdev / ACL helpers needed by XFS */
static inline bool bdev_stable_writes(const struct block_device *bdev) { (void)bdev; return false; }
static inline bool bdev_is_partition(const struct block_device *bdev) { (void)bdev; return false; }
static inline struct file *bdev_file_open_by_path(const char *path, blk_mode_t mode, void *holder,
                                                  const struct blk_holder_ops *ops) {
    (void)path; (void)mode; (void)holder; (void)ops; return ERR_PTR(-EOPNOTSUPP);
}
static inline blk_mode_t sb_open_mode(unsigned long flags) {
    return (flags & SB_RDONLY) ? BLK_OPEN_READ : (BLK_OPEN_READ | BLK_OPEN_WRITE);
}
static inline void bio_io_error(struct bio *bio) {
    if (!bio) return;
    bio->bi_status = BLK_STS_IOERR;
    if (bio->bi_end_io) bio->bi_end_io(bio);
}
static inline void mapping_set_stable_writes(struct address_space *m) { (void)m; }
static inline void mapping_clear_stable_writes(struct address_space *m) { (void)m; }
static inline void mapping_set_folio_min_order(struct address_space *m, unsigned int min_order) {
    (void)m; (void)min_order;
}
static inline void filemap_invalidate_lock_two(struct address_space *m1, struct address_space *m2) {
    (void)m1; (void)m2;
}
static inline void filemap_invalidate_unlock_two(struct address_space *m1, struct address_space *m2) {
    (void)m1; (void)m2;
}
static inline int inode_init_always(struct super_block *sb, struct inode *inode) {
    if (!inode) return -EINVAL;
    inode_init_once(inode);
    inode->i_sb = sb;
    inode->i_blkbits = sb ? sb->s_blocksize_bits : 12;
    inode->i_nlink = 1;
    atomic_set(&inode->i_count, 1);
    return 0;
}
static inline void __destroy_inode(struct inode *inode) { (void)inode; }
static inline void inode_sb_list_add(struct inode *inode) {
    if (inode && inode->i_sb && list_empty(&inode->i_sb_list)) {
        list_add(&inode->i_sb_list, &inode->i_sb->s_inodes);
    }
}
static inline void inode_fake_hash(struct inode *inode) { (void)inode; }
static inline void inode_fsuid_set(struct inode *inode, struct mnt_idmap *idmap) {
    (void)idmap; if (inode) inode->i_uid = current_fsuid();
}
static inline void inode_has_no_xattr(struct inode *inode) { (void)inode; }
static inline bool inode_maybe_inc_iversion(struct inode *inode, bool force) {
    (void)force; if (inode) inode->i_version++; return true;
}
static inline bool inode_wrong_type(const struct inode *inode, umode_t mode) {
    return !inode || ((inode->i_mode ^ mode) & S_IFMT) != 0;
}
static inline int icount_read(const struct inode *inode) {
    return inode ? atomic_read(&inode->i_count) : 0;
}
static inline bool IS_PRIVATE(const struct inode *i) { return i && (i->i_flags & S_PRIVATE); }
static inline bool special_file(umode_t mode) {
    return S_ISCHR(mode) || S_ISBLK(mode) || S_ISFIFO(mode) || S_ISSOCK(mode);
}
static inline struct dentry *d_add_ci(struct dentry *dentry, struct inode *inode, struct qstr *name) {
    (void)name;
    return d_splice_alias(inode, dentry);
}
static inline void d_mark_dontcache(struct inode *inode) { (void)inode; }
static inline void cache_no_acl(struct inode *inode) { (void)inode; }
static inline int posix_acl_create(struct inode *dir, umode_t *mode,
                                   struct posix_acl **def, struct posix_acl **acc) {
    (void)dir; (void)mode; if (def) *def = NULL; if (acc) *acc = NULL; return 0;
}
static inline void posix_acl_release(struct posix_acl *acl) { (void)acl; }
static inline kuid_t mapped_fsuid(struct mnt_idmap *idmap, struct user_namespace *ns) {
    (void)idmap; (void)ns; return current_fsuid();
}
static inline kgid_t mapped_fsgid(struct mnt_idmap *idmap, struct user_namespace *ns) {
    (void)idmap; (void)ns; return current_fsgid();
}
static inline kuid_t vfsuid_into_kuid(vfsuid_t u) { return (kuid_t){ u.val }; }
static inline kgid_t vfsgid_into_kgid(vfsgid_t g) { return (kgid_t){ g.val }; }
static inline bool has_capability_noaudit(struct task_struct *t, int cap) { (void)t; (void)cap; return true; }
static inline void fill_mg_cmtime(struct kstat *stat, u32 request_mask, struct inode *inode) {
    (void)request_mask;
    if (!stat || !inode) return;
    stat->mtime = inode->__i_mtime;
    stat->ctime = inode->__i_ctime;
}
static inline int generic_update_time(struct inode *inode, int flags) {
    (void)inode; (void)flags; return 0;
}
static inline ssize_t generic_write_check_limits(struct file *file, loff_t pos, loff_t *count) {
    (void)file; (void)pos; (void)count; return -EROFS;
}
static inline int kiocb_modified(struct kiocb *iocb) { (void)iocb; return -EROFS; }
static inline void iov_iter_reexpand(struct iov_iter *i, size_t count) { if (i) i->count = count; }
static inline void sync_inodes_sb(struct super_block *sb) { (void)sb; }
static inline void seq_show_option(struct seq_file *m, const char *name, const char *val) {
    (void)m; (void)name; (void)val;
}

#ifndef MAX_RW_COUNT
#define MAX_RW_COUNT (INT_MAX & PAGE_MASK)
#endif
#ifndef WQ_MEM_RECLAIM
#define WQ_MEM_RECLAIM 0
#endif
#ifndef WQ_FREEZABLE
#define WQ_FREEZABLE 0
#endif
#ifndef WQ_PERCPU
#define WQ_PERCPU 0
#endif
#ifndef WQ_UNBOUND
#define WQ_UNBOUND 0
#endif
#ifndef WQ_HIGHPRI
#define WQ_HIGHPRI 0
#endif
#ifndef WQ_SYSFS
#define WQ_SYSFS 0
#endif

#define rwsem_assert_held_write(sem)            do { (void)(sem); } while (0)
#define rwsem_assert_held_write_nolockdep(sem)  do { (void)(sem); } while (0)
#define rwsem_assert_held(sem)                  do { (void)(sem); } while (0)
#define lockdep_assert_held(l)                  do { (void)(l); } while (0)
#define lockdep_assert_not_held(l)              do { (void)(l); } while (0)

#ifndef callback_head
#define callback_head rcu_head
#endif

#endif /* UEFI_DRIVERS_DDE_XFS_COMPAT_H */
