/* Runtime loading in the initial thread and namespace. */
#include "loader.h"
#include "interface.h"
#include "../include/dlfcn.h"
#include <asm/unistd.h>

void **recovery;
static char message[PATH_SIZE+128];
static int pending, busy, main_argc;
static char **main_argv;

void set_error(const char *reason, const char *detail)
{
    size_t n = 0;
    while (*reason && n < sizeof message-3) message[n++] = *reason++;
    if (detail && *detail) {
        message[n++] = ':';
        message[n++] = ' ';
        while (*detail && n < sizeof message-1) message[n++] = *detail++;
    }
    message[n] = 0;
    pending = 1;
}

static char *last_error(void)
{
    if (!pending) return NULL;
    pending = 0;
    return message;
}

static Object *caller(void *pc)
{
    for (size_t i = 0; i < object_count; ++i) {
        Object *o = loaded[i];
        for (size_t j = 0; j < o->nph; ++j) {
            const Elf64_Phdr *p = o->ph+j;
            if (p->p_type == PT_LOAD && (word)pc-o->base-p->p_vaddr < p->p_memsz)
                return o;
        }
    }
    return objects;
}

static Object *handle_object(void *handle)
{
    for (size_t i = 0; i < object_count; ++i)
        if (loaded[i] == handle && loaded[i]->handles) return loaded[i];
    set_error("invalid shared object handle", NULL);
    return NULL;
}

static void append(Scope *s, Object *o)
{
    for (size_t i = 0; i < s->count; ++i)
        if (s->list[i] == o) return;
    s->list[s->count++] = o;
}

static void globals(Scope *s)
{
    for (size_t i = 0; i < object_count; ++i)
        if (loaded[i]->global) append(s, loaded[i]);
}

/* Explicit handles search their own dependency graph breadth first. */
static void group(Scope *s, Object *root)
{
    append(s, root);
    for (size_t i = 0; i < s->count; ++i) {
        Object *o = s->list[i];
        for (size_t j = 0; j < o->ndeps; ++j) append(s, o->deps[j]);
    }
}

static void *symbol(void *handle, const char *name, void *pc)
{
    Scope scope; scope.count = 0;
    size_t start = 0;
    pending = 0;
    if (!name) { set_error("null symbol name", NULL); return NULL; }
    if (handle == RTLD_DEFAULT || handle == RTLD_NEXT) {
        Object *from = caller(pc);
        globals(&scope);
        if (!from->global) group(&scope, from);
        if (handle == RTLD_NEXT) {
            while (start < scope.count && scope.list[start] != from) ++start;
            ++start;
        }
    } else {
        Object *o = handle_object(handle);
        if (!o) return NULL;
        if (o == objects) globals(&scope);
        else group(&scope, o);
    }
    for (size_t i = start; i < scope.count; ++i) {
        Object *o = scope.list[i];
        const Elf64_Sym *s = find_symbol(o, name);
        if (!s) continue;
        if (ELF64_ST_TYPE(s->st_info) == STT_TLS) {
            set_error("TLS symbol unsupported", name);
            return NULL;
        }
        word value = s->st_value;
        if (s->st_shndx != SHN_ABS) value += o->base;
        if (ELF64_ST_TYPE(s->st_info) == STT_GNU_IFUNC)
            value = ((word (*)(void))value)();
        return (void *)value;
    }
    set_error("undefined symbol", name);
    return NULL;
}

static void rollback(size_t first)
{
    recovery = NULL;
    release_queue();
    if (pending_fd >= 0) {
        os(__NR_close, pending_fd, 0, 0, 0, 0, 0);
        pending_fd = -1;
    }
    while (object_count > first) discard(loaded[--object_count]);
    busy = 0;
}

static void *open_object(const char *name, int flags, void *pc, char **env)
{
    pending = 0;
    int binding = flags & (RTLD_LAZY | RTLD_NOW);
    if ((binding != RTLD_LAZY && binding != RTLD_NOW) ||
        (flags & ~(RTLD_LAZY | RTLD_NOW | RTLD_NOLOAD | RTLD_GLOBAL | RTLD_NODELETE))) {
        set_error("unsupported dlopen flags", name);
        return NULL;
    }
    if (busy) { set_error("recursive loading unsupported", name); return NULL; }
    if (!name || !*name) {
        ++objects->handles;
        return objects;
    }

    /* Before publishing a handle, fail() unwinds to here instead of exiting.
       All allocations and relocations are confined to the new suffix. */
    size_t first = object_count;
    void *checkpoint[5];
    if (__builtin_setjmp(checkpoint)) {
        rollback(first);
        return NULL;
    }
    busy = 1;
    recovery = checkpoint;
    Object *root = dependency(caller(pc), name, flags);
    dependencies(first);
    Scope local; local.count = 0;
    group(&local, root);
    if (first != object_count) {
        Scope scope; scope.count = 0;
        globals(&scope);
        for (size_t i = 0; i < local.count; ++i) append(&scope, local.list[i]);
        relocate(first, &scope);
        for (size_t i = first; i < object_count; ++i) {
            Object *o = loaded[i];
            seal(o);
            if (tag(o, DT_FLAGS_1) & DF_1_NODELETE) o->pinned = 1;
        }
    }
    recovery = NULL;
    if (flags & RTLD_GLOBAL)
        for (size_t i = 0; i < local.count; ++i) local.list[i]->global = 1;
    if (flags & RTLD_NODELETE) root->pinned = 1;
    ++root->handles;
    initialize(root, main_argc, main_argv, env);
    busy = 0;
    return root;
}

static uint32_t bit(Object *o) { return 1U << (o-objects); }

static int close_object(void *handle)
{
    pending = 0;
    if (busy) { set_error("recursive close unsupported", NULL); return -1; }
    Object *o = handle_object(handle);
    if (!o) return -1;
    if (--o->handles || o->pinned) return 0;

    /* Mark from startup objects and open handles. Include bindings provided
       by RTLD_GLOBAL even when they have no explicit DT_NEEDED edge. */
    uint32_t live = 0, before;
    for (size_t i = 0; i < object_count; ++i)
        if (loaded[i]->pinned || loaded[i]->handles) live |= bit(loaded[i]);
    do {
        before = live;
        for (size_t i = 0; i < object_count; ++i) {
            Object *p = loaded[i];
            if (!(live & bit(p))) continue;
            live |= p->providers;
            for (size_t j = 0; j < p->ndeps; ++j) live |= bit(p->deps[j]);
        }
    } while (live != before);

    busy = 1;
    for (size_t i = ninit; i; --i)
        if (!(live & bit(initialized[i-1]))) finalize_object(initialized[i-1]);
    size_t kept = 0;
    for (size_t i = 0; i < ninit; ++i)
        if (live & bit(initialized[i])) initialized[kept++] = initialized[i];
    ninit = kept;
    kept = 0;
    for (size_t i = 0; i < object_count; ++i) {
        if (live & bit(loaded[i])) loaded[kept++] = loaded[i];
        else discard(loaded[i]);
    }
    object_count = kept;
    busy = 0;
    return 0;
}

void setup_dynamic(int argc, char **argv)
{
    main_argc = argc;
    main_argv = argv;
    for (size_t i = 0; i < object_count; ++i) {
        Object *o = loaded[i];
        o->pinned = o->global = 1;
        if (!equal(o->name, "libc.so.6")) continue;
        const Elf64_Sym *s = find_symbol(o, "__iris_dl");
        if (!s || s->st_size != sizeof(struct iris_dl)) fail("incompatible libc", o->name);
        /* Individual stores keep the static PIE free of self-relocations. */
        volatile struct iris_dl *api = address(o, s->st_value, sizeof *api, PF_W);
        api->open = open_object;
        api->symbol = symbol;
        api->close = close_object;
        api->error = last_error;
    }
}
