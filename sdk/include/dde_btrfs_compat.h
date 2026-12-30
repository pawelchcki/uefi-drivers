/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Dedicated Linux 6.18.x kernel compatibility additions for fs/btrfs in UEFI DDE.
 * Force-included via -include dde_btrfs_compat.h so shared headers (dde_vfs.h /
 * dde_linux_compat.h) remain minimally touched.
 */
#ifndef UEFI_DRIVERS_DDE_BTRFS_COMPAT_H
#define UEFI_DRIVERS_DDE_BTRFS_COMPAT_H

#include <dde_vfs.h>

/* ---- Sizes ---- */
#ifndef SZ_1K
#define SZ_1K 0x00000400u
#endif
#ifndef SZ_2K
#define SZ_2K 0x00000800u
#endif
#ifndef SZ_4K
#define SZ_4K 0x00001000u
#endif
#ifndef SZ_8K
#define SZ_8K 0x00002000u
#endif
#ifndef SZ_16K
#define SZ_16K 0x00004000u
#endif
#ifndef SZ_32K
#define SZ_32K 0x00008000u
#endif
#ifndef SZ_64K
#define SZ_64K 0x00010000u
#endif
#ifndef SZ_128K
#define SZ_128K 0x00020000u
#endif
#ifndef SZ_256K
#define SZ_256K 0x00040000u
#endif
#ifndef SZ_512K
#define SZ_512K 0x00080000u
#endif
#ifndef SZ_1M
#define SZ_1M 0x00100000u
#endif
#ifndef SZ_2M
#define SZ_2M 0x00200000u
#endif
#ifndef SZ_4M
#define SZ_4M 0x00400000u
#endif
#ifndef SZ_8M
#define SZ_8M 0x00800000u
#endif
#ifndef SZ_16M
#define SZ_16M 0x01000000u
#endif
#ifndef SZ_32M
#define SZ_32M 0x02000000u
#endif
#ifndef SZ_64M
#define SZ_64M 0x04000000u
#endif
#ifndef SZ_128M
#define SZ_128M 0x08000000u
#endif
#ifndef SZ_256M
#define SZ_256M 0x10000000u
#endif
#ifndef SZ_512M
#define SZ_512M 0x20000000u
#endif
#ifndef SZ_1G
#define SZ_1G 0x40000000UL
#endif
#ifndef SZ_2G
#define SZ_2G 0x80000000UL
#endif

/* ---- Error injection / debug ---- */
#ifndef ALLOW_ERROR_INJECTION
#define ALLOW_ERROR_INJECTION(fname, _etype)
#endif

/* ---- CRC32 optimization query ---- */
#ifndef CRC32C_OPTIMIZATION
#define CRC32C_OPTIMIZATION (1u << 0)
static inline u32 crc32_optimizations(void) { return 0; }
#endif

/* ---- Hashing ---- */
#ifndef hash_64
#define GOLDEN_RATIO_64 0x61C8864680B583EBULL
static inline u32 hash_64(u64 val, unsigned int bits) {
    return (u32)((val * GOLDEN_RATIO_64) >> (64 - bits));
}
static inline unsigned long hash_ptr(const void *ptr, unsigned int bits) {
    return hash_64((u64)(uintptr_t)ptr, bits);
}
#endif

/* ---- Semaphore ---- */
struct semaphore {
    int count;
};
static inline void sema_init(struct semaphore *sem, int val) { if (sem) sem->count = val; }
static inline void down(struct semaphore *sem) { if (sem) sem->count--; }
static inline int down_trylock(struct semaphore *sem) {
    if (!sem || sem->count <= 0) return 1;
    sem->count--;
    return 0;
}
static inline int down_interruptible(struct semaphore *sem) { down(sem); return 0; }
static inline void up(struct semaphore *sem) { if (sem) sem->count++; }

/* ---- Wait bit ---- */
static inline int wait_on_bit_io(unsigned long *word, int bit, unsigned mode) {
    (void)mode;
    flush_scheduled_work();
    (void)word; (void)bit;
    return 0;
}
static inline int wait_on_bit(unsigned long *word, int bit, unsigned mode) {
    (void)mode;
    flush_scheduled_work();
    (void)word; (void)bit;
    return 0;
}
static inline void wake_up_bit(void *word, int bit) { (void)word; (void)bit; }
static inline void clear_and_wake_up_bit(int bit, void *word) {
    clear_bit(bit, (volatile unsigned long *)word);
}
static inline void wake_up_var(void *var) { (void)var; }
#define wait_var_event(var, condition) do { flush_scheduled_work(); (void)(var); (void)(condition); } while (0)
#define wait_var_event_killable(var, condition) ({ flush_scheduled_work(); (void)(var); (void)(condition); 0; })

/* ---- Miscdevice ---- */
struct miscdevice {
    int minor;
    const char *name;
    const struct file_operations *fops;
    unsigned short mode;
};
#define BTRFS_MINOR 234
#ifndef MODULE_ALIAS_MISCDEV
#define MODULE_ALIAS_MISCDEV(minor)
#endif
enum kobject_action { DDE_KOBJ_ADD = 0, DDE_KOBJ_REMOVE = 1, DDE_KOBJ_CHANGE = 2 };
typedef unsigned int blk_mode_t;
static inline int misc_register(struct miscdevice *misc) { (void)misc; return 0; }
static inline void misc_deregister(struct miscdevice *misc) { (void)misc; }

/* ---- PSI / blk-cgroup / migrate / ref_tracker / blkzoned stubs ---- */
static inline void psi_memstall_enter(unsigned long *flags) { if (flags) *flags = 0; }
static inline void psi_memstall_leave(unsigned long *flags) { (void)flags; }

struct ref_tracker_dir { int dummy; };
struct ref_tracker { int dummy; };
static inline void ref_tracker_dir_init(struct ref_tracker_dir *dir, unsigned int quarantine_count, const char *name) {
    (void)dir; (void)quarantine_count; (void)name;
}
static inline void ref_tracker_dir_exit(struct ref_tracker_dir *dir) { (void)dir; }
static inline int ref_tracker_alloc(struct ref_tracker_dir *dir, struct ref_tracker **trackerp, gfp_t gfp) {
    (void)dir; (void)gfp; if (trackerp) *trackerp = NULL; return 0;
}
static inline int ref_tracker_free(struct ref_tracker_dir *dir, struct ref_tracker **trackerp) {
    (void)dir; if (trackerp) *trackerp = NULL; return 0;
}

#ifndef MIGRATE_SYNC
enum migrate_mode { MIGRATE_ASYNC, MIGRATE_SYNC_LIGHT, MIGRATE_SYNC, MIGRATE_SYNC_NO_COPY };
#endif

static inline bool bdev_is_zoned(const struct block_device *bdev) { (void)bdev; return false; }
static inline unsigned int bdev_zone_sectors(const struct block_device *bdev) { (void)bdev; return 0; }
static inline unsigned int bdev_nr_zones(const struct block_device *bdev) { (void)bdev; return 0; }
static inline unsigned int bdev_max_open_zones(const struct block_device *bdev) { (void)bdev; return 0; }
static inline unsigned int bdev_max_active_zones(const struct block_device *bdev) { (void)bdev; return 0; }

/* ---- XArray & Radix Tree (real working single-threaded associative maps) ---- */
typedef unsigned int xa_mark_t;
#define XA_MARK_0 ((xa_mark_t)0)
#define XA_MARK_1 ((xa_mark_t)1)
#define XA_MARK_2 ((xa_mark_t)2)
#define XA_PRESENT ((xa_mark_t)8)
#define XA_FLAGS_LOCK_IRQ (1u << 0)
#define XA_FLAGS_LOCK_BH  (1u << 1)
#define XA_FLAGS_TRACK_FREE (1u << 2)
#define XA_FLAGS_ALLOC1   (1u << 3)
#define XA_FLAGS_ALLOC    (1u << 4)
#define XA_FLAGS_ACCOUNT  (1u << 5)

#define DEFINE_XARRAY(name) struct xarray name = { .xa_lock = { 0 }, .xa_flags = 0, .items = NULL, .count = 0, .cap = 0 }
#define DEFINE_XARRAY_FLAGS(name, flags) struct xarray name = { .xa_lock = { 0 }, .xa_flags = (flags), .items = NULL, .count = 0, .cap = 0 }

static inline void xa_init_flags(struct xarray *xa, gfp_t flags) {
    if (!xa) return;
    memset(xa, 0, sizeof(*xa));
    xa->xa_flags = flags;
}
static inline void xa_init(struct xarray *xa) { xa_init_flags(xa, 0); }
static inline void xa_lock(struct xarray *xa) { (void)xa; }
static inline void xa_unlock(struct xarray *xa) { (void)xa; }
static inline void xa_lock_irq(struct xarray *xa) { (void)xa; }
static inline void xa_unlock_irq(struct xarray *xa) { (void)xa; }
#define xa_lock_irqsave(xa, flags) do { (void)(xa); (flags) = 0; } while (0)
#define xa_unlock_irqrestore(xa, flags) do { (void)(xa); (void)(flags); } while (0)
static inline bool xa_empty(const struct xarray *xa) { return !xa || xa->count == 0; }
static inline int xa_err(void *entry) { return IS_ERR(entry) ? (int)PTR_ERR(entry) : 0; }
static inline bool xa_is_err(const void *entry) { return IS_ERR(entry); }
static inline bool xa_is_value(const void *entry) { return ((unsigned long)entry & 1UL) != 0; }
static inline void *xa_mk_value(unsigned long v) { return (void *)((v << 1) | 1UL); }
static inline unsigned long xa_to_value(const void *entry) { return (unsigned long)entry >> 1; }

void *xa_load(struct xarray *xa, unsigned long index);
void *xa_store(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp);
void *__xa_store(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp);
int xa_insert(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp);
int __xa_insert(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp);
void *xa_erase(struct xarray *xa, unsigned long index);
void *__xa_erase(struct xarray *xa, unsigned long index);
void *xa_cmpxchg(struct xarray *xa, unsigned long index, void *old_e, void *new_e, gfp_t gfp);
void *__xa_cmpxchg(struct xarray *xa, unsigned long index, void *old_e, void *new_e, gfp_t gfp);
void xa_set_mark(struct xarray *xa, unsigned long index, xa_mark_t mark);
void __xa_set_mark(struct xarray *xa, unsigned long index, xa_mark_t mark);
void xa_clear_mark(struct xarray *xa, unsigned long index, xa_mark_t mark);
void __xa_clear_mark(struct xarray *xa, unsigned long index, xa_mark_t mark);
bool xa_get_mark(struct xarray *xa, unsigned long index, xa_mark_t mark);
bool xa_marked(const struct xarray *xa, xa_mark_t mark);
void *xa_find(struct xarray *xa, unsigned long *indexp, unsigned long max, xa_mark_t filter);
void *xa_find_after(struct xarray *xa, unsigned long *indexp, unsigned long max, xa_mark_t filter);
void xa_destroy(struct xarray *xa);

#define xa_for_each_range(xa, index, entry, start, last) \
    for ((index) = (start), (entry) = xa_find((xa), &(index), (last), XA_PRESENT); \
         (entry); \
         (entry) = xa_find_after((xa), &(index), (last), XA_PRESENT))
#define xa_for_each_start(xa, index, entry, start) \
    xa_for_each_range((xa), (index), (entry), (start), ULONG_MAX)
#define xa_for_each(xa, index, entry) \
    xa_for_each_range((xa), (index), (entry), 0, ULONG_MAX)
#define xa_for_each_marked(xa, index, entry, filter) \
    for ((index) = 0, (entry) = xa_find((xa), &(index), ULONG_MAX, (filter)); \
         (entry); \
         (entry) = xa_find_after((xa), &(index), ULONG_MAX, (filter)))

/* Radix tree mapped directly onto xarray */
#define radix_tree_root xarray
#define INIT_RADIX_TREE(root, mask) xa_init_flags((root), (mask))
#define RADIX_TREE_INIT(name, mask) { .xa_lock = { 0 }, .xa_flags = (mask), .items = NULL, .count = 0, .cap = 0 }
#define RADIX_TREE(name, mask) struct radix_tree_root name = RADIX_TREE_INIT(name, mask)

static inline int radix_tree_preload(gfp_t gfp_mask) { (void)gfp_mask; return 0; }
static inline int radix_tree_maybe_preload(gfp_t gfp_mask) { (void)gfp_mask; return 0; }
static inline void radix_tree_preload_end(void) {}
static inline void *radix_tree_lookup(const struct radix_tree_root *root, unsigned long index) {
    return xa_load((struct xarray *)root, index);
}
static inline int radix_tree_insert(struct radix_tree_root *root, unsigned long index, void *item) {
    return xa_insert(root, index, item, GFP_ATOMIC);
}
static inline void *radix_tree_delete(struct radix_tree_root *root, unsigned long index) {
    return xa_erase(root, index);
}
static inline void *radix_tree_tag_set(struct radix_tree_root *root, unsigned long index, unsigned int tag) {
    xa_set_mark(root, index, (xa_mark_t)tag);
    return xa_load(root, index);
}
static inline void *radix_tree_tag_clear(struct radix_tree_root *root, unsigned long index, unsigned int tag) {
    xa_clear_mark(root, index, (xa_mark_t)tag);
    return xa_load(root, index);
}
static inline int radix_tree_tag_get(const struct radix_tree_root *root, unsigned long index, unsigned int tag) {
    return xa_get_mark((struct xarray *)root, index, (xa_mark_t)tag) ? 1 : 0;
}
static inline int radix_tree_tagged(const struct radix_tree_root *root, unsigned int tag) {
    return xa_marked(root, (xa_mark_t)tag) ? 1 : 0;
}
unsigned int radix_tree_gang_lookup(const struct radix_tree_root *root, void **results,
                                    unsigned long first_index, unsigned int max_items);
unsigned int radix_tree_gang_lookup_tag(const struct radix_tree_root *root, void **results,
                                        unsigned long first_index, unsigned int max_items,
                                        unsigned int tag);

/* ---- Maple tree stub (only for unused lru_cache.h) ---- */
struct maple_tree { int dummy; };

/* ---- Attributes & compiler helpers ---- */
#ifndef __pure
#define __pure __attribute__((__pure__))
#endif
#ifndef __attribute_const__
#define __attribute_const__ __attribute__((__const__))
#endif
#ifndef __DECLARE_FLEX_ARRAY
#define __DECLARE_FLEX_ARRAY(TYPE, NAME) \
    struct { \
        struct {} __empty_##NAME; \
        TYPE NAME[]; \
    }
#endif
#ifndef TASK_INTERRUPTIBLE
#define TASK_INTERRUPTIBLE   0x0001
#define TASK_UNINTERRUPTIBLE 0x0002
#define TASK_KILLABLE        0x0102
#endif

/* ---- BIO iter helpers ---- */
static inline struct bio_vec bio_iter_iovec(struct bio *bio, struct bvec_iter iter) {
    struct bio_vec bv = { 0 };
    if (!bio || iter.bi_idx >= bio->bi_vcnt) return bv;
    bv = bio->bi_io_vec[iter.bi_idx];
    bv.bv_offset += iter.bi_bvec_done;
    if (bv.bv_len > iter.bi_bvec_done) bv.bv_len -= iter.bi_bvec_done;
    else bv.bv_len = 0;
    if (bv.bv_len > iter.bi_size) bv.bv_len = iter.bi_size;
    return bv;
}

static inline phys_addr_t bvec_phys(const struct bio_vec *bv) {
    return (bv && bv->bv_page) ? (page_to_phys(bv->bv_page) + bv->bv_offset) : 0;
}

static inline void bio_advance_iter_single(const struct bio *bio, struct bvec_iter *iter, unsigned int bytes) {
    if (!bio || !iter) return;
    iter->bi_sector += bytes >> SECTOR_SHIFT;
    if (bytes >= iter->bi_size) {
        iter->bi_size = 0;
        iter->bi_idx = bio->bi_vcnt;
        iter->bi_bvec_done = 0;
        return;
    }
    iter->bi_size -= bytes;
    while (bytes > 0 && iter->bi_idx < bio->bi_vcnt) {
        unsigned int rem = bio->bi_io_vec[iter->bi_idx].bv_len - iter->bi_bvec_done;
        if (bytes < rem) {
            iter->bi_bvec_done += bytes;
            break;
        }
        bytes -= rem;
        iter->bi_idx++;
        iter->bi_bvec_done = 0;
    }
}

#define bio_for_each_bvec_all(bvec, bio, i) \
    for ((i) = 0; (bio) && (i) < (int)(bio)->bi_vcnt && ((bvec) = &(bio)->bi_io_vec[(i)], 1); (i)++)

/* ---- Waitqueue helpers ---- */
static inline bool waitqueue_active(struct wait_queue_head *wq) { (void)wq; return false; }
static inline bool wq_has_sleeper(struct wait_queue_head *wq) { (void)wq; return false; }

/* ---- Generic RB-tree find/insert helpers ---- */
static inline struct rb_node *rb_find(const void *key, const struct rb_root *tree,
                                      int (*cmp)(const void *key, const struct rb_node *)) {
    struct rb_node *node = tree ? tree->rb_node : NULL;
    while (node) {
        int c = cmp(key, node);
        if (c < 0) node = node->rb_left;
        else if (c > 0) node = node->rb_right;
        else return node;
    }
    return NULL;
}

static inline struct rb_node *rb_find_add(struct rb_node *node, struct rb_root *tree,
                                          int (*cmp)(struct rb_node *, const struct rb_node *)) {
    struct rb_node **link = &tree->rb_node;
    struct rb_node *parent = NULL;
    while (*link) {
        parent = *link;
        int c = cmp(node, parent);
        if (c < 0) link = &parent->rb_left;
        else if (c > 0) link = &parent->rb_right;
        else return parent;
    }
    rb_link_node(node, parent, link);
    rb_insert_color(node, tree);
    return NULL;
}

/* ---- Superblock / mount helpers needed by btrfs_get_tree_subvol ---- */
/* ---- Additional Linux 6.18.x btrfs compat definitions ---- */
#undef __free
#define __free(name) __attribute__((__cleanup__(__free_##name)))
#define DEFINE_FREE(name, type, action) \
    static inline void __free_##name(void *__p) { type _T = *(type *)__p; if (_T) { action; } }
DEFINE_FREE(kfree, void *, kfree(_T))
DEFINE_FREE(kvfree, void *, kvfree(_T))

#ifndef const_ilog2
#define const_ilog2(n) ((n) == 0 ? 0 : (63 - __builtin_clzll((unsigned long long)(n))))
#endif
#ifndef GOLDEN_RATIO_PRIME
#define GOLDEN_RATIO_PRIME GOLDEN_RATIO_64
#endif
#ifndef MAX_LOCKDEP_SUBCLASSES
#define MAX_LOCKDEP_SUBCLASSES 8
#endif
#ifndef _THIS_IP_
#define _THIS_IP_ ((unsigned long)0)
#endif
struct lockdep_map { int dummy; };
static inline void lockdep_init_map(struct lockdep_map *l, const char *name,
                                    struct lock_class_key *k, int subclass) {
    (void)l; (void)name; (void)k; (void)subclass;
}
static inline void lockdep_set_novalidate_class(void *lock) { (void)lock; }
static inline void lock_acquire_shared_recursive(struct lockdep_map *l, unsigned int s, int t, void *n, unsigned long ip) {
    (void)l; (void)s; (void)t; (void)n; (void)ip;
}
static inline void lock_acquire_exclusive(struct lockdep_map *l, unsigned int s, int t, void *n, unsigned long ip) {
    (void)l; (void)s; (void)t; (void)n; (void)ip;
}
static inline void lock_release(struct lockdep_map *l, unsigned long ip) { (void)l; (void)ip; }
static inline void rwsem_acquire_read(struct lockdep_map *l, unsigned int s, int t, unsigned long ip) {
    (void)l; (void)s; (void)t; (void)ip;
}
static inline void rwsem_acquire(struct lockdep_map *l, unsigned int s, int t, unsigned long ip) {
    (void)l; (void)s; (void)t; (void)ip;
}
static inline void rwsem_release(struct lockdep_map *l, unsigned long ip) { (void)l; (void)ip; }
#define lockdep_assert_held_exclusive(l) do { (void)(l); } while (0)
#define lockdep_is_held_type(l, r) ((void)(l), (void)(r), 1)

struct queue_limits {
    unsigned int max_zone_append_sectors;
    unsigned int max_hw_sectors;
    unsigned int logical_block_size;
    unsigned int physical_block_size;
    unsigned int chunk_sectors;
};

struct blk_zone {
    u64 start;
    u64 len;
    u64 wp;
    u8 type;
    u8 cond;
    u8 non_seq;
    u8 reset;
    u64 capacity;
};

struct bio_list {
    struct bio *head;
    struct bio *tail;
};

#ifndef REQ_OP_ZONE_APPEND
#define REQ_OP_ZONE_APPEND 13u
#endif
#ifndef REQ_FS_PRIVATE
#define REQ_FS_PRIVATE (1u << 24)
#endif
#ifndef BIO_POOL_SIZE
#define BIO_POOL_SIZE 2
#endif
#ifndef BIOSET_NEED_BVECS
#define BIOSET_NEED_BVECS (1u << 0)
#endif
#ifndef BIO_CLONED
#define BIO_CLONED 5
#endif
static inline u32 bio_op(const struct bio *bio) { return bio ? (bio->bi_opf & REQ_OP_MASK) : 0; }
static inline bool bio_is_zone_append(const struct bio *bio) { return bio_op(bio) == REQ_OP_ZONE_APPEND; }
static inline void bio_add_folio_nofail(struct bio *bio, struct folio *folio, size_t len, size_t off) {
    (void)bio_add_folio(bio, folio, len, off);
}
static inline void bio_init(struct bio *bio, struct block_device *bdev,
                            struct bio_vec *table, unsigned short max_vecs, blk_opf_t opf) {
    if (!bio) return;
    memset(bio, 0, sizeof(*bio));
    bio->bi_bdev = bdev;
    bio->bi_opf = opf;
    bio->bi_max_vecs = max_vecs;
    bio->bi_io_vec = table ? table : bio->bi_inline_vecs;
    atomic_set(&bio->__bi_cnt, 1);
}
static inline int bioset_init(struct bio_set *bs, unsigned int pool_size,
                              unsigned int front_pad, int flags) {
    (void)pool_size; (void)flags;
    if (bs) bs->front_pad = front_pad;
    return 0;
}
static inline void bioset_exit(struct bio_set *bs) { if (bs) bs->front_pad = 0; }
static inline blk_status_t errno_to_blk_status(int err) { return err == 0 ? BLK_STS_OK : BLK_STS_IOERR; }

/* ---- UUID / GUID ---- */
static inline bool uuid_is_null(const uuid_t *uu) {
    if (!uu) return true;
    for (int i = 0; i < 16; i++) if (uu->b[i]) return false;
    return true;
}
static inline void generate_random_guid(u8 guid[16]) {
    get_random_bytes(guid, 16);
    guid[6] = (guid[6] & 0x0f) | 0x40;
    guid[8] = (guid[8] & 0x3f) | 0x80;
}

/* ---- Atomics / refcount ---- */
static inline int atomic_xchg(atomic_t *v, int n) {
    int old = v->counter;
    v->counter = n;
    return old;
}
static inline void refcount_dec(refcount_t *r) { if (r) r->refs.counter--; }

/* ---- Scheduling / waitqueues / ratelimit ---- */
static inline bool freezing(void *p) { (void)p; return false; }
static inline bool signal_pending(void *p) { (void)p; return false; }
static inline int wake_up_process(struct task_struct *p) { (void)p; return 0; }
static inline bool need_resched(void) { return false; }
static inline int cond_resched_lock(spinlock_t *l) { (void)l; return 0; }
static inline int cond_resched_rwlock_write(rwlock_t *l) { (void)l; return 0; }
#ifndef __GFP_DIRECT_RECLAIM
#define __GFP_DIRECT_RECLAIM 0x400u
#endif
#ifndef __GFP_DMA32
#define __GFP_DMA32 0x04u
#endif
#ifndef __GFP_NOMEMALLOC
#define __GFP_NOMEMALLOC 0x10000u
#endif
#ifndef __GFP_NORETRY
#define __GFP_NORETRY 0x1000u
#endif
#ifndef GFP_KERNEL_ACCOUNT
#define GFP_KERNEL_ACCOUNT GFP_KERNEL
#endif
static inline bool gfpflags_allow_blocking(gfp_t gfp) { return (gfp & __GFP_DIRECT_RECLAIM) != 0; }

struct wait_queue_entry { int dummy; };
#define DEFINE_WAIT(name) struct wait_queue_entry name = { 0 }
static inline void prepare_to_wait(struct wait_queue_head *wq, struct wait_queue_entry *wait, int state) {
    (void)wq; (void)wait; (void)state;
}
static inline void finish_wait(struct wait_queue_head *wq, struct wait_queue_entry *wait) {
    (void)wq; (void)wait;
}
static inline void wait_for_completion_io(struct completion *x) {
    flush_scheduled_work();
    wait_for_completion(x);
}
#ifndef DEFAULT_RATELIMIT_INTERVAL
#define DEFAULT_RATELIMIT_INTERVAL (5 * HZ)
#endif
#ifndef RATELIMIT_STATE_INIT
#define RATELIMIT_STATE_INIT(name, interval_init, burst_init) \
    { .interval = (interval_init), .burst = (burst_init) }
#endif
#ifndef PRINTK_MAX_SINGLE_HEADER_LEN
#define PRINTK_MAX_SINGLE_HEADER_LEN 2
#endif

/* ---- XArray state (xa_state) ---- */
struct xa_state {
    struct xarray *xa;
    unsigned long xa_index;
    unsigned long xa_shift;
    unsigned long xa_sibs;
    unsigned long xa_offset;
    unsigned long xa_pad;
    void *xa_node;
    void *xa_update;
};
#define XA_STATE(name, array, index) \
    struct xa_state name = { .xa = (array), .xa_index = (index) }
#define xas_lock_irqsave(xas, flags) do { (void)(xas); (flags) = 0; } while (0)
#define xas_unlock_irqrestore(xas, flags) do { (void)(xas); (void)(flags); } while (0)
static inline void *xas_load(struct xa_state *xas) {
    return xas ? xa_load(xas->xa, xas->xa_index) : NULL;
}
static inline void xas_set_mark(const struct xa_state *xas, xa_mark_t mark) {
    if (xas) xa_set_mark(xas->xa, xas->xa_index, mark);
}
static inline void xas_clear_mark(const struct xa_state *xas, xa_mark_t mark) {
    if (xas) xa_clear_mark(xas->xa, xas->xa_index, mark);
}
static inline bool xas_get_mark(const struct xa_state *xas, xa_mark_t mark) {
    return xas ? xa_get_mark(xas->xa, xas->xa_index, mark) : false;
}

/* ---- Folio / page / mapping helpers ---- */
#ifndef PAGE_ALIGNED
#define PAGE_ALIGNED(addr) (((unsigned long)(addr) & (PAGE_SIZE - 1)) == 0)
#endif
#ifndef PAGECACHE_TAG_WRITEBACK
#define PAGECACHE_TAG_WRITEBACK 1u
#endif
static inline void mapping_set_stable_writes(struct address_space *m) { (void)m; }
static inline void mapping_clear_stable_writes(struct address_space *m) { (void)m; }
static inline bool folio_test_private(const struct folio *f) {
    return f && ((f->page.flags & (1UL << PG_private)) != 0 || f->page.private != 0);
}
static inline bool folio_test_owner_2(const struct folio *f) { (void)f; return false; }
static inline void folio_set_owner_2(struct folio *f) { (void)f; }
static inline void folio_clear_owner_2(struct folio *f) { (void)f; }
static inline void memcpy_to_folio(struct folio *folio, size_t offset, const void *from, size_t len) {
    if (folio && from && len) memcpy((u8 *)folio_address(folio) + offset, from, len);
}
static inline struct page *phys_to_page(phys_addr_t paddr) {
    return virt_to_page(phys_to_virt(paddr));
}
static inline void dump_page(struct page *page, const char *reason) {
    (void)page; (void)reason;
}
static inline int invalidate_inode_pages2_range(struct address_space *mapping, pgoff_t start, pgoff_t end) {
    (void)mapping; (void)start; (void)end; return 0;
}
static inline blk_opf_t wbc_to_write_flags(struct writeback_control *wbc) { (void)wbc; return 0; }
static inline void percpu_counter_add_batch(struct percpu_counter *fbc, s64 amount, s32 batch) {
    (void)batch; percpu_counter_add(fbc, amount);
}

/* ---- Bitmap set/clear ---- */
static inline void bitmap_set(unsigned long *map, unsigned int start, int len) {
    for (int i = 0; i < len; i++) set_bit(start + i, map);
}
static inline void bitmap_clear(unsigned long *map, unsigned int start, int len) {
    for (int i = 0; i < len; i++) clear_bit(start + i, map);
}

/* ---- Xattr constants & structs ---- */
struct xattr {
    const char *name;
    void *value;
    size_t value_len;
};
#ifndef XATTR_BTRFS_PREFIX
#define XATTR_BTRFS_PREFIX "btrfs."
#define XATTR_BTRFS_PREFIX_LEN (sizeof(XATTR_BTRFS_PREFIX) - 1)
#endif
#ifndef XATTR_SECURITY_PREFIX
#define XATTR_SECURITY_PREFIX "security."
#endif
#ifndef XATTR_SECURITY_PREFIX_LEN
#define XATTR_SECURITY_PREFIX_LEN (sizeof(XATTR_SECURITY_PREFIX) - 1)
#endif
#ifndef XATTR_NAME_CAPS
#define XATTR_NAME_CAPS "security.capability"
#endif

/* ---- Misc strings / lists / errnos / bdev ---- */
#ifndef ETXTBSY
#define ETXTBSY 26
#endif
#ifndef ECANCELED
#define ECANCELED 125
#endif
#ifndef ENOTCONN
#define ENOTCONN 107
#endif
static inline char *kstrdup(const char *s, gfp_t gfp) {
    if (!s) return NULL;
    size_t len = strlen(s);
    char *p = kmalloc(len + 1, gfp);
    if (p) memcpy(p, s, len + 1);
    return p;
}
#ifndef list_for_each_entry_rcu
#define list_for_each_entry_rcu(pos, head, member, ...) \
    list_for_each_entry(pos, head, member)
#endif
static inline int lookup_bdev(const char *pathname, dev_t *dev) {
    (void)pathname;
    if (dev) *dev = 1;
    return 0;
}
static inline void free_anon_bdev(dev_t dev) { (void)dev; }

/* ---- Superblock / mount helpers needed by btrfs_get_tree_subvol ---- */
/* ---- Remaining Linux 6.18.x btrfs compat definitions ---- */
#ifndef noinline_for_stack
#define noinline_for_stack noinline
#endif
#ifndef DEFINE_HASHTABLE
#define DEFINE_HASHTABLE(name, bits) \
    struct hlist_head name[1 << (bits)] = { [0 ... ((1 << (bits)) - 1)] = HLIST_HEAD_INIT }
#endif
#ifndef hash_min
#define hash_min(val, bits) __dde_hash_min((u64)(val), (bits))
#endif
#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef PFN_PHYS
#define PFN_PHYS(x) ((phys_addr_t)(x) << PAGE_SHIFT)
#endif
#ifndef TASK_RUNNING
#define TASK_RUNNING 0
#endif
#ifndef WQ_PERCPU
#define WQ_PERCPU 0
#endif
#ifndef system_dfl_wq
#define system_dfl_wq system_wq
#endif
#ifndef BDP_ASYNC
#define BDP_ASYNC (1u << 0)
#endif
#ifndef BLK_STS_TARGET
#define BLK_STS_TARGET BLK_STS_IOERR
#endif
#ifndef DEFAULT_SEEKS
#define DEFAULT_SEEKS 2
#endif
#ifndef SHRINKER_NONSLAB
#define SHRINKER_NONSLAB (1u << 2)
#endif
#ifndef SHRINK_STOP
#define SHRINK_STOP (~0UL)
#endif
#ifndef FOP_BUFFER_WASYNC
#define FOP_BUFFER_WASYNC (1u << 4)
#endif
#ifndef AS_KERNEL_FILE
#define AS_KERNEL_FILE 8
#endif
#ifndef IOP_XATTR
#define IOP_XATTR 0x0008
#endif
#ifndef PAGEVEC_SIZE
#define PAGEVEC_SIZE 15
#endif
#ifndef STATX_SUBVOL
#define STATX_SUBVOL 0x00008000u
#endif
#ifndef S_MTIME
#define S_MTIME   (1u << 1)
#define S_CTIME   (1u << 2)
#define S_VERSION (1u << 3)
#endif
#ifndef ACL_TYPE_ACCESS
#define ACL_TYPE_ACCESS  0x8000
#define ACL_TYPE_DEFAULT 0x4000
#endif
#ifndef XATTR_TRUSTED_PREFIX
#define XATTR_TRUSTED_PREFIX "trusted."
#endif
#ifndef XATTR_USER_PREFIX
#define XATTR_USER_PREFIX "user."
#endif
#ifndef XATTR_NAME_POSIX_ACL_ACCESS
#define XATTR_NAME_POSIX_ACL_ACCESS  "system.posix_acl_access"
#define XATTR_NAME_POSIX_ACL_DEFAULT "system.posix_acl_default"
#endif
#ifndef IS_NOCMTIME
#define IS_NOCMTIME(inode) (((inode)->i_flags & S_NOCMTIME) != 0)
#endif
#ifndef FT_UNKNOWN
enum {
    FT_UNKNOWN  = 0,
    FT_REG_FILE = 1,
    FT_DIR      = 2,
    FT_CHRDEV   = 3,
    FT_BLKDEV   = 4,
    FT_FIFO     = 5,
    FT_SOCK     = 6,
    FT_SYMLINK  = 7,
    FT_MAX      = 8
};
#endif
static inline unsigned char fs_ftype_to_dtype(unsigned int filetype) {
    static const unsigned char tbl[8] = {
        DT_UNKNOWN, DT_REG, DT_DIR, DT_CHR, DT_BLK, DT_FIFO, DT_SOCK, DT_LNK
    };
    return filetype < 8 ? tbl[filetype] : DT_UNKNOWN;
}
static inline unsigned char fs_umode_to_ftype(umode_t mode) {
    switch (mode & S_IFMT) {
    case S_IFREG: return FT_REG_FILE;
    case S_IFDIR: return FT_DIR;
    case S_IFCHR: return FT_CHRDEV;
    case S_IFBLK: return FT_BLKDEV;
    case S_IFIFO: return FT_FIFO;
    case S_IFSOCK: return FT_SOCK;
    case S_IFLNK: return FT_SYMLINK;
    default: return FT_UNKNOWN;
    }
}

typedef unsigned int fgf_t;
static inline fgf_t fgf_set_order(unsigned int order) { (void)order; return 0; }
#ifndef hweight64
static inline unsigned int hweight64(u64 w) {
    w -= (w >> 1) & 0x5555555555555555ULL;
    w = (w & 0x3333333333333333ULL) + ((w >> 2) & 0x3333333333333333ULL);
    w = (w + (w >> 4)) & 0x0f0f0f0f0f0f0f0fULL;
    return (unsigned int)((w * 0x0101010101010101ULL) >> 56);
}
#endif
#ifndef memset_startat
#define memset_startat(obj, v, member) \
    memset(&(obj)->member, (v), sizeof(*(obj)) - offsetof(typeof(*(obj)), member))
#endif
#ifndef list_for_each_prev_safe
#define list_for_each_prev_safe(pos, n, head) \
    for ((pos) = (head)->prev, (n) = (pos)->prev; (pos) != (head); (pos) = (n), (n) = (pos)->prev)
#endif
#define list_add_rcu(new, head) list_add((new), (head))
#define list_del_rcu(entry) list_del(entry)
#define list_splice_init_rcu(list, head, sync) do { (void)(sync); list_splice_init((list), (head)); } while (0)
#define kfree_rcu_mightsleep(p) kfree(p)

/* Atomics */
static inline int atomic_add_return(int i, atomic_t *v) { v->counter += i; return v->counter; }
static inline int atomic_sub_return(int i, atomic_t *v) { v->counter -= i; return v->counter; }
static inline bool atomic_sub_and_test(int i, atomic_t *v) { v->counter -= i; return v->counter == 0; }
static inline bool atomic_try_cmpxchg(atomic_t *v, int *old, int n) {
    if (v->counter == *old) { v->counter = n; return true; }
    *old = v->counter;
    return false;
}
static inline void atomic64_sub(s64 i, atomic64_t *v) { if (v) v->counter -= i; }
static inline s64 atomic64_cmpxchg(atomic64_t *v, s64 old, s64 n) {
    s64 cur = v->counter;
    if (cur == old) v->counter = n;
    return cur;
}

/* BIO / block helpers */
static inline bool bdev_nonrot(const struct block_device *bdev) { (void)bdev; return true; }
static inline bool op_is_sync(blk_opf_t opf) { (void)opf; return true; }
static inline void bio_endio(struct bio *bio) {
    if (bio && bio->bi_end_io) bio->bi_end_io(bio);
}
static inline void bio_io_error(struct bio *bio) {
    if (bio) { bio->bi_status = BLK_STS_IOERR; bio_endio(bio); }
}
static inline void bio_inc_remaining(struct bio *bio) { (void)bio; }
static inline bool bio_flagged(const struct bio *bio, unsigned int bit) {
    return bio && ((bio->bi_flags & (1u << bit)) != 0);
}
static inline struct bio_vec *bio_first_bvec_all(struct bio *bio) {
    return (bio && bio->bi_vcnt > 0) ? &bio->bi_io_vec[0] : NULL;
}
static inline void bio_reset(struct bio *bio, struct block_device *bdev, blk_opf_t opf) {
    if (!bio) return;
    bio->bi_bdev = bdev;
    bio->bi_opf = opf;
    bio->bi_status = BLK_STS_OK;
    bio->bi_vcnt = 0;
    memset(&bio->bi_iter, 0, sizeof(bio->bi_iter));
}
static inline void bio_advance(struct bio *bio, unsigned int nbytes) {
    if (bio) bio_advance_iter_single(bio, &bio->bi_iter, nbytes);
}
struct bio *bio_split(struct bio *bio, int sectors, gfp_t gfp, struct bio_set *bs);
static inline int bio_split_rw_at(struct bio *bio, const struct queue_limits *lim,
                                  unsigned *segs, unsigned max_bytes) {
    (void)bio; (void)lim; if (segs) *segs = 1; (void)max_bytes; return 0;
}
static inline void *bvec_kmap_local(struct bio_vec *bv) {
    return (bv && bv->bv_page) ? ((u8 *)page_address(bv->bv_page) + bv->bv_offset) : NULL;
}
static inline void zero_fill_bio_iter(struct bio *bio, struct bvec_iter iter) {
    if (!bio || iter.bi_size == 0) return;
    unsigned int rem = iter.bi_size;
    unsigned int idx = iter.bi_idx;
    unsigned int done = iter.bi_bvec_done;
    while (rem > 0 && idx < bio->bi_vcnt) {
        struct bio_vec *bv = &bio->bi_io_vec[idx++];
        if (done >= bv->bv_len) {
            done -= bv->bv_len;
            continue;
        }
        unsigned int avail = bv->bv_len - done;
        unsigned int take = rem < avail ? rem : avail;
        if (bv->bv_virt) {
            memset((u8 *)bv->bv_virt + bv->bv_offset + done, 0, take);
        } else if (bv->bv_page && page_address(bv->bv_page)) {
            memset((u8 *)page_address(bv->bv_page) + bv->bv_offset + done, 0, take);
        }
        done = 0;
        rem -= take;
    }
}
static inline void zero_fill_bio(struct bio *bio) {
    if (bio) zero_fill_bio_iter(bio, bio->bi_iter);
}
static inline bool blkcg_punt_bio_submit(struct bio *bio) { (void)bio; return false; }

/* Bitmap read */
static inline unsigned long bitmap_read(const unsigned long *map, unsigned long start, unsigned long nbits) {
    unsigned long v = 0;
    for (unsigned long i = 0; i < nbits && i < BITS_PER_LONG; i++) {
        if (test_bit((int)(start + i), map)) v |= (1UL << i);
    }
    return v;
}

/* Folio / page / mapping helpers */
static inline unsigned long folio_pfn(const struct folio *f) {
    return f ? ((unsigned long)page_to_phys(&f->page) >> PAGE_SHIFT) : 0;
}
static inline unsigned int folio_shift(const struct folio *f) {
    return PAGE_SHIFT + folio_order(f);
}
static inline int folio_ref_count(const struct folio *f) {
    return f ? atomic_read(&f->page._refcount) : 0;
}
static inline int page_ref_count(const struct page *p) {
    return p ? atomic_read(&p->_refcount) : 0;
}
static inline struct inode *folio_inode(const struct folio *f) {
    return (f && f->page.mapping) ? f->page.mapping->host : NULL;
}
static inline bool folio_test_large(const struct folio *f) {
    return f && f->page.order > 0;
}
static inline bool folio_test_partial_kmap(const struct folio *f) { (void)f; return false; }
static inline bool folio_test_workingset(const struct folio *f) { (void)f; return false; }
static inline bool folio_trylock(struct folio *f) {
    if (!f || folio_test_locked(f)) return false;
    folio_lock(f);
    return true;
}
static inline void folio_wait_locked(struct folio *f) {
    flush_scheduled_work();
    (void)f;
}
static inline void folio_mark_accessed(struct folio *f) { (void)f; }
static inline void folio_invalidate(struct folio *f, size_t off, size_t len) { (void)f; (void)off; (void)len; }
static inline bool folio_start_writeback(struct folio *f) { (void)f; return false; }
static inline struct folio *virt_to_folio(const void *p) {
    struct page *pg = virt_to_page(p);
    return pg ? page_folio(pg) : NULL;
}
static inline pgoff_t page_pgoff(const struct folio *f, const struct page *p) {
    (void)p;
    return f ? f->page.index : 0;
}
static inline struct folio *filemap_alloc_folio(gfp_t gfp, unsigned int order) {
    return folio_alloc(gfp, order);
}
static inline struct page *read_cache_page_gfp(struct address_space *mapping, pgoff_t index, gfp_t gfp) {
    (void)gfp;
    return read_mapping_page(mapping, index, NULL);
}
static inline unsigned long alloc_pages_bulk(gfp_t gfp, unsigned long nr_pages, struct page **page_array) {
    unsigned long i = 0;
    for (; i < nr_pages; i++) {
        if (page_array[i]) continue;
        page_array[i] = alloc_page(gfp);
        if (!page_array[i]) break;
    }
    return i;
}
static inline unsigned int filemap_get_folios_contig(struct address_space *mapping, pgoff_t *start,
                                                     pgoff_t end, struct folio_batch *fbatch) {
    (void)mapping; (void)start; (void)end;
    if (fbatch) fbatch->nr = 0;
    return 0;
}
static inline bool filemap_range_has_page(struct address_space *mapping, loff_t start, loff_t end) {
    (void)mapping; (void)start; (void)end; return false;
}
static inline bool filemap_range_needs_writeback(struct address_space *mapping, loff_t start, loff_t end) {
    (void)mapping; (void)start; (void)end; return false;
}
static inline int filemap_fdatawrite_wbc(struct address_space *mapping, struct writeback_control *wbc) {
    (void)mapping; (void)wbc; return 0;
}
static inline int filemap_check_wb_err(struct address_space *mapping, errseq_t since) {
    (void)mapping; (void)since; return 0;
}
static inline int file_check_and_advance_wb_err(struct file *file) { (void)file; return 0; }
static inline size_t mapping_max_folio_size(const struct address_space *mapping) { (void)mapping; return PAGE_SIZE; }
static inline int balance_dirty_pages_ratelimited_flags(struct address_space *m, unsigned int flags) {
    (void)m; (void)flags; return 0;
}
static inline size_t copy_page_to_iter(struct page *page, size_t offset, size_t bytes, struct iov_iter *i) {
    return copy_folio_to_iter(page_folio(page), offset, bytes, i);
}
static inline size_t copy_from_iter(void *addr, size_t bytes, struct iov_iter *i) {
    (void)addr; (void)bytes; (void)i; return 0;
}
static inline unsigned long copy_to_user_nofault(void *to, const void *from, unsigned long n) {
    if (to && from && n) memcpy(to, from, n);
    return 0;
}
static inline void *memdup_user(const void *src, size_t len) {
    (void)src; (void)len; return ERR_PTR(-EOPNOTSUPP);
}

/* Inode / VFS helpers */
static inline int icount_read(const struct inode *i) { return i ? atomic_read(&i->i_count) : 0; }
static inline bool inode_unhashed(const struct inode *i) { (void)i; return false; }
static inline void __insert_inode_hash(struct inode *i, unsigned long hashval) { (void)i; (void)hashval; }
static inline struct inode *iget5_locked_rcu(struct super_block *sb, unsigned long hashval,
                                             int (*test)(struct inode *, void *),
                                             int (*set)(struct inode *, void *), void *data) {
    return iget5_locked(sb, hashval, test, set, data);
}
static inline int insert_inode_locked4(struct inode *inode, unsigned long hashval,
                                       int (*test)(struct inode *, void *), void *data) {
    (void)inode; (void)hashval; (void)test; (void)data; return 0;
}
static inline void inode_add_bytes(struct inode *inode, loff_t bytes) {
    if (inode) inode->i_blocks += (u64)bytes >> 9;
}
static inline void inode_sub_bytes(struct inode *inode, loff_t bytes) {
    if (inode && inode->i_blocks >= ((u64)bytes >> 9)) inode->i_blocks -= (u64)bytes >> 9;
}
static inline long inode_get_atime_nsec(const struct inode *i) { return i ? i->__i_atime.tv_nsec : 0; }
static inline long inode_get_mtime_nsec(const struct inode *i) { return i ? i->__i_mtime.tv_nsec : 0; }
static inline long inode_get_ctime_nsec(const struct inode *i) { return i ? i->__i_ctime.tv_nsec : 0; }
static inline int inode_update_timestamps(struct inode *i, int flags) { (void)i; (void)flags; return 0; }
static inline int inode_update_time(struct inode *i, int flags) { (void)i; (void)flags; return 0; }
static inline void d_prune_aliases(struct inode *i) { (void)i; }
static inline void cache_no_acl(struct inode *i) { (void)i; }
static inline int posix_acl_create(struct inode *dir, umode_t *mode,
                                   struct posix_acl **default_acl, struct posix_acl **acl) {
    (void)dir; (void)mode;
    if (default_acl) *default_acl = NULL;
    if (acl) *acl = NULL;
    return 0;
}
static inline void posix_acl_release(struct posix_acl *acl) { (void)acl; }
static inline ssize_t generic_write_checks_count(struct kiocb *iocb, loff_t *count) {
    (void)iocb; (void)count; return -EROFS;
}
static inline const char *xattr_full_name(const struct xattr_handler *handler, const char *name) {
    (void)handler; return name;
}
static inline blk_mode_t sb_open_mode(unsigned long flags) {
    return (flags & SB_RDONLY) ? BLK_OPEN_READ : (BLK_OPEN_READ | BLK_OPEN_WRITE);
}
static inline int super_setup_bdi(struct super_block *sb) { (void)sb; return 0; }
static inline int get_anon_bdev(dev_t *p) { if (p) *p = 1; return 0; }
static inline void shrinker_debugfs_rename(struct shrinker *s, const char *fmt, ...) { (void)s; (void)fmt; }
static inline void seq_show_option(struct seq_file *m, const char *name, const char *val) {
    (void)m; (void)name; (void)val;
}
static inline void sysfs_notify(struct kobject *kobj, const char *dir, const char *attr) {
    (void)kobj; (void)dir; (void)attr;
}
static inline int kern_path(const char *name, unsigned int flags, struct path *path) {
    (void)name; (void)flags; if (path) memset(path, 0, sizeof(*path)); return -ENOENT;
}
static inline bool path_equal(const struct path *p1, const struct path *p2) {
    return p1 && p2 && p1->dentry == p2->dentry && p1->mnt == p2->mnt;
}
static inline long compat_ptr_ioctl(struct file *file, unsigned int cmd, unsigned long arg) {
    (void)file; (void)cmd; (void)arg; return -EOPNOTSUPP;
}
extern const struct inode_operations simple_dir_inode_operations;
extern const struct file_operations simple_dir_operations;

/* Cgroup / writeback / kthread / misc stubs */
struct cgroup_subsys_state { int dummy; };
extern struct cgroup_subsys_state *blkcg_root_css;
static inline void css_get(struct cgroup_subsys_state *css) { (void)css; }
static inline void css_put(struct cgroup_subsys_state *css) { (void)css; }
static inline struct cgroup_subsys_state *wbc_blkcg_css(struct writeback_control *wbc) { (void)wbc; return NULL; }
static inline void wbc_attach_fdatawrite_inode(struct writeback_control *wbc, struct inode *i) { (void)wbc; (void)i; }
static inline void wbc_detach_inode(struct writeback_control *wbc) { (void)wbc; }
static inline void kthread_associate_blkcg(struct cgroup_subsys_state *css) { (void)css; }
static inline bool kthread_should_park(void) { return false; }
static inline void kthread_parkme(void) {}
static inline int kthread_park(struct task_struct *k) { (void)k; return 0; }
static inline struct task_struct *dde_btrfs_kthread_run(int (*fn)(void *), void *data, const char *fmt, ...) {
    static struct task_struct dummy_kthread;
    (void)fn; (void)data; (void)fmt;
    return &dummy_kthread;
}
#undef kthread_run
#define kthread_run(fn, data, fmt, ...) dde_btrfs_kthread_run((fn), (data), (fmt), ##__VA_ARGS__)
static inline void __set_current_state(int st) { (void)st; }
static inline void set_current_state(int st) { (void)st; }
static inline bool in_task(void) { return true; }
static inline bool rwlock_needbreak(rwlock_t *l) { (void)l; return false; }
static inline void workqueue_set_max_active(struct workqueue_struct *wq, int max_active) {
    (void)wq; (void)max_active;
}
static inline time64_t ktime_get_seconds(void) { return ktime_get_real_seconds(); }
static inline unsigned long secs_to_jiffies(unsigned int secs) { return (unsigned long)secs * HZ; }
static inline bool timer_pending(const struct timer_list *t) { (void)t; return false; }
static inline vm_fault_t vmf_error(int err) { (void)err; return VM_FAULT_SIGBUS; }
#define wait_event_killable(wq, condition) ({ flush_scheduled_work(); (void)(wq); (void)(condition); 0; })

/* Mempool helpers */
static inline int mempool_init_kmalloc_pool(mempool_t *pool, int min_nr, size_t size) {
    if (pool) pool->obj_size = size;
    (void)min_nr;
    return 0;
}
static inline void mempool_exit(mempool_t *pool) { (void)pool; }

/* GUID / UUID */
static const guid_t guid_null = { { 0 } };
static inline void export_guid(u8 *dst, const guid_t *src) {
    if (dst && src) memcpy(dst, src->b, 16);
}
static inline void generate_random_uuid(u8 uuid[16]) { generate_random_guid(uuid); }

/* Percpu counter compare */
static inline int __percpu_counter_compare(struct percpu_counter *fbc, s64 rhs, s32 batch) {
    (void)batch;
    s64 cur = percpu_counter_sum(fbc);
    return cur < rhs ? -1 : (cur > rhs ? 1 : 0);
}

/* Printk level helpers */
static inline int printk_get_level(const char *buffer) {
    if (buffer && buffer[0] == '\001' && buffer[1]) return buffer[1];
    return 0;
}
static inline const char *printk_skip_level(const char *buffer) {
    if (printk_get_level(buffer)) return buffer + 2;
    return buffer;
}
#define _printk printk

/* memparse */
static inline unsigned long long memparse(const char *ptr, char **retptr) {
    unsigned long long ret = 0;
    const char *p = ptr;
    int base = 10;
    if (p && p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
    while (p && *p) {
        int d = -1;
        if (*p >= '0' && *p <= '9') d = *p - '0';
        else if (base == 16 && *p >= 'a' && *p <= 'f') d = 10 + (*p - 'a');
        else if (base == 16 && *p >= 'A' && *p <= 'F') d = 10 + (*p - 'A');
        else break;
        ret = ret * (unsigned long long)base + (unsigned long long)d;
        p++;
    }
    if (p) {
        switch (*p) {
        case 'G': case 'g': ret <<= 10; /* fallthrough */
        case 'M': case 'm': ret <<= 10; /* fallthrough */
        case 'K': case 'k': ret <<= 10; p++; break;
        default: break;
        }
    }
    if (retptr) *retptr = (char *)p;
    return ret;
}

/* Cached RB-tree find/add */
static inline struct rb_node *rb_find_add_cached(struct rb_node *node, struct rb_root_cached *tree,
                                                 int (*cmp)(struct rb_node *, const struct rb_node *)) {
    struct rb_node **link = &tree->rb_root.rb_node;
    struct rb_node *parent = NULL;
    bool leftmost = true;
    while (*link) {
        parent = *link;
        int c = cmp(node, parent);
        if (c < 0) link = &parent->rb_left;
        else if (c > 0) { link = &parent->rb_right; leftmost = false; }
        else return parent;
    }
    rb_link_node(node, parent, link);
    rb_insert_color_cached(node, tree, leftmost);
    return NULL;
}

/* Additional XArray / xas helpers */
#ifndef XA_CHECK_SCHED
#define XA_CHECK_SCHED 4096
#endif
static inline void *xa_cmpxchg_irq(struct xarray *xa, unsigned long index, void *old_e, void *new_e, gfp_t gfp) {
    return xa_cmpxchg(xa, index, old_e, new_e, gfp);
}
static inline int xa_reserve(struct xarray *xa, unsigned long index, gfp_t gfp) {
    (void)xa; (void)index; (void)gfp; return 0;
}
static inline void xa_release(struct xarray *xa, unsigned long index) {
    (void)xa; (void)index;
}
static inline void xas_lock_irq(struct xa_state *xas) { (void)xas; }
static inline void xas_unlock_irq(struct xa_state *xas) { (void)xas; }
static inline void xas_reset(struct xa_state *xas) { (void)xas; }
static inline void xas_pause(struct xa_state *xas) { if (xas) xas->xa_index++; }
static inline bool xas_retry(struct xa_state *xas, const void *entry) { (void)xas; (void)entry; return false; }
static inline void *xas_reload(struct xa_state *xas) { return xas_load(xas); }
static inline void *xas_find_marked(struct xa_state *xas, unsigned long max, xa_mark_t mark) {
    if (!xas) return NULL;
    void *e = xa_find(xas->xa, &xas->xa_index, max, mark);
    return e;
}
#define xas_for_each_marked(xas, entry, max, mark) \
    for ((entry) = xas_find_marked((xas), (max), (mark)); \
         (entry); \
         (xas)->xa_index++, (entry) = xas_find_marked((xas), (max), (mark)))

/* ---- Superblock / mount helpers needed by btrfs_get_tree_subvol ---- */
struct file *bdev_file_open_by_path(const char *path, blk_mode_t mode, void *holder,
                                    const struct blk_holder_ops *ops);
struct super_block *sget_fc(struct fs_context *fc,
                            int (*test)(struct super_block *, struct fs_context *),
                            int (*set)(struct super_block *, struct fs_context *));
int set_anon_super_fc(struct super_block *sb, struct fs_context *fc);
void kill_anon_super(struct super_block *sb);
void deactivate_locked_super(struct super_block *s);
struct fs_context *vfs_dup_fs_context(struct fs_context *src_fc);
void put_fs_context(struct fs_context *fc);
struct vfsmount *vfs_create_mount(struct fs_context *fc);
struct dentry *mount_subtree(struct vfsmount *m, const char *name);
void mntput(struct vfsmount *mnt);

#endif /* UEFI_DRIVERS_DDE_BTRFS_COMPAT_H */
