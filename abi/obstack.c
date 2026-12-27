#include <sys/cdefs.h>
#include <obstack.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int __vasprintf_chk(char **, int, const char *, va_list);

void _obstack_newchunk(struct obstack *o, int extra)
{
    size_t used = o->next_free - o->object_base;
    size_t size = sizeof(struct _obstack_chunk) + o->alignment_mask + used + extra;
    if (size < (size_t)o->chunk_size) size = o->chunk_size;
    union {
        struct _obstack_chunk *(*with_arg)(void *, long);
        struct _obstack_chunk *(*plain)(long);
    } alloc = { o->chunkfun };
    struct _obstack_chunk *chunk = o->use_extra_arg ?
        alloc.with_arg(o->extra_arg, size) : alloc.plain(size);
    if (!chunk) abort();
    chunk->prev = o->chunk;
    chunk->limit = (char *)chunk + size;
    char *base = (char *)(((uintptr_t)chunk->contents + o->alignment_mask)
                          & ~(uintptr_t)o->alignment_mask);
    memcpy(base, o->object_base, used);
    o->chunk = chunk;
    o->chunk_limit = chunk->limit;
    o->object_base = base;
    o->next_free = base + used;
    o->maybe_empty_object = 0;
}

int obstack_vprintf(struct obstack *o, const char *fmt, va_list args)
{
    char *buf;
    int n = __vasprintf_chk(&buf, 0, fmt, args);
    if (n >= 0) {
        if (o->chunk_limit - o->next_free < n) _obstack_newchunk(o, n);
        memcpy(o->next_free, buf, n);
        o->next_free += n;
        free(buf);
    }
    return n;
}
