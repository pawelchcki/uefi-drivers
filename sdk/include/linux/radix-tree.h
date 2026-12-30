#ifdef DDE_BTRFS_MODULE
#include <dde_vfs.h>
#else
#ifndef _DDE_LINUX_RADIX_TREE_H
#define _DDE_LINUX_RADIX_TREE_H
#include "dde_linux_compat.h"

struct dde_rt_slot {
    unsigned long index;
    void *item;
    unsigned int tags;
};

struct radix_tree_root {
    struct dde_rt_slot *slots;
    size_t count;
    size_t cap;
};

struct radix_tree_iter {
    unsigned long index;
    unsigned long next_index;
    unsigned long tags;
};

#define INIT_RADIX_TREE(root, mask) do { \
    (void)(mask); \
    memset((root), 0, sizeof(*(root))); \
} while (0)

static inline bool radix_tree_empty(const struct radix_tree_root *root) {
    return !root || root->count == 0;
}

static inline int radix_tree_preload(gfp_t gfp) { (void)gfp; return 0; }
static inline int radix_tree_maybe_preload(gfp_t gfp) { (void)gfp; return 0; }
static inline void radix_tree_preload_end(void) {}

static inline void *radix_tree_lookup(const struct radix_tree_root *root, unsigned long index) {
    if (!root || !root->slots) return NULL;
    for (size_t i = 0; i < root->count; i++) {
        if (root->slots[i].index == index) return root->slots[i].item;
        if (root->slots[i].index > index) break;
    }
    return NULL;
}

static inline int radix_tree_insert(struct radix_tree_root *root, unsigned long index, void *item) {
    if (!root) return -EINVAL;
    size_t pos = 0;
    while (pos < root->count && root->slots[pos].index < index) pos++;
    if (pos < root->count && root->slots[pos].index == index) return -EEXIST;
    if (root->count == root->cap) {
        size_t ncap = root->cap ? (root->cap * 2u) : 16u;
        struct dde_rt_slot *ns = (struct dde_rt_slot *)kmalloc(ncap * sizeof(*ns), GFP_KERNEL);
        if (!ns) return -ENOMEM;
        if (root->slots) {
            memcpy(ns, root->slots, root->count * sizeof(*ns));
            kfree(root->slots);
        }
        root->slots = ns;
        root->cap = ncap;
    }
    if (pos < root->count) {
        memmove(&root->slots[pos + 1], &root->slots[pos], (root->count - pos) * sizeof(*root->slots));
    }
    root->slots[pos].index = index;
    root->slots[pos].item = item;
    root->slots[pos].tags = 0;
    root->count++;
    return 0;
}

static inline void *radix_tree_delete(struct radix_tree_root *root, unsigned long index) {
    if (!root || !root->slots) return NULL;
    for (size_t i = 0; i < root->count; i++) {
        if (root->slots[i].index == index) {
            void *old = root->slots[i].item;
            if (i + 1 < root->count) {
                memmove(&root->slots[i], &root->slots[i + 1],
                        (root->count - i - 1u) * sizeof(*root->slots));
            }
            root->count--;
            if (root->count == 0) {
                kfree(root->slots);
                root->slots = NULL;
                root->cap = 0;
            }
            return old;
        }
        if (root->slots[i].index > index) break;
    }
    return NULL;
}

static inline void *radix_tree_tag_set(struct radix_tree_root *root,
                                       unsigned long index, unsigned int tag) {
    if (!root || !root->slots || tag >= 32u) return NULL;
    for (size_t i = 0; i < root->count; i++) {
        if (root->slots[i].index == index) {
            root->slots[i].tags |= (1u << tag);
            return root->slots[i].item;
        }
        if (root->slots[i].index > index) break;
    }
    return NULL;
}

static inline void *radix_tree_tag_clear(struct radix_tree_root *root,
                                         unsigned long index, unsigned int tag) {
    if (!root || !root->slots || tag >= 32u) return NULL;
    for (size_t i = 0; i < root->count; i++) {
        if (root->slots[i].index == index) {
            root->slots[i].tags &= ~(1u << tag);
            return root->slots[i].item;
        }
        if (root->slots[i].index > index) break;
    }
    return NULL;
}

static inline int radix_tree_tag_get(const struct radix_tree_root *root,
                                     unsigned long index, unsigned int tag) {
    if (!root || !root->slots || tag >= 32u) return 0;
    for (size_t i = 0; i < root->count; i++) {
        if (root->slots[i].index == index) {
            return (root->slots[i].tags & (1u << tag)) ? 1 : 0;
        }
        if (root->slots[i].index > index) break;
    }
    return 0;
}

static inline int radix_tree_tagged(const struct radix_tree_root *root, unsigned int tag) {
    if (!root || !root->slots || tag >= 32u) return 0;
    for (size_t i = 0; i < root->count; i++) {
        if (root->slots[i].tags & (1u << tag)) return 1;
    }
    return 0;
}

static inline unsigned int radix_tree_gang_lookup(const struct radix_tree_root *root,
                                                  void **results,
                                                  unsigned long first_index,
                                                  unsigned int max_items) {
    if (!root || !root->slots || !results || max_items == 0) return 0;
    unsigned int found = 0;
    for (size_t i = 0; i < root->count && found < max_items; i++) {
        if (root->slots[i].index >= first_index) {
            results[found++] = root->slots[i].item;
        }
    }
    return found;
}

static inline unsigned int radix_tree_gang_lookup_tag(const struct radix_tree_root *root,
                                                      void **results,
                                                      unsigned long first_index,
                                                      unsigned int max_items,
                                                      unsigned int tag) {
    if (!root || !root->slots || !results || max_items == 0 || tag >= 32u) return 0;
    unsigned int found = 0;
    for (size_t i = 0; i < root->count && found < max_items; i++) {
        if (root->slots[i].index >= first_index && (root->slots[i].tags & (1u << tag))) {
            results[found++] = root->slots[i].item;
        }
    }
    return found;
}
#endif
#endif
