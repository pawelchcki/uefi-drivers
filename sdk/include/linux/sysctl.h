#ifndef _DDE_LINUX_SYSCTL_H
#define _DDE_LINUX_SYSCTL_H
#include "dde_linux_compat.h"

struct ctl_table_header { int dummy; };
struct ctl_table {
    const char *procname;
    void *data;
    int maxlen;
    umode_t mode;
    void *proc_handler;
    void *extra1;
    void *extra2;
};
#endif
