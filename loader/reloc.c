#include "loader.h"
#include <asm/unistd.h>
#include <sys/mman.h>

static const Elf64_Rela *table(Object *o, int plt, size_t *count)
{
    word n = tag(o, plt ? DT_PLTRELSZ : DT_RELASZ);
    *count = n / sizeof(Elf64_Rela);
    if (!n) return NULL;
    if (n % sizeof(Elf64_Rela) ||
        (plt ? tag(o, DT_PLTREL) != DT_RELA : tag(o, DT_RELAENT) != sizeof(Elf64_Rela)))
        fail("unsupported relocation format", o->name);
    return address(o, tag(o, plt ? DT_JMPREL : DT_RELA), n, PF_R);
}

static size_t imported_count(Object *o)
{
    /* Import-only executables can have empty GNU hash buckets. */
    size_t count = o->symoffset;
    for (int plt = 0; plt < 2; ++plt) {
        size_t n;
        const Elf64_Rela *r = table(o, plt, &n);
        for (size_t i = 0; i < n; ++i) {
            word idx = ELF64_R_SYM(r[i].r_info);
            if (idx >= count) count = idx+1;
        }
    }
    return count;
}

void prepare_symbols(Object *o)
{
    word hash = tag(o, DT_HASH), gnu = tag(o, DT_GNU_HASH);
    if (hash) {
        const uint32_t *h = address(o, hash, 8, PF_R);
        o->nsymbols = h[1];
        if (!h[0] || !h[1]) fail("invalid SysV hash header", o->name);
        if (!gnu) {
            o->nbuckets = h[0];
            o->buckets = address(o, hash+8, 4UL*h[0], PF_R);
            o->chains = address(o, hash+8+4UL*h[0], 4UL*h[1], PF_R);
        }
    }
    if (gnu) {
        const uint32_t *h = address(o, gnu, 16, PF_R);
        if (!h[0] || !h[2] || (h[2] & (h[2]-1)) || h[3] >= 32)
            fail("invalid GNU hash header", o->name);
        o->nbuckets = h[0];
        o->symoffset = h[1];
        o->bloom_mask = h[2]-1;
        o->bloom_shift = h[3];
        o->bloom = address(o, gnu+16, 8UL*h[2], PF_R);
        word buckets = gnu+16+8UL*h[2];
        o->buckets = address(o, buckets, 4UL*h[0], PF_R);
        word chains = buckets+4UL*h[0];
        /* The final nonempty bucket ends at the last dynamic symbol.
           An empty table has no chain words, even if SysV counts imports. */
        word last = 0;
        for (size_t i = 0; i < h[0]; ++i)
            if (o->buckets[i] > last) last = o->buckets[i];
        if (!last) {
            if (!hash) o->nsymbols = imported_count(o);
            o->symoffset = o->nsymbols;
        } else if (!hash) {
            if (last < o->symoffset) fail("invalid GNU bucket", o->name);
            word pos = chains+4*(last-o->symoffset);
            while (!(*(uint32_t *)address(o, pos, 4, PF_R) & 1)) {
                pos += 4;
                ++last;
            }
            o->nsymbols = last+1;
        }
        if (o->nsymbols < o->symoffset) fail("invalid GNU symbol offset", o->name);
        if (o->nsymbols > o->symoffset)
            o->chains = address(o, chains, 4*(o->nsymbols-o->symoffset), PF_R);
    } else if (!hash) fail("missing symbol hash", o->name);
    o->symbols = address(o, tag(o, DT_SYMTAB), o->nsymbols*sizeof(Elf64_Sym), PF_R);
    if (tag(o, DT_VERSYM))
        o->versions = address(o, tag(o, DT_VERSYM), o->nsymbols*2, PF_R);
}

static const char *version_name(Object *o, unsigned id)
{
    for (word pos = tag(o, DT_VERDEF); pos; ) {
        const Elf64_Verdef *d = address(o, pos, sizeof *d, PF_R);
        if (d->vd_ndx == id) {
            const Elf64_Verdaux *a = address(o, pos+d->vd_aux, sizeof *a, PF_R);
            return string(o, a->vda_name);
        }
        if (!d->vd_next) break;
        pos += d->vd_next;
    }
    /* Executables with COPY relocations can also export needed versions. */
    for (word pos = tag(o, DT_VERNEED); pos; ) {
        const Elf64_Verneed *d = address(o, pos, sizeof *d, PF_R);
        word off = pos+d->vn_aux;
        for (unsigned i = 0; i < d->vn_cnt; ++i) {
            const Elf64_Vernaux *a = address(o, off, sizeof *a, PF_R);
            if ((a->vna_other & 0x7fff) == id) return string(o, a->vna_name);
            off += a->vna_next;
        }
        if (!d->vn_next) break;
        pos += d->vn_next;
    }
    fail("invalid symbol version", o->name);
}

static const char *version(Object *o, word idx)
{
    unsigned id = o->versions ? o->versions[idx] & 0x7fff : 0;
    if (id < 2) return NULL;
    if (id >= sizeof o->version_names/sizeof *o->version_names)
        return version_name(o, id);
    if (!o->version_names[id]) o->version_names[id] = version_name(o, id);
    return o->version_names[id];
}

static uint32_t gnu_hash(const char *name)
{
    uint32_t h = 5381;
    while (*name) h = h*33 + (unsigned char)*name++;
    return h;
}

static uint32_t sysv_hash(const char *name)
{
    uint32_t h = 0;
    while (*name) {
        h = (h << 4) + (unsigned char)*name++;
        h ^= (h & 0xf0000000) >> 24;
        h &= 0x0fffffff;
    }
    return h;
}

static const Elf64_Sym *match(Object *p, size_t j, const char *name, const char *need)
{
    const Elf64_Sym *s = p->symbols+j;
    unsigned visibility = ELF64_ST_VISIBILITY(s->st_other);
    if (s->st_shndx == SHN_UNDEF || ELF64_ST_BIND(s->st_info) == STB_LOCAL ||
        visibility == STV_HIDDEN || visibility == STV_INTERNAL ||
        !equal(name, string(p, s->st_name))) return NULL;
    if (need) {
        const char *have = version(p, j);
        if (!have || !equal(need, have)) return NULL;
    } else if (p->versions && (p->versions[j] & 0x8000)) return NULL;
    return s;
}

static const Elf64_Sym *lookup(Object *p, uint32_t h, const char *name, const char *need)
{
    if (p->bloom) {
        word bits = p->bloom[(h >> 6) & p->bloom_mask];
        word mask = (1UL << (h & 63)) | (1UL << ((h >> p->bloom_shift) & 63));
        if ((bits & mask) != mask) return NULL;
        size_t j = p->buckets[h % p->nbuckets];
        if (!j) return NULL;
        if (j < p->symoffset) fail("invalid GNU bucket", p->name);
        for (; j < p->nsymbols; ++j) {
            uint32_t chain = p->chains[j-p->symoffset];
            /* Bit zero terminates the bucket and is not part of the hash. */
            if ((chain | 1) == (h | 1)) {
                const Elf64_Sym *s = match(p, j, name, need);
                if (s) return s;
            }
            if (chain & 1) return NULL;
        }
        fail("unterminated GNU hash chain", p->name);
    }
    size_t j = p->buckets[sysv_hash(name) % p->nbuckets];
    for (size_t steps = 0; j; ++steps) {
        if (j >= p->nsymbols || steps >= p->nsymbols) fail("invalid SysV hash chain", p->name);
        const Elf64_Sym *s = match(p, j, name, need);
        if (s) return s;
        j = p->chains[j];
    }
    return NULL;
}

const Elf64_Sym *find_symbol(Object *o, const char *name)
{
    return lookup(o, gnu_hash(name), name, NULL);
}

static const Scope *binding_scope;
struct binding { const Elf64_Sym *ref, *def; Object *provider; };
static struct binding cache[128];

static const Elf64_Sym *resolve(Object **owner, word idx, int is_copy)
{
    Object *o = *owner;
    if (idx >= o->nsymbols) fail("invalid symbol index", o->name);
    const Elf64_Sym *ref = o->symbols+idx;
    if (!idx || ELF64_ST_BIND(ref->st_info) == STB_LOCAL) return ref;

    /* COPY skips the executable, so it must
       bypass the ordinary cache even when the symbol index is identical. */
    struct binding *slot = &cache[idx % 128];
    if (!is_copy && slot->ref == ref) {
        *owner = slot->provider;
        return slot->def;
    }
    const char *name = string(o, ref->st_name), *need = version(o, idx);
    uint32_t h = gnu_hash(name);
    size_t count = binding_scope ? binding_scope->count : object_count;
    for (size_t i = is_copy; i < count; ++i) {
        Object *p = binding_scope ? binding_scope->list[i] : loaded[i];
        const Elf64_Sym *s = lookup(p, h, name, need);
        if (!s) continue;
        *owner = p;
        if (binding_scope) o->providers |= 1U << (p-objects);
        if (!is_copy) *slot = (struct binding){ref, s, p};
        return s;
    }
    if (ELF64_ST_BIND(ref->st_info) == STB_WEAK) return NULL;
    fail("unresolved symbol", name);
}

/* Most images have a single writable load segment. Preserve the full
   range check for other layouts and for writes crossing a boundary. */
static word *destination(Object *o, word offset)
{
    if (offset - o->write_start < o->write_slots)
        return (word *)(o->base + offset);
    return address(o, offset, sizeof(word), PF_W);
}

static void packed(Object *o)
{
    size_t size = tag(o, DT_RELRSZ);
    if (!size) return;
    if (size % sizeof(word) || tag(o, DT_RELRENT) != sizeof(word))
        fail("invalid RELR table", o->name);
    const word *r = address(o, tag(o, DT_RELR), size, PF_R);
    word cursor = 0;
    for (size_t i = 0; i < size/sizeof(word); ++i) {
        if (!(r[i] & 1)) {
            *destination(o, r[i]) += o->base;
            cursor = r[i]+8;
        } else {
            for (word bits = r[i] >> 1, at = cursor; bits; bits >>= 1, at += 8)
                if (bits & 1) *destination(o, at) += o->base;
            cursor += 63*8;
        }
    }
}

/* IFUNC calls must wait for all ordinary relocations. Keep the resolved
   address and destination so we never have to look the symbol up again. */
struct resolver {
    word *dst;
    word (*call)(void);
    word addend;
};

static struct resolver *apply(Object *o, const Elf64_Rela *r, struct resolver *next)
{
    unsigned kind = ELF64_R_TYPE(r->r_info);
    word idx = ELF64_R_SYM(r->r_info), off = r->r_offset, add = r->r_addend;
    if (kind == R_X86_64_NONE) return next;
    word *dst = destination(o, off);
    if (kind == R_X86_64_RELATIVE) {
        *dst = o->base+add;
        return next;
    }
    if (kind == R_X86_64_IRELATIVE) {
        *next++ = (struct resolver){dst, address(o, add, 1, PF_X), 0};
        return next;
    }

    Object *p = o;
    const Elf64_Sym *s = resolve(&p, idx, 0);
    word val = s ? s->st_value : 0;
    if (kind == R_X86_64_TPOFF64) {
        if (!p->tls) fail("missing TLS block", p->name);
        *dst = p->tls_offset + val + add;
        return next;
    }
    if (kind == R_X86_64_GLOB_DAT || kind == R_X86_64_JUMP_SLOT) add = 0;
    else if (kind != R_X86_64_64) fail("unsupported x86-64 relocation", o->name);
    if (s && idx && s->st_shndx != SHN_ABS) val += p->base;
    if (s && ELF64_ST_TYPE(s->st_info) == STT_GNU_IFUNC)
        *next++ = (struct resolver){dst, (word (*)(void))val, add};
    else *dst = val+add;
    return next;
}

static void copy_data(Object *o, const Elf64_Rela *r)
{
    Object *p = o;
    word idx = ELF64_R_SYM(r->r_info);
    const Elf64_Sym *s = resolve(&p, idx, 1);
    size_t n = o->symbols[idx].st_size;
    if (!s || s->st_size < n) fail("incompatible COPY", o->name);
    copy(address(o, r->r_offset, n, PF_W), address(p, s->st_value, n, PF_R), n);
}

static long scratch;
static size_t scratch_size;

void release_queue(void)
{
    if (scratch) os(__NR_munmap, scratch, scratch_size, 0, 0, 0, 0);
    scratch = 0;
    binding_scope = NULL;
}

void relocate(size_t first, const Scope *scope)
{
    binding_scope = scope;
    /* A dlclose followed by dlopen may reuse the very same addresses. */
    if (first)
        for (size_t i = 0; i < sizeof cache/sizeof *cache; ++i) cache[i].ref = NULL;
    struct range {
        Object *owner;
        const Elf64_Rela *entries;
        size_t count;
        int copies;
    } ranges[2*MAX_OBJECTS];
    size_t nranges = 0, total = 0;
    for (size_t i = first; i < object_count; ++i) {
        Object *o = loaded[i];
        packed(o);
        for (int plt = 0; plt < 2; ++plt) {
            size_t n;
            const Elf64_Rela *r = table(o, plt, &n);
            if (!n) continue;
            if (n > SIZE_MAX/sizeof(struct resolver)-total)
                fail("too many relocations", o->name);
            ranges[nranges++] = (struct range){o, r, n, 0};
            total += n;
        }
    }

    /* At most one deferred call per entry. Only pages containing actual
       resolvers are touched. Small binaries use stack space instead. */
    struct resolver local[128];
    size_t bytes = total*sizeof(struct resolver);
    struct resolver *queue = local;
    if (bytes > sizeof local) {
        long mem = os(__NR_mmap, 0, bytes, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (mem < 0) fail("cannot allocate resolver queue", objects->name);
        scratch = mem;
        scratch_size = bytes;
        queue = (void *)mem;
    }
    struct resolver *next = queue;
    for (size_t i = 0; i < nranges; ++i) {
        struct range *range = ranges+i;
        for (size_t j = 0; j < range->count; ++j) {
            const Elf64_Rela *r = range->entries+j;
            if (ELF64_R_TYPE(r->r_info) == R_X86_64_COPY) {
                if (first) fail("COPY outside executable", range->owner->name);
                range->copies = 1;
            }
            else next = apply(range->owner, r, next);
        }
    }
    for (struct resolver *r = queue; r < next; ++r)
        *r->dst = r->call() + r->addend;

    /* COPY must observe fully relocated source data. */
    for (size_t i = 0; i < nranges; ++i) {
        struct range *range = ranges+i;
        if (!range->copies) continue;
        for (size_t j = 0; j < range->count; ++j) {
            const Elf64_Rela *r = range->entries+j;
            if (ELF64_R_TYPE(r->r_info) == R_X86_64_COPY) copy_data(range->owner, r);
        }
    }
    release_queue();
}
