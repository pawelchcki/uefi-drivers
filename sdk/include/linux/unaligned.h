#include "dde_linux_compat.h"
#ifndef DDE_UNALIGNED_BE64_H
#define DDE_UNALIGNED_BE64_H
static inline u64 get_unaligned_be64(const void *p) {
    u64 v;
    __builtin_memcpy(&v, p, 8);
    return swab64(v);
}
static inline void put_unaligned_be64(u64 v, void *p) {
    v = swab64(v);
    __builtin_memcpy(p, &v, 8);
}
#endif
