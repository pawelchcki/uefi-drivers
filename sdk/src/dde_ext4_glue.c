/* SPDX-License-Identifier: GPL-2.0
 *
 * Thin read-only glue for upstream Linux fs/ext4 in UEFI DDE.
 * Stubs write-only, online-resize, sysfs, ioctl, defrag, orphan, MMP,
 * and fast-commit subsystems that are unreachable under SB_RDONLY mounts.
 */
#include "ext4.h"
#include "xattr.h"

/* ---- ialloc.c read-only helpers ---- */
void ext4_end_bitmap_read(struct buffer_head *bh, int uptodate) {
    if (!bh) return;
    if (uptodate) {
        set_buffer_uptodate(bh);
        set_buffer_verified(bh);
    } else {
        clear_buffer_uptodate(bh);
    }
    unlock_buffer(bh);
    put_bh(bh);
}

void ext4_mark_bitmap_end(int start_bit, int end_bit, char *bitmap) {
    (void)start_bit; (void)end_bit; (void)bitmap;
}

unsigned long ext4_count_free_inodes(struct super_block *sb) {
    (void)sb; return 0;
}

unsigned long ext4_count_dirs(struct super_block *sb) {
    (void)sb; return 0;
}

struct inode *__ext4_new_inode(struct mnt_idmap *idmap, handle_t *handle,
                               struct inode *dir, umode_t mode,
                               const struct qstr *qstr, __u32 goal,
                               uid_t *owner, __u32 i_flags, int handle_type,
                               unsigned int line_no, int nblocks) {
    (void)idmap; (void)handle; (void)dir; (void)mode; (void)qstr;
    (void)goal; (void)owner; (void)i_flags; (void)handle_type;
    (void)line_no; (void)nblocks;
    return ERR_PTR(-EROFS);
}

void ext4_free_inode(handle_t *handle, struct inode *inode) {
    (void)handle; (void)inode;
}

/* ---- mballoc.c write-only allocator stubs ---- */
int __init ext4_init_mballoc(void) { return 0; }
void ext4_exit_mballoc(void) {}
int ext4_mb_init(struct super_block *sb) { (void)sb; return 0; }
void ext4_mb_release(struct super_block *sb) { (void)sb; }
void ext4_discard_preallocations(struct inode *inode) { (void)inode; }
ext4_fsblk_t ext4_mb_new_blocks(handle_t *handle, struct ext4_allocation_request *ar, int *errp) {
    (void)handle; (void)ar;
    if (errp) *errp = -EROFS;
    return 0;
}
void ext4_free_blocks(handle_t *handle, struct inode *inode, struct buffer_head *bh,
                      ext4_fsblk_t block, unsigned long count, int flags) {
    (void)handle; (void)inode; (void)bh; (void)block; (void)count; (void)flags;
}
void ext4_process_freed_data(struct super_block *sb, tid_t commit_tid) {
    (void)sb; (void)commit_tid;
}
void ext4_mb_mark_bb(struct super_block *sb, ext4_fsblk_t block, int len, bool state) {
    (void)sb; (void)block; (void)len; (void)state;
}

/* ---- fast_commit.c stubs ---- */
int __init ext4_fc_init_dentry_cache(void) { return 0; }
void ext4_fc_destroy_dentry_cache(void) {}
void ext4_fc_init(struct super_block *sb, journal_t *journal) { (void)sb; (void)journal; }
void ext4_fc_init_inode(struct inode *inode) {
    if (!inode) return;
    struct ext4_inode_info *ei = EXT4_I(inode);
    INIT_LIST_HEAD(&ei->i_fc_list);
    INIT_LIST_HEAD(&ei->i_fc_dilist);
    init_waitqueue_head(&ei->i_fc_wait);
}
void ext4_fc_track_range(handle_t *h, struct inode *i, ext4_lblk_t s, ext4_lblk_t e) {
    (void)h; (void)i; (void)s; (void)e;
}
void ext4_fc_track_unlink(handle_t *h, struct dentry *d) { (void)h; (void)d; }
void ext4_fc_track_inode(handle_t *h, struct inode *i) { (void)h; (void)i; }
void ext4_fc_mark_ineligible(struct super_block *sb, int reason, handle_t *h) {
    (void)sb; (void)reason; (void)h;
}
void ext4_fc_del(struct inode *inode) { (void)inode; }
void ext4_fc_replay_cleanup(struct super_block *sb) { (void)sb; }
int ext4_fc_commit(journal_t *journal, tid_t commit_tid) {
    (void)journal; (void)commit_tid; return 0;
}
int ext4_fc_record_regions(struct super_block *sb, int ino, ext4_lblk_t lblk,
                           ext4_fsblk_t pblk, int len, int replay) {
    (void)sb; (void)ino; (void)lblk; (void)pblk; (void)len; (void)replay; return 0;
}

/* ---- orphan.c / mmp.c / sysfs.c / fsync.c / ioctl.c / resize.c stubs ---- */
int ext4_init_orphan_info(struct super_block *sb) { (void)sb; return 0; }
void ext4_release_orphan_info(struct super_block *sb) { (void)sb; }
int ext4_orphan_add(handle_t *handle, struct inode *inode) { (void)handle; (void)inode; return 0; }
int ext4_orphan_del(handle_t *handle, struct inode *inode) { (void)handle; (void)inode; return 0; }
void ext4_orphan_cleanup(struct super_block *sb, struct ext4_super_block *es) { (void)sb; (void)es; }
int ext4_orphan_file_empty(struct super_block *sb) { (void)sb; return 1; }
void ext4_orphan_file_block_trigger(struct jbd2_buffer_trigger_type *triggers,
                                    struct buffer_head *bh, void *data, size_t size) {
    (void)triggers; (void)bh; (void)data; (void)size;
}

int ext4_multi_mount_protect(struct super_block *sb, ext4_fsblk_t mmp_block) {
    (void)sb; (void)mmp_block; return 0;
}
void ext4_stop_mmpd(struct ext4_sb_info *sbi) { (void)sbi; }

int __init ext4_init_sysfs(void) { return 0; }
void ext4_exit_sysfs(void) {}
int ext4_register_sysfs(struct super_block *sb) { (void)sb; return 0; }
void ext4_unregister_sysfs(struct super_block *sb) { (void)sb; }
void ext4_notify_error_sysfs(struct ext4_sb_info *sbi) { (void)sbi; }

int ext4_sync_file(struct file *file, loff_t start, loff_t end, int datasync) {
    (void)file; (void)start; (void)end; (void)datasync; return 0;
}
long ext4_ioctl(struct file *filp, unsigned int cmd, unsigned long arg) {
    (void)filp; (void)cmd; (void)arg; return -EOPNOTSUPP;
}
int ext4_fileattr_get(struct dentry *dentry, struct file_kattr *fa) {
    (void)dentry; (void)fa; return -EOPNOTSUPP;
}
int ext4_fileattr_set(struct mnt_idmap *idmap, struct dentry *dentry, struct file_kattr *fa) {
    (void)idmap; (void)dentry; (void)fa; return -EROFS;
}
int ext4_update_overhead(struct super_block *sb, bool force) {
    (void)sb; (void)force; return 0;
}
int ext4_force_shutdown(struct super_block *sb, u32 flags) {
    (void)sb; (void)flags; return 0;
}
void ext4_kvfree_array_rcu(void *to_free) {
    kvfree(to_free);
}

/* ---- xattr handlers ---- */
const struct xattr_handler ext4_xattr_user_handler = { .prefix = "user." };
const struct xattr_handler ext4_xattr_trusted_handler = { .prefix = "trusted." };
const struct xattr_handler ext4_xattr_hurd_handler = { .prefix = "gnu." };
