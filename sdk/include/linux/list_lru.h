#ifndef _DDE_LINUX_LIST_LRU_H
#define _DDE_LINUX_LIST_LRU_H
#include "dde_vfs.h"

enum lru_status {
    LRU_REMOVED = 0,
    LRU_REMOVED_RETRY,
    LRU_ROTATE,
    LRU_SKIP,
    LRU_RETRY,
    LRU_STOP,
};

struct list_lru_one {
    struct list_head list;
    long nr_items;
};

struct list_lru {
    struct list_lru_one node;
};

typedef enum lru_status (*list_lru_walk_cb)(struct list_head *item,
                                            struct list_lru_one *list,
                                            void *cb_arg);

static inline int list_lru_init(struct list_lru *lru) {
    if (!lru) return -EINVAL;
    INIT_LIST_HEAD(&lru->node.list);
    lru->node.nr_items = 0;
    return 0;
}

static inline void list_lru_destroy(struct list_lru *lru) {
    if (!lru) return;
    INIT_LIST_HEAD(&lru->node.list);
    lru->node.nr_items = 0;
}

static inline bool list_lru_add_obj(struct list_lru *lru, struct list_head *item) {
    if (!lru || !item || !list_empty(item)) return false;
    list_add_tail(item, &lru->node.list);
    lru->node.nr_items++;
    return true;
}

static inline bool list_lru_del_obj(struct list_lru *lru, struct list_head *item) {
    if (!lru || !item || list_empty(item)) return false;
    list_del_init(item);
    if (lru->node.nr_items > 0) lru->node.nr_items--;
    return true;
}

static inline void list_lru_isolate(struct list_lru_one *list, struct list_head *item) {
    if (!list || !item) return;
    list_del_init(item);
    if (list->nr_items > 0) list->nr_items--;
}

static inline void list_lru_isolate_move(struct list_lru_one *list,
                                         struct list_head *item,
                                         struct list_head *head) {
    if (!list || !item || !head) return;
    list_move(item, head);
    if (list->nr_items > 0) list->nr_items--;
}

static inline unsigned long list_lru_count(struct list_lru *lru) {
    return (lru && lru->node.nr_items > 0) ? (unsigned long)lru->node.nr_items : 0UL;
}

static inline unsigned long list_lru_shrink_count(struct list_lru *lru,
                                                  struct shrink_control *sc) {
    (void)sc;
    return list_lru_count(lru);
}

static inline unsigned long list_lru_walk(struct list_lru *lru,
                                          list_lru_walk_cb isolate,
                                          void *cb_arg,
                                          unsigned long nr_to_walk) {
    if (!lru || !isolate) return 0;
    unsigned long isolated = 0;
    struct list_head *pos, *tmp;
    list_for_each_safe(pos, tmp, &lru->node.list) {
        if (nr_to_walk == 0) break;
        nr_to_walk--;
        enum lru_status ret = isolate(pos, &lru->node, cb_arg);
        if (ret == LRU_REMOVED || ret == LRU_REMOVED_RETRY) {
            isolated++;
        } else if (ret == LRU_ROTATE) {
            list_move_tail(pos, &lru->node.list);
        } else if (ret == LRU_STOP) {
            break;
        }
    }
    return isolated;
}

static inline unsigned long list_lru_shrink_walk(struct list_lru *lru,
                                                 struct shrink_control *sc,
                                                 list_lru_walk_cb isolate,
                                                 void *cb_arg) {
    unsigned long nr = sc ? sc->nr_to_scan : 0;
    return list_lru_walk(lru, isolate, cb_arg, nr);
}
#endif
