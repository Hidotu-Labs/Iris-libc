/* This DSO is built against the host libc independently of the executable. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *label;

__attribute__((constructor)) static void init(void)
{
    if (getenv("IRIS_PROBE") && !setenv("IRIS_LIBRARY", "ready", 1))
        label = strdup("shared object");
}

char *library_message(const char *arg)
{
    if (!label)
        return NULL;
    size_t size = strlen(label) + strlen(arg) + 2;
    char *message = malloc(size);
    if (message)
        snprintf(message, size, "%s %s", label, arg);
    return message;
}

__attribute__((destructor)) static void fini(void)
{
    free(label);
    puts("library destructor");
}
