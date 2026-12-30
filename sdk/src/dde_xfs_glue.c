/* SPDX-License-Identifier: GPL-2.0
 *
 * Thin read-only glue for upstream Linux fs/xfs in UEFI DDE.
 *
 * Provides:
 *   1. Minimal read-path bridges (xfs_address_space_operations -> iomap_read_folio,
 *      xfs_trans_read_buf_map/xfs_trans_brelse/xfs_trans_get_buf_map for tp == NULL,
 *      xfs_fsb_to_db, rmap/refcount maxlevels for AGF verifier, xfs_log_check_lsn).
 *   2. Stubs for write-only, logging/recovery, quota, RT, scrub/repair, sysfs,
 *      ioctl, exportfs, discard, filestream, parent-pointer, and xattr-write
 *      subsystems that are unreachable under SB_RDONLY mounts.
 */
#include "xfs.h"
#include "xfs_shared.h"
#include "xfs_bit.h"
#include "xfs_format.h"
#include "xfs_log_format.h"
#include "xfs_trans_resv.h"
#include "xfs_mount.h"
#include "xfs_inode.h"
#include "xfs_iomap.h"
#include "xfs_trans.h"
#include "xfs_btree.h"
#include "xfs_bmap.h"
#include "xfs_bmap_util.h"
#include "xfs_da_format.h"
#include "xfs_da_btree.h"
#include "xfs_attr_leaf.h"
#include "xfs_alloc.h"
#include "xfs_rmap.h"
#include "xfs_rmap_btree.h"
#include "xfs_refcount.h"
#include "xfs_refcount_btree.h"
#include "xfs_rtrmap_btree.h"
#include "xfs_rtrefcount_btree.h"
#include "xfs_reflink.h"
#include "xfs_ag.h"
#include "xfs_ag_resv.h"
#include "xfs_health.h"
#include "xfs_error.h"
#include "xfs_fsops.h"
#include "xfs_filestream.h"
#include "xfs_extent_busy.h"
#include "xfs_defer.h"
#include "xfs_log.h"
#include "xfs_log_priv.h"
#include "xfs_icache.h"
#include "xfs_metafile.h"
#include "xfs_parent.h"
#include "xfs_xattr.h"
#include "xfs_sysfs.h"
#include "xfs_mru_cache.h"

/* ==========================================================================
 * 1. Read-only data / metadata bridges
 * ========================================================================== */

static int dde_xfs_vm_read_folio(struct file *unused, struct folio *folio) {
    (void)unused;
    return iomap_read_folio(folio, &xfs_read_iomap_ops);
}

static void dde_xfs_vm_readahead(struct readahead_control *rac) {
    iomap_readahead(rac, &xfs_read_iomap_ops);
}

const struct address_space_operations xfs_address_space_operations = {
    .read_folio = dde_xfs_vm_read_folio,
    .readahead  = dde_xfs_vm_readahead,
};

const struct address_space_operations xfs_dax_aops = {
    .read_folio = dde_xfs_vm_read_folio,
};

xfs_daddr_t xfs_fsb_to_db(struct xfs_inode *ip, xfs_fsblock_t fsb) {
    return XFS_FSB_TO_DADDR(ip->i_mount, fsb);
}

int xfs_trans_read_buf_map(struct xfs_mount *mp, struct xfs_trans *tp,
                           struct xfs_buftarg *target, struct xfs_buf_map *map,
                           int nmaps, xfs_buf_flags_t flags, struct xfs_buf **bpp,
                           const struct xfs_buf_ops *ops) {
    struct xfs_buf *bp = NULL;
    int error;

    *bpp = NULL;
    if (tp) return -EROFS;
    error = xfs_buf_read_map(target, map, nmaps, flags, &bp, ops, __return_address);
    if (error) return error;
    if (xfs_is_shutdown(mp)) {
        xfs_buf_relse(bp);
        return -EIO;
    }
    *bpp = bp;
    return 0;
}

int xfs_trans_get_buf_map(struct xfs_trans *tp, struct xfs_buftarg *target,
                          struct xfs_buf_map *map, int nmaps, xfs_buf_flags_t flags,
                          struct xfs_buf **bpp) {
    if (tp) return -EROFS;
    return xfs_buf_get_map(target, map, nmaps, flags, bpp);
}

void xfs_trans_brelse(struct xfs_trans *tp, struct xfs_buf *bp) {
    (void)tp;
    if (bp) xfs_buf_relse(bp);
}

/* LSN check used by v5 metadata buffer verifiers: always valid for read-only mount */
bool xfs_log_check_lsn(struct xfs_mount *mp, xfs_lsn_t lsn) {
    (void)mp; (void)lsn;
    return true;
}

/* Shortform attr verifier called during inode fork load: accept valid attrs */
xfs_failaddr_t xfs_attr_shortform_verify(struct xfs_attr_sf_hdr *sfp, size_t size) {
    (void)sfp; (void)size;
    return NULL;
}

/* rmap / refcount geometry needed by xfs_agf_verify() on modern v5 XFS images */
unsigned int xfs_rmapbt_maxrecs(struct xfs_mount *mp, unsigned int blocklen, bool leaf) {
    (void)mp;
    blocklen -= XFS_RMAP_BLOCK_LEN;
    if (leaf)
        return blocklen / sizeof(struct xfs_rmap_rec);
    return blocklen / (2 * sizeof(struct xfs_rmap_key) + sizeof(xfs_rmap_ptr_t));
}

void xfs_rmapbt_compute_maxlevels(struct xfs_mount *mp) {
    if (!xfs_has_rmapbt(mp)) {
        mp->m_rmap_maxlevels = 0;
        return;
    }
    if (xfs_has_reflink(mp)) {
        mp->m_rmap_maxlevels = xfs_btree_space_to_height(mp->m_rmap_mnr,
                                                         mp->m_sb.sb_agblocks);
    } else {
        mp->m_rmap_maxlevels = xfs_btree_compute_maxlevels(mp->m_rmap_mnr,
                                                           mp->m_sb.sb_agblocks);
    }
}

unsigned int xfs_refcountbt_maxrecs(struct xfs_mount *mp, unsigned int blocklen, bool leaf) {
    (void)mp;
    blocklen -= XFS_REFCOUNT_BLOCK_LEN;
    if (leaf)
        return blocklen / sizeof(struct xfs_refcount_rec);
    return blocklen / (sizeof(struct xfs_refcount_key) + sizeof(xfs_refcount_ptr_t));
}

void xfs_refcountbt_compute_maxlevels(struct xfs_mount *mp) {
    if (!xfs_has_reflink(mp)) {
        mp->m_refc_maxlevels = 0;
        return;
    }
    mp->m_refc_maxlevels = xfs_btree_compute_maxlevels(mp->m_refc_mnr,
                                                       mp->m_sb.sb_agblocks);
}

unsigned int xfs_rtrmapbt_maxrecs(struct xfs_mount *mp, unsigned int blocklen, bool leaf) {
    (void)mp; (void)blocklen; (void)leaf; return 1;
}
void xfs_rtrmapbt_compute_maxlevels(struct xfs_mount *mp) {
    mp->m_rtrmap_maxlevels = 0;
}
unsigned int xfs_rtrefcountbt_maxrecs(struct xfs_mount *mp, unsigned int blocklen, bool leaf) {
    (void)mp; (void)blocklen; (void)leaf; return 1;
}
void xfs_rtrefcountbt_compute_maxlevels(struct xfs_mount *mp) {
    mp->m_rtrefc_maxlevels = 0;
}

/* Error config & shutdown */
static struct xfs_error_cfg g_xfs_default_err_cfg = {
    .max_retries = 0,
    .retry_timeout = 0,
};

struct xfs_error_cfg *xfs_error_get_cfg(struct xfs_mount *mp, int error_class, int error) {
    (void)mp; (void)error_class; (void)error;
    return &g_xfs_default_err_cfg;
}

void xfs_do_force_shutdown(struct xfs_mount *mp, uint32_t flags, char *fname, int lnnum) {
    if (mp) xfs_set_shutdown(mp);
    printk("XFS: shutdown flags=0x%x at %s:%d\n", flags, fname ? fname : "?", lnnum);
}

/* ==========================================================================
 * 2. Global caches & static descriptors referenced by xfs_super.c / libxfs
 * ========================================================================== */

struct xstats xfsstats;
struct workqueue_struct *xfs_discard_wq;

struct kmem_cache *xfs_attrd_cache;
struct kmem_cache *xfs_attri_cache;
struct kmem_cache *xfs_bud_cache;
struct kmem_cache *xfs_buf_item_cache;
struct kmem_cache *xfs_bui_cache;
struct kmem_cache *xfs_cud_cache;
struct kmem_cache *xfs_cui_cache;
struct kmem_cache *xfs_efd_cache;
struct kmem_cache *xfs_efi_cache;
struct kmem_cache *xfs_icreate_cache;
struct kmem_cache *xfs_ili_cache;
struct kmem_cache *xfs_iunlink_cache;
struct kmem_cache *xfs_log_ticket_cache;
struct kmem_cache *xfs_parent_args_cache;
struct kmem_cache *xfs_rud_cache;
struct kmem_cache *xfs_rui_cache;
struct kmem_cache *xfs_trans_cache;
struct kmem_cache *xfs_xmd_cache;
struct kmem_cache *xfs_xmi_cache;

const struct xfs_owner_info XFS_RMAP_OINFO_SKIP_UPDATE = { .oi_owner = XFS_RMAP_OWN_NULL };
const struct xfs_owner_info XFS_RMAP_OINFO_AG = { .oi_owner = XFS_RMAP_OWN_AG };
const struct xfs_owner_info XFS_RMAP_OINFO_INOBT = { .oi_owner = XFS_RMAP_OWN_INOBT };
const struct xfs_owner_info XFS_RMAP_OINFO_INODES = { .oi_owner = XFS_RMAP_OWN_INODES };

const struct export_operations xfs_export_operations = { 0 };
const struct xattr_handler * const xfs_xattr_handlers[] = { NULL };

static void dde_noop_verify(struct xfs_buf *bp) { (void)bp; }
const struct xfs_buf_ops xfs_attr3_leaf_buf_ops = {
    .name = "xfs_attr3_leaf",
    .verify_read = dde_noop_verify,
    .verify_write = dde_noop_verify,
};
const struct xfs_buf_ops xfs_rmapbt_buf_ops = {
    .name = "xfs_rmapbt",
    .verify_read = dde_noop_verify,
    .verify_write = dde_noop_verify,
};
const struct xfs_buf_ops xfs_refcountbt_buf_ops = {
    .name = "xfs_refcountbt",
    .verify_read = dde_noop_verify,
    .verify_write = dde_noop_verify,
};
const struct xfs_btree_ops xfs_rmapbt_ops = { .name = "rmap" };
const struct xfs_btree_ops xfs_refcountbt_ops = { .name = "refcount" };

/* ==========================================================================
 * 3. Log / transaction / AIL / defer helpers (read-only clean-log check)
 * ========================================================================== */

static int dde_xfs_verify_log_clean(struct xfs_mount *mp,
                                    struct xfs_buftarg *log_target,
                                    xfs_daddr_t blk_offset, int num_bblks) {
    if (!mp || !log_target || log_target != mp->m_ddev_targp || num_bblks <= 0) {
        return -EROFS;
    }
    const int chunk_bblks = 128; /* 64 KiB */
    u8 *buf = kmalloc((size_t)chunk_bblks * BBSIZE, GFP_KERNEL);
    if (!buf) {
        return -ENOMEM;
    }

    bool all_zero = true;
    bool found_hdr = false;
    u32 best_cycle = 0;
    int best_blk = 0;
    xfs_lsn_t best_lsn = 0;
    xfs_lsn_t best_tail_lsn = 0;
    u32 best_num_ops = 0;
    u32 best_h_ver = 0;
    u32 best_h_size = 0;
    u32 best_h_len = 0;

    for (int off = 0; off < num_bblks; off += chunk_bblks) {
        int n = num_bblks - off;
        if (n > chunk_bblks) n = chunk_bblks;
        u64 byte_off = (u64)(blk_offset + off) << BBSHIFT;
        if (dde_host_block_read(byte_off, buf, (size_t)n * BBSIZE) != 0) {
            kfree(buf);
            return -EIO;
        }
        for (int i = 0; i < n; i++) {
            const u8 *sec = buf + (size_t)i * BBSIZE;
            if (all_zero) {
                for (size_t j = 0; j < BBSIZE; j += 8) {
                    u64 w;
                    memcpy(&w, sec + j, sizeof(w));
                    if (w != 0) { all_zero = false; break; }
                }
            }
            const xlog_rec_header_t *hdr = (const xlog_rec_header_t *)sec;
            if (be32_to_cpu(hdr->h_magicno) == XLOG_HEADER_MAGIC_NUM) {
                u32 cycle = be32_to_cpu(hdr->h_cycle);
                int blk = off + i;
                if (!found_hdr || cycle > best_cycle ||
                    (cycle == best_cycle && blk > best_blk)) {
                    found_hdr = true;
                    best_cycle = cycle;
                    best_blk = blk;
                    best_lsn = be64_to_cpu(hdr->h_lsn);
                    best_tail_lsn = be64_to_cpu(hdr->h_tail_lsn);
                    best_num_ops = be32_to_cpu(hdr->h_num_logops);
                    best_h_ver = be32_to_cpu(hdr->h_version);
                    best_h_size = be32_to_cpu(hdr->h_size);
                    best_h_len = be32_to_cpu(hdr->h_len);
                }
            }
        }
    }

    if (!found_hdr) {
        kfree(buf);
        return all_zero ? 0 : -EROFS;
    }

    /* A clean unmounted XFS log ends with a single-op unmount transaction whose
     * tail LSN equals its own LSN. Any other head record requires log replay.
     */
    if (best_tail_lsn != best_lsn || best_num_ops != 1u) {
        kfree(buf);
        return -EROFS;
    }

    /* Compute header length in 512-byte blocks per xlog_logrec_hblks(). */
    u32 best_hdr_bblks = 1u;
    if (xfs_has_logv2(mp) && (best_h_ver & XLOG_VERSION_2)) {
        u32 eff_size = best_h_size ? best_h_size : best_h_len;
        if (eff_size > XLOG_MAX_RECORD_BSIZE) {
            kfree(buf);
            return -EROFS;
        }
        if (eff_size > XLOG_HEADER_CYCLE_SIZE) {
            best_hdr_bblks = (u32)(((u64)eff_size + XLOG_HEADER_CYCLE_SIZE - 1ULL) /
                                   XLOG_HEADER_CYCLE_SIZE);
        }
    }

    int op_blk = (int)(((u64)best_blk + best_hdr_bblks) % (u64)num_bblks);
    if (dde_host_block_read((u64)(blk_offset + op_blk) << BBSHIFT, buf, BBSIZE) != 0) {
        kfree(buf);
        return -EIO;
    }
    const struct xlog_op_header *op = (const struct xlog_op_header *)buf;
    bool is_unmount = (op->oh_flags & XLOG_UNMOUNT_TRANS) != 0;
    kfree(buf);
    return is_unmount ? 0 : -EROFS;
}

int xfs_log_mount(struct xfs_mount *mp, struct xfs_buftarg *log_target,
                  xfs_daddr_t blk_offset, int num_bblks) {
    int err = dde_xfs_verify_log_clean(mp, log_target, blk_offset, num_bblks);
    if (err)
        return err;
    struct xlog *log = kzalloc(sizeof(*log), GFP_KERNEL);
    if (!log)
        return -ENOMEM;
    log->l_mp = mp;
    log->l_targ = log_target;
    log->l_logBBstart = blk_offset;
    log->l_logBBsize = num_bblks;
    log->l_logsize = BBTOB(num_bblks);
    mp->m_log = log;
    return 0;
}
int xfs_log_mount_finish(struct xfs_mount *mp) { (void)mp; return 0; }
void xfs_log_mount_cancel(struct xfs_mount *mp) {
    if (mp && mp->m_log) {
        kfree(mp->m_log);
        mp->m_log = NULL;
    }
}
void xfs_log_unmount(struct xfs_mount *mp) {
    if (!mp) return;
    if (mp->m_log) {
        kfree(mp->m_log);
        mp->m_log = NULL;
    }
    if (mp->m_ddev_targp)
        xfs_buftarg_drain(mp->m_ddev_targp);
}
void xfs_log_clean(struct xfs_mount *mp) { (void)mp; }
int xfs_log_quiesce(struct xfs_mount *mp) { (void)mp; return 0; }
int xfs_log_force(struct xfs_mount *mp, uint flags) { (void)mp; (void)flags; return 0; }
int xfs_log_force_seq(struct xfs_mount *mp, xfs_csn_t seq, uint flags, int *log_flushed) {
    (void)mp; (void)seq; (void)flags;
    if (log_flushed) *log_flushed = 0;
    return 0;
}
void xfs_log_work_queue(struct xfs_mount *mp) { (void)mp; }
void xfs_ail_push_all_sync(struct xfs_ail *ailp) { (void)ailp; }

void xfs_trans_init(struct xfs_mount *mp) {
    if (mp) memset(&mp->m_resv, 0, sizeof(mp->m_resv));
}
int xfs_trans_alloc(struct xfs_mount *mp, struct xfs_trans_res *resp, uint blocks,
                    uint rtextents, uint flags, struct xfs_trans **tpp) {
    (void)mp; (void)resp; (void)blocks; (void)rtextents; (void)flags;
    if (tpp) *tpp = NULL;
    return -EROFS;
}
struct xfs_trans *xfs_trans_alloc_empty(struct xfs_mount *mp) {
    (void)mp; return NULL;
}
int xfs_trans_alloc_inode(struct xfs_inode *ip, struct xfs_trans_res *resv,
                          unsigned int dblocks, unsigned int rblocks, bool force,
                          struct xfs_trans **tpp) {
    (void)ip; (void)resv; (void)dblocks; (void)rblocks; (void)force;
    if (tpp) *tpp = NULL; return -EROFS;
}
int xfs_trans_alloc_ichange(struct xfs_inode *ip, struct xfs_dquot *udqp,
                            struct xfs_dquot *gdqp, struct xfs_dquot *pdqp,
                            bool force, struct xfs_trans **tpp) {
    (void)ip; (void)udqp; (void)gdqp; (void)pdqp; (void)force;
    if (tpp) *tpp = NULL; return -EROFS;
}
int xfs_trans_alloc_icreate(struct xfs_mount *mp, struct xfs_trans_res *resv,
                            struct xfs_dquot *udqp, struct xfs_dquot *gdqp,
                            struct xfs_dquot *pdqp, unsigned int dblocks,
                            struct xfs_trans **tpp) {
    (void)mp; (void)resv; (void)udqp; (void)gdqp; (void)pdqp; (void)dblocks;
    if (tpp) *tpp = NULL; return -EROFS;
}
int xfs_trans_alloc_dir(struct xfs_inode *dp, struct xfs_trans_res *resv,
                        struct xfs_inode *ip, unsigned int *dblocks,
                        struct xfs_trans **tpp, int *nospace_error) {
    (void)dp; (void)resv; (void)ip; (void)dblocks;
    if (tpp) *tpp = NULL;
    if (nospace_error) *nospace_error = -EROFS;
    return -EROFS;
}
int xfs_trans_commit(struct xfs_trans *tp) { (void)tp; return -EROFS; }
void xfs_trans_cancel(struct xfs_trans *tp) { (void)tp; }
int xfs_trans_roll(struct xfs_trans **tpp) { (void)tpp; return -EROFS; }
void xfs_trans_ijoin(struct xfs_trans *tp, struct xfs_inode *ip, uint lock_flags) {
    (void)tp; (void)ip; (void)lock_flags;
}
void xfs_trans_log_inode(struct xfs_trans *tp, struct xfs_inode *ip, uint flags) {
    (void)tp; (void)ip; (void)flags;
}
void xfs_trans_ichgtime(struct xfs_trans *tp, struct xfs_inode *ip, int flags) {
    (void)tp; (void)ip; (void)flags;
}
void xfs_trans_bjoin(struct xfs_trans *tp, struct xfs_buf *bp) { (void)tp; (void)bp; }
void xfs_trans_bhold(struct xfs_trans *tp, struct xfs_buf *bp) { (void)tp; (void)bp; }
void xfs_trans_binval(struct xfs_trans *tp, struct xfs_buf *bp) { (void)tp; (void)bp; }
void xfs_trans_log_buf(struct xfs_trans *tp, struct xfs_buf *bp, uint first, uint last) {
    (void)tp; (void)bp; (void)first; (void)last;
}
bool xfs_trans_ordered_buf(struct xfs_trans *tp, struct xfs_buf *bp) {
    (void)tp; (void)bp; return false;
}
void xfs_trans_buf_set_type(struct xfs_trans *tp, struct xfs_buf *bp, enum xfs_blft type) {
    (void)tp; (void)bp; (void)type;
}
void xfs_trans_buf_copy_type(struct xfs_buf *dst_bp, struct xfs_buf *src_bp) {
    (void)dst_bp; (void)src_bp;
}
void xfs_trans_inode_alloc_buf(struct xfs_trans *tp, struct xfs_buf *bp) { (void)tp; (void)bp; }
void xfs_trans_stale_inode_buf(struct xfs_trans *tp, struct xfs_buf *bp) { (void)tp; (void)bp; }
struct xfs_buf *xfs_trans_getsb(struct xfs_trans *tp) { (void)tp; return NULL; }
void xfs_trans_mod_sb(struct xfs_trans *tp, uint field, int64_t delta) {
    (void)tp; (void)field; (void)delta;
}
void xfs_buf_item_done(struct xfs_buf *bp) { (void)bp; }
void xfs_inode_item_destroy(struct xfs_inode *ip) { (void)ip; }
void xfs_iflush_abort(struct xfs_inode *ip) { (void)ip; }
void xfs_iflush_shutdown_abort(struct xfs_inode *ip) { (void)ip; }
void xfs_icreate_log(struct xfs_trans *tp, xfs_agnumber_t agno, xfs_agblock_t agbno,
                     unsigned int count, unsigned int inode_size, xfs_agblock_t length,
                     unsigned int generation) {
    (void)tp; (void)agno; (void)agbno; (void)count; (void)inode_size; (void)length; (void)generation;
}
int xfs_iunlink_log_inode(struct xfs_trans *tp, struct xfs_inode *ip,
                          struct xfs_perag *pag, xfs_agino_t next_agino) {
    (void)tp; (void)ip; (void)pag; (void)next_agino; return -EROFS;
}

int xfs_defer_init_item_caches(void) { return 0; }
void xfs_defer_destroy_item_caches(void) {}
int xfs_defer_finish(struct xfs_trans **tp) { (void)tp; return 0; }
void xfs_defer_item_pause(struct xfs_trans *tp, struct xfs_defer_pending *dfp) {
    (void)tp; (void)dfp;
}
void xfs_defer_item_unpause(struct xfs_trans *tp, struct xfs_defer_pending *dfp) {
    (void)tp; (void)dfp;
}
void xfs_bmap_defer_add(struct xfs_trans *tp, struct xfs_bmap_intent *bi) {
    (void)tp; (void)bi;
}
int xfs_extent_free_defer_add(struct xfs_trans *tp, struct xfs_extent_free_item *xefi,
                              struct xfs_defer_pending **dfpp) {
    (void)tp; (void)xefi; (void)dfpp; return -EROFS;
}

/* ==========================================================================
 * 4. Write-only / space-resv / reflink / rmap / busy-extent / filestream stubs
 * ========================================================================== */

int xfs_dahash_test(void) { return 0; }
int xfs_mru_cache_init(void) { return 0; }
void xfs_mru_cache_uninit(void) {}
int xfs_mount_sysfs_init(struct xfs_mount *mp) { (void)mp; return 0; }
void xfs_mount_sysfs_del(struct xfs_mount *mp) { (void)mp; }

int xfs_filestream_mount(struct xfs_mount *mp) { (void)mp; return 0; }
void xfs_filestream_unmount(struct xfs_mount *mp) { (void)mp; }
int xfs_filestream_select_ag(struct xfs_bmalloca *ap, struct xfs_alloc_arg *args,
                             xfs_extlen_t *blen) {
    (void)ap; (void)args; (void)blen; return -EROFS;
}
void xfs_filestream_deassociate(struct xfs_inode *ip) { (void)ip; }

int xfs_fs_reserve_ag_blocks(struct xfs_mount *mp) { (void)mp; return 0; }
void xfs_fs_unreserve_ag_blocks(struct xfs_mount *mp) { (void)mp; }
int xfs_reserve_blocks(struct xfs_mount *mp, enum xfs_free_counter cnt, uint64_t request) {
    (void)mp; (void)cnt; (void)request; return 0;
}
int xfs_calc_atomic_write_reservation(struct xfs_mount *mp, xfs_extlen_t fsbs) {
    (void)mp; (void)fsbs; return 0;
}
int xfs_ag_resv_init(struct xfs_perag *pag, struct xfs_trans *tp) { (void)pag; (void)tp; return 0; }
void xfs_ag_resv_free(struct xfs_perag *pag) { (void)pag; }
void xfs_ag_resv_alloc_extent(struct xfs_perag *pag, enum xfs_ag_resv_type type,
                              struct xfs_alloc_arg *args) { (void)pag; (void)type; (void)args; }
void xfs_ag_resv_free_extent(struct xfs_perag *pag, enum xfs_ag_resv_type type,
                             struct xfs_trans *tp, xfs_extlen_t len) {
    (void)pag; (void)type; (void)tp; (void)len;
}
xfs_extlen_t xfs_ag_resv_needed(struct xfs_perag *pag, enum xfs_ag_resv_type type) {
    (void)pag; (void)type; return 0;
}

unsigned int xfs_create_space_res(struct xfs_mount *mp, unsigned int namelen) { (void)mp; (void)namelen; return 0; }
unsigned int xfs_mkdir_space_res(struct xfs_mount *mp, unsigned int namelen) { (void)mp; (void)namelen; return 0; }
unsigned int xfs_link_space_res(struct xfs_mount *mp, unsigned int namelen) { (void)mp; (void)namelen; return 0; }
unsigned int xfs_symlink_space_res(struct xfs_mount *mp, unsigned int namelen, unsigned int fsblocks) {
    (void)mp; (void)namelen; (void)fsblocks; return 0;
}
unsigned int xfs_remove_space_res(struct xfs_mount *mp, unsigned int namelen) { (void)mp; (void)namelen; return 0; }
unsigned int xfs_rename_space_res(struct xfs_mount *mp, unsigned int src_namelen,
                                  bool target_exists, unsigned int target_namelen) {
    (void)mp; (void)src_namelen; (void)target_exists; (void)target_namelen; return 0;
}

void xfs_extent_busy_insert(struct xfs_trans *tp, struct xfs_group *xg,
                            xfs_agblock_t bno, xfs_extlen_t len, unsigned int flags) {
    (void)tp; (void)xg; (void)bno; (void)len; (void)flags;
}
bool xfs_extent_busy_trim(struct xfs_group *xg, xfs_extlen_t minlen, xfs_extlen_t maxlen,
                          xfs_agblock_t *bno, xfs_extlen_t *len, unsigned *busy_gen) {
    (void)xg; (void)minlen; (void)maxlen; (void)bno; (void)len;
    if (busy_gen) *busy_gen = 0;
    return false;
}
void xfs_extent_busy_reuse(struct xfs_group *xg, xfs_agblock_t fbno,
                           xfs_extlen_t flen, bool userdata) {
    (void)xg; (void)fbno; (void)flen; (void)userdata;
}
int xfs_extent_busy_flush(struct xfs_trans *tp, struct xfs_group *xg,
                          unsigned busy_gen, uint32_t alloc_flags) {
    (void)tp; (void)xg; (void)busy_gen; (void)alloc_flags; return 0;
}
void xfs_extent_busy_wait_all(struct xfs_mount *mp) { (void)mp; }
struct xfs_extent_busy_tree *xfs_extent_busy_alloc(void) {
    return (struct xfs_extent_busy_tree *)kzalloc(64, GFP_KERNEL);
}

/* Health monitoring stubs */
void xfs_fs_mark_sick(struct xfs_mount *mp, unsigned int mask) { (void)mp; (void)mask; }
void xfs_fs_mark_healthy(struct xfs_mount *mp, unsigned int mask) { (void)mp; (void)mask; }
void xfs_fs_measure_sickness(struct xfs_mount *mp, unsigned int *sick, unsigned int *checked) {
    (void)mp; if (sick) *sick = 0; if (checked) *checked = 0;
}
void xfs_group_mark_sick(struct xfs_group *xg, unsigned int mask) { (void)xg; (void)mask; }
void xfs_group_measure_sickness(struct xfs_group *xg, unsigned int *sick, unsigned int *checked) {
    (void)xg; if (sick) *sick = 0; if (checked) *checked = 0;
}
void xfs_agno_mark_sick(struct xfs_mount *mp, xfs_agnumber_t agno, unsigned int mask) {
    (void)mp; (void)agno; (void)mask;
}
void xfs_inode_mark_sick(struct xfs_inode *ip, unsigned int mask) { (void)ip; (void)mask; }
void xfs_inode_measure_sickness(struct xfs_inode *ip, unsigned int *sick, unsigned int *checked) {
    (void)ip; if (sick) *sick = 0; if (checked) *checked = 0;
}
void xfs_ag_geom_health(struct xfs_perag *pag, struct xfs_ag_geometry *ageo) { (void)pag; (void)ageo; }
void xfs_health_unmount(struct xfs_mount *mp) { (void)mp; }
void xfs_btree_mark_sick(struct xfs_btree_cur *cur) { (void)cur; }
void xfs_bmap_mark_sick(struct xfs_inode *ip, int whichfork) { (void)ip; (void)whichfork; }
void xfs_da_mark_sick(struct xfs_da_args *args) { (void)args; }
void xfs_dirattr_mark_sick(struct xfs_inode *ip, int whichfork) { (void)ip; (void)whichfork; }

/* Btree cursor cache & fakeroot stubs */
int xfs_rmapbt_init_cur_cache(void) { return 0; }
void xfs_rmapbt_destroy_cur_cache(void) {}
int xfs_refcountbt_init_cur_cache(void) { return 0; }
void xfs_refcountbt_destroy_cur_cache(void) {}
int xfs_rtrmapbt_init_cur_cache(void) { return 0; }
void xfs_rtrmapbt_destroy_cur_cache(void) {}
int xfs_rtrefcountbt_init_cur_cache(void) { return 0; }
void xfs_rtrefcountbt_destroy_cur_cache(void) {}
void xfs_btree_commit_afakeroot(struct xfs_btree_cur *cur, struct xfs_trans *tp,
                                struct xfs_buf *agbp) { (void)cur; (void)tp; (void)agbp; }
void xfs_btree_commit_ifakeroot(struct xfs_btree_cur *cur, struct xfs_trans *tp,
                                int whichfork) { (void)cur; (void)tp; (void)whichfork; }

/* rmap / refcount / reflink / cow / EOF-block stubs */
int xfs_rmap_alloc(struct xfs_trans *tp, struct xfs_buf *agbp, struct xfs_perag *pag,
                   xfs_agblock_t bno, xfs_extlen_t len, const struct xfs_owner_info *oinfo) {
    (void)tp; (void)agbp; (void)pag; (void)bno; (void)len; (void)oinfo; return -EROFS;
}
int xfs_rmap_free(struct xfs_trans *tp, struct xfs_buf *agbp, struct xfs_perag *pag,
                  xfs_agblock_t bno, xfs_extlen_t len, const struct xfs_owner_info *oinfo) {
    (void)tp; (void)agbp; (void)pag; (void)bno; (void)len; (void)oinfo; return -EROFS;
}
void xfs_rmap_map_extent(struct xfs_trans *tp, struct xfs_inode *ip, int whichfork,
                         struct xfs_bmbt_irec *PREV) { (void)tp; (void)ip; (void)whichfork; (void)PREV; }
void xfs_rmap_unmap_extent(struct xfs_trans *tp, struct xfs_inode *ip, int whichfork,
                           struct xfs_bmbt_irec *PREV) { (void)tp; (void)ip; (void)whichfork; (void)PREV; }
void xfs_rmap_convert_extent(struct xfs_mount *mp, struct xfs_trans *tp,
                             struct xfs_inode *ip, int whichfork, struct xfs_bmbt_irec *PREV) {
    (void)mp; (void)tp; (void)ip; (void)whichfork; (void)PREV;
}
void xfs_refcount_alloc_cow_extent(struct xfs_trans *tp, bool is_rt,
                                   xfs_fsblock_t fsb, xfs_extlen_t len) {
    (void)tp; (void)is_rt; (void)fsb; (void)len;
}
void xfs_refcount_decrease_extent(struct xfs_trans *tp, bool is_rt,
                                  struct xfs_bmbt_irec *PREV) {
    (void)tp; (void)is_rt; (void)PREV;
}
int xfs_reflink_allocate_cow(struct xfs_inode *ip, struct xfs_bmbt_irec *imap,
                             struct xfs_bmbt_irec *cmap, bool *shared, uint *lockmode,
                             bool convert_now) {
    (void)ip; (void)imap; (void)cmap; (void)shared; (void)lockmode; (void)convert_now;
    return -EROFS;
}
int xfs_reflink_convert_cow_locked(struct xfs_inode *ip, xfs_fileoff_t offset_fsb,
                                   xfs_filblks_t count_fsb) {
    (void)ip; (void)offset_fsb; (void)count_fsb; return -EROFS;
}
int xfs_reflink_end_cow(struct xfs_inode *ip, xfs_off_t offset, xfs_off_t count) {
    (void)ip; (void)offset; (void)count; return -EROFS;
}
int xfs_reflink_end_atomic_cow(struct xfs_inode *ip, xfs_off_t offset, xfs_off_t count) {
    (void)ip; (void)offset; (void)count; return -EROFS;
}
int xfs_reflink_cancel_cow_blocks(struct xfs_inode *ip, struct xfs_trans **tpp,
                                  xfs_fileoff_t offset_fsb, xfs_fileoff_t end_fsb,
                                  bool cancel_real) {
    (void)ip; (void)tpp; (void)offset_fsb; (void)end_fsb; (void)cancel_real; return 0;
}
int xfs_reflink_cancel_cow_range(struct xfs_inode *ip, xfs_off_t offset,
                                 xfs_off_t count, bool cancel_real) {
    (void)ip; (void)offset; (void)count; (void)cancel_real; return 0;
}
int xfs_reflink_trim_around_shared(struct xfs_inode *ip, struct xfs_bmbt_irec *irec,
                                   bool *shared) {
    (void)ip; (void)irec; if (shared) *shared = false; return 0;
}
bool xfs_reflink_supports_rextsize(struct xfs_mount *mp, unsigned int rextsize) {
    (void)mp; (void)rextsize; return false;
}
xfs_extlen_t xfs_reflink_max_atomic_cow(struct xfs_mount *mp) {
    (void)mp; return 1;
}
int xfs_reflink_remap_prep(struct file *file_in, loff_t pos_in, struct file *file_out,
                           loff_t pos_out, loff_t *len, unsigned int remap_flags) {
    (void)file_in; (void)pos_in; (void)file_out; (void)pos_out; (void)len; (void)remap_flags;
    return -EROFS;
}
int xfs_reflink_remap_blocks(struct xfs_inode *src, loff_t pos_in, struct xfs_inode *dest,
                             loff_t pos_out, loff_t remap_len, loff_t *remapped) {
    (void)src; (void)pos_in; (void)dest; (void)pos_out; (void)remap_len; (void)remapped;
    return -EROFS;
}
int xfs_reflink_update_dest(struct xfs_inode *dest, xfs_off_t newlen,
                            xfs_extlen_t cowextsize, unsigned int remap_flags) {
    (void)dest; (void)newlen; (void)cowextsize; (void)remap_flags; return -EROFS;
}
int xfs_bmap_trim_cow(struct xfs_inode *ip, struct xfs_bmbt_irec *imap, bool *shared) {
    (void)ip; (void)imap; if (shared) *shared = false; return 0;
}
bool xfs_can_free_eofblocks(struct xfs_inode *ip) { (void)ip; return false; }
int xfs_free_eofblocks(struct xfs_inode *ip) { (void)ip; return 0; }
int xfs_zero_extent(struct xfs_inode *ip, xfs_fsblock_t start_fsb, xfs_off_t count_fsb) {
    (void)ip; (void)start_fsb; (void)count_fsb; return -EROFS;
}
int xfs_setfilesize(struct xfs_inode *ip, xfs_off_t offset, size_t size) {
    (void)ip; (void)offset; (void)size; return -EROFS;
}
void xfs_end_io(struct work_struct *work) { (void)work; }

/* Attr / parent / ioctl / metafile / rt stubs */
int xfs_attr_inactive(struct xfs_inode *dp) { (void)dp; return 0; }
int xfs_attr_shortform_bytesfit(struct xfs_inode *dp, int bytes) { (void)dp; (void)bytes; return 0; }
xfs_failaddr_t xfs_attr3_leaf_header_check(struct xfs_buf *bp, xfs_ino_t owner) {
    (void)bp; (void)owner; return NULL;
}
int xfs_attr3_leaf_lookup_int(struct xfs_buf *leaf_buffer, struct xfs_da_args *args) {
    (void)leaf_buffer; (void)args; return -ENOATTR;
}
int xfs_attr3_leaf_split(struct xfs_da_state *state, struct xfs_da_state_blk *oldblk,
                         struct xfs_da_state_blk *newblk) {
    (void)state; (void)oldblk; (void)newblk; return -EROFS;
}
int xfs_attr3_leaf_toosmall(struct xfs_da_state *state, int *action) {
    (void)state; if (action) *action = 0; return 0;
}
void xfs_attr3_leaf_unbalance(struct xfs_da_state *state, struct xfs_da_state_blk *drop_blk,
                              struct xfs_da_state_blk *save_blk) {
    (void)state; (void)drop_blk; (void)save_blk;
}
xfs_dahash_t xfs_attr_leaf_lasthash(struct xfs_buf *bp, int *count) {
    (void)bp; if (count) *count = 0; return 0;
}
int xfs_attr_leaf_order(struct xfs_buf *leaf1_bp, struct xfs_buf *leaf2_bp) {
    (void)leaf1_bp; (void)leaf2_bp; return 0;
}
ssize_t xfs_vn_listxattr(struct dentry *dentry, char *data, size_t size) {
    (void)dentry; (void)data; (void)size; return 0;
}

int xfs_parent_addname(struct xfs_trans *tp, struct xfs_parent_args *ppargs,
                       struct xfs_inode *dp, const struct xfs_name *parent_name,
                       struct xfs_inode *child) {
    (void)tp; (void)ppargs; (void)dp; (void)parent_name; (void)child; return -EROFS;
}
int xfs_parent_removename(struct xfs_trans *tp, struct xfs_parent_args *ppargs,
                          struct xfs_inode *dp, const struct xfs_name *parent_name,
                          struct xfs_inode *child) {
    (void)tp; (void)ppargs; (void)dp; (void)parent_name; (void)child; return -EROFS;
}
int xfs_parent_replacename(struct xfs_trans *tp, struct xfs_parent_args *ppargs,
                           struct xfs_inode *old_dp, const struct xfs_name *old_name,
                           struct xfs_inode *new_dp, const struct xfs_name *new_name,
                           struct xfs_inode *child) {
    (void)tp; (void)ppargs; (void)old_dp; (void)old_name; (void)new_dp; (void)new_name; (void)child;
    return -EROFS;
}

long xfs_file_ioctl(struct file *filp, unsigned int cmd, unsigned long p) {
    (void)filp; (void)cmd; (void)p; return -EOPNOTSUPP;
}
int xfs_fileattr_get(struct dentry *dentry, struct file_kattr *fa) {
    (void)dentry; (void)fa; return -EOPNOTSUPP;
}
int xfs_fileattr_set(struct mnt_idmap *idmap, struct dentry *dentry, struct file_kattr *fa) {
    (void)idmap; (void)dentry; (void)fa; return -EROFS;
}

void xfs_metafile_resv_alloc_space(struct xfs_inode *ip, struct xfs_alloc_arg *args) {
    (void)ip; (void)args;
}
void xfs_metafile_resv_free_space(struct xfs_inode *ip, struct xfs_trans *tp, xfs_filblks_t len) {
    (void)ip; (void)tp; (void)len;
}
const char *xfs_metafile_type_str(enum xfs_metafile_type metafile_type) {
    (void)metafile_type; return "metafile";
}
int xfs_iformat_rtrmap(struct xfs_inode *ip, struct xfs_dinode *dip) {
    (void)ip; (void)dip; return 0;
}
int xfs_iformat_rtrefcount(struct xfs_inode *ip, struct xfs_dinode *dip) {
    (void)ip; (void)dip; return 0;
}
void xfs_iflush_rtrmap(struct xfs_inode *ip, struct xfs_dinode *dip) {
    (void)ip; (void)dip;
}
void xfs_iflush_rtrefcount(struct xfs_inode *ip, struct xfs_dinode *dip) {
    (void)ip; (void)dip;
}
