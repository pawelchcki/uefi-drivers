#ifndef _DDE_LINUX_PERCPU_H
#define _DDE_LINUX_PERCPU_H
#include "dde_linux_compat.h"

#ifndef this_cpu_ptr
#define this_cpu_ptr(ptr) (ptr)
#endif
#ifndef this_cpu_inc
#define this_cpu_inc(p)   do { (*(this_cpu_ptr(&(p))))++; } while (0)
#endif
#ifndef this_cpu_dec
#define this_cpu_dec(p)   do { (*(this_cpu_ptr(&(p))))--; } while (0)
#endif
#ifndef this_cpu_add
#define this_cpu_add(p, v) do { (*(this_cpu_ptr(&(p)))) += (v); } while (0)
#endif
#ifndef raw_cpu_ptr
#define raw_cpu_ptr(ptr)  (ptr)
#endif
#ifndef get_cpu_ptr
#define get_cpu_ptr(ptr)  (ptr)
#endif
#ifndef put_cpu_ptr
#define put_cpu_ptr(ptr)  do { (void)(ptr); } while (0)
#endif
#endif
