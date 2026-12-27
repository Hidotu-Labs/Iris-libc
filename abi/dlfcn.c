#include <dlfcn.h>
#include <stddef.h>
#include "../loader/interface.h"

extern char **environ;
#ifdef IRIS_STANDALONE
struct iris_dl __iris_dl;
#else
static struct iris_dl __iris_dl;
#endif

static char *unavailable;

void *iris_dlopen(const char *path, int flags)
{
    if (__iris_dl.open)
        return __iris_dl.open(path, flags, __builtin_return_address(0), environ);
    unavailable = "dlopen requires the Iris interpreter";
    return NULL;
}

void *iris_dlsym(void *handle, const char *name)
{
    if (__iris_dl.symbol)
        return __iris_dl.symbol(handle, name, __builtin_return_address(0));
    unavailable = "dlsym requires the Iris interpreter";
    return NULL;
}

int iris_dlclose(void *handle)
{
    if (__iris_dl.close) return __iris_dl.close(handle);
    unavailable = "dlclose requires the Iris interpreter";
    return -1;
}

char *iris_dlerror(void)
{
    if (__iris_dl.error) return __iris_dl.error();
    char *message = unavailable;
    unavailable = NULL;
    return message;
}

#define DL_VERSIONS(fn) \
    __asm__(".symver iris_" #fn "," #fn "@GLIBC_2.2.5"); \
    __asm__(".symver iris_" #fn "," #fn "@@GLIBC_2.34")
DL_VERSIONS(dlopen);
DL_VERSIONS(dlsym);
DL_VERSIONS(dlclose);
DL_VERSIONS(dlerror);
