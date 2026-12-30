/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Minimal JBD2 types and read-only stubs for freestanding Linux ext4.udrv.
 */
#ifndef DDE_LINUX_JBD2_H
#define DDE_LINUX_JBD2_H

#include "dde_vfs.h"

typedef u32 tid_t;

#define JBD2_ABORT       0x002u
#define JBD2_UNMOUNT     0x001u
#define JBD2_ACK_ERR     0x004u
#define JBD2_FLUSHED     0x008u
#define JBD2_LOADED      0x010u
#define JBD2_BARRIER     0x020u
#define JBD2_ABORT_ON_SYNCDATA_ERR 0x040u
#define JBD2_REC_ERR     0x080u
#define JBD2_CYCLE_RECORD 0x100u
#define JBD2_FAST_COMMIT_ONGOING 0x200u
#define JBD2_FULL_COMMIT_ONGOING 0x400u
#define JBD2_JOURNAL_FLUSH_DISCARD 0x0001u
#define JBD2_JOURNAL_FLUSH_ZEROOUT 0x0002u
#define JBD2_FEATURE_INCOMPAT_REVOKE       0x00000001u
#define JBD2_FEATURE_INCOMPAT_64BIT        0x00000002u
#define JBD2_FEATURE_INCOMPAT_ASYNC_COMMIT 0x00000004u
#define JBD2_FEATURE_INCOMPAT_CSUM_V2      0x00000008u
#define JBD2_FEATURE_INCOMPAT_CSUM_V3      0x00000010u
#define JBD2_FEATURE_INCOMPAT_FAST_COMMIT  0x00000020u
#define JBD2_FEATURE_COMPAT_CHECKSUM       0x00000001u
#define JBD2_MIN_JOURNAL_BLOCKS            1024u
#define JBD2_DEFAULT_MAX_COMMIT_AGE        5u

#define JBD2_MAGIC_NUMBER 0xc03b3998U
#define JBD2_SUPERBLOCK_V1 3u
#define JBD2_SUPERBLOCK_V2 4u

struct journal_superblock_s {
    __be32 h_magic;
    __be32 h_blocktype;
    __be32 h_sequence;
    __be32 s_blocksize;
    __be32 s_maxlen;
    __be32 s_first;
    __be32 s_sequence;
    __be32 s_start;
    __be32 s_errno;
    __be32 s_feature_compat;
    __be32 s_feature_incompat;
    __be32 s_feature_ro_compat;
    u8     s_uuid[16];
    __be32 s_nr_users;
};

struct journal_s;
typedef struct journal_s journal_t;
struct jbd2_journal_handle;
typedef struct jbd2_journal_handle handle_t;

struct jbd2_buffer_trigger_type {
    void (*t_frozen)(struct jbd2_buffer_trigger_type *type, struct buffer_head *bh,
                     void *mapped_data, size_t size);
    void (*t_abort)(struct jbd2_buffer_trigger_type *type, struct buffer_head *bh);
};

struct jbd2_inode {
    struct inode *i_vfs_inode;
    unsigned long i_flags;
    loff_t i_dirty_start;
    loff_t i_dirty_end;
    struct transaction_s *i_transaction;
    struct transaction_s *i_next_transaction;
};

#define T_FINISHED 6
typedef struct transaction_s {
    tid_t t_tid;
    int t_state;
    journal_t *t_journal;
    unsigned long t_expires;
    atomic_t t_outstanding_credits;
} transaction_t;

struct jbd2_journal_handle {
    transaction_t *h_transaction;
    journal_t *h_journal;
    int h_err;
    unsigned int h_type;
    unsigned int h_line_no;
    unsigned int h_total_credits;
    unsigned int h_requested_credits;
    unsigned int h_revoke_credits;
    unsigned int h_ref;
    unsigned int h_sync:1;
    unsigned int h_jdata:1;
    unsigned int h_reserved:1;
    unsigned int h_aborted:1;
    unsigned int h_rsv_credits;
    struct jbd2_journal_handle *h_rsv_handle;
};

struct journal_s {
    unsigned long j_flags;
    int j_errno;
    struct super_block *j_private;
    struct block_device *j_dev;
    struct block_device *j_fs_dev;
    struct inode *j_inode;
    unsigned long j_first;
    unsigned long j_last;
    unsigned long j_maxlen;
    unsigned long j_total_len;
    unsigned int j_blocksize;
    unsigned int j_blk_offset;
    unsigned int j_max_transaction_buffers;
    unsigned int j_total_credits;
    unsigned int j_max_batch_time;
    unsigned int j_min_batch_time;
    unsigned long j_commit_interval;
    tid_t j_commit_sequence;
    tid_t j_transaction_sequence;
    tid_t j_commit_request;
    tid_t j_tail_sequence;
    transaction_t *j_running_transaction;
    transaction_t *j_committing_transaction;
    struct task_struct *j_task;
    unsigned long j_fc_first;
    unsigned long j_fc_last;
    unsigned long j_fc_off;
    int j_fc_eligible;
    struct buffer_head *j_sb_buffer;
    struct journal_superblock_s *j_superblock;
    u32 j_csum_seed;
    int (*j_bmap)(journal_t *journal, sector_t *block);
    int (*j_submit_inode_data_buffers)(struct jbd2_inode *jinode);
    int (*j_finish_inode_data_buffers)(struct jbd2_inode *jinode);
    int (*j_fc_replay_callback)(journal_t *journal, struct buffer_head *bh, int pass, int off, tid_t expected_tid);
    void (*j_fc_cleanup_callback)(journal_t *journal, int full, tid_t tid);
    void (*j_commit_callback)(journal_t *journal, transaction_t *commit_transaction);
    struct rw_semaphore j_state_lock;
    struct mutex j_checkpoint_mutex;
    u8 j_uuid[16];
};

static inline int is_journal_aborted(journal_t *journal) { return journal && (journal->j_flags & JBD2_ABORT) != 0; }
static inline int is_handle_aborted(handle_t *handle) { return !handle || handle->h_aborted; }
static inline handle_t *journal_current_handle(void) { return NULL; }
static inline int jbd2_journal_errno(journal_t *j) { return j ? j->j_errno : 0; }
static inline int jbd2_journal_clear_err(journal_t *j) { if (j) j->j_errno = 0; return 0; }
static inline void jbd2_journal_ack_err(journal_t *j) { (void)j; }
static inline void jbd2_journal_abort(journal_t *j, int err) { if (j) { j->j_flags |= JBD2_ABORT; j->j_errno = err; } }
static inline int jbd2_journal_destroy(journal_t *j) { kfree(j); return 0; }
static inline int jbd2_journal_load(journal_t *j) {
    if (!j || !j->j_private) return -EINVAL;
    sector_t blk = 0;
    if (j->j_bmap) {
        int rc = j->j_bmap(j, &blk);
        if (rc != 0) return rc;
    } else if (j->j_blk_offset) {
        blk = (sector_t)j->j_blk_offset;
    } else {
        return -EINVAL;
    }
    struct buffer_head *bh = sb_bread(j->j_private, blk);
    if (!bh) return -EIO;
    const struct journal_superblock_s *jsb = (const struct journal_superblock_s *)bh->b_data;
    u32 magic = be32_to_cpu(jsb->h_magic);
    u32 btype = be32_to_cpu(jsb->h_blocktype);
    u32 start = be32_to_cpu(jsb->s_start);
    brelse(bh);
    if (magic != JBD2_MAGIC_NUMBER || (btype != JBD2_SUPERBLOCK_V1 && btype != JBD2_SUPERBLOCK_V2)) {
        return -EINVAL;
    }
    if (start != 0u) {
        /* Uncommitted journal transactions require write-capable recovery. */
        return -EROFS;
    }
    j->j_flags |= JBD2_LOADED;
    return 0;
}
static inline int jbd2_journal_wipe(journal_t *j, int write) { (void)j; (void)write; return 0; }
static inline int jbd2_journal_flush(journal_t *j, unsigned int flags) { (void)j; (void)flags; return 0; }
static inline void jbd2_journal_lock_updates(journal_t *j) { (void)j; }
static inline void jbd2_journal_unlock_updates(journal_t *j) { (void)j; }
static inline int jbd2_journal_force_commit(journal_t *j) { (void)j; return 0; }
static inline int jbd2_journal_force_commit_nested(journal_t *j) { (void)j; return 0; }
static inline int jbd2_complete_transaction(journal_t *j, tid_t tid) { (void)j; (void)tid; return 0; }
static inline int jbd2_log_start_commit(journal_t *j, tid_t tid) { (void)j; (void)tid; return 0; }
static inline int jbd2_log_wait_commit(journal_t *j, tid_t tid) { (void)j; (void)tid; return 0; }
static inline int jbd2_trans_will_send_data_barrier(journal_t *j, tid_t tid) { (void)j; (void)tid; return 0; }
static inline bool jbd2_journal_has_csum_v2or3(journal_t *j) { (void)j; return false; }
static inline bool jbd2_has_feature_checksum(journal_t *j) { (void)j; return false; }
static inline bool jbd2_has_feature_fast_commit(journal_t *j) { (void)j; return false; }
static inline bool jbd2_has_feature_csum2(journal_t *j) { (void)j; return false; }
static inline bool jbd2_has_feature_csum3(journal_t *j) { (void)j; return false; }
static inline bool jbd2_has_feature_64bit(journal_t *j) { (void)j; return true; }
static inline bool jbd2_has_feature_async_commit(journal_t *j) { (void)j; return false; }
static inline int jbd2_journal_set_features(journal_t *j, unsigned long c, unsigned long ro, unsigned long inc) {
    (void)j; (void)c; (void)ro; (void)inc; return 1;
}
static inline void jbd2_journal_clear_features(journal_t *j, unsigned long c, unsigned long ro, unsigned long inc) {
    (void)j; (void)c; (void)ro; (void)inc;
}
static inline int jbd2_journal_check_used_features(journal_t *j, unsigned long c, unsigned long ro, unsigned long inc) {
    (void)j; (void)c; (void)ro; (void)inc; return 0;
}
static inline int jbd2_journal_check_available_features(journal_t *j, unsigned long c, unsigned long ro, unsigned long inc) {
    (void)j; (void)c; (void)ro; (void)inc; return 1;
}
static inline int jbd2_journal_blocks_per_page(struct inode *inode) { (void)inode; return 1; }
static inline int jbd2_journal_blocks_per_folio(struct inode *inode) { (void)inode; return 1; }
#define BUFFER_TRACE(bh, info) do { } while (0)
struct journal_head {
    struct buffer_head *b_bh;
    int b_jcount;
    void *b_transaction;
    void *b_next_transaction;
};
static inline struct journal_head *bh2jh(struct buffer_head *bh) { (void)bh; return NULL; }
static inline void jbd2_journal_init_jbd_inode(struct jbd2_inode *jinode, struct inode *inode) {
    if (jinode) { memset(jinode, 0, sizeof(*jinode)); jinode->i_vfs_inode = inode; }
}
static inline void jbd2_journal_release_jbd_inode(journal_t *j, struct jbd2_inode *ji) { (void)j; (void)ji; }
static inline int jbd2_journal_inode_ranged_write(handle_t *h, struct jbd2_inode *ji, loff_t s, loff_t l) {
    (void)h; (void)ji; (void)s; (void)l; return 0;
}
static inline int jbd2_journal_inode_ranged_wait(handle_t *h, struct jbd2_inode *ji, loff_t s, loff_t l) {
    (void)h; (void)ji; (void)s; (void)l; return 0;
}
static inline int jbd2_journal_begin_ordered_truncate(journal_t *j, struct jbd2_inode *ji, loff_t s) {
    (void)j; (void)ji; (void)s; return 0;
}
static inline int jbd2_journal_invalidate_folio(journal_t *j, struct folio *f, size_t off, size_t len) {
    (void)j; (void)f; (void)off; (void)len; return 0;
}
static inline int jbd2_journal_try_to_free_buffers(journal_t *j, struct folio *f) { (void)j; (void)f; return 1; }
static inline journal_t *jbd2_journal_init_inode(struct inode *inode) {
    journal_t *j = (journal_t *)kzalloc(sizeof(*j), GFP_KERNEL);
    if (j) { j->j_inode = inode; j->j_blocksize = inode && inode->i_sb ? (unsigned int)inode->i_sb->s_blocksize : 4096u; }
    return j;
}
static inline journal_t *jbd2_journal_init_dev(struct block_device *bdev, struct block_device *fs_dev,
                                               unsigned long long start, int len, int bsize) {
    (void)start; (void)len;
    journal_t *j = (journal_t *)kzalloc(sizeof(*j), GFP_KERNEL);
    if (j) { j->j_dev = bdev; j->j_fs_dev = fs_dev; j->j_blocksize = (unsigned int)bsize; }
    return j;
}
static inline handle_t *jbd2__journal_start(journal_t *j, int nblocks, int rsv, int revoke, gfp_t gfp, unsigned int type, unsigned int line) {
    (void)j; (void)nblocks; (void)rsv; (void)revoke; (void)gfp; (void)type; (void)line; return ERR_PTR(-EROFS);
}
static inline int jbd2_journal_start_reserved(handle_t *h, unsigned int type, unsigned int line) {
    (void)h; (void)type; (void)line; return -EROFS;
}
static inline void jbd2_journal_free_reserved(handle_t *h) { (void)h; }
static inline int jbd2_journal_stop(handle_t *h) { (void)h; return 0; }
static inline int jbd2_journal_get_write_access(handle_t *h, struct buffer_head *bh) { (void)h; (void)bh; return -EROFS; }
static inline int jbd2_journal_get_create_access(handle_t *h, struct buffer_head *bh) { (void)h; (void)bh; return -EROFS; }
static inline int jbd2_journal_dirty_metadata(handle_t *h, struct buffer_head *bh) { (void)h; (void)bh; return -EROFS; }
static inline int jbd2_journal_forget(handle_t *h, struct buffer_head *bh) { (void)h; brelse(bh); return 0; }
static inline int jbd2_journal_revoke(handle_t *h, unsigned long long blk, struct buffer_head *bh) { (void)h; (void)blk; (void)bh; return 0; }
static inline void jbd2_journal_set_triggers(struct buffer_head *bh, struct jbd2_buffer_trigger_type *t) { (void)bh; (void)t; }
static inline int jbd2_journal_extend(handle_t *h, int nblocks, int revoke) { (void)h; (void)nblocks; (void)revoke; return 1; }
static inline int jbd2_journal_restart(handle_t *h, int nblocks, int revoke) { (void)h; (void)nblocks; (void)revoke; return -EROFS; }
static inline int jbd2__journal_restart(handle_t *h, int nblocks, int revoke, gfp_t gfp) { (void)h; (void)nblocks; (void)revoke; (void)gfp; return -EROFS; }
static inline int jbd2_journal_bmap(journal_t *j, unsigned long blocknr, unsigned long long *retp) { (void)j; (void)blocknr; (void)retp; return -EIO; }
static inline int jbd2_journal_update_sb_errno(journal_t *j) { (void)j; return 0; }
static inline int jbd2_journal_start_commit(journal_t *j, tid_t *ptid) { (void)j; if (ptid) *ptid = 0; return 0; }
static inline int jbd2_fc_begin_commit(journal_t *j, tid_t tid) { (void)j; (void)tid; return -EOPNOTSUPP; }
static inline int jbd2_fc_end_commit(journal_t *j) { (void)j; return 0; }
static inline int jbd2_fc_end_commit_fallback(journal_t *j) { (void)j; return 0; }
static inline int jbd2_fc_get_buf(journal_t *j, struct buffer_head **bh) { (void)j; (void)bh; return -EOPNOTSUPP; }
static inline int jbd2_fc_wait_bufs(journal_t *j, int n) { (void)j; (void)n; return 0; }
static inline int jbd2_fc_release_bufs(journal_t *j) { (void)j; return 0; }
static inline int jbd2_submit_inode_data(journal_t *j, struct jbd2_inode *ji) { (void)j; (void)ji; return 0; }
static inline int jbd2_wait_inode_data(journal_t *j, struct jbd2_inode *ji) { (void)j; (void)ji; return 0; }
static inline bool jbd2_transaction_committed(journal_t *j, tid_t tid) { (void)j; (void)tid; return true; }
static inline int jbd2_journal_force_commit_nested_locked(journal_t *j) { (void)j; return 0; }
static inline int jbd2_journal_shrink_checkpoint_list(journal_t *j, unsigned long *nr) { (void)j; (void)nr; return 0; }
static inline int jbd2_inode_cache_init(void) { return 0; }
static inline void jbd2_inode_cache_exit(void) {}
#define jbd2_journal_get_max_txn_bufs(j) 1024u
static inline int jbd2_handle_buffer_credits(handle_t *h) { return h ? (int)h->h_total_credits : 0; }
static inline handle_t *jbd2_journal_start(journal_t *j, int nblocks) { (void)j; (void)nblocks; return ERR_PTR(-EROFS); }
static inline void jbd2_journal_abort_handle(handle_t *handle) { (void)handle; }
static inline struct jbd2_inode *jbd2_alloc_inode(gfp_t gfp) {
    return (struct jbd2_inode *)kzalloc(sizeof(struct jbd2_inode), gfp);
}
static inline void jbd2_free_inode(struct jbd2_inode *jinode) { kfree(jinode); }
static inline tid_t jbd2_get_latest_transaction(journal_t *j) { return j ? j->j_transaction_sequence : 0; }
static inline int jbd2_journal_finish_inode_data_buffers(struct jbd2_inode *ji) { (void)ji; return 0; }
static inline int buffer_jbd(const struct buffer_head *bh) { (void)bh; return 0; }
static inline int buffer_jbddirty(const struct buffer_head *bh) { (void)bh; return 0; }

#endif /* DDE_LINUX_JBD2_H */
