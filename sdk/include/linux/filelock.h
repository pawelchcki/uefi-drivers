#ifndef _DDE_LINUX_FILELOCK_H
#define _DDE_LINUX_FILELOCK_H
#include "dde_vfs.h"

static inline int break_lease(struct inode *inode, unsigned int mode) {
    (void)inode; (void)mode; return 0;
}
static inline int break_layout(struct inode *inode, bool wait) {
    (void)inode; (void)wait; return 0;
}
static inline int break_deleg(struct inode *inode, unsigned int mode) {
    (void)inode; (void)mode; return 0;
}
#endif
