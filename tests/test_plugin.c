/* Host-built DSOs exercise the system ABI, with no Iris headers. */
extern void event(int);
#ifdef DEPENDENCY
__attribute__((constructor)) static void init(void) { event('D'); }
__attribute__((destructor)) static void fini(void) { event('d'); }
int offset(void) { return 40; }
#elif defined(CONSUMER)
extern int plugin(int);
int consumer(void) { return plugin(3); }
#elif defined(WITH_TLS)
_Thread_local int state = 1;
int *tls_address(void) { return &state; }
#else
#include <stdio.h>
extern int offset(void);
int value = 2;
extern void *__dso_handle;
extern int __cxa_atexit(void (*)(void *), void *, void *);
extern void released(void *);
__attribute__((constructor)) static void init(void)
{
    if (__cxa_atexit(released, NULL, __dso_handle)) event('!');
    event('P');
}
__attribute__((destructor)) static void fini(void) { event('p'); }
int plugin(int x) { return x + offset() + value; }
int format(char *buf) { return sprintf(buf, "value=%d", plugin(0)); }
#endif
