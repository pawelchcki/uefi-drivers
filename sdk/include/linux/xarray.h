#ifdef DDE_BTRFS_MODULE
#include <dde_vfs.h>
#else
#ifndef _DDE_LINUX_XARRAY_H
#define _DDE_LINUX_XARRAY_H
#include "dde_linux_compat.h"

typedef unsigned int xa_mark_t;
#define XA_MARK_0   ((xa_mark_t)0U)
#define XA_MARK_1   ((xa_mark_t)1U)
#define XA_MARK_2   ((xa_mark_t)2U)
#define XA_PRESENT  ((xa_mark_t)8U)
#define XA_MARK_MAX XA_MARK_2

struct dde_xa_slot {
    unsigned long index;
    void *entry;
    unsigned int marks;
};

struct xarray {
    spinlock_t xa_lock;
    struct dde_xa_slot *slots;
    size_t count;
    size_t cap;
};

static inline void xa_init(struct xarray *xa) {
    if (!xa) return;
    memset(xa, 0, sizeof(*xa));
    spin_lock_init(&xa->xa_lock);
}

static inline void xa_init_flags(struct xarray *xa, gfp_t flags) {
    (void)flags;
    xa_init(xa);
}

static inline void xa_destroy(struct xarray *xa) {
    if (!xa) return;
    if (xa->slots) kfree(xa->slots);
    xa->slots = NULL;
    xa->count = 0;
    xa->cap = 0;
}

static inline void *xa_load(struct xarray *xa, unsigned long index) {
    if (!xa || !xa->slots) return NULL;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->slots[i].index == index) return xa->slots[i].entry;
        if (xa->slots[i].index > index) break;
    }
    return NULL;
}

static inline int xa_insert(struct xarray *xa, unsigned long index, void *entry, gfp_t gfp) {
    if (!xa) return -EINVAL;
    size_t pos = 0;
    while (pos < xa->count && xa->slots[pos].index < index) pos++;
    if (pos < xa->count && xa->slots[pos].index == index) return -EBUSY;
    if (xa->count == xa->cap) {
        size_t ncap = xa->cap ? (xa->cap * 2u) : 16u;
        struct dde_xa_slot *ns = (struct dde_xa_slot *)kmalloc(ncap * sizeof(*ns), gfp);
        if (!ns) return -ENOMEM;
        if (xa->slots) {
            memcpy(ns, xa->slots, xa->count * sizeof(*ns));
            kfree(xa->slots);
        }
        xa->slots = ns;
        xa->cap = ncap;
    }
    if (pos < xa->count) {
        memmove(&xa->slots[pos + 1], &xa->slots[pos], (xa->count - pos) * sizeof(*xa->slots));
    }
    xa->slots[pos].index = index;
    xa->slots[pos].entry = entry;
    xa->slots[pos].marks = 0;
    xa->count++;
    return 0;
}

static inline void *xa_erase(struct xarray *xa, unsigned long index) {
    if (!xa || !xa->slots) return NULL;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->slots[i].index == index) {
            void *old = xa->slots[i].entry;
            if (i + 1 < xa->count) {
                memmove(&xa->slots[i], &xa->slots[i + 1],
                        (xa->count - i - 1u) * sizeof(*xa->slots));
            }
            xa->count--;
            return old;
        }
        if (xa->slots[i].index > index) break;
    }
    return NULL;
}

static inline void xa_set_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    if (!xa || !xa->slots || mark > XA_MARK_MAX) return;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->slots[i].index == index) {
            xa->slots[i].marks |= (1u << mark);
            return;
        }
        if (xa->slots[i].index > index) break;
    }
}

static inline void xa_clear_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    if (!xa || !xa->slots || mark > XA_MARK_MAX) return;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->slots[i].index == index) {
            xa->slots[i].marks &= ~(1u << mark);
            return;
        }
        if (xa->slots[i].index > index) break;
    }
}

static inline bool xa_get_mark(struct xarray *xa, unsigned long index, xa_mark_t mark) {
    if (!xa || !xa->slots || mark > XA_MARK_MAX) return false;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->slots[i].index == index) {
            return (xa->slots[i].marks & (1u << mark)) != 0;
        }
        if (xa->slots[i].index > index) break;
    }
    return false;
}

static inline bool xa_marked(const struct xarray *xa, xa_mark_t mark) {
    if (!xa || !xa->slots || mark > XA_MARK_MAX) return false;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->slots[i].marks & (1u << mark)) return true;
    }
    return false;
}

static inline void *xa_find(struct xarray *xa, unsigned long *indexp,
                            unsigned long max, xa_mark_t filter) {
    if (!xa || !xa->slots || !indexp) return NULL;
    unsigned long start = *indexp;
    for (size_t i = 0; i < xa->count; i++) {
        if (xa->slots[i].index < start) continue;
        if (xa->slots[i].index > max) break;
        if (filter == XA_PRESENT || (filter <= XA_MARK_MAX && (xa->slots[i].marks & (1u << filter)))) {
            *indexp = xa->slots[i].index;
            return xa->slots[i].entry;
        }
    }
    return NULL;
}

static inline bool xa_empty(const struct xarray *xa) {
    return !xa || xa->count == 0;
}

static inline void xa_lock(struct xarray *xa) { (void)xa; }
static inline void xa_unlock(struct xarray *xa) { (void)xa; }
static inline void xa_lock_irq(struct xarray *xa) { (void)xa; }
static inline void xa_unlock_irq(struct xarray *xa) { (void)xa; }

struct xa_state {
    struct xarray *xa;
    unsigned long xa_index;
    size_t __pos;
};

#define XA_STATE(name, array, index) \
    struct xa_state name = { .xa = (array), .xa_index = (index), .__pos = 0 }

static inline void *__dde_xas_next_marked(struct xa_state *xas, unsigned long max, xa_mark_t mark) {
    if (!xas || !xas->xa || !xas->xa->slots) return NULL;
    while (xas->__pos < xas->xa->count) {
        struct dde_xa_slot *s = &xas->xa->slots[xas->__pos++];
        if (s->index < xas->xa_index) continue;
        if (s->index > max) return NULL;
        if (mark == XA_PRESENT || (mark <= XA_MARK_MAX && (s->marks & (1u << mark)))) {
            xas->xa_index = s->index;
            return s->entry;
        }
    }
    return NULL;
}

#define xas_for_each_marked(xas, entry, max, filter) \
    for ((entry) = __dde_xas_next_marked((xas), (max), (filter)); \
         (entry); \
         (entry) = __dde_xas_next_marked((xas), (max), (filter)))
#endif
#endif
