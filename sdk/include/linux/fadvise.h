#ifndef _DDE_LINUX_FADVISE_H
#define _DDE_LINUX_FADVISE_H
#include "dde_vfs.h"

#define POSIX_FADV_NORMAL     0
#define POSIX_FADV_RANDOM     1
#define POSIX_FADV_SEQUENTIAL 2
#define POSIX_FADV_WILLNEED   3
#define POSIX_FADV_DONTNEED   4
#define POSIX_FADV_NOREUSE    5

static inline int generic_fadvise(struct file *file, loff_t offset, loff_t len, int advice) {
    (void)file; (void)offset; (void)len; (void)advice;
    return 0;
}
#endif
