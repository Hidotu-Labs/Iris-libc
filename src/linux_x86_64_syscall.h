#ifndef IRIS_LINUX_X86_64_SYSCALL_H
#define IRIS_LINUX_X86_64_SYSCALL_H

/* Only bind the registers that the kernel consumes for each call. */
static inline long linux_syscall0(long number)
{
    long result;

    __asm__ volatile("syscall"
        : "=a"(result)
        : "a"(number)
        : "rcx", "r11", "memory");
    return result;
}

static inline long linux_syscall1(long number, long first)
{
    long result;

    __asm__ volatile("syscall"
        : "=a"(result)
        : "a"(number), "D"(first)
        : "rcx", "r11", "memory");
    return result;
}

static inline long linux_syscall2(long number, long first, long second)
{
    long result;

    __asm__ volatile("syscall"
        : "=a"(result)
        : "a"(number), "D"(first), "S"(second)
        : "rcx", "r11", "memory");
    return result;
}

static inline long linux_syscall3(long number, long first, long second, long third)
{
    long result;

    __asm__ volatile("syscall"
        : "=a"(result)
        : "a"(number), "D"(first), "S"(second), "d"(third)
        : "rcx", "r11", "memory");
    return result;
}

static inline long linux_syscall4(long number, long first, long second, long third, long fourth)
{
    long result;
    register long fourth_argument __asm__("r10") = fourth;

    __asm__ volatile("syscall"
        : "=a"(result)
        : "a"(number), "D"(first), "S"(second), "d"(third), "r"(fourth_argument)
        : "rcx", "r11", "memory");
    return result;
}

static inline long linux_syscall5(long nr, long a, long b, long c, long d, long e)
{
    register long fourth __asm__("r10") = d;
    register long fifth __asm__("r8") = e;
    long result;
    __asm__ volatile("syscall" : "=a"(result)
        : "a"(nr), "D"(a), "S"(b), "d"(c), "r"(fourth), "r"(fifth)
        : "rcx", "r11", "memory");
    return result;
}

#endif
