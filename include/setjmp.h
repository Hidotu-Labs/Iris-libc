#ifndef IRIS_SETJMP_H
#define IRIS_SETJMP_H

#include <stdint.h>

#if defined(__x86_64__)
typedef uint64_t jmp_buf[8];
#elif defined(__aarch64__)
typedef uint64_t jmp_buf[22];
#else
#error "Iris setjmp.h currently supports x86-64 and AArch64"
#endif

__attribute__((returns_twice)) int setjmp(jmp_buf environment);
_Noreturn void longjmp(jmp_buf environment, int value);

#endif
