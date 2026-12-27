/* Freestanding x86-64 ELF interpreter. No libc, PLT or self-relocations. */
#include "loader.h"
#include "../include/dlfcn.h"
#include <asm/stat.h>
#include <asm/unistd.h>
#include <sys/mman.h>

Object objects[MAX_OBJECTS];
size_t object_count;
Object *loaded[MAX_OBJECTS];
int pending_fd = -1;
Object *initialized[MAX_OBJECTS];
size_t ninit;
static char runtime[PATH_SIZE];
static const char *search;
static int listing;

static size_t length(const char *s)
{
    size_t n = 0;
    while (s[n]) ++n;
    return n;
}

int equal(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

void copy(void *dst, const void *src, size_t n)
{
    for (size_t i = 0; i < n; ++i)
        ((char *)dst)[i] = ((const char *)src)[i];
}

static void print(int fd, const char *s)
{
    os(__NR_write, fd, (long)s, length(s), 0, 0, 0);
}

static _Noreturn void quit(int code)
{
    os(__NR_exit_group, code, 0, 0, 0, 0, 0);
    __builtin_unreachable();
}

_Noreturn void fail(const char *what, const char *detail)
{
    if (recovery) {
        set_error(what, detail);
        __builtin_longjmp(recovery, 1);
    }
    print(2, "ld-iris: ");
    print(2, what);
    print(2, ": ");
    print(2, detail);
    print(2, "\n");
    quit(127);
}

static word map(word at, size_t size, int prot, int flags, int fd, word offset)
{
    long r = os(__NR_mmap, at, size, prot, MAP_PRIVATE | flags, fd, offset);
    if (r < 0 || (at && (word)r != at))
        fail("cannot map ELF segment", loaded[object_count-1]->path);
    return r;
}

static void protect(word start, word end, int prot)
{
    if (end > start && os(__NR_mprotect, start, end-start, prot, 0, 0, 0))
        fail("mprotect failed", "ELF segment");
}

void *address(Object *o, word offset, size_t n, unsigned flags)
{
    for (size_t i = 0; i < o->nph; ++i) {
        const Elf64_Phdr *p = &o->ph[i];
        if (p->p_type == PT_LOAD && (p->p_flags & flags) == flags &&
            n <= p->p_memsz && offset - p->p_vaddr <= p->p_memsz - n)
            return (void *)(o->base + offset);
    }
    fail("invalid ELF address", o->path);
}

word tag(Object *o, long key)
{
    for (const Elf64_Dyn *d = o->dynamic; d->d_tag; ++d)
        if (d->d_tag == key)
            return d->d_un.d_val;
    return 0;
}

const char *string(Object *o, word i)
{
    if (i >= o->strsize)
        fail("invalid string reference", o->path);
    return o->strings + i;
}

static void inspect(Object *o)
{
    for (size_t i = 0; i < o->nph; ++i) {
        const Elf64_Phdr *p = &o->ph[i];
        if (p->p_type == PT_LOAD && (p->p_flags & PF_W) && p->p_memsz >= sizeof(word)) {
            o->write_start = p->p_vaddr;
            o->write_slots = p->p_memsz - sizeof(word) + 1;
        }
        if (p->p_type == PT_DYNAMIC) {
            o->dynamic = address(o, p->p_vaddr, p->p_memsz, PF_R);
            size_t n = p->p_memsz / sizeof(Elf64_Dyn);
            if (!n || o->dynamic[n-1].d_tag)
                fail("unterminated dynamic table", o->path);
        }
        if (p->p_type == PT_TLS)
            o->tls = p;
    }
    if (!o->dynamic || tag(o, DT_REL) || tag(o, DT_TEXTREL) ||
        tag(o, DT_SYMENT) != sizeof(Elf64_Sym))
        fail("unsupported dynamic section", o->path);
    o->strsize = tag(o, DT_STRSZ);
    o->strings = address(o, tag(o, DT_STRTAB), o->strsize, PF_R);
    if (!o->strsize || o->strings[o->strsize-1])
        fail("invalid string table", o->path);
    prepare_symbols(o);
}

static int open_file(const char *path)
{
    return os(__NR_openat, -100, (long)path, 0, 0, 0, 0);
}

/* Reserve the entire span before using MAP_FIXED. Fixed-address programs
   must not replace the interpreter, stack, or another mapped image. */
static void load(Object *o, int fd)
{
    Elf64_Ehdr eh;
    Elf64_Phdr ph[128];
    long size = os(__NR_lseek, fd, 0, 2, 0, 0, 0);
    if (size < (long)sizeof eh ||
        os(__NR_pread64, fd, (long)&eh, sizeof eh, 0, 0, 0) != sizeof eh ||
        eh.e_ident[0] != ELFMAG0 || eh.e_ident[1] != ELFMAG1 ||
        eh.e_ident[2] != ELFMAG2 || eh.e_ident[3] != ELFMAG3 ||
        eh.e_ident[EI_CLASS] != ELFCLASS64 || eh.e_ident[EI_DATA] != ELFDATA2LSB ||
        eh.e_machine != EM_X86_64 || eh.e_phentsize != sizeof(*ph) ||
        !eh.e_phnum || eh.e_phnum > 128 ||
        (eh.e_type != ET_DYN && (o != objects || eh.e_type != ET_EXEC)))
        fail("expected x86-64 dynamic ELF", o->path);
    long bytes = eh.e_phnum * sizeof(*ph);
    if (os(__NR_pread64, fd, (long)ph, bytes, eh.e_phoff, 0, 0) != bytes)
        fail("truncated program headers", o->path);
    word first = UINTPTR_MAX, end = 0, headers = 0;
    for (size_t i = 0; i < eh.e_phnum; ++i) {
        Elf64_Phdr *p = &ph[i];
        if (p->p_type != PT_LOAD) continue;
        if (p->p_vaddr > (1UL<<47) || p->p_memsz > (1UL<<40) ||
            p->p_filesz > p->p_memsz || p->p_offset > (word)size ||
            p->p_filesz > (word)size - p->p_offset ||
            (p->p_vaddr - p->p_offset) % PAGE ||
            (p->p_flags & (PF_W|PF_X)) == (PF_W|PF_X))
            fail("invalid load segment", o->path);
        if (DOWN(p->p_vaddr) < first) first = DOWN(p->p_vaddr);
        if (UP(p->p_vaddr + p->p_memsz) > end) end = UP(p->p_vaddr + p->p_memsz);
        if (!p->p_offset && eh.e_phoff <= p->p_filesz &&
            (word)bytes <= p->p_filesz - eh.e_phoff)
            headers = p->p_vaddr + eh.e_phoff;
    }
    if (!headers || end <= first || end-first > (1UL<<40))
        fail("invalid load span", o->path);
    int fixed = eh.e_type == ET_EXEC;
    if (fixed && !first) fail("invalid fixed address", o->path);
    word start = map(fixed ? first : 0, end-first, PROT_NONE,
        MAP_ANONYMOUS | (fixed ? 0x100000 /* MAP_FIXED_NOREPLACE */ : 0), -1, 0);
    o->mapping = start;
    o->map_size = end-first;
    o->base = start - first;
    for (size_t i = 0; i < eh.e_phnum; ++i) {
        Elf64_Phdr *p = &ph[i];
        if (p->p_type != PT_LOAD || !p->p_memsz) continue;
        word begin = o->base + DOWN(p->p_vaddr);
        word file_end = o->base + p->p_vaddr + p->p_filesz;
        word mem_end = o->base + p->p_vaddr + p->p_memsz;
        int prot = (p->p_flags & PF_R ? PROT_READ : 0) |
            (p->p_flags & PF_W ? PROT_WRITE : 0) | (p->p_flags & PF_X ? PROT_EXEC : 0);
        word anon = p->p_filesz ? UP(file_end) : begin;
        if (anon > begin)
            map(begin, anon-begin, prot, MAP_FIXED, fd, DOWN(p->p_offset));
        if (mem_end > file_end && file_end < anon) {
            if (!(prot & PROT_WRITE))
                fail("non-writable BSS", o->path);
            for (word v = file_end; v < anon && v < mem_end; ++v)
                *(char *)v = 0;
        }
        if (UP(mem_end) > anon)
            map(anon, UP(mem_end)-anon, prot, MAP_FIXED | MAP_ANONYMOUS, -1, 0);
    }
    os(__NR_close, fd, 0, 0, 0, 0, 0);
    pending_fd = -1;
    o->ph = (void *)(o->base + headers);
    o->nph = eh.e_phnum;
    o->entry = o->base + eh.e_entry;
    inspect(o);
}

static size_t directory(const char *path)
{
    size_t n = length(path);
    while (n && path[n-1] != '/') --n;
    return n;
}

static void path_copy(char *dst, const char *src)
{
    size_t n = length(src);
    if (n >= PATH_SIZE) fail("path too long", src);
    copy(dst, src, n+1);
}

static int find_file(Object *o, Object *parent, const char *paths)
{
    while (paths && *paths) {
        size_t n = 0;
        while (paths[n] && paths[n] != ':') ++n;
        size_t at = 0, skip = 0;
        size_t prefix = 0;
        while (prefix < n && prefix < 7 && paths[prefix] == "$ORIGIN"[prefix])
            ++prefix;
        if (prefix == 7 && (n == 7 || paths[7] == '/')) {
            at = directory(parent->path);
            copy(o->path, parent->path, at);
            skip = 7;
            if (!at) o->path[at++] = '.';
        }
        if (n && at + n-skip + length(o->name) + 2 <= PATH_SIZE) {
            if (at && o->path[at-1] == '/' && paths[skip] == '/') --at;
            copy(o->path + at, paths + skip, n-skip);
            at += n-skip;
            if (o->path[at-1] != '/') o->path[at++] = '/';
            path_copy(o->path + at, o->name);
            int fd = open_file(o->path);
            if (fd >= 0) return fd;
        }
        paths += n;
        if (*paths) ++paths;
    }
    return -1;
}

void discard(Object *o)
{
    if (o->mapping) os(__NR_munmap, o->mapping, o->map_size, 0, 0, 0, 0);
    for (size_t i = 0; i < sizeof *o; ++i) ((unsigned char *)o)[i] = 0;
}

static int named(Object *o, const char *name)
{
    if (equal(name, o->name) || equal(name, o->path)) return 1;
    word soname = tag(o, DT_SONAME);
    return soname && equal(name, string(o, soname));
}

Object *dependency(Object *parent, const char *name, int flags)
{
    size_t dir = directory(name);
    if (!dir) {
        for (size_t i = 1; i < object_count; ++i)
            if (named(loaded[i], name)) return loaded[i];
    } else if (!flags) fail("expected dependency soname", name);
    if (equal(name+dir, "ld-linux-x86-64.so.2"))
        fail("host loader dependency", name);
    if (object_count == MAX_OBJECTS) fail("too many shared objects", name);

    /* Keep object addresses stable even when earlier handles are closed. */
    Object *o = objects+1;
    while (o->name) ++o;
    loaded[object_count++] = o;
    o->name = name;
    int fd;
    if (dir) {
        path_copy(o->path, name);
        fd = open_file(o->path);
    } else if (equal(name, "libc.so.6") || equal(name, "libm.so.6")) {
        size_t n = length(runtime);
        if (n + length(name) + 1 > PATH_SIZE) fail("path too long", runtime);
        copy(o->path, runtime, n);
        copy(o->path+n, name, length(name)+1);
        fd = open_file(o->path);
    } else {
        fd = find_file(o, parent, search);
        word path = tag(parent, DT_RUNPATH);
        if (!path) path = tag(parent, DT_RPATH);
        if (fd < 0 && path) fd = find_file(o, parent, string(parent, path));
        if (fd < 0) fd = find_file(o, parent, "/lib/x86_64-linux-gnu:/usr/lib/x86_64-linux-gnu:/usr/lib:/lib64:/lib");
    }
    if (fd < 0) fail("missing dependency", name);
    pending_fd = fd;
    struct stat st;
    if (os(__NR_fstat, fd, (long)&st, 0, 0, 0, 0)) fail("cannot stat", name);
    for (size_t i = 1; i+1 < object_count; ++i) {
        Object *prev = loaded[i];
        if (prev->device == st.st_dev && prev->inode == st.st_ino) {
            os(__NR_close, fd, 0, 0, 0, 0, 0);
            pending_fd = -1;
            --object_count;
            discard(o);
            return prev;
        }
    }
    if (flags & RTLD_NOLOAD) fail("object not loaded", name);
    o->device = st.st_dev;
    o->inode = st.st_ino;
    /* Never retain the caller's buffer or a parent's string table. */
    o->name = o->path + directory(o->path);
    load(o, fd);
    if (recovery) {
        if (o->tls) fail("dynamic TLS unsupported", name);
        if (tag(o, DT_FLAGS_1) & DF_1_PIE) fail("cannot load PIE", name);
        if (named(o, "libc.so.6") || named(o, "ld-linux-x86-64.so.2"))
            fail("cannot load another runtime", name);
        for (size_t i = 0; i < o->nph; ++i)
            if (o->ph[i].p_type == PT_INTERP) fail("cannot load executable", name);
    }
    return o;
}

void dependencies(size_t first)
{
    for (size_t i = first; i < object_count; ++i) {
        Object *p = loaded[i];
        for (const Elf64_Dyn *d = p->dynamic; d->d_tag; ++d)
            if (d->d_tag == DT_NEEDED) {
                if (p->ndeps == MAX_OBJECTS) fail("too many dependencies", p->name);
                p->deps[p->ndeps++] = dependency(p, string(p, d->d_un.d_val), 0);
            }
    }
}

void seal(Object *o)
{
    for (size_t j = 0; j < o->nph; ++j) {
        const Elf64_Phdr *p = o->ph+j;
        if (p->p_type == PT_GNU_RELRO) {
            word start = (word)address(o, p->p_vaddr, p->p_memsz, PF_R);
            protect(DOWN(start), DOWN(start+p->p_memsz), PROT_READ);
        }
    }
}

/* Initial thread, x86-64 variant II static TLS. */
#define TLS_SIZE (256 * 1024)
static _Alignas(PAGE) unsigned char storage[TLS_SIZE + PAGE];

static void setup_tls(word random)
{
    word *tp = (void *)(storage + TLS_SIZE);
    size_t used = 0;
    for (size_t i = 0; i < object_count; ++i) {
        Object *o = loaded[i];
        const Elf64_Phdr *p = o->tls;
        if (!p) continue;
        word a = p->p_align ? p->p_align : 1;
        if (a > PAGE || (a & (a-1)) || p->p_filesz > p->p_memsz ||
            p->p_memsz > TLS_SIZE || p->p_vaddr % a)
            fail("unsupported TLS layout", o->name);
        used = (used + p->p_memsz + a-1) & ~(a-1);
        if (used > TLS_SIZE) fail("static TLS exhausted", o->name);
        o->tls_offset = -used;
    }
    tp[0] = tp[2] = (word)tp;
    if (!random) fail("missing AT_RANDOM", objects->name);
    copy(tp+5, (void *)random, 16);
    tp[5] &= ~255UL;
    if (os(__NR_arch_prctl, 0x1002, (long)tp, 0, 0, 0, 0))
        fail("cannot install thread pointer", objects->name);
    relocate(0, NULL);
    for (size_t i = 0; i < object_count; ++i) {
        Object *o = loaded[i];
        const Elf64_Phdr *p = o->tls;
        if (p && p->p_filesz)
            copy((void *)((word)tp + o->tls_offset),
                 address(o, p->p_vaddr, p->p_filesz, PF_R), p->p_filesz);
        seal(o);
    }
}

typedef void (*Init)(int, char **, char **);
void initialize(Object *o, int argc, char **argv, char **env)
{
    if (o->visited) return;
    o->visited = 1;
    if (o == objects) {
        size_t n = tag(o, DT_PREINIT_ARRAYSZ);
        if (n) {
            Init *a = address(o, tag(o, DT_PREINIT_ARRAY), n, PF_R);
            for (size_t i = 0; i < n/sizeof *a; ++i) a[i](argc, argv, env);
        }
    }
    for (size_t i = 0; i < o->ndeps; ++i)
        initialize(o->deps[i], argc, argv, env);
    /* __libc_start_main runs the executable's constructors. */
    if (o != objects) {
        word init = tag(o, DT_INIT);
        if (init) ((Init)address(o, init, 1, PF_X))(argc, argv, env);
        size_t n = tag(o, DT_INIT_ARRAYSZ);
        if (n) {
            Init *a = address(o, tag(o, DT_INIT_ARRAY), n, PF_R);
            for (size_t i = 0; i < n/sizeof *a; ++i) a[i](argc, argv, env);
        }
    }
    initialized[ninit++] = o;
}

void finalize_object(Object *o)
{
    typedef void (*Fini)(void);
    size_t n = tag(o, DT_FINI_ARRAYSZ);
    if (n) {
        Fini *a = address(o, tag(o, DT_FINI_ARRAY), n, PF_R);
        for (size_t i = n/sizeof *a; i; ) a[--i]();
    }
    word fini = tag(o, DT_FINI);
    if (fini) ((Fini)address(o, fini, 1, PF_X))();
}

static void finish(void)
{
    while (ninit) finalize_object(initialized[--ninit]);
}

extern char __ehdr_start[];
void bootstrap(word *stack)
{
    int argc = stack[0];
    char **argv = (void *)(stack+1), **env = argv+argc+1;
    char **end = env;
    while (*end) ++end;
    Elf64_auxv_t *aux = (void *)(end+1), *last = aux;
    word base = 0, random = 0;
    Object *o = objects;
    loaded[0] = o;
    object_count = 1;
    o->name = o->path;
    for (; last->a_type; ++last) {
        word v = last->a_un.a_val;
        switch (last->a_type) {
        case AT_SECURE: if (v) fail("secure execution unsupported", "AT_SECURE"); break;
        case AT_BASE: base = v; break;
        case AT_PHDR: o->ph = (void *)v; break;
        case AT_PHNUM: o->nph = v; break;
        case AT_ENTRY: o->entry = v; break;
        case AT_RANDOM: random = v; break;
        case AT_EXECFN: path_copy(o->path, (char *)v); break;
        }
    }
    if (base) {
        int found = 0;
        for (size_t i = 0; i < o->nph; ++i)
            if (o->ph[i].p_type == PT_PHDR) {
                o->base = (word)o->ph - o->ph[i].p_vaddr;
                found = 1;
            }
        if (!found) fail("missing PT_PHDR", o->path);
        for (size_t i = 0; i < o->nph; ++i)
            if (o->ph[i].p_type == PT_INTERP)
                path_copy(runtime, address(o, o->ph[i].p_vaddr, o->ph[i].p_filesz, PF_R));
        inspect(o);
    } else {
        long n = os(__NR_readlink, (long)"/proc/self/exe", (long)runtime, PATH_SIZE, 0, 0, 0);
        if (n <= 0 || n >= PATH_SIZE) fail("cannot locate loader", "/proc/self/exe");
        runtime[n] = 0;
        int skip = 1;
        while (skip < argc) {
            if (equal(argv[skip], "--list")) listing = 1;
            else if (equal(argv[skip], "--library-path") && skip+1 < argc)
                search = argv[++skip];
            else {
                if (equal(argv[skip], "--")) ++skip;
                break;
            }
            ++skip;
        }
        if (skip >= argc) fail("usage", "ld-iris [--list] [--library-path DIR] PROGRAM [ARGS]");
        path_copy(o->path, argv[skip]);
        int fd = open_file(o->path);
        if (fd < 0 || os(__NR_access, (long)o->path, 1, 0, 0, 0, 0))
            fail("cannot execute", o->path);
        load(o, fd);
        /* Slide pointers down to preserve the kernel's stack alignment. */
        argc -= skip;
        stack[0] = argc;
        copy(argv, argv+skip, (word)(last+1) - (word)(argv+skip));
        env = argv+argc+1;
        aux = (void *)((word *)aux-skip);
        for (; aux->a_type; ++aux) {
            word *v = &aux->a_un.a_val;
            switch (aux->a_type) {
            case AT_PHDR: *v = (word)o->ph; break;
            case AT_PHNUM: *v = o->nph; break;
            case AT_ENTRY: *v = o->entry; break;
            case AT_EXECFN: *v = (word)argv[0]; break;
            case AT_BASE: *v = (word)__ehdr_start; break;
            }
        }
    }
    if (*runtime != '/') fail("absolute interpreter path required", runtime);
    runtime[directory(runtime)] = 0;
    address(o, o->entry-o->base, 1, PF_X);
    dependencies(0);
    if (listing) {
        for (size_t i = 1; i < object_count; ++i) {
            print(1, loaded[i]->name);
            print(1, " => ");
            print(1, loaded[i]->path);
            print(1, " (Iris)\n");
        }
        quit(0);
    }
    setup_tls(random);
    setup_dynamic(argc, argv);
    initialize(o, argc, argv, env);
    enter(o->entry, stack, finish);
}
