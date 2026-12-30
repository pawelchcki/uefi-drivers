/* SPDX-License-Identifier: MIT OR Apache-2.0
 * Minimal fscrypt no-op stubs (CONFIG_FS_ENCRYPTION disabled).
 */
#ifndef DDE_LINUX_FSCRYPT_H
#define DDE_LINUX_FSCRYPT_H

#include "dde_vfs.h"

struct fscrypt_str {
    unsigned char *name;
    u32 len;
};
#define FSTR_INIT(n, l) { .name = (unsigned char *)(n), .len = (l) }

struct fscrypt_name {
    const struct qstr *usr_fname;
    struct fscrypt_str disk_name;
    u32 hash;
    u32 minor_hash;
    struct fscrypt_str crypto_buf;
    bool is_nokey_name;
};
#define FSTR_TO_QSTR(f) QSTR_LEN((const char *)(f)->name, (f)->len)

struct fscrypt_dummy_policy {
    const void *policy;
};

struct fscrypt_operations {
    unsigned int flags;
    const char *key_prefix;
    int (*get_context)(struct inode *, void *, size_t);
    int (*set_context)(struct inode *, const void *, size_t, void *);
    bool (*has_stable_inodes)(struct super_block *sb);
    void (*get_ino_and_lblk_bits)(struct super_block *sb, int *ino_bits_ret, int *lblk_bits_ret);
    bool (*inline_crypt_enabled)(struct super_block *sb);
    struct block_device **(*get_devices)(struct super_block *sb, unsigned int *num_devs);
};

static inline bool fscrypt_has_encryption_key(const struct inode *i) { (void)i; return false; }
static inline bool fscrypt_is_nokey_name(const struct dentry *d) { (void)d; return false; }
static inline int  fscrypt_prepare_lookup(struct inode *dir, struct dentry *dentry, struct fscrypt_name *fname) {
    memset(fname, 0, sizeof(*fname));
    fname->usr_fname = &dentry->d_name;
    fname->disk_name.name = (unsigned char *)dentry->d_name.name;
    fname->disk_name.len = dentry->d_name.len;
    return 0;
}
static inline int  fscrypt_setup_filename(struct inode *dir, const struct qstr *iname, int lookup, struct fscrypt_name *fname) {
    (void)dir; (void)lookup;
    memset(fname, 0, sizeof(*fname));
    fname->usr_fname = iname;
    fname->disk_name.name = (unsigned char *)iname->name;
    fname->disk_name.len = iname->len;
    return 0;
}
static inline void fscrypt_free_filename(struct fscrypt_name *fname) { (void)fname; }
static inline int  fscrypt_fname_alloc_buffer(u32 max_encrypted_len, struct fscrypt_str *crypto_str) {
    crypto_str->name = (unsigned char *)kmalloc(max_encrypted_len + 1, GFP_KERNEL);
    crypto_str->len = max_encrypted_len;
    return crypto_str->name ? 0 : -ENOMEM;
}
static inline void fscrypt_fname_free_buffer(struct fscrypt_str *crypto_str) {
    if (crypto_str) { kfree(crypto_str->name); crypto_str->name = NULL; }
}
static inline int  fscrypt_fname_disk_to_usr(const struct inode *inode, u32 hash, u32 minor_hash,
                                             const struct fscrypt_str *iname, struct fscrypt_str *oname) {
    (void)inode; (void)hash; (void)minor_hash;
    memcpy(oname->name, iname->name, iname->len);
    oname->len = iname->len;
    return 0;
}
static inline bool fscrypt_match_name(const struct fscrypt_name *fname, const u8 *de_name, u32 de_name_len) {
    return fname->disk_name.len == de_name_len && memcmp(fname->disk_name.name, de_name, de_name_len) == 0;
}
static inline int  fscrypt_file_open(struct inode *inode, struct file *filp) { (void)inode; (void)filp; return 0; }
static inline int  fscrypt_get_encryption_info(struct inode *inode, bool allow_unsupported) {
    (void)inode; (void)allow_unsupported; return 0;
}
static inline void fscrypt_put_encryption_info(struct inode *inode) { (void)inode; }
static inline void fscrypt_free_inode(struct inode *inode) { (void)inode; }
static inline int  fscrypt_drop_inode(struct inode *inode) { (void)inode; return 0; }
static inline int  fscrypt_decrypt_bio(struct bio *bio) { (void)bio; return 0; }
static inline void fscrypt_set_bio_crypt_ctx(struct bio *bio, const struct inode *i, u64 lblk, gfp_t g) {
    (void)bio; (void)i; (void)lblk; (void)g;
}
static inline bool fscrypt_inode_uses_fs_layer_crypto(const struct inode *i) { (void)i; return false; }
static inline bool fscrypt_inode_uses_inline_crypto(const struct inode *i) { (void)i; return false; }
static inline bool fscrypt_mergeable_bio(struct bio *b, const struct inode *i, u64 blk) { (void)b; (void)i; (void)blk; return true; }
static inline const char *fscrypt_get_symlink(struct inode *i, const void *caddr, unsigned int max_size, struct delayed_call *done) {
    (void)i; (void)caddr; (void)max_size; (void)done; return ERR_PTR(-EOPNOTSUPP);
}
static inline int  fscrypt_symlink_getattr(const struct path *p, struct kstat *st) { (void)p; (void)st; return 0; }
static inline void fscrypt_free_dummy_policy(struct fscrypt_dummy_policy *p) { (void)p; }
static inline bool fscrypt_is_dummy_policy_set(const struct fscrypt_dummy_policy *p) { (void)p; return false; }
static inline bool fscrypt_dummy_policies_equal(const struct fscrypt_dummy_policy *a, const struct fscrypt_dummy_policy *b) {
    (void)a; (void)b; return true;
}
static inline void fscrypt_show_test_dummy_encryption(struct seq_file *seq, char sep, struct super_block *sb) {
    (void)seq; (void)sep; (void)sb;
}
static inline int  fscrypt_parse_test_dummy_encryption(const struct fs_parameter *param, struct fscrypt_dummy_policy *p) {
    (void)param; (void)p; return -EINVAL;
}
static inline bool fscrypt_dio_supported(struct inode *i) { (void)i; return true; }
static inline u64 fscrypt_fname_siphash(const struct inode *dir, const struct qstr *name) {
    (void)dir; (void)name; return 0;
}
static inline int  fscrypt_prepare_readdir(struct inode *dir) { (void)dir; return 0; }
static inline void fscrypt_enqueue_decrypt_work(struct work_struct *w) { (void)w; }
static inline int  fscrypt_prepare_new_inode(struct inode *dir, struct inode *inode, bool *enc) {
    (void)dir; (void)inode; if (enc) *enc = false; return 0;
}
static inline int  fscrypt_set_context(struct inode *inode, void *fs_data) { (void)inode; (void)fs_data; return 0; }
static inline int  fscrypt_prepare_setattr(struct dentry *d, struct iattr *a) { (void)d; (void)a; return 0; }
static inline int  fscrypt_prepare_symlink(struct inode *dir, const char *t, unsigned int l, unsigned int max, struct fscrypt_str *ds) {
    (void)dir; (void)t; (void)l; (void)max; (void)ds; return -EROFS;
}
static inline int  fscrypt_encrypt_symlink(struct inode *inode, const char *t, unsigned int l, struct fscrypt_str *ds) {
    (void)inode; (void)t; (void)l; (void)ds; return -EROFS;
}
static inline int  fscrypt_prepare_link(struct dentry *old, struct inode *dir, struct dentry *d) {
    (void)old; (void)dir; (void)d; return -EROFS;
}
static inline int  fscrypt_prepare_rename(struct inode *od, struct dentry *o, struct inode *nd, struct dentry *n, unsigned int f) {
    (void)od; (void)o; (void)nd; (void)n; (void)f; return -EROFS;
}
static inline int  fscrypt_ioctl_set_policy(struct file *f, const void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline int  fscrypt_ioctl_get_policy(struct file *f, void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline int  fscrypt_ioctl_get_policy_ex(struct file *f, void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline int  fscrypt_ioctl_add_key(struct file *f, void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline int  fscrypt_ioctl_remove_key(struct file *f, void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline int  fscrypt_ioctl_remove_key_all_users(struct file *f, void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline int  fscrypt_ioctl_get_key_status(struct file *f, void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline int  fscrypt_ioctl_get_nonce(struct file *f, void *arg) { (void)f; (void)arg; return -EOPNOTSUPP; }
static inline bool fscrypt_has_permitted_context(struct inode *parent, struct inode *child) { (void)parent; (void)child; return true; }
static inline int  fscrypt_d_revalidate(struct inode *dir, const struct qstr *name, struct dentry *dentry, unsigned int flags) {
    (void)dir; (void)name; (void)dentry; (void)flags; return 1;
}
static inline int  fscrypt_limit_io_blocks(const struct inode *i, u64 lblk, unsigned int nr) { (void)i; (void)lblk; return (int)nr; }
static inline struct folio *fscrypt_pagecache_folio(struct folio *f) { return f; }
static inline bool fscrypt_is_bounce_folio(struct folio *f) { (void)f; return false; }
static inline void fscrypt_free_bounce_page(struct page *p) { (void)p; }
static inline int  fscrypt_decrypt_pagecache_blocks(struct folio *f, size_t len, size_t offs) { (void)f; (void)len; (void)offs; return 0; }
static inline struct page *fscrypt_encrypt_pagecache_blocks(struct folio *f, size_t len, size_t offs, gfp_t g) {
    (void)f; (void)len; (void)offs; (void)g; return ERR_PTR(-EOPNOTSUPP);
}
static inline int  fscrypt_zeroout_range(const struct inode *i, pgoff_t lblk, sector_t pblk, unsigned int len) {
    (void)i; (void)lblk; (void)pblk; (void)len; return -EROFS;
}
static inline void fscrypt_set_bio_crypt_ctx_bh(struct bio *bio, const struct buffer_head *bh, gfp_t g) {
    (void)bio; (void)bh; (void)g;
}
static inline bool fscrypt_mergeable_bio_bh(struct bio *bio, const struct buffer_head *bh) {
    (void)bio; (void)bh; return true;
}

#endif /* DDE_LINUX_FSCRYPT_H */
