#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { const char *err = dlerror(); \
    fprintf(stderr, "dl test line %d: %s (%s)\n", __LINE__, #x, err ? err : "no error"); \
    return 1; } } while (0)

static char events[1024];
static size_t used, releases;
void released(void *arg) { (void)arg; ++releases; }
void event(int c) { events[used++] = c; }

extern void *legacy_open(const char *, int);
__asm__(".symver legacy_open,dlopen@GLIBC_2.2.5");

int main(int argc, char **argv)
{
    (void)argv;
    CHECK(!dlerror());
    if (argc > 1) {
        CHECK(!dlopen("./tls.so", RTLD_NOW));
        const char *reason = dlerror();
        CHECK(reason && strstr(reason, "TLS"));
        CHECK(!dlopen("./probe", RTLD_NOW) && dlerror());
        CHECK(!dlopen("./plugin.so", 0) && dlerror());
        CHECK(!dlopen("./broken/plugin.so", RTLD_NOW));
        reason = dlerror();
        CHECK(reason && strstr(reason, "liboffset.so"));
        CHECK(!dlopen("./broken/plugin.so", RTLD_NOW | RTLD_NOLOAD));
        dlerror();
    }
    void *libc = legacy_open("libc.so.6", RTLD_NOW);
    CHECK(libc && dlsym(libc, "memcpy") && !dlclose(libc));
    void *zlib = dlopen("libz.so.1", RTLD_NOW);
    CHECK(zlib);
    const char *(*version)(void) = dlsym(zlib, "zlibVersion");
    CHECK(version && version()[0] && !dlclose(zlib));
    void *self = dlopen(NULL, RTLD_NOW);
    CHECK(self && dlsym(self, "event") == (void *)event);
    CHECK(dlsym(RTLD_DEFAULT, "event") == (void *)event);
    CHECK(dlsym(RTLD_NEXT, "printf") != NULL);
    CHECK(!dlclose(self));
    CHECK(!dlopen("./invalid", RTLD_NOW));
    CHECK(dlerror() && !dlerror());
    CHECK(!dlopen("./missing.so", RTLD_NOW));
    CHECK(dlerror() && !dlerror());
    CHECK(!dlopen("./plugin.so", RTLD_NOW | RTLD_NOLOAD));
    dlerror();
    for (int i = 0; i < 40; ++i) {
        CHECK(!dlopen("./consumer.so", RTLD_NOW));
        char *err = dlerror();
        CHECK(err && strstr(err, "plugin") && !dlerror());
    }
    CHECK(!used);
    void *h = dlopen("./plugin.so", RTLD_LOCAL | RTLD_LAZY);
    CHECK(h && !strcmp(events, "DP"));
    void *alias = dlopen("./alias.so", RTLD_NOW);
    CHECK(alias == h && !strcmp(events, "DP"));
    CHECK(!dlclose(alias));
    CHECK(!dlsym(h, "nonexistent"));
    CHECK(dlerror() && !dlerror());
    int (*fn)(int) = dlsym(h, "plugin");
    int (*offset)(void) = dlsym(h, "offset");
    int *value = dlsym(h, "value");
    CHECK(fn && value && offset && offset() == 40 && fn(1) == 43);
    int (*format)(char *) = dlsym(h, "format");
    char buf[80];
    CHECK(format && format(buf) == 8 && !strcmp(buf, "value=42"));
    *value = 4;
    CHECK(fn(2) == 46);
    CHECK(!dlsym(RTLD_DEFAULT, "plugin") && dlerror());
    CHECK(!dlopen("./consumer.so", RTLD_NOW) && dlerror());
    CHECK(fn(0) == 44);
    void *dep = dlopen("liboffset.so", RTLD_NOW | RTLD_NOLOAD);
    CHECK(dep && !dlclose(h) && !strcmp(events, "DPp"));
    CHECK(offset() == 40 && !dlclose(dep) && !strcmp(events, "DPpd"));

    h = dlopen("./plugin.so", RTLD_NOW | RTLD_GLOBAL);
    CHECK(h && !strcmp(events, "DPpdDP"));
    void *consumer = dlopen("./consumer.so", RTLD_NOW);
    CHECK(consumer);
    int (*call)(void) = dlsym(consumer, "consumer");
    CHECK(call && call() == 45);
    CHECK(!dlclose(h) && call() == 45);
    CHECK(!dlclose(consumer) && !strcmp(events, "DPpdDPpd"));
    for (int i = 0; i < 80; ++i) {
        h = dlopen("./plugin.so", RTLD_NOW);
        CHECK(h && !dlclose(h));
    }
    CHECK(used == 328 && releases == 82);
    h = dlopen("./plugin.so", RTLD_NOW | RTLD_NODELETE | RTLD_GLOBAL);
    CHECK(h && dlsym(RTLD_DEFAULT, "plugin") == dlsym(h, "plugin"));
    CHECK(h && !dlclose(h) && used == 330);
    puts("dlopen, dlsym, dlerror and dlclose verified");
    return 0;
}
