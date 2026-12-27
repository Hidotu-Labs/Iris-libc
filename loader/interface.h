#ifndef IRIS_LOADER_INTERFACE_H
#define IRIS_LOADER_INTERFACE_H
/* Installed in the standalone libc before running any constructors. */
struct iris_dl {
    void *(*open)(const char *, int, void *, char **);
    void *(*symbol)(void *, const char *, void *);
    int (*close)(void *);
    char *(*error)(void);
};
#endif
