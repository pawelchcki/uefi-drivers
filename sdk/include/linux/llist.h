#ifndef _DDE_LINUX_LLIST_H
#define _DDE_LINUX_LLIST_H
#include "dde_linux_compat.h"

struct llist_node {
    struct llist_node *next;
};

struct llist_head {
    struct llist_node *first;
};

#define LLIST_HEAD_INIT(name) { NULL }
#define LLIST_HEAD(name) struct llist_head name = LLIST_HEAD_INIT(name)

static inline void init_llist_head(struct llist_head *list) {
    if (list) list->first = NULL;
}

static inline bool llist_empty(const struct llist_head *head) {
    return !head || head->first == NULL;
}

static inline bool llist_add(struct llist_node *new_node, struct llist_head *head) {
    bool was_empty = (head->first == NULL);
    new_node->next = head->first;
    head->first = new_node;
    return was_empty;
}

static inline struct llist_node *llist_del_all(struct llist_head *head) {
    struct llist_node *first = head ? head->first : NULL;
    if (head) head->first = NULL;
    return first;
}

static inline struct llist_node *llist_del_first(struct llist_head *head) {
    if (!head || !head->first) return NULL;
    struct llist_node *entry = head->first;
    head->first = entry->next;
    return entry;
}

static inline struct llist_node *llist_reverse_order(struct llist_node *head) {
    struct llist_node *new_head = NULL;
    while (head) {
        struct llist_node *tmp = head;
        head = head->next;
        tmp->next = new_head;
        new_head = tmp;
    }
    return new_head;
}

#define llist_entry(ptr, type, member) container_of(ptr, type, member)
#define llist_for_each_entry(pos, node, member) \
    for ((pos) = llist_entry((node), typeof(*(pos)), member); \
         member_address_is_nonnull(pos, member); \
         (pos) = llist_entry((pos)->member.next, typeof(*(pos)), member))
#define llist_for_each_entry_safe(pos, n, node, member) \
    for (pos = (node) ? llist_entry((node), typeof(*pos), member) : NULL; \
         pos && ({ n = pos->member.next ? llist_entry(pos->member.next, typeof(*pos), member) : NULL; 1; }); \
         pos = n)
#endif
