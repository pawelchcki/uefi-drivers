#ifdef DDE_BTRFS_MODULE
#include <dde_vfs.h>
#else
#ifndef _DDE_LINUX_SEMAPHORE_H
#define _DDE_LINUX_SEMAPHORE_H
#include "dde_linux_compat.h"

struct semaphore {
    int count;
};

static inline void sema_init(struct semaphore *sem, int val) {
    if (sem) sem->count = val;
}

static inline void down(struct semaphore *sem) {
    if (!sem) return;
    if (sem->count <= 0) flush_scheduled_work();
    sem->count--;
}

static inline int down_interruptible(struct semaphore *sem) {
    down(sem);
    return 0;
}

static inline int down_killable(struct semaphore *sem) {
    down(sem);
    return 0;
}

static inline int down_trylock(struct semaphore *sem) {
    if (!sem) return 1;
    if (sem->count <= 0) flush_scheduled_work();
    if (sem->count <= 0) return 1;
    sem->count--;
    return 0;
}

static inline void up(struct semaphore *sem) {
    if (sem) sem->count++;
}
#endif
#endif
