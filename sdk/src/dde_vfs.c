/* SPDX-License-Identifier: MIT OR Apache-2.0
 *
 * Synchronous single-threaded Linux 6.18.x VFS runtime for UEFI .udrv
 * filesystem drivers (buffer_head LRU cache, bio -> host block_read, folio
 * read_folio/mpage/iomap bridge, inode/dentry lookup, symlink traversal, NLS).
 */
#include "dde_vfs.h"

struct user_namespace init_user_ns;
struct mnt_idmap nop_mnt_idmap;
struct timezone sys_tz = { 0, 0 };
struct bio_set fs_bio_set;
const struct blk_holder_ops fs_holder_ops = { 0 };
const struct qstr dotdot_name = QSTR_INIT("..", 2);
static struct fs_struct g_current_fs = { .umask = 0022 };
static struct dde_current_task g_current_task = { .fs = &g_current_fs, .comm = "uefi", .pid = 1 };
struct dde_current_task *dde_current_ptr(void) { return &g_current_task; }
static struct backing_dev_info g_bdi = { .ra_pages = 32, .io_pages = 32 };

char *kmemdup_nul(const char *s, size_t len, gfp_t gfp) {
    if (!s) return NULL;
    char *buf = (char *)kmalloc(len + 1, gfp);
    if (!buf) return NULL;
    memcpy(buf, s, len);
    buf[len] = '\0';
    return buf;
}

char *strsep(char **s, const char *ct) {
    char *sbegin = *s;
    if (!sbegin) return NULL;
    char *end = sbegin;
    while (*end) {
        const char *c = ct;
        while (*c && *c != *end) c++;
        if (*c) {
            *end++ = '\0';
            *s = end;
            return sbegin;
        }
        end++;
    }
    *s = NULL;
    return sbegin;
}

char *strreplace(char *s, char old_c, char new_c) {
    char *p = s;
    for (; *p; p++) {
        if (*p == old_c) *p = new_c;
    }
    return p;
}

/* ---- RB-tree (standard BST operations — single-threaded UEFI) ---- */
static void rb_set_parent(struct rb_node *n, struct rb_node *p) {
    if (n) n->__rb_parent_color = (unsigned long)p;
}

void rb_insert_color(struct rb_node *node, struct rb_root *root) {
    (void)node; (void)root;
}

static void rb_transplant(struct rb_root *root, struct rb_node *u, struct rb_node *v) {
    struct rb_node *p = rb_parent(u);
    if (!p) root->rb_node = v;
    else if (u == p->rb_left) p->rb_left = v;
    else p->rb_right = v;
    if (v) rb_set_parent(v, p);
}

void rb_erase(struct rb_node *node, struct rb_root *root) {
    if (!node || !root) return;
    if (!node->rb_left) {
        rb_transplant(root, node, node->rb_right);
    } else if (!node->rb_right) {
        rb_transplant(root, node, node->rb_left);
    } else {
        struct rb_node *y = node->rb_right;
        while (y->rb_left) y = y->rb_left;
        if (rb_parent(y) != node) {
            rb_transplant(root, y, y->rb_right);
            y->rb_right = node->rb_right;
            rb_set_parent(y->rb_right, y);
        }
        rb_transplant(root, node, y);
        y->rb_left = node->rb_left;
        rb_set_parent(y->rb_left, y);
    }
    node->rb_left = node->rb_right = NULL;
    RB_CLEAR_NODE(node);
}

struct rb_node *rb_first(const struct rb_root *root) {
    struct rb_node *n = root ? root->rb_node : NULL;
    while (n && n->rb_left) n = n->rb_left;
    return n;
}

struct rb_node *rb_last(const struct rb_root *root) {
    struct rb_node *n = root ? root->rb_node : NULL;
    while (n && n->rb_right) n = n->rb_right;
    return n;
}

struct rb_node *rb_next(const struct rb_node *node) {
    if (!node || RB_EMPTY_NODE(node)) return NULL;
    if (node->rb_right) {
        struct rb_node *n = node->rb_right;
        while (n->rb_left) n = n->rb_left;
        return n;
    }
    struct rb_node *p = rb_parent(node);
    while (p && node == p->rb_right) { node = p; p = rb_parent(p); }
    return p;
}

struct rb_node *rb_prev(const struct rb_node *node) {
    if (!node || RB_EMPTY_NODE(node)) return NULL;
    if (node->rb_left) {
        struct rb_node *n = node->rb_left;
        while (n->rb_right) n = n->rb_right;
        return n;
    }
    struct rb_node *p = rb_parent(node);
    while (p && node == p->rb_left) { node = p; p = rb_parent(p); }
    return p;
}

static struct rb_node *rb_left_deepest(const struct rb_node *node) {
    while (node) {
        if (node->rb_left) node = node->rb_left;
        else if (node->rb_right) node = node->rb_right;
        else return (struct rb_node *)node;
    }
    return NULL;
}

struct rb_node *rb_first_postorder(const struct rb_root *root) {
    return root && root->rb_node ? rb_left_deepest(root->rb_node) : NULL;
}

struct rb_node *rb_next_postorder(const struct rb_node *node) {
    if (!node) return NULL;
    struct rb_node *p = rb_parent(node);
    if (p && node == p->rb_left && p->rb_right) return rb_left_deepest(p->rb_right);
    return p;
}

void rb_replace_node(struct rb_node *victim, struct rb_node *new_node, struct rb_root *root) {
    if (!victim || !new_node || !root) return;
    struct rb_node *p = rb_parent(victim);
    *new_node = *victim;
    if (victim->rb_left) rb_set_parent(victim->rb_left, new_node);
    if (victim->rb_right) rb_set_parent(victim->rb_right, new_node);
    if (!p) root->rb_node = new_node;
    else if (p->rb_left == victim) p->rb_left = new_node;
    else p->rb_right = new_node;
}

u32 crc32c(u32 crc, const void *address, unsigned int length) {
    const u8 *p = (const u8 *)address;
    while (length--) {
        crc ^= *p++;
        for (int i = 0; i < 8; i++)
            crc = (crc >> 1) ^ (0x82F63B78u & (u32)(-(s32)(crc & 1u)));
    }
    return crc;
}

u16 crc16(u16 crc, const u8 *buffer, size_t len) {
    while (len--) {
        crc ^= *buffer++;
        for (int i = 0; i < 8; i++)
            crc = (u16)((crc >> 1) ^ ((crc & 1u) ? 0xA001u : 0u));
    }
    return crc;
}

void list_sort(void *priv, struct list_head *head, list_cmp_func_t cmp) {
    if (!head || !cmp || list_empty(head) || head->next->next == head) return;
    bool swapped;
    do {
        swapped = false;
        struct list_head *a = head->next;
        while (a->next != head) {
            struct list_head *b = a->next;
            if (cmp(priv, a, b) > 0) {
                /* swap a and b */
                a->prev->next = b;
                b->prev = a->prev;
                a->next = b->next;
                b->next->prev = a;
                b->next = a;
                a->prev = b;
                swapped = true;
            } else {
                a = a->next;
            }
        }
    } while (swapped);
}

struct dde_vmap_entry {
    struct dde_vmap_entry *next;
    u8 *addr;
    struct page **pages;
    unsigned int count;
};

static struct dde_vmap_entry *g_vmap_list = NULL;

void *vmap(struct page **pages, unsigned int count, unsigned long flags, unsigned long prot) {
    (void)flags; (void)prot;
    if (!pages || count == 0 || (size_t)count > SIZE_MAX / PAGE_SIZE) return NULL;
    u8 *buf = (u8 *)kmalloc((size_t)count * PAGE_SIZE, GFP_KERNEL);
    if (!buf) return NULL;
    struct dde_vmap_entry *ent = (struct dde_vmap_entry *)kmalloc(sizeof(*ent), GFP_KERNEL);
    struct page **pages_copy = (struct page **)kmalloc_array(count, sizeof(*pages_copy), GFP_KERNEL);
    if (!ent || !pages_copy) {
        kfree(pages_copy);
        kfree(ent);
        kfree(buf);
        return NULL;
    }
    for (unsigned int i = 0; i < count; i++) {
        pages_copy[i] = pages[i];
        if (pages[i] && pages[i]->virt_addr) {
            memcpy(buf + (size_t)i * PAGE_SIZE, pages[i]->virt_addr, PAGE_SIZE);
        } else {
            memset(buf + (size_t)i * PAGE_SIZE, 0, PAGE_SIZE);
        }
    }
    ent->addr = buf;
    ent->pages = pages_copy;
    ent->count = count;
    ent->next = g_vmap_list;
    g_vmap_list = ent;
    return buf;
}

void vunmap(const void *addr) {
    if (!addr) return;
    struct dde_vmap_entry **pp = &g_vmap_list;
    while (*pp) {
        struct dde_vmap_entry *ent = *pp;
        if (ent->addr == addr) {
            *pp = ent->next;
            for (unsigned int i = 0; i < ent->count; i++) {
                if (ent->pages[i] && ent->pages[i]->virt_addr) {
                    memcpy(ent->pages[i]->virt_addr, ent->addr + (size_t)i * PAGE_SIZE, PAGE_SIZE);
                }
            }
            kfree(ent->pages);
            kfree(ent->addr);
            kfree(ent);
            return;
        }
        pp = &ent->next;
    }
    kfree((void *)addr);
}

void kfree_link(void *p) {
    kfree(p);
}

/* ---- Registered filesystem & active mount state ---- */
static struct file_system_type *g_fs_type = NULL;
static struct super_block      *g_sb = NULL;
static struct block_device      g_bdev;
static struct gendisk           g_gendisk;
static struct inode             g_bdev_inode;
static struct file              g_bdev_file;

/* ---- Buffer head LRU cache (avoids redundant UEFI BlockIo reads) ---- */
#define DDE_BH_CACHE_SIZE 128u

struct dde_bh_slot {
    struct buffer_head bh;
    bool   in_use;
    u64    lru_tick;
};

static struct dde_bh_slot g_bh_cache[DDE_BH_CACHE_SIZE];
static u64 g_bh_tick = 1;

static void bh_cache_clear(void) {
    for (size_t i = 0; i < DDE_BH_CACHE_SIZE; i++) {
        if (g_bh_cache[i].in_use) {
            if (g_bh_cache[i].bh.b_data) kfree(g_bh_cache[i].bh.b_data);
            memset(&g_bh_cache[i], 0, sizeof(g_bh_cache[i]));
        }
    }
}

static struct buffer_head *bh_cache_get(struct block_device *bdev, sector_t block, unsigned size, bool do_read) {
    if (!bdev || size == 0) return NULL;

    for (size_t i = 0; i < DDE_BH_CACHE_SIZE; i++) {
        if (g_bh_cache[i].in_use &&
            g_bh_cache[i].bh.b_bdev == bdev &&
            g_bh_cache[i].bh.b_blocknr == block &&
            g_bh_cache[i].bh.b_size == size) {
            g_bh_cache[i].lru_tick = ++g_bh_tick;
            atomic_inc(&g_bh_cache[i].bh.b_count);
            if (do_read && !buffer_uptodate(&g_bh_cache[i].bh)) {
                if (bh_read(&g_bh_cache[i].bh, 0) < 0) {
                    brelse(&g_bh_cache[i].bh);
                    return NULL;
                }
            }
            return &g_bh_cache[i].bh;
        }
    }

    /* Find free slot or evict least-recently-used unreferenced slot. */
    size_t victim = DDE_BH_CACHE_SIZE;
    u64 oldest = ~0ULL;
    for (size_t i = 0; i < DDE_BH_CACHE_SIZE; i++) {
        if (!g_bh_cache[i].in_use) {
            victim = i;
            break;
        }
        if (atomic_read(&g_bh_cache[i].bh.b_count) <= 0 && g_bh_cache[i].lru_tick < oldest) {
            oldest = g_bh_cache[i].lru_tick;
            victim = i;
        }
    }

    struct buffer_head *bh = NULL;
    bool cached = false;
    if (victim < DDE_BH_CACHE_SIZE) {
        if (g_bh_cache[victim].in_use && g_bh_cache[victim].bh.b_data) {
            kfree(g_bh_cache[victim].bh.b_data);
        }
        memset(&g_bh_cache[victim], 0, sizeof(g_bh_cache[victim]));
        bh = &g_bh_cache[victim].bh;
        cached = true;
    } else {
        bh = (struct buffer_head *)kzalloc(sizeof(*bh), GFP_KERNEL);
        if (!bh) return NULL;
    }

    bh->b_data = (char *)kmalloc(size, GFP_KERNEL | __GFP_ZERO);
    if (!bh->b_data) {
        if (!cached) kfree(bh);
        return NULL;
    }
    bh->b_bdev = bdev;
    bh->b_blocknr = block;
    bh->b_size = size;
    bh->b_state = (1UL << BH_Mapped);
    atomic_set(&bh->b_count, 1);

    if (cached) {
        g_bh_cache[victim].in_use = true;
        g_bh_cache[victim].lru_tick = ++g_bh_tick;
    }

    if (do_read) {
        if (bh_read(bh, 0) < 0) {
            if (cached) {
                kfree(bh->b_data);
                memset(&g_bh_cache[victim], 0, sizeof(g_bh_cache[victim]));
            } else {
                kfree(bh->b_data);
                kfree(bh);
            }
            return NULL;
        }
    }
    return bh;
}

static bool bh_is_cached_slot(const struct buffer_head *bh) {
    uintptr_t p = (uintptr_t)bh;
    uintptr_t lo = (uintptr_t)&g_bh_cache[0];
    uintptr_t hi = (uintptr_t)&g_bh_cache[DDE_BH_CACHE_SIZE];
    return p >= lo && p < hi;
}

int bh_read(struct buffer_head *bh, blk_opf_t op_flags) {
    (void)op_flags;
    if (!bh || !bh->b_data || bh->b_size == 0) return -EINVAL;
    if ((u64)bh->b_blocknr > (~0ULL / (u64)bh->b_size)) {
        clear_buffer_uptodate(bh);
        return -EIO;
    }
    u64 byte_off = (u64)bh->b_blocknr * (u64)bh->b_size;
    int32_t rc = dde_host_block_read(byte_off, bh->b_data, bh->b_size);
    if (rc != 0) {
        clear_buffer_uptodate(bh);
        return rc;
    }
    set_buffer_uptodate(bh);
    return 0;
}

void bh_readahead_batch(int nr, struct buffer_head *bhs[], blk_opf_t op_flags) {
    for (int i = 0; i < nr; i++) {
        if (bhs[i] && !buffer_uptodate(bhs[i])) (void)bh_read(bhs[i], op_flags);
    }
}

struct buffer_head *__bread_gfp(struct block_device *bdev, sector_t block, unsigned size, gfp_t gfp) {
    (void)gfp;
    return bh_cache_get(bdev, block, size, true);
}

struct buffer_head *__getblk_gfp(struct block_device *bdev, sector_t block, unsigned size, gfp_t gfp) {
    (void)gfp;
    return bh_cache_get(bdev, block, size, false);
}

struct buffer_head *sb_bread(struct super_block *sb, sector_t block) {
    return sb ? __bread_gfp(sb->s_bdev, block, (unsigned)sb->s_blocksize, GFP_KERNEL) : NULL;
}

struct buffer_head *sb_bread_unmovable(struct super_block *sb, sector_t block) {
    return sb_bread(sb, block);
}

struct buffer_head *sb_getblk(struct super_block *sb, sector_t block) {
    return sb ? __getblk_gfp(sb->s_bdev, block, (unsigned)sb->s_blocksize, GFP_KERNEL) : NULL;
}

void __brelse(struct buffer_head *bh) {
    if (!bh) return;
    if (atomic_dec_and_test(&bh->b_count) && !bh_is_cached_slot(bh)) {
        if (bh->b_data) kfree(bh->b_data);
        kfree(bh);
    }
}

void brelse(struct buffer_head *bh) { __brelse(bh); }
void bforget(struct buffer_head *bh) { __brelse(bh); }

void end_buffer_read_sync(struct buffer_head *bh, int uptodate) {
    if (!bh) return;
    if (uptodate) set_buffer_uptodate(bh);
    else clear_buffer_uptodate(bh);
    unlock_buffer(bh);
    put_bh(bh);
}

void end_buffer_write_sync(struct buffer_head *bh, int uptodate) {
    if (!bh) return;
    if (!uptodate) set_buffer_write_io_error(bh);
    unlock_buffer(bh);
    put_bh(bh);
}

int submit_bh(blk_opf_t opf, struct buffer_head *bh) {
    if (!bh) return -EINVAL;
    u32 op = opf & REQ_OP_MASK;
    int ok = 0;
    if (op == REQ_OP_READ) {
        ok = (bh_read(bh, opf) == 0) ? 1 : 0;
    }
    if (bh->b_end_io) {
        bh->b_end_io(bh, ok);
    } else {
        if (ok) set_buffer_uptodate(bh);
        unlock_buffer(bh);
        put_bh(bh);
    }
    return ok ? 0 : -EIO;
}

/* ---- Synchronous BIO execution ---- */
struct bio *bio_alloc_bioset(struct block_device *bdev, unsigned short nr_vecs,
                             blk_opf_t opf, gfp_t gfp_mask, struct bio_set *bs) {
    size_t pad = bs ? bs->front_pad : 0;
    size_t sz = pad + sizeof(struct bio) + (size_t)nr_vecs * sizeof(struct bio_vec);
    u8 *raw = (u8 *)kzalloc(sz, gfp_mask);
    if (!raw) return NULL;
    struct bio *bio = (struct bio *)(raw + pad);
    bio->bi_bdev = bdev;
    bio->bi_opf = opf;
    bio->bi_max_vecs = nr_vecs;
    bio->bi_io_vec = bio->bi_inline_vecs;
    bio->bi_pool = bs;
    atomic_set(&bio->__bi_cnt, 1);
    return bio;
}

void bio_put(struct bio *bio) {
    if (bio && atomic_dec_and_test(&bio->__bi_cnt)) {
        size_t pad = bio->bi_pool ? bio->bi_pool->front_pad : 0;
        kfree((u8 *)bio - pad);
    }
}

int bio_add_page(struct bio *bio, struct page *page, unsigned int len, unsigned int offset) {
    if (!bio || !page || bio->bi_vcnt >= bio->bi_max_vecs) return 0;
    struct bio_vec *bv = &bio->bi_io_vec[bio->bi_vcnt++];
    bv->bv_page = page;
    bv->bv_len = len;
    bv->bv_offset = offset;
    bio->bi_iter.bi_size += len;
    return (int)len;
}

bool bio_add_folio(struct bio *bio, struct folio *folio, size_t len, size_t off) {
    return folio && bio_add_page(bio, &folio->page, (unsigned int)len, (unsigned int)off) == (int)len;
}

struct bio *bio_alloc_clone(struct block_device *bdev, struct bio *bio_src,
                            gfp_t gfp, struct bio_set *bs) {
    if (!bio_src) return NULL;
    struct bio *bio = bio_alloc_bioset(bdev ? bdev : bio_src->bi_bdev,
                                       bio_src->bi_vcnt, bio_src->bi_opf, gfp, bs);
    if (!bio) return NULL;
    bio->bi_iter = bio_src->bi_iter;
    bio->bi_vcnt = bio_src->bi_vcnt;
    for (unsigned short i = 0; i < bio_src->bi_vcnt; i++) {
        bio->bi_io_vec[i] = bio_src->bi_io_vec[i];
    }
    return bio;
}

void bio_trim(struct bio *bio, sector_t offset, sector_t size) {
    if (!bio) return;
    u64 skip = (u64)offset << SECTOR_SHIFT;
    u64 keep = (u64)size << SECTOR_SHIFT;
    if (skip >= bio->bi_iter.bi_size) {
        bio->bi_iter.bi_sector += offset;
        bio->bi_iter.bi_size = 0;
        bio->bi_iter.bi_idx = 0;
        bio->bi_iter.bi_bvec_done = 0;
        bio->bi_vcnt = 0;
        return;
    }
    u64 avail_after_skip = (u64)bio->bi_iter.bi_size - skip;
    if (keep > avail_after_skip) keep = avail_after_skip;

    u64 total_skip = skip + (u64)bio->bi_iter.bi_bvec_done;
    u64 rem = keep;
    unsigned short out = 0;
    for (unsigned int i = bio->bi_iter.bi_idx; i < bio->bi_vcnt && rem > 0; i++) {
        struct bio_vec bv = bio->bi_io_vec[i];
        if (total_skip >= bv.bv_len) {
            total_skip -= bv.bv_len;
            continue;
        }
        bv.bv_offset += (unsigned int)total_skip;
        bv.bv_len -= (unsigned int)total_skip;
        total_skip = 0;
        if (bv.bv_len > rem) bv.bv_len = (unsigned int)rem;
        rem -= bv.bv_len;
        bio->bi_io_vec[out++] = bv;
    }
    bio->bi_iter.bi_sector += offset;
    bio->bi_iter.bi_size = (unsigned int)(keep - rem);
    bio->bi_iter.bi_idx = 0;
    bio->bi_iter.bi_bvec_done = 0;
    bio->bi_vcnt = out;
}

void bio_add_virt_nofail(struct bio *bio, void *vaddr, unsigned int len) {
    if (!bio || !vaddr || len == 0 || bio->bi_vcnt >= bio->bi_max_vecs) return;
    struct bio_vec *bv = &bio->bi_io_vec[bio->bi_vcnt++];
    bv->bv_page = NULL;
    bv->bv_virt = vaddr;
    bv->bv_len = len;
    bv->bv_offset = 0;
    bio->bi_iter.bi_size += len;
}

void bio_add_vmalloc(struct bio *bio, void *vaddr, unsigned int len) {
    bio_add_virt_nofail(bio, vaddr, len);
}

unsigned int bio_add_vmalloc_chunk(struct bio *bio, void *vaddr, unsigned int len) {
    if (!bio || !vaddr || len == 0 || bio->bi_vcnt >= bio->bi_max_vecs) return 0;
    bio_add_virt_nofail(bio, vaddr, len);
    return len;
}

struct bio *bio_split(struct bio *bio, int sectors, gfp_t gfp, struct bio_set *bs) {
    if (!bio || sectors <= 0) return NULL;
    u64 split_bytes = (u64)sectors << SECTOR_SHIFT;
    if (split_bytes > bio->bi_iter.bi_size) split_bytes = bio->bi_iter.bi_size;
    unsigned short rem_vecs = (bio->bi_iter.bi_idx < bio->bi_vcnt)
        ? (unsigned short)(bio->bi_vcnt - bio->bi_iter.bi_idx) : 1u;
    struct bio *split = bio_alloc_bioset(bio->bi_bdev, rem_vecs,
                                         bio->bi_opf, gfp, bs);
    if (!split) return NULL;
    split->bi_iter.bi_sector = bio->bi_iter.bi_sector;
    u64 head_rem = split_bytes;
    u64 tail_rem = (u64)bio->bi_iter.bi_size - split_bytes;
    unsigned int bvec_done = bio->bi_iter.bi_bvec_done;
    unsigned short out = 0;
    for (unsigned int i = bio->bi_iter.bi_idx; i < bio->bi_vcnt && (head_rem > 0 || tail_rem > 0); i++) {
        struct bio_vec bv = bio->bi_io_vec[i];
        if (bvec_done >= bv.bv_len) {
            bvec_done -= bv.bv_len;
            continue;
        }
        bv.bv_offset += bvec_done;
        bv.bv_len -= bvec_done;
        bvec_done = 0;
        if (head_rem > 0) {
            if (bv.bv_len <= head_rem) {
                split->bi_io_vec[split->bi_vcnt++] = bv;
                split->bi_iter.bi_size += bv.bv_len;
                head_rem -= bv.bv_len;
                continue;
            } else {
                struct bio_vec head = bv;
                head.bv_len = (unsigned int)head_rem;
                split->bi_io_vec[split->bi_vcnt++] = head;
                split->bi_iter.bi_size += head.bv_len;
                bv.bv_offset += (unsigned int)head_rem;
                bv.bv_len -= (unsigned int)head_rem;
                head_rem = 0;
            }
        }
        if (tail_rem > 0) {
            if (bv.bv_len > tail_rem) bv.bv_len = (unsigned int)tail_rem;
            tail_rem -= bv.bv_len;
            bio->bi_io_vec[out++] = bv;
        }
    }
    bio->bi_vcnt = out;
    bio->bi_iter.bi_sector += (sector_t)(split->bi_iter.bi_size >> SECTOR_SHIFT);
    if (bio->bi_iter.bi_size >= split->bi_iter.bi_size)
        bio->bi_iter.bi_size -= split->bi_iter.bi_size;
    else
        bio->bi_iter.bi_size = 0;
    bio->bi_iter.bi_idx = 0;
    bio->bi_iter.bi_bvec_done = 0;
    return split;
}

static void dde_bio_chain_endio(struct bio *bio) {
    struct bio *parent = (struct bio *)bio->bi_private;
    if (parent && bio->bi_status != BLK_STS_OK && parent->bi_status == BLK_STS_OK) {
        parent->bi_status = bio->bi_status;
    }
    bio_put(bio);
}

void bio_chain(struct bio *bio, struct bio *parent) {
    if (!bio || !parent) return;
    bio->bi_private = parent;
    bio->bi_end_io = dde_bio_chain_endio;
}

int bdev_rw_virt(struct block_device *bdev, sector_t sector, void *data,
                 unsigned int len, blk_opf_t opf) {
    (void)bdev;
    if ((opf & REQ_OP_MASK) != REQ_OP_READ) return -EROFS;
    if (!data || len == 0) return 0;
    return dde_host_block_read((u64)sector << SECTOR_SHIFT, data, len);
}

void submit_bio(struct bio *bio) {
    if (!bio) return;
    u32 op = bio->bi_opf & REQ_OP_MASK;
    if (op != REQ_OP_READ) {
        bio->bi_status = BLK_STS_NOTSUPP;
        if (bio->bi_end_io) bio->bi_end_io(bio);
        return;
    }
    u64 off = (u64)bio->bi_iter.bi_sector << SECTOR_SHIFT;
    blk_status_t st = bio->bi_status;
    if (st == BLK_STS_OK) {
        u32 rem = bio->bi_iter.bi_size;
        unsigned int idx = bio->bi_iter.bi_idx;
        unsigned int bvec_done = bio->bi_iter.bi_bvec_done;
        while (rem > 0 && idx < bio->bi_vcnt) {
            struct bio_vec *bv = &bio->bi_io_vec[idx++];
            if (bvec_done >= bv->bv_len) {
                bvec_done -= bv->bv_len;
                continue;
            }
            unsigned int avail = bv->bv_len - bvec_done;
            unsigned int take = rem < avail ? rem : avail;
            u8 *dst = bv->bv_virt
                ? ((u8 *)bv->bv_virt + bv->bv_offset + bvec_done)
                : ((u8 *)page_address(bv->bv_page) + bv->bv_offset + bvec_done);
            bvec_done = 0;
            if (dde_host_block_read(off, dst, take) != 0) {
                st = BLK_STS_IOERR;
                break;
            }
            off += take;
            rem -= take;
        }
    }
    bio->bi_status = st;
    if (bio->bi_end_io) bio->bi_end_io(bio);
    flush_scheduled_work();
}

int submit_bio_wait(struct bio *bio) {
    if (!bio) return -EINVAL;
    bio->bi_end_io = NULL;
    submit_bio(bio);
    return blk_status_to_errno(bio->bi_status);
}

/* ---- Inode & Dentry management ---- */
void inode_init_once(struct inode *inode) {
    if (!inode) return;
    memset(inode, 0, sizeof(*inode));
    INIT_LIST_HEAD(&inode->i_sb_list);
    INIT_LIST_HEAD(&inode->i_io_list);
    INIT_HLIST_NODE(&inode->i_hash);
    init_rwsem(&inode->i_rwsem);
    spin_lock_init(&inode->i_lock);
    inode->i_mapping = &inode->i_data;
    inode->i_data.host = inode;
    INIT_LIST_HEAD(&inode->i_data.i_private_list);
    init_rwsem(&inode->i_data.invalidate_lock);
}

static struct inode *alloc_inode_for_sb(struct super_block *sb) {
    struct inode *inode = NULL;
    if (sb && sb->s_op && sb->s_op->alloc_inode) {
        inode = sb->s_op->alloc_inode(sb);
    } else {
        inode = (struct inode *)kzalloc(sizeof(*inode), GFP_KERNEL);
        if (inode) inode_init_once(inode);
    }
    if (!inode) return NULL;
    inode->i_sb = sb;
    inode->i_mapping = &inode->i_data;
    inode->i_data.host = inode;
    inode->i_blkbits = sb ? sb->s_blocksize_bits : 12;
    inode->i_nlink = 1;
    atomic_set(&inode->i_count, 1);
    INIT_LIST_HEAD(&inode->i_sb_list);
    if (sb) list_add(&inode->i_sb_list, &sb->s_inodes);
    return inode;
}

struct inode *new_inode(struct super_block *sb) {
    return alloc_inode_for_sb(sb);
}

struct inode *ilookup(struct super_block *sb, unsigned long ino) {
    if (!sb) return NULL;
    struct inode *pos;
    list_for_each_entry(pos, &sb->s_inodes, i_sb_list) {
        if (pos->i_ino == ino && !(pos->i_state & (I_FREEING | I_CLEAR))) {
            ihold(pos);
            return pos;
        }
    }
    return NULL;
}

struct inode *ilookup5(struct super_block *sb, unsigned long hashval,
                       int (*test)(struct inode *, void *), void *data) {
    (void)hashval;
    if (!sb || !test) return NULL;
    struct inode *pos;
    list_for_each_entry(pos, &sb->s_inodes, i_sb_list) {
        if (!(pos->i_state & (I_FREEING | I_CLEAR)) && test(pos, data)) {
            ihold(pos);
            return pos;
        }
    }
    return NULL;
}

struct inode *iget_locked(struct super_block *sb, unsigned long ino) {
    struct inode *existing = ilookup(sb, ino);
    if (existing) return existing;
    struct inode *inode = alloc_inode_for_sb(sb);
    if (!inode) return NULL;
    inode->i_ino = ino;
    inode->i_state = I_NEW;
    return inode;
}

struct inode *iget5_locked(struct super_block *sb, unsigned long hashval,
                           int (*test)(struct inode *, void *),
                           int (*set)(struct inode *, void *), void *data) {
    struct inode *existing = ilookup5(sb, hashval, test, data);
    if (existing) return existing;
    struct inode *inode = alloc_inode_for_sb(sb);
    if (!inode) return NULL;
    if (set && set(inode, data) != 0) {
        iput(inode);
        return NULL;
    }
    inode->i_state = I_NEW;
    return inode;
}

void unlock_new_inode(struct inode *inode) {
    if (inode) inode->i_state &= ~I_NEW;
}

void iget_failed(struct inode *inode) {
    if (!inode) return;
    make_bad_inode(inode);
    unlock_new_inode(inode);
    iput(inode);
}

void clear_inode(struct inode *inode) {
    if (inode) inode->i_state |= I_CLEAR;
}

static void folio_cache_invalidate(struct address_space *mapping);

void iput(struct inode *inode) {
    if (!inode) return;
    if (!atomic_dec_and_test(&inode->i_count)) return;
    inode->i_state |= I_FREEING;
    folio_cache_invalidate(&inode->i_data);
    if (inode->i_sb && !list_empty(&inode->i_sb_list)) {
        list_del_init(&inode->i_sb_list);
    }
    if (inode->i_sb && inode->i_sb->s_op) {
        const struct super_operations *ops = inode->i_sb->s_op;
        if (ops->evict_inode) ops->evict_inode(inode);
        if (ops->destroy_inode) ops->destroy_inode(inode);
        if (ops->free_inode) ops->free_inode(inode);
        if (ops->destroy_inode || ops->free_inode) return;
    }
    kfree(inode);
}

void init_special_inode(struct inode *inode, umode_t mode, dev_t rdev) {
    if (!inode) return;
    inode->i_mode = mode;
    inode->i_rdev = rdev;
}

void insert_inode_hash(struct inode *inode) { (void)inode; }
void remove_inode_hash(struct inode *inode) { (void)inode; }

static unsigned long g_next_iunique = 2;
unsigned int iunique(struct super_block *sb, ino_t max_reserved) {
    (void)sb;
    if (g_next_iunique <= max_reserved) g_next_iunique = max_reserved + 1;
    return (unsigned int)(g_next_iunique++);
}

int generic_permission(struct mnt_idmap *idmap, struct inode *inode, int mask) {
    (void)idmap; (void)inode; (void)mask;
    return 0;
}
int setattr_prepare(struct mnt_idmap *idmap, struct dentry *dentry, struct iattr *attr) {
    (void)idmap; (void)dentry; (void)attr;
    return -EROFS;
}
void setattr_copy(struct mnt_idmap *idmap, struct inode *inode, const struct iattr *attr) {
    (void)idmap; (void)inode; (void)attr;
}
void generic_fillattr(struct mnt_idmap *idmap, u32 request_mask, struct inode *inode, struct kstat *stat) {
    (void)idmap; (void)request_mask;
    if (!inode || !stat) return;
    memset(stat, 0, sizeof(*stat));
    stat->ino = inode->i_ino;
    stat->mode = inode->i_mode;
    stat->nlink = inode->i_nlink;
    stat->uid = inode->i_uid;
    stat->gid = inode->i_gid;
    stat->size = inode->i_size;
    stat->atime = inode->__i_atime;
    stat->mtime = inode->__i_mtime;
    stat->ctime = inode->__i_ctime;
    stat->blocks = inode->i_blocks;
    stat->blksize = 1u << inode->i_blkbits;
}
void truncate_inode_pages_final(struct address_space *mapping) { (void)mapping; }
void truncate_inode_pages(struct address_space *mapping, loff_t lstart) { (void)mapping; (void)lstart; }
void truncate_setsize(struct inode *inode, loff_t newsize) { if (inode) inode->i_size = newsize; }
void inode_nohighmem(struct inode *inode) { (void)inode; }

static struct dentry *alloc_dentry(struct super_block *sb, struct dentry *parent, const char *name, size_t len) {
    struct dentry *d = (struct dentry *)kzalloc(sizeof(*d), GFP_KERNEL);
    if (!d) return NULL;
    d->d_sb = sb;
    d->d_op = sb ? sb->s_d_op : NULL;
    d->d_parent = parent ? dget(parent) : d;
    atomic_set(&d->d_refcount, 1);
    INIT_LIST_HEAD(&d->d_subdirs);
    INIT_LIST_HEAD(&d->d_child);
    if (name && len > 0) {
        if (len < sizeof(d->d_iname)) {
            memcpy(d->d_iname, name, len);
            d->d_iname[len] = '\0';
            d->d_name.name = d->d_iname;
        } else {
            char *copy = (char *)kmalloc(len + 1, GFP_KERNEL);
            if (!copy) {
                if (parent) dput(parent);
                kfree(d);
                return NULL;
            }
            memcpy(copy, name, len);
            copy[len] = '\0';
            d->d_name.name = (const unsigned char *)copy;
        }
        d->d_name.len = (u32)len;
        d->d_name.hash = full_name_hash(parent, (const char *)d->d_name.name, (unsigned int)len);
    } else {
        d->d_iname[0] = '/';
        d->d_iname[1] = '\0';
        d->d_name.name = d->d_iname;
        d->d_name.len = 1;
    }
    return d;
}

struct dentry *d_make_root(struct inode *root_inode) {
    if (!root_inode) return NULL;
    struct dentry *d = alloc_dentry(root_inode->i_sb, NULL, "/", 1);
    if (!d) { iput(root_inode); return NULL; }
    d->d_inode = root_inode;
    return d;
}

void d_instantiate(struct dentry *dentry, struct inode *inode) {
    if (dentry) dentry->d_inode = inode;
}

void d_add(struct dentry *dentry, struct inode *inode) {
    d_instantiate(dentry, inode);
}

struct dentry *d_splice_alias(struct inode *inode, struct dentry *dentry) {
    if (IS_ERR(inode)) return ERR_CAST(inode);
    if (dentry) dentry->d_inode = inode;
    return NULL;
}

struct dentry *d_obtain_alias(struct inode *inode) {
    if (IS_ERR_OR_NULL(inode)) return ERR_CAST(inode);
    return d_make_root(inode);
}

struct dentry *dget(struct dentry *dentry) {
    if (dentry) atomic_inc(&dentry->d_refcount);
    return dentry;
}

void dput(struct dentry *dentry) {
    while (dentry) {
        if (!atomic_dec_and_test(&dentry->d_refcount)) return;
        struct dentry *parent = (dentry->d_parent && dentry->d_parent != dentry)
            ? dentry->d_parent : NULL;
        dentry->d_parent = NULL;
        if (dentry->d_op && dentry->d_op->d_release) dentry->d_op->d_release(dentry);
        if (dentry->d_inode) iput(dentry->d_inode);
        if (dentry->d_name.name && dentry->d_name.name != dentry->d_iname) {
            kfree((void *)dentry->d_name.name);
        }
        kfree(dentry);
        dentry = parent;
    }
}

void d_drop(struct dentry *dentry) { (void)dentry; }
void d_invalidate(struct dentry *dentry) { (void)dentry; }

/* ---- Page / Folio reading helpers (block_read_full_folio, mpage, iomap) ---- */
int block_read_full_folio(struct folio *folio, get_block_t *get_block) {
    if (!folio || !folio->page.mapping || !folio->page.mapping->host || !get_block) {
        if (folio) folio_end_read(folio, false);
        return -EINVAL;
    }
    struct inode *inode = folio->page.mapping->host;
    unsigned int bbits = inode->i_blkbits ? inode->i_blkbits : 12;
    unsigned int bsize = 1u << bbits;
    size_t fsize = folio_size(folio);
    u8 *base = (u8 *)folio_address(folio);
    sector_t iblock = ((sector_t)folio_index(folio) << PAGE_SHIFT) >> bbits;
    int err = 0;

    for (size_t off = 0; off < fsize; off += bsize, iblock++) {
        struct buffer_head bh;
        memset(&bh, 0, sizeof(bh));
        bh.b_size = bsize;
        bh.b_bdev = inode->i_sb ? inode->i_sb->s_bdev : NULL;
        int rc = get_block(inode, iblock, &bh, 0);
        if (rc != 0) {
            err = rc;
            break;
        }
        if (!buffer_mapped(&bh) || buffer_unwritten(&bh)) {
            memset(base + off, 0, bsize);
        } else {
            rc = dde_host_block_read((u64)bh.b_blocknr * (u64)bsize, base + off, bsize);
            if (rc != 0) {
                err = rc;
                break;
            }
        }
    }
    folio_end_read(folio, err == 0);
    return err;
}

int mpage_read_folio(struct folio *folio, get_block_t *get_block) {
    return block_read_full_folio(folio, get_block);
}

void mpage_readahead(struct readahead_control *rac, get_block_t *get_block) {
    (void)rac; (void)get_block;
}

int mpage_writepages(struct address_space *mapping, struct writeback_control *wbc, get_block_t *get_block) {
    (void)mapping; (void)wbc; (void)get_block; return -EROFS;
}
int block_write_begin(struct address_space *mapping, loff_t pos, unsigned len, struct folio **foliop, get_block_t *get_block) {
    (void)mapping; (void)pos; (void)len; (void)foliop; (void)get_block; return -EROFS;
}
int generic_write_end(const struct kiocb *iocb, struct address_space *mapping, loff_t pos, unsigned len, unsigned copied, struct folio *folio, void *fsdata) {
    (void)iocb; (void)mapping; (void)pos; (void)len; (void)copied; (void)folio; (void)fsdata; return -EROFS;
}
int block_write_end(loff_t pos, unsigned len, unsigned copied, struct folio *folio) {
    (void)pos; (void)len; (void)copied; (void)folio; return -EROFS;
}
sector_t generic_block_bmap(struct address_space *mapping, sector_t block, get_block_t *get_block) {
    if (!mapping || !mapping->host || !get_block) return 0;
    struct buffer_head bh;
    memset(&bh, 0, sizeof(bh));
    bh.b_size = 1u << mapping->host->i_blkbits;
    if (get_block(mapping->host, block, &bh, 0) != 0 || !buffer_mapped(&bh)) return 0;
    return bh.b_blocknr;
}

int iomap_read_folio(struct folio *folio, const struct iomap_ops *ops) {
    if (!folio || !folio->page.mapping || !folio->page.mapping->host || !ops || !ops->iomap_begin) {
        if (folio) folio_end_read(folio, false);
        return -EINVAL;
    }
    struct inode *inode = folio->page.mapping->host;
    loff_t pos = folio_pos(folio);
    size_t fsize = folio_size(folio);
    u8 *base = (u8 *)folio_address(folio);
    if (!base || pos < 0 || (u64)pos > (u64)MAX_LFS_FILESIZE - (u64)fsize) {
        folio_end_read(folio, false);
        return -EIO;
    }
    size_t done = 0;
    int err = 0;

    while (done < fsize) {
        struct iomap im, src;
        memset(&im, 0, sizeof(im));
        memset(&src, 0, sizeof(src));
        loff_t cur_pos = pos + (loff_t)done;
        int rc = ops->iomap_begin(inode, cur_pos, (loff_t)(fsize - done), 0, &im, &src);
        if (rc != 0) { err = rc; break; }
        if (im.offset < 0 || cur_pos < im.offset) {
            if (ops->iomap_end) (void)ops->iomap_end(inode, cur_pos, 0, 0, 0, &im);
            err = -EIO;
            break;
        }
        u64 rel = (u64)cur_pos - (u64)im.offset;
        if (rel >= im.length) {
            if (ops->iomap_end) (void)ops->iomap_end(inode, cur_pos, 0, 0, 0, &im);
            err = -EIO;
            break;
        }
        u64 avail = im.length - rel;
        size_t chunk = (avail < (u64)(fsize - done)) ? (size_t)avail : (fsize - done);
        if (chunk == 0) {
            if (ops->iomap_end) (void)ops->iomap_end(inode, cur_pos, 0, 0, 0, &im);
            err = -EIO;
            break;
        }
        if (im.type == IOMAP_MAPPED && im.addr != IOMAP_NULL_ADDR) {
            if (rel > (~0ULL - im.addr)) {
                err = -EIO;
            } else {
                u64 disk_off = im.addr + rel;
                rc = dde_host_block_read(disk_off, base + done, chunk);
                if (rc != 0) err = rc;
            }
        } else if (im.type == IOMAP_INLINE && im.inline_data) {
            memcpy(base + done, (const u8 *)im.inline_data + (size_t)rel, chunk);
        } else {
            memset(base + done, 0, chunk);
        }
        if (ops->iomap_end) {
            (void)ops->iomap_end(inode, cur_pos, (loff_t)chunk, err ? 0 : (ssize_t)chunk, 0, &im);
        }
        if (err != 0) break;
        done += chunk;
    }
    folio_end_read(folio, err == 0);
    return err;
}

void iomap_readahead(struct readahead_control *rac, const struct iomap_ops *ops) {
    (void)rac; (void)ops;
}

/* ---- Folio cache (avoids redundant compressed-block decompression) ---- */
#define DDE_FOLIO_CACHE_SIZE 64u

struct dde_folio_slot {
    struct folio *folio;
    struct address_space *mapping;
    pgoff_t index;
    u64 lru_tick;
};

static struct dde_folio_slot g_folio_cache[DDE_FOLIO_CACHE_SIZE];
static u64 g_folio_tick = 1;

static void folio_cache_evict_slot(struct dde_folio_slot *slot, bool invalidate) {
    struct folio *f = slot->folio;
    struct address_space *mapping = slot->mapping;
    memset(slot, 0, sizeof(*slot));
    if (!f) return;
    if (mapping && mapping->a_ops) {
        bool was_locked = folio_test_locked(f);
        if (!was_locked) folio_lock(f);
        if (invalidate && mapping->a_ops->invalidate_folio) {
            mapping->a_ops->invalidate_folio(f, 0, folio_size(f));
        } else if (mapping->a_ops->release_folio) {
            (void)mapping->a_ops->release_folio(f, 0);
        } else if (mapping->a_ops->invalidate_folio) {
            mapping->a_ops->invalidate_folio(f, 0, folio_size(f));
        }
        if (!was_locked) folio_unlock(f);
    }
    folio_put(f);
}

static void folio_cache_clear(void) {
    for (size_t i = 0; i < DDE_FOLIO_CACHE_SIZE; i++) {
        if (g_folio_cache[i].folio) {
            folio_cache_evict_slot(&g_folio_cache[i], true);
        }
    }
}

static void folio_cache_invalidate(struct address_space *mapping) {
    if (!mapping) return;
    for (size_t i = 0; i < DDE_FOLIO_CACHE_SIZE; i++) {
        if (g_folio_cache[i].folio && g_folio_cache[i].mapping == mapping) {
            folio_cache_evict_slot(&g_folio_cache[i], true);
        }
    }
}

static void folio_cache_remove(struct folio *f) {
    if (!f) return;
    for (size_t i = 0; i < DDE_FOLIO_CACHE_SIZE; i++) {
        if (g_folio_cache[i].folio == f) {
            folio_cache_evict_slot(&g_folio_cache[i], true);
        }
    }
}

static struct folio *folio_cache_lookup(struct address_space *mapping, pgoff_t index) {
    if (!mapping) return NULL;
    for (size_t i = 0; i < DDE_FOLIO_CACHE_SIZE; i++) {
        if (g_folio_cache[i].folio &&
            g_folio_cache[i].mapping == mapping &&
            g_folio_cache[i].index == index) {
            g_folio_cache[i].lru_tick = ++g_folio_tick;
            folio_get(g_folio_cache[i].folio);
            return g_folio_cache[i].folio;
        }
    }
    return NULL;
}

int filemap_add_folio(struct address_space *mapping, struct folio *folio, pgoff_t index, gfp_t gfp) {
    (void)gfp;
    if (!mapping || !folio) return -EINVAL;
    size_t first_empty = DDE_FOLIO_CACHE_SIZE;
    size_t victim = DDE_FOLIO_CACHE_SIZE;
    u64 oldest = ~0ULL;
    for (size_t i = 0; i < DDE_FOLIO_CACHE_SIZE; i++) {
        if (g_folio_cache[i].folio) {
            if (g_folio_cache[i].mapping == mapping &&
                g_folio_cache[i].index == index) {
                return -EEXIST;
            }
            if (!folio_test_locked(g_folio_cache[i].folio) &&
                g_folio_cache[i].lru_tick < oldest) {
                oldest = g_folio_cache[i].lru_tick;
                victim = i;
            }
        } else if (first_empty == DDE_FOLIO_CACHE_SIZE) {
            first_empty = i;
        }
    }
    if (first_empty < DDE_FOLIO_CACHE_SIZE) {
        victim = first_empty;
    } else if (victim == DDE_FOLIO_CACHE_SIZE) {
        for (size_t i = 0; i < DDE_FOLIO_CACHE_SIZE; i++) {
            if (g_folio_cache[i].lru_tick < oldest) {
                oldest = g_folio_cache[i].lru_tick;
                victim = i;
            }
        }
    }
    folio->mapping = mapping;
    folio->index = index;
    if (victim < DDE_FOLIO_CACHE_SIZE) {
        if (g_folio_cache[victim].folio) {
            folio_cache_evict_slot(&g_folio_cache[victim], false);
        }
        folio_get(folio);
        g_folio_cache[victim].folio = folio;
        g_folio_cache[victim].mapping = mapping;
        g_folio_cache[victim].index = index;
        g_folio_cache[victim].lru_tick = ++g_folio_tick;
    }
    return 0;
}

struct folio *__filemap_get_folio(struct address_space *mapping, pgoff_t index, unsigned int fgp_flags, gfp_t gfp) {
    struct folio *f = folio_cache_lookup(mapping, index);
    if (f) {
        if (fgp_flags & FGP_LOCK) folio_lock(f);
        return f;
    }
    if (!(fgp_flags & FGP_CREAT)) return ERR_PTR(-ENOENT);
    f = folio_alloc(gfp | __GFP_ZERO, 0);
    if (!f) return ERR_PTR(-ENOMEM);
    if (fgp_flags & FGP_LOCK) folio_lock(f);
    (void)filemap_add_folio(mapping, f, index, gfp);
    return f;
}

struct page *find_get_page(struct address_space *mapping, pgoff_t index) {
    struct folio *f = folio_cache_lookup(mapping, index);
    return f ? &f->page : NULL;
}

struct folio *read_mapping_folio(struct address_space *mapping, pgoff_t index, struct file *file) {
    if (!mapping || !mapping->a_ops || !mapping->a_ops->read_folio) return ERR_PTR(-EINVAL);
    struct folio *cached = folio_cache_lookup(mapping, index);
    if (cached && folio_test_uptodate(cached)) return cached;
    if (cached) folio_put(cached);

    struct folio *f = folio_alloc(GFP_KERNEL | __GFP_ZERO, 0);
    if (!f) return ERR_PTR(-ENOMEM);
    f->page.mapping = mapping;
    f->page.index = index;
    folio_lock(f);
    (void)filemap_add_folio(mapping, f, index, GFP_KERNEL);
    int rc = mapping->a_ops->read_folio(file, f);
    if (rc != 0 || !folio_test_uptodate(f)) {
        folio_cache_remove(f);
        folio_put(f);
        return ERR_PTR(rc ? rc : -EIO);
    }
    return f;
}

struct page *read_mapping_page(struct address_space *mapping, pgoff_t index, struct file *file) {
    struct folio *f = read_mapping_folio(mapping, index, file);
    if (IS_ERR(f)) return ERR_CAST(f);
    return &f->page;
}

ssize_t filemap_read(struct kiocb *iocb, struct iov_iter *iter, ssize_t already_read) {
    if (!iocb || !iocb->ki_filp || !iter) return -EINVAL;
    struct file *file = iocb->ki_filp;
    struct inode *inode = file_inode(file);
    if (!inode || !inode->i_mapping) return -EINVAL;
    loff_t isize = i_size_read(inode);
    if (iocb->ki_pos >= isize || iter->count == 0) return already_read;

    ssize_t total = already_read;
    while (iter->count > 0 && iocb->ki_pos < isize) {
        pgoff_t idx = (pgoff_t)(iocb->ki_pos >> PAGE_SHIFT);
        size_t pg_off = (size_t)(iocb->ki_pos & (PAGE_SIZE - 1));
        loff_t rem_file = isize - iocb->ki_pos;
        size_t take = PAGE_SIZE - pg_off;
        if ((loff_t)take > rem_file) take = (size_t)rem_file;
        if (take > iter->count) take = iter->count;

        struct folio *f = read_mapping_folio(inode->i_mapping, idx, file);
        if (IS_ERR(f)) return total > 0 ? total : PTR_ERR(f);
        size_t copied = copy_folio_to_iter(f, pg_off, take, iter);
        folio_put(f);
        iocb->ki_pos += (loff_t)copied;
        total += (ssize_t)copied;
        if (copied == 0) break;
    }
    return total;
}

ssize_t generic_file_read_iter(struct kiocb *iocb, struct iov_iter *iter) {
    return filemap_read(iocb, iter, 0);
}
ssize_t generic_file_write_iter(struct kiocb *iocb, struct iov_iter *iter) {
    (void)iocb; (void)iter; return -EROFS;
}
loff_t generic_file_llseek(struct file *file, loff_t offset, int whence) {
    if (!file) return -EINVAL;
    loff_t pos = file->f_pos;
    if (whence == SEEK_SET) pos = offset;
    else if (whence == SEEK_CUR) pos += offset;
    else if (whence == SEEK_END) pos = i_size_read(file_inode(file)) + offset;
    else return -EINVAL;
    if (pos < 0) return -EINVAL;
    file->f_pos = pos;
    return pos;
}
loff_t noop_llseek(struct file *file, loff_t offset, int whence) { (void)offset; (void)whence; return file ? file->f_pos : 0; }
int generic_file_open(struct inode *inode, struct file *filp) { (void)inode; (void)filp; return 0; }
int generic_file_fsync(struct file *file, loff_t start, loff_t end, int datasync) {
    (void)file; (void)start; (void)end; (void)datasync; return 0;
}
ssize_t generic_read_dir(struct file *filp, char *buf, size_t siz, loff_t *ppos) {
    (void)filp; (void)buf; (void)siz; (void)ppos; return -EISDIR;
}
int file_ra_state_init(struct file_ra_state *ra, struct address_space *mapping) {
    (void)mapping;
    if (ra) memset(ra, 0, sizeof(*ra));
    return 0;
}
void page_cache_sync_readahead(struct address_space *mapping, struct file_ra_state *ra,
                               struct file *file, pgoff_t index, unsigned long req_count) {
    (void)mapping; (void)ra; (void)file; (void)index; (void)req_count;
}

static void put_folio_delayed(void *arg) {
    folio_put((struct folio *)arg);
}

const char *page_get_link(struct dentry *dentry, struct inode *inode, struct delayed_call *callback) {
    (void)dentry;
    if (!inode || !inode->i_mapping) return ERR_PTR(-EINVAL);
    loff_t isize = i_size_read(inode);
    if (isize < 0 || (u64)isize >= PAGE_SIZE) return ERR_PTR(-ENAMETOOLONG);
    struct folio *f = read_mapping_folio(inode->i_mapping, 0, NULL);
    if (IS_ERR(f)) return ERR_CAST(f);
    char *addr = (char *)folio_address(f);
    if (!addr) {
        folio_put(f);
        return ERR_PTR(-EIO);
    }
    addr[isize] = '\0';
    set_delayed_call(callback, put_folio_delayed, f);
    return addr;
}

const char *simple_get_link(struct dentry *dentry, struct inode *inode, struct delayed_call *callback) {
    (void)dentry; (void)callback;
    if (!inode) return ERR_PTR(-EINVAL);
    return inode->i_link ? inode->i_link : ERR_PTR(-EIO);
}

int page_readlink(struct dentry *dentry, char *buffer, int buflen) {
    if (!buffer || buflen < 0) return -EINVAL;
    struct delayed_call done = { NULL, NULL };
    struct inode *inode = d_inode(dentry);
    if (!inode || !inode->i_op || !inode->i_op->get_link) return -EINVAL;
    const char *link = inode->i_op->get_link(dentry, inode, &done);
    if (IS_ERR_OR_NULL(link)) {
        if (!IS_ERR(link)) do_delayed_call(&done);
        return IS_ERR(link) ? (int)PTR_ERR(link) : -EIO;
    }
    size_t len = strlen(link);
    if ((size_t)buflen < len) len = (size_t)buflen;
    memcpy(buffer, link, len);
    do_delayed_call(&done);
    return (int)len;
}

const struct inode_operations page_symlink_inode_operations = {
    .get_link = page_get_link,
};
const struct inode_operations simple_symlink_inode_operations = {
    .get_link = simple_get_link,
};

/* ---- NLS (UTF-8 / ASCII / UTF-16) ---- */
static unsigned char g_ascii_lower[256];
static unsigned char g_ascii_upper[256];
static bool g_nls_inited = false;

static void init_nls_tables(void) {
    if (g_nls_inited) return;
    for (int i = 0; i < 256; i++) {
        g_ascii_lower[i] = (i >= 'A' && i <= 'Z') ? (unsigned char)(i - 'A' + 'a') : (unsigned char)i;
        g_ascii_upper[i] = (i >= 'a' && i <= 'z') ? (unsigned char)(i - 'a' + 'A') : (unsigned char)i;
    }
    g_nls_inited = true;
}

static int utf8_uni2char(wchar_t uni, unsigned char *out, int boundlen) {
    if (boundlen <= 0) return -ENAMETOOLONG;
    if (uni < 0x80) { out[0] = (unsigned char)uni; return 1; }
    if (uni < 0x800) {
        if (boundlen < 2) return -ENAMETOOLONG;
        out[0] = (unsigned char)(0xC0 | (uni >> 6));
        out[1] = (unsigned char)(0x80 | (uni & 0x3F));
        return 2;
    }
    if (boundlen < 3) return -ENAMETOOLONG;
    out[0] = (unsigned char)(0xE0 | (uni >> 12));
    out[1] = (unsigned char)(0x80 | ((uni >> 6) & 0x3F));
    out[2] = (unsigned char)(0x80 | (uni & 0x3F));
    return 3;
}

static int utf8_char2uni(const unsigned char *raw, int boundlen, wchar_t *uni) {
    if (boundlen <= 0) return -EINVAL;
    if (raw[0] < 0x80) { *uni = raw[0]; return 1; }
    if ((raw[0] & 0xE0) == 0xC0 && boundlen >= 2) {
        *uni = (wchar_t)(((raw[0] & 0x1F) << 6) | (raw[1] & 0x3F));
        return 2;
    }
    if ((raw[0] & 0xF0) == 0xE0 && boundlen >= 3) {
        *uni = (wchar_t)(((raw[0] & 0x0F) << 12) | ((raw[1] & 0x3F) << 6) | (raw[2] & 0x3F));
        return 3;
    }
    *uni = raw[0];
    return 1;
}

static struct nls_table g_utf8_nls = {
    .charset = "utf8",
    .uni2char = utf8_uni2char,
    .char2uni = utf8_char2uni,
    .charset2lower = g_ascii_lower,
    .charset2upper = g_ascii_upper,
};

struct nls_table *load_nls(const char *charset) {
    (void)charset;
    init_nls_tables();
    return &g_utf8_nls;
}
struct nls_table *load_nls_default(void) { return load_nls("utf8"); }
void unload_nls(struct nls_table *nls) { (void)nls; }

int utf8_to_utf32(const u8 *s, int inlen, unicode_t *pu) {
    if (!s || inlen <= 0) return -1;
    if (s[0] < 0x80) { *pu = s[0]; return 1; }
    if ((s[0] & 0xE0) == 0xC0 && inlen >= 2 && (s[1] & 0xC0) == 0x80) {
        *pu = ((unicode_t)(s[0] & 0x1F) << 6) | (s[1] & 0x3F);
        return 2;
    }
    if ((s[0] & 0xF0) == 0xE0 && inlen >= 3 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        *pu = ((unicode_t)(s[0] & 0x0F) << 12) | ((unicode_t)(s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        return 3;
    }
    if ((s[0] & 0xF8) == 0xF0 && inlen >= 4 && (s[1] & 0xC0) == 0x80 &&
        (s[2] & 0xC0) == 0x80 && (s[3] & 0xC0) == 0x80) {
        *pu = ((unicode_t)(s[0] & 0x07) << 18) | ((unicode_t)(s[1] & 0x3F) << 12) |
              ((unicode_t)(s[2] & 0x3F) << 6) | (s[3] & 0x3F);
        return 4;
    }
    return -1;
}

int utf32_to_utf8(unicode_t u, u8 *s, int maxout) {
    if (u < 0x80) { if (maxout < 1) return -1; s[0] = (u8)u; return 1; }
    if (u < 0x800) { if (maxout < 2) return -1; s[0] = (u8)(0xC0 | (u >> 6)); s[1] = (u8)(0x80 | (u & 0x3F)); return 2; }
    if (u < 0x10000) { if (maxout < 3) return -1; s[0] = (u8)(0xE0 | (u >> 12)); s[1] = (u8)(0x80 | ((u >> 6) & 0x3F)); s[2] = (u8)(0x80 | (u & 0x3F)); return 3; }
    if (u <= 0x10FFFF) { if (maxout < 4) return -1; s[0] = (u8)(0xF0 | (u >> 18)); s[1] = (u8)(0x80 | ((u >> 12) & 0x3F)); s[2] = (u8)(0x80 | ((u >> 6) & 0x3F)); s[3] = (u8)(0x80 | (u & 0x3F)); return 4; }
    return -1;
}

static inline wchar_t put_utf16(u16 v, enum utf16_endian e) {
    return (e == UTF16_BIG_ENDIAN) ? (wchar_t)((v >> 8) | (v << 8)) : (wchar_t)v;
}
static inline u16 get_utf16(wchar_t v, enum utf16_endian e) {
    return (e == UTF16_BIG_ENDIAN) ? (u16)(((u16)v >> 8) | ((u16)v << 8)) : (u16)v;
}

int utf8s_to_utf16s(const u8 *s, int inlen, enum utf16_endian endian, wchar_t *pwcs, int maxout) {
    int out = 0, i = 0;
    while (i < inlen && out < maxout) {
        unicode_t u = 0;
        int n = utf8_to_utf32(s + i, inlen - i, &u);
        if (n < 0) { u = s[i]; n = 1; }
        i += n;
        if (u > 0xFFFFu) {
            if (out + 2 > maxout) break;
            u -= 0x10000u;
            pwcs[out++] = put_utf16((u16)(0xD800u + (u >> 10)), endian);
            pwcs[out++] = put_utf16((u16)(0xDC00u + (u & 0x3FFu)), endian);
        } else {
            pwcs[out++] = put_utf16((u16)u, endian);
        }
    }
    return out;
}

int utf16s_to_utf8s(const wchar_t *pwcs, int inlen, enum utf16_endian endian, u8 *s, int maxout) {
    int out = 0, i = 0;
    while (i < inlen && out < maxout) {
        u16 w = get_utf16(pwcs[i++], endian);
        unicode_t u = w;
        if (w >= 0xD800u && w <= 0xDBFFu && i < inlen) {
            u16 w2 = get_utf16(pwcs[i], endian);
            if (w2 >= 0xDC00u && w2 <= 0xDFFFu) {
                i++;
                u = 0x10000u + (((unicode_t)(w - 0xD800u) << 10) | (w2 - 0xDC00u));
            }
        }
        int n = utf32_to_utf8(u, s + out, maxout - out);
        if (n < 0) break;
        out += n;
    }
    return out;
}

/* ---- Superblock registration & mount ---- */
int register_filesystem(struct file_system_type *fs) {
    if (!fs) return -EINVAL;
    g_fs_type = fs;
    return 0;
}

int unregister_filesystem(struct file_system_type *fs) {
    if (g_fs_type == fs) g_fs_type = NULL;
    return 0;
}

int sb_set_blocksize(struct super_block *sb, int size) {
    if (!sb || size < 512 || size > (int)PAGE_SIZE || (size & (size - 1)) != 0) return 0;
    unsigned char bits = 0;
    int s = size;
    while (s > 1) { s >>= 1; bits++; }
    sb->s_blocksize = (unsigned long)size;
    sb->s_blocksize_bits = bits;
    if (sb->s_bdev) sb->s_bdev->bd_block_size = (u32)size;
    return size;
}

int sb_min_blocksize(struct super_block *sb, int size) {
    if (!sb) return 0;
    int minsize = (int)bdev_logical_block_size(sb->s_bdev);
    if (size < minsize) size = minsize;
    if (size > (int)PAGE_SIZE) return 0;
    return sb_set_blocksize(sb, size);
}

int get_tree_bdev_flags(struct fs_context *fc,
                        int (*fill_super)(struct super_block *, struct fs_context *),
                        unsigned int flags) {
    (void)flags;
    if (!fc || !fill_super) return -EINVAL;
    struct super_block *sb = (struct super_block *)kzalloc(sizeof(*sb), GFP_KERNEL);
    if (!sb) return -ENOMEM;

    uint64_t byte_size = 0;
    uint32_t blk_size = 512;
    int32_t brc = dde_host_block_info(&byte_size, &blk_size);
    if (brc != 0 || byte_size == 0) {
        kfree(sb);
        return brc ? brc : -ENODEV;
    }

    memset(&g_bdev, 0, sizeof(g_bdev));
    memset(&g_gendisk, 0, sizeof(g_gendisk));
    memset(&g_bdev_file, 0, sizeof(g_bdev_file));
    inode_init_once(&g_bdev_inode);
    memcpy(g_gendisk.disk_name, "uefi0", 6);
    g_bdev.bd_dev = 1;
    g_bdev.bd_disk = &g_gendisk;
    g_bdev.bd_inode = &g_bdev_inode;
    g_bdev.bd_mapping = &g_bdev_inode.i_data;
    g_bdev.bd_nr_sectors = byte_size >> SECTOR_SHIFT;
    g_bdev.bd_logical_block_size = blk_size ? blk_size : 512u;
    g_bdev.bd_block_size = g_bdev.bd_logical_block_size;
    g_bdev.bd_read_only = true;
    g_bdev.bd_super = sb;
    g_bdev_inode.i_size = (loff_t)byte_size;
    g_bdev_file.f_inode = &g_bdev_inode;
    g_bdev_file.private_data = &g_bdev;

    sb->s_dev = g_bdev.bd_dev;
    sb->s_bdev = &g_bdev;
    sb->s_bdev_file = &g_bdev_file;
    sb->s_bdi = &g_bdi;
    sb->s_fs_info = fc->s_fs_info;
    fc->s_fs_info = NULL;
    sb->s_type = fc->fs_type;
    sb->s_flags = fc->sb_flags | SB_RDONLY;
    sb->s_user_ns = &init_user_ns;
    sb->s_maxbytes = MAX_LFS_FILESIZE;
    sb->s_time_gran = 1;
    INIT_LIST_HEAD(&sb->s_inodes);
    init_rwsem(&sb->s_umount);
    memcpy(sb->s_id, "uefi0", 6);
    sb_min_blocksize(sb, (int)g_bdev.bd_logical_block_size);

    int rc = fill_super(sb, fc);
    if (rc != 0) {
        if (sb->s_root) { dput(sb->s_root); sb->s_root = NULL; }
        bh_cache_clear();
        kfree(sb);
        return rc;
    }
    fc->root = dget(sb->s_root);
    g_sb = sb;
    return 0;
}

int get_tree_bdev(struct fs_context *fc,
                  int (*fill_super)(struct super_block *, struct fs_context *)) {
    return get_tree_bdev_flags(fc, fill_super, 0);
}

void kill_block_super(struct super_block *sb) {
    if (!sb) return;
    if (sb->s_root) {
        dput(sb->s_root);
        sb->s_root = NULL;
    }
    folio_cache_clear();
    if (sb->s_op && sb->s_op->put_super) {
        sb->s_op->put_super(sb);
    }
    bh_cache_clear();
}

/* ---- Path resolution (with symlink following) ---- */
static uint32_t mode_to_dde_type(umode_t mode) {
    if (S_ISREG(mode)) return DDE_FS_TYPE_REG;
    if (S_ISDIR(mode)) return DDE_FS_TYPE_DIR;
    if (S_ISLNK(mode)) return DDE_FS_TYPE_LNK;
    return DDE_FS_TYPE_UNKNOWN;
}

static uint32_t dt_to_dde_type(unsigned dt) {
    if (dt == DT_REG) return DDE_FS_TYPE_REG;
    if (dt == DT_DIR) return DDE_FS_TYPE_DIR;
    if (dt == DT_LNK) return DDE_FS_TYPE_LNK;
    return DDE_FS_TYPE_UNKNOWN;
}

static struct dentry *g_mount_root = NULL;

struct dentry *dde_vfs_lookup_rel(struct dentry *base, const char *path) {
    if (!base || !d_inode(base) || !path) return ERR_PTR(-EINVAL);
    struct super_block *sb = base->d_sb ? base->d_sb : d_inode(base)->i_sb;
    struct dentry *cur = dget(base);
    const char *p = path;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *seg = p;
        while (*p && *p != '/') p++;
        size_t slen = (size_t)(p - seg);
        bool must_be_dir = (*p == '/');
        if (slen == 1 && seg[0] == '.') {
            if (!d_inode(cur) || !S_ISDIR(d_inode(cur)->i_mode)) {
                dput(cur);
                return ERR_PTR(-ENOTDIR);
            }
            continue;
        }
        if (slen == 2 && seg[0] == '.' && seg[1] == '.') {
            if (!d_inode(cur) || !S_ISDIR(d_inode(cur)->i_mode)) {
                dput(cur);
                return ERR_PTR(-ENOTDIR);
            }
            if (cur != base && cur->d_parent) {
                struct dentry *par = dget(cur->d_parent);
                dput(cur);
                cur = par;
            }
            continue;
        }
        struct inode *dir = d_inode(cur);
        if (!dir || !S_ISDIR(dir->i_mode) || !dir->i_op || !dir->i_op->lookup) {
            dput(cur);
            return ERR_PTR(-ENOTDIR);
        }
        struct dentry *child = alloc_dentry(sb, cur, seg, slen);
        if (!child) { dput(cur); return ERR_PTR(-ENOMEM); }
        struct dentry *res = dir->i_op->lookup(dir, child, 0);
        if (IS_ERR(res)) {
            dput(child);
            dput(cur);
            return res;
        }
        if (res) {
            dput(child);
            child = res;
        }
        if (!d_inode(child)) {
            dput(child);
            dput(cur);
            return ERR_PTR(-ENOENT);
        }
        dput(cur);
        cur = child;
        if (must_be_dir && (!d_inode(cur) || !S_ISDIR(d_inode(cur)->i_mode))) {
            dput(cur);
            return ERR_PTR(-ENOTDIR);
        }
    }
    return cur;
}

#define DDE_VFS_MAX_SYMLINKS 40

static struct dentry *resolve_path_from(struct dentry *base, const char *path,
                                        bool follow_last, int *total_links, int nest_depth) {
    struct dentry *root = g_mount_root ? g_mount_root : (g_sb ? g_sb->s_root : NULL);
    if (!g_sb || !root || !base || !path) return ERR_PTR(-EINVAL);
    if (nest_depth > DDE_VFS_MAX_SYMLINKS) return ERR_PTR(-ELOOP);
    if (path[0] == '\0') return ERR_PTR(-ENOENT);

    struct dentry *cur = (path[0] == '/') ? dget(root) : dget(base);
    const char *p = path;

    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *seg = p;
        while (*p && *p != '/') p++;
        size_t slen = (size_t)(p - seg);
        bool must_be_dir = (*p == '/');
        bool is_last = true;
        for (const char *q = p; *q; q++) {
            if (*q != '/') { is_last = false; break; }
        }

        if (slen == 1 && seg[0] == '.') {
            if (!d_inode(cur) || !S_ISDIR(d_inode(cur)->i_mode)) {
                dput(cur);
                return ERR_PTR(-ENOTDIR);
            }
            continue;
        }
        if (slen == 2 && seg[0] == '.' && seg[1] == '.') {
            if (!d_inode(cur) || !S_ISDIR(d_inode(cur)->i_mode)) {
                dput(cur);
                return ERR_PTR(-ENOTDIR);
            }
            if (cur != root && cur->d_parent) {
                struct dentry *par = dget(cur->d_parent);
                dput(cur);
                cur = par;
            }
            continue;
        }

        struct inode *dir = d_inode(cur);
        if (!dir || !S_ISDIR(dir->i_mode) || !dir->i_op || !dir->i_op->lookup) {
            dput(cur);
            return ERR_PTR(-ENOTDIR);
        }

        struct dentry *child = alloc_dentry(g_sb, cur, seg, slen);
        if (!child) { dput(cur); return ERR_PTR(-ENOMEM); }
        struct dentry *res = dir->i_op->lookup(dir, child, 0);
        if (IS_ERR(res)) {
            dput(child);
            dput(cur);
            return res;
        }
        if (res) {
            dput(child);
            child = res;
        }
        if (!d_inode(child)) {
            dput(child);
            dput(cur);
            return ERR_PTR(-ENOENT);
        }

        if (S_ISLNK(d_inode(child)->i_mode) && (!is_last || follow_last || must_be_dir)) {
            if (++(*total_links) > DDE_VFS_MAX_SYMLINKS) {
                dput(child);
                dput(cur);
                return ERR_PTR(-ELOOP);
            }
            struct inode *li = d_inode(child);
            struct delayed_call done = { NULL, NULL };
            const char *target = (li->i_op && li->i_op->get_link)
                ? li->i_op->get_link(child, li, &done)
                : ERR_PTR(-EOPNOTSUPP);
            if (IS_ERR_OR_NULL(target)) {
                int err = IS_ERR(target) ? (int)PTR_ERR(target) : -EIO;
                if (!IS_ERR(target)) do_delayed_call(&done);
                dput(child);
                dput(cur);
                return ERR_PTR(err);
            }
            size_t tlen = strlen(target);
            if (tlen >= PATH_MAX) {
                do_delayed_call(&done);
                dput(child);
                dput(cur);
                return ERR_PTR(-ENAMETOOLONG);
            }
            char *target_copy = (char *)kmalloc(tlen + 1, GFP_KERNEL);
            if (!target_copy) {
                do_delayed_call(&done);
                dput(child);
                dput(cur);
                return ERR_PTR(-ENOMEM);
            }
            memcpy(target_copy, target, tlen + 1);
            do_delayed_call(&done);
            dput(child);

            struct dentry *next_base = (target_copy[0] == '/') ? root : cur;
            struct dentry *resolved = resolve_path_from(next_base, target_copy, true,
                                                        total_links, nest_depth + 1);
            kfree(target_copy);
            dput(cur);
            if (IS_ERR(resolved)) return resolved;
            cur = resolved;
            if (must_be_dir && (!d_inode(cur) || !S_ISDIR(d_inode(cur)->i_mode))) {
                dput(cur);
                return ERR_PTR(-ENOTDIR);
            }
            continue;
        }

        dput(cur);
        cur = child;
        if (must_be_dir && (!d_inode(cur) || !S_ISDIR(d_inode(cur)->i_mode))) {
            dput(cur);
            return ERR_PTR(-ENOTDIR);
        }
    }
    return cur;
}

static struct dentry *resolve_path_depth(const char *path, bool follow_last, int depth) {
    struct dentry *root = g_mount_root ? g_mount_root : (g_sb ? g_sb->s_root : NULL);
    int total_links = depth;
    return resolve_path_from(root, path, follow_last, &total_links, depth);
}

/* ---- DDE VFS ABI implementation ---- */
bool dde_is_fs_module(void) { return true; }

const char *dde_vfs_fs_name(void) {
    return (g_fs_type && g_fs_type->name) ? g_fs_type->name : "linux";
}

int32_t dde_vfs_mount(uint32_t flags) {
    if (!g_fs_type) return -ENODEV;
    if (g_sb) dde_vfs_unmount();

    folio_cache_clear();
    bh_cache_clear();
    struct fs_context fc;
    memset(&fc, 0, sizeof(fc));
    fc.fs_type = g_fs_type;
    fc.user_ns = &init_user_ns;
    fc.sb_flags = SB_RDONLY | ((flags & DDE_FS_MOUNT_RDONLY) ? SB_RDONLY : 0);
    fc.source = "/dev/uefi0";
    fc.purpose = FS_CONTEXT_FOR_MOUNT;

    int rc = -EOPNOTSUPP;
    struct dentry *mounted_root = NULL;
    if (g_fs_type->init_fs_context) {
        rc = g_fs_type->init_fs_context(&fc);
        if (rc == 0 && fc.ops && fc.ops->get_tree) {
            rc = fc.ops->get_tree(&fc);
        }
        if (rc == 0 && fc.root) {
            mounted_root = fc.root;
            if (!g_sb && fc.root->d_sb) {
                g_sb = fc.root->d_sb;
                if (!g_sb->s_root) g_sb->s_root = dget(fc.root);
            }
        }
        if (fc.ops && fc.ops->free) fc.ops->free(&fc);
    } else if (g_fs_type->mount) {
        struct dentry *root = g_fs_type->mount(g_fs_type, (int)fc.sb_flags, fc.source, NULL);
        if (IS_ERR(root)) rc = (int)PTR_ERR(root);
        else {
            rc = 0;
            mounted_root = root;
            if (!g_sb && root && root->d_sb) {
                g_sb = root->d_sb;
                if (!g_sb->s_root) g_sb->s_root = dget(root);
            }
        }
    }

    if (rc != 0 || !g_sb || (!mounted_root && !g_sb->s_root)) {
        if (mounted_root) dput(mounted_root);
        if (g_sb) dde_vfs_unmount();
        return rc != 0 ? rc : -EIO;
    }
    g_mount_root = mounted_root ? mounted_root : dget(g_sb->s_root);
    printk("dde_vfs: mounted %s (block_size=%lu)\n", dde_vfs_fs_name(), g_sb->s_blocksize);
    return 0;
}

void dde_vfs_unmount(void) {
    if (g_mount_root) {
        dput(g_mount_root);
        g_mount_root = NULL;
    }
    if (!g_sb) return;
    struct super_block *sb = g_sb;
    g_sb = NULL;
    if (g_fs_type && g_fs_type->kill_sb) {
        g_fs_type->kill_sb(sb);
    } else {
        kill_block_super(sb);
    }
    bh_cache_clear();
    kfree(sb);
}

int32_t dde_vfs_stat(const char *path, struct dde_fs_stat *out_stat) {
    if (!g_sb || !path || !out_stat) return -EINVAL;
    struct dentry *d = resolve_path_depth(path, true, 0);
    if (IS_ERR(d)) return (int32_t)PTR_ERR(d);
    struct inode *i = d_inode(d);
    memset(out_stat, 0, sizeof(*out_stat));
    out_stat->ino = i->i_ino;
    out_stat->size = (uint64_t)(i->i_size > 0 ? i->i_size : 0);
    out_stat->mtime_sec = (uint64_t)(i->__i_mtime.tv_sec > 0 ? i->__i_mtime.tv_sec : 0);
    out_stat->mode = i->i_mode;
    out_stat->type = mode_to_dde_type(i->i_mode);
    dput(d);
    return 0;
}

struct readdir_state {
    struct dir_context ctx;
    struct dentry *dir_dentry;
    struct dde_fs_dirent *out;
    size_t max_entries;
    size_t skip;
    size_t seen;
    size_t written;
    int err;
};

static bool dde_filldir(struct dir_context *ctx, const char *name, int namelen,
                        loff_t pos, u64 ino, unsigned d_type) {
    (void)pos;
    struct readdir_state *st = container_of(ctx, struct readdir_state, ctx);
    if (namelen <= 0) return true;
    if ((namelen == 1 && name[0] == '.') || (namelen == 2 && name[0] == '.' && name[1] == '.')) {
        return true;
    }
    if (st->seen < st->skip) {
        st->seen++;
        return true;
    }
    if (st->written >= st->max_entries) {
        return false;
    }
    struct dde_fs_dirent *ent = &st->out[st->written];
    if ((size_t)namelen >= sizeof(ent->name)) {
        st->err = -ENAMETOOLONG;
        return false;
    }
    memset(ent, 0, sizeof(*ent));
    ent->ino = ino;
    ent->type = dt_to_dde_type(d_type);
    memcpy(ent->name, name, (size_t)namelen);
    ent->name[namelen] = '\0';
    ent->name_len = (uint16_t)namelen;

    /* Lookup child inode to populate exact file size (and type when DT_UNKNOWN). */
    struct inode *dir = d_inode(st->dir_dentry);
    if (dir && dir->i_op && dir->i_op->lookup) {
        struct dentry *ch = alloc_dentry(g_sb, st->dir_dentry, name, (size_t)namelen);
        if (ch) {
            struct dentry *res = dir->i_op->lookup(dir, ch, 0);
            if (!IS_ERR(res)) {
                if (res) { dput(ch); ch = res; }
                if (d_inode(ch)) {
                    ent->size = (uint64_t)(d_inode(ch)->i_size > 0 ? d_inode(ch)->i_size : 0);
                    if (ent->type == DDE_FS_TYPE_UNKNOWN) {
                        ent->type = mode_to_dde_type(d_inode(ch)->i_mode);
                    }
                }
            }
            dput(ch);
        }
    }

    st->seen++;
    st->written++;
    return st->written < st->max_entries;
}

int32_t dde_vfs_readdir(const char *path, struct dde_fs_dirent *out_entries,
                        size_t max_entries, size_t offset) {
    if (!g_sb || !path || !out_entries || max_entries == 0) return -EINVAL;
    struct dentry *d = resolve_path_depth(path, true, 0);
    if (IS_ERR(d)) return (int32_t)PTR_ERR(d);
    struct inode *dir = d_inode(d);
    if (!S_ISDIR(dir->i_mode) || !dir->i_fop || !dir->i_fop->iterate_shared) {
        dput(d);
        return -ENOTDIR;
    }

    struct file filp;
    memset(&filp, 0, sizeof(filp));
    filp.f_path.dentry = d;
    filp.f_inode = dir;
    filp.f_op = dir->i_fop;
    filp.f_mapping = dir->i_mapping;
    filp.f_flags = O_RDONLY | O_DIRECTORY;
    filp.f_mode = FMODE_READ;

    if (dir->i_fop->open) {
        int orc = dir->i_fop->open(dir, &filp);
        if (orc != 0) { dput(d); return orc; }
    }

    struct readdir_state st;
    memset(&st, 0, sizeof(st));
    st.ctx.actor = dde_filldir;
    st.ctx.pos = 0;
    st.dir_dentry = d;
    st.out = out_entries;
    st.max_entries = max_entries;
    st.skip = offset;

    int rc = dir->i_fop->iterate_shared(&filp, &st.ctx);
    if (dir->i_fop->release) (void)dir->i_fop->release(dir, &filp);
    dput(d);
    if (st.written > 0) return (int32_t)st.written;
    if (st.err != 0) return st.err;
    return rc < 0 ? rc : 0;
}

int64_t dde_vfs_read(const char *path, uint64_t offset, void *buf, size_t len) {
    if (!g_sb || !path || (!buf && len > 0)) return -EINVAL;
    struct dentry *d = resolve_path_depth(path, true, 0);
    if (IS_ERR(d)) return (int64_t)PTR_ERR(d);
    struct inode *inode = d_inode(d);
    if (S_ISDIR(inode->i_mode)) { dput(d); return -EISDIR; }

    loff_t isize = i_size_read(inode);
    if (isize <= 0 || offset >= (uint64_t)isize || len == 0) {
        dput(d);
        return 0;
    }

    struct file filp;
    memset(&filp, 0, sizeof(filp));
    filp.f_path.dentry = d;
    filp.f_inode = inode;
    filp.f_op = inode->i_fop;
    filp.f_mapping = inode->i_mapping;
    filp.f_flags = O_RDONLY;
    filp.f_mode = FMODE_READ;

    if (inode->i_fop && inode->i_fop->open) {
        int orc = inode->i_fop->open(inode, &filp);
        if (orc != 0) { dput(d); return orc; }
    }

    struct kiocb iocb;
    memset(&iocb, 0, sizeof(iocb));
    iocb.ki_filp = &filp;
    iocb.ki_pos = (loff_t)offset;

    struct iov_iter iter;
    memset(&iter, 0, sizeof(iter));
    iter.buf = buf;
    iter.count = len;

    ssize_t got = (inode->i_fop && inode->i_fop->read_iter)
        ? inode->i_fop->read_iter(&iocb, &iter)
        : filemap_read(&iocb, &iter, 0);

    if (inode->i_fop && inode->i_fop->release) (void)inode->i_fop->release(inode, &filp);
    dput(d);
    return (int64_t)got;
}

int32_t dde_vfs_readlink(const char *path, char *out_buf, size_t buf_cap) {
    if (!g_sb || !path || !out_buf || buf_cap == 0) return -EINVAL;
    struct dentry *d = resolve_path_depth(path, false, 0);
    if (IS_ERR(d)) return (int32_t)PTR_ERR(d);
    struct inode *i = d_inode(d);
    if (!S_ISLNK(i->i_mode) || !i->i_op || !i->i_op->get_link) {
        dput(d);
        return -EINVAL;
    }
    struct delayed_call done = { NULL, NULL };
    const char *link = i->i_op->get_link(d, i, &done);
    if (IS_ERR_OR_NULL(link)) {
        if (!IS_ERR(link)) do_delayed_call(&done);
        dput(d);
        return IS_ERR(link) ? (int32_t)PTR_ERR(link) : -EIO;
    }
    size_t len = strlen(link);
    if (len >= buf_cap) {
        do_delayed_call(&done);
        dput(d);
        return -ENAMETOOLONG;
    }
    memcpy(out_buf, link, len);
    out_buf[len] = '\0';
    do_delayed_call(&done);
    dput(d);
    return (int32_t)len;
}
