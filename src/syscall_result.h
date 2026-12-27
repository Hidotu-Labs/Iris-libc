#ifndef IRIS_SYSCALL_RESULT_H
#define IRIS_SYSCALL_RESULT_H

#include <errno.h>

__attribute__((noinline, cold))
static long syscall_error(long result)
{
    errno = (int)-result;
    return -1;
}

static inline long syscall_result(long result)
{
    if (__builtin_expect((unsigned long)result >= (unsigned long)-4095L, 0)) {
        return syscall_error(result);
    }
    return result;
}

#endif
