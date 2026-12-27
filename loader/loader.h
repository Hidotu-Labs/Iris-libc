#ifndef IRIS_LOADER_H
#define IRIS_LOADER_H
#include <elf.h>
#include <stddef.h>
#include <stdint.h>

#if !defined(__linux__) || !defined(__x86_64__) || defined(__ILP32__)
#error ld-iris requires x86-64 Linux
#endif

#define MAX_OBJECTS 32
#define PATH_SIZE 4096
#define PAGE 4096UL
#define DOWN(x) ((x) & ~(PAGE - 1))
#define UP(x) DOWN((x) + PAGE - 1)

typedef uintptr_t word;
typedef struct object Object;
typedef struct {
    Object *list[MAX_OBJECTS];
    size_t count;
} Scope;

struct object {
    char path[PATH_SIZE];
    const char *name;
    word base, entry;
    word write_start, write_slots;
    const Elf64_Phdr *ph;
    size_t nph;
    const Elf64_Dyn *dynamic;
    const char *strings;
    size_t strsize;
    const Elf64_Sym *symbols;
    size_t nsymbols;
    const uint16_t *versions;
    const char *version_names[64];
    const word *bloom;
    const uint32_t *buckets, *chains;
    uint32_t nbuckets, symoffset, bloom_mask, bloom_shift;
    const Elf64_Phdr *tls;
    word tls_offset;
    Object *deps[MAX_OBJECTS];
    size_t ndeps;
    int visited;
    word mapping, map_size, device, inode;
    unsigned handles, pinned, global;
    uint32_t providers;
};

extern Object objects[MAX_OBJECTS];
extern size_t object_count;
extern Object *loaded[MAX_OBJECTS];
extern Object *initialized[MAX_OBJECTS];
extern size_t ninit;
extern int pending_fd;
extern void **recovery;
void set_error(const char *reason, const char *detail);
void setup_dynamic(int argc, char **argv);
void initialize(Object *o, int argc, char **argv, char **env);
void finalize_object(Object *o);
void seal(Object *o);
void dependencies(size_t first);
Object *dependency(Object *parent, const char *name, int flags);
void discard(Object *o);
void release_queue(void);
const Elf64_Sym *find_symbol(Object *o, const char *name);
long os(long nr, long a, long b, long c, long d, long e, long f);
_Noreturn void enter(word entry, word *stack, void (*fini)(void));
_Noreturn void fail(const char *what, const char *detail);
int equal(const char *a, const char *b);
void copy(void *dst, const void *src, size_t size);
void *address(Object *o, word offset, size_t size, unsigned flags);
word tag(Object *o, long key);
const char *string(Object *o, word index);
void prepare_symbols(Object *o);
void relocate(size_t first, const Scope *scope);
#endif
