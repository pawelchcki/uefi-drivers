#ifndef _DDE_LINUX_RHASHTABLE_H
#define _DDE_LINUX_RHASHTABLE_H
#include "dde_linux_compat.h"

struct rhash_head {
    struct rhash_head *next;
};

struct rhashtable;

struct rhashtable_compare_arg {
    struct rhashtable *ht;
    const void *key;
};

struct rhashtable_params {
    u16 nelem_hint;
    u16 key_len;
    u16 key_offset;
    u16 head_offset;
    unsigned int max_size;
    u16 min_size;
    bool automatic_shrinking;
    u32 (*hashfn)(const void *data, u32 len, u32 seed);
    u32 (*obj_hashfn)(const void *data, u32 len, u32 seed);
    int (*obj_cmpfn)(struct rhashtable_compare_arg *arg, const void *obj);
};

struct rhashtable {
    struct rhashtable_params p;
    struct rhash_head **buckets;
    u32 nbuckets;
};

static inline u32 __dde_rhash_bytes(const void *key, u16 len) {
    const u8 *p = (const u8 *)key;
    u32 h = 2166136261u;
    for (u16 i = 0; i < len; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

static inline int rhashtable_init(struct rhashtable *ht,
                                  const struct rhashtable_params *params) {
    if (!ht || !params) return -EINVAL;
    memset(ht, 0, sizeof(*ht));
    ht->p = *params;
    u32 nb = params->min_size ? (u32)params->min_size : 64u;
    /* round up to power of 2 */
    u32 p2 = 64u;
    while (p2 < nb && p2 < 4096u) p2 <<= 1;
    ht->nbuckets = p2;
    ht->buckets = (struct rhash_head **)kcalloc(p2, sizeof(struct rhash_head *), GFP_KERNEL);
    return ht->buckets ? 0 : -ENOMEM;
}

static inline void rhashtable_destroy(struct rhashtable *ht) {
    if (!ht) return;
    if (ht->buckets) {
        kfree(ht->buckets);
        ht->buckets = NULL;
    }
    ht->nbuckets = 0;
}

static inline void *rhashtable_lookup(struct rhashtable *ht,
                                      const void *key,
                                      const struct rhashtable_params params) {
    if (!ht || !ht->buckets || !key || ht->nbuckets == 0) return NULL;
    u32 b = __dde_rhash_bytes(key, params.key_len) & (ht->nbuckets - 1u);
    struct rhashtable_compare_arg arg = { .ht = ht, .key = key };
    for (struct rhash_head *h = ht->buckets[b]; h; h = h->next) {
        void *obj = (char *)h - params.head_offset;
        if (params.obj_cmpfn) {
            if (params.obj_cmpfn(&arg, obj) == 0) return obj;
        } else {
            if (memcmp((const char *)obj + params.key_offset, key, params.key_len) == 0)
                return obj;
        }
    }
    return NULL;
}

static inline void *rhashtable_lookup_fast(struct rhashtable *ht,
                                           const void *key,
                                           const struct rhashtable_params params) {
    return rhashtable_lookup(ht, key, params);
}

static inline void *rhashtable_lookup_get_insert_fast(struct rhashtable *ht,
                                                      struct rhash_head *obj_head,
                                                      const struct rhashtable_params params) {
    if (!ht || !ht->buckets || !obj_head || ht->nbuckets == 0) return ERR_PTR(-EINVAL);
    void *new_obj = (char *)obj_head - params.head_offset;
    const void *key = (const char *)new_obj + params.key_offset;
    u32 b = __dde_rhash_bytes(key, params.key_len) & (ht->nbuckets - 1u);
    for (struct rhash_head *h = ht->buckets[b]; h; h = h->next) {
        void *obj = (char *)h - params.head_offset;
        if (memcmp((const char *)obj + params.key_offset, key, params.key_len) == 0) {
            return obj;
        }
    }
    obj_head->next = ht->buckets[b];
    ht->buckets[b] = obj_head;
    return NULL;
}

static inline int rhashtable_insert_fast(struct rhashtable *ht,
                                         struct rhash_head *obj_head,
                                         const struct rhashtable_params params) {
    void *r = rhashtable_lookup_get_insert_fast(ht, obj_head, params);
    if (IS_ERR(r)) return (int)PTR_ERR(r);
    return r ? -EEXIST : 0;
}

static inline int rhashtable_remove_fast(struct rhashtable *ht,
                                         struct rhash_head *obj_head,
                                         const struct rhashtable_params params) {
    if (!ht || !ht->buckets || !obj_head || ht->nbuckets == 0) return -ENOENT;
    void *obj = (char *)obj_head - params.head_offset;
    const void *key = (const char *)obj + params.key_offset;
    u32 b = __dde_rhash_bytes(key, params.key_len) & (ht->nbuckets - 1u);
    struct rhash_head **pp = &ht->buckets[b];
    while (*pp) {
        if (*pp == obj_head) {
            *pp = obj_head->next;
            obj_head->next = NULL;
            return 0;
        }
        pp = &(*pp)->next;
    }
    return -ENOENT;
}

#ifdef DDE_XFS_MODULE
#include "dde_xfs_compat.h"
#endif
#endif
