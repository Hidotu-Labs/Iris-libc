/* Compile with system headers and glibc, never with -Iinclude. */
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

extern void *legacy_copy(void *, const void *, size_t);
__asm__(".symver legacy_copy,memcpy@GLIBC_2.2.5");

static int initialized;
extern char *library_message(const char *arg);

__attribute__((constructor)) static void before(void)
{
    initialized = 1;
    puts("constructor");
}

__attribute__((destructor)) static void after(void)
{
    puts("destructor");
}

static void first(void) { puts("first"); }
static void second(void) { puts("second"); }

int main(int argc, char **argv)
{
    if (!initialized || argc != 2 || atexit(first) || atexit(second))
        return 1;
    if (!getenv("IRIS_LIBRARY") || strcmp(getenv("IRIS_LIBRARY"), "ready"))
        return 7;
    time_t now;
    time_t seconds = time(&now);
    if (seconds <= 0 || seconds != now)
        return 10;
    char *aligned = aligned_alloc(4096, 4096);
    if (!aligned || (uintptr_t)aligned % 4096)
        return 8;
    aligned[4095] = 42;
    aligned = realloc(aligned, 8192);
    if (!aligned || aligned[4095] != 42)
        return 9;
    free(aligned);
    const char *value = getenv("IRIS_PROBE");
    if (!value || strcmp(value, argv[1]))
        return 2;
    size_t n = strlen(value) + 1;
    char *copy = malloc(2 * n);
    if (!copy)
        return 3;
    memcpy(copy, value, n);
    legacy_copy(copy + n, copy, n);
    if (memcmp(copy + n, value, n))
        return 4;
    if (close(-1) != -1 || errno != EBADF)
        return 5;
    printf("main %s %d\n", copy + n, errno);
    free(copy);
    char *message = library_message(argv[1]);
    if (!message)
        return 6;
    puts(message);
    free(message);
    return 23;
}
