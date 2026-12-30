#ifndef _DDE_LINUX_ONCE_LITE_H
#define _DDE_LINUX_ONCE_LITE_H
#include "dde_linux_compat.h"

#define DO_ONCE_LITE_IF(condition, func, ...) ({ \
    bool __ret_do_once = !!(condition);          \
    static bool __already_done = false;          \
    if (__ret_do_once && !__already_done) {      \
        __already_done = true;                   \
        func(__VA_ARGS__);                       \
    }                                            \
    __ret_do_once;                               \
})
#define DO_ONCE_LITE(func, ...) DO_ONCE_LITE_IF(true, func, ##__VA_ARGS__)
#endif
