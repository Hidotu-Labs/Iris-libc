#if !defined(__linux__) || !defined(__x86_64__) || defined(__ILP32__)
#error "The shared ABI target requires x86-64 Linux (LP64)"
#endif

#include <elf.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

char **environ;
extern char **__environ __attribute__((alias("environ")));
static const Elf64_auxv_t *auxv;
unsigned long getauxval(unsigned long key)
{
    for (const Elf64_auxv_t *a = auxv; a && a->a_type; ++a)
        if (a->a_type == key) return a->a_un.a_val;
    errno = ENOENT;
    return 0;
}
char *__progname, *__progname_full;
extern char *program_invocation_name __attribute__((alias("__progname_full")));
extern char *program_invocation_short_name __attribute__((alias("__progname")));
static _Thread_local int thread_errno __attribute__((tls_model("initial-exec")));

int *__errno_location(void)
{
    return &thread_errno;
}

_Noreturn void __stack_chk_fail(void)
{
    _exit(134);
}

#ifndef IRIS_STANDALONE
/* ld-linux calls this hook before running constructors. */
void __libc_early_init(_Bool initial) { (void)initial; }
#endif

struct handler {
    void (*fn)(void *);
    void *arg, *dso;
};
static struct handler handlers[64];
static size_t used;

int __cxa_atexit(void (*fn)(void *), void *arg, void *dso)
{
    if (used == sizeof handlers / sizeof handlers[0]) {
        size_t n = 0;
        for (size_t i = 0; i < used; i++)
            if (handlers[i].fn) handlers[n++] = handlers[i];
        if (n == used) return -1;
        used = n;
    }
    handlers[used++] = (struct handler){fn, arg, dso};
    return 0;
}

void __cxa_finalize(void *dso)
{
    for (size_t i = used; i;) {
        struct handler *h = &handlers[--i];
        if (!h->fn || (dso && h->dso != dso)) continue;
        void (*fn)(void *) = h->fn;
        h->fn = NULL;
        fn(h->arg);
        i = used; /* A callback may register more handlers. */
    }
}

static void finalize(void) { __cxa_finalize(NULL); }

typedef void (*initializer)(int, char **, char **);
typedef int (*main_fn)(int, char **, char **);

/* The loader initializes dependencies. Run the executable's own
   constructors here, using its relocated dynamic section. */
static void init_main(int argc, char **argv, char **env)
{
    while (*env) env++;
    const Elf64_Phdr *phdr = NULL;
    size_t count = 0;
    for (const Elf64_auxv_t *a = (const Elf64_auxv_t *)(env+1); a->a_type; a++) {
        if (a->a_type == AT_PHDR) phdr = (const Elf64_Phdr *)a->a_un.a_val;
        if (a->a_type == AT_PHNUM) count = a->a_un.a_val;
    }
    if (!phdr) _exit(127);
    Elf64_Addr base = 0, dynamic = 0;
    for (size_t i = 0; i < count; i++) {
        if (phdr[i].p_type == PT_PHDR) base = (Elf64_Addr)phdr - phdr[i].p_vaddr;
        if (phdr[i].p_type == PT_DYNAMIC) dynamic = phdr[i].p_vaddr;
    }
    if (!dynamic) _exit(127);
    initializer init = NULL, *array = NULL;
    size_t n = 0;
    for (const Elf64_Dyn *d = (const Elf64_Dyn *)(base+dynamic); d->d_tag; d++) {
        if (d->d_tag == DT_INIT) init = (initializer)(base+d->d_un.d_ptr);
        if (d->d_tag == DT_INIT_ARRAY) array = (initializer *)(base+d->d_un.d_ptr);
        if (d->d_tag == DT_INIT_ARRAYSZ) n = d->d_un.d_val / sizeof *array;
    }
    if (init) init(argc, argv, environ);
    for (size_t i = 0; i < n; i++) array[i](argc, argv, environ);
}

extern int __iris_init_vdso(uintptr_t image_address);

static void init_process(int argc, char **argv, char **env)
{
    environ = env;
    __environ = env;
    while (*env) env++;
    auxv = (const Elf64_auxv_t *)(env+1);
    for (const Elf64_auxv_t *a = auxv; a->a_type; ++a) {
        if (a->a_type == AT_SYSINFO_EHDR) {
            (void)__iris_init_vdso(a->a_un.a_val);
            break;
        }
    }
    __progname_full = argc ? argv[0] : "";
    char *slash = strrchr(__progname_full, '/');
    __progname = slash ? slash+1 : __progname_full;
}

static initializer const process_initializer
    __attribute__((used, section(".init_array"))) = init_process;

_Noreturn void iris_start(main_fn main, int argc, char **argv, initializer init,
    void (*fini)(void), void (*rtld_fini)(void), void *stack_end)
{
    (void)fini;
    (void)stack_end;
    if ((rtld_fini && atexit(rtld_fini)) || atexit(finalize))
        _exit(127);
    if (init)
        init(argc, argv, environ);
    else
        init_main(argc, argv, argv + argc + 1);
    exit(main(argc, argv, environ));
}

__asm__(".symver iris_start,__libc_start_main@@GLIBC_2.34");
__asm__(".symver iris_start,__libc_start_main@GLIBC_2.2.5");

void *old_memcpy(void *dst, const void *src, size_t n)
{
    return memmove(dst, src, n);
}
__asm__(".symver old_memcpy,memcpy@GLIBC_2.2.5");
