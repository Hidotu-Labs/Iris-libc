/* Optional shell facilities. Report unavailable operations to callers. */
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

void *iconv_open(const char *to, const char *from)
{
    (void)to; (void)from;
    errno = EINVAL;
    return (void *)-1;
}
size_t iconv(void *cd, char **in, size_t *left, char **out, size_t *space)
{
    (void)cd; (void)in; (void)left; (void)out; (void)space;
    errno = EBADF;
    return (size_t)-1;
}
int iconv_close(void *cd) { (void)cd; errno = EBADF; return -1; }

#ifndef IRIS_PCRE2
int regcomp(void *re, const char *pattern, int flags)
{
    (void)re; (void)pattern; (void)flags;
    return 16; /* REG_ESIZE */
}
int regexec(const void *re, const char *s, size_t n, void *match, int flags)
{
    (void)re; (void)s; (void)n; (void)match; (void)flags;
    return 1;
}
size_t regerror(int code, const void *re, char *out, size_t n)
{
    (void)code; (void)re;
    return snprintf(out, n, "Regular expressions unavailable")+1;
}
void regfree(void *re) { (void)re; }
#endif

int getaddrinfo(const char *host, const char *port, const void *hints, void **result)
{
    (void)host; (void)port; (void)hints;
    *result = NULL;
    errno = ENOSYS;
    return -11; /* EAI_SYSTEM */
}
void freeaddrinfo(void *result) { free(result); }
const char *gai_strerror(int code)
{
    return code == -11 ? "System error" : "Unknown address error";
}
void setservent(int stayopen) { (void)stayopen; }
void endservent(void) {}
void *getservent(void) { errno = ENOSYS; return NULL; }

/* Optional facilities imported by libcrypto, outside the digest API. */
int getcontext(void *ctx) { (void)ctx; errno = ENOSYS; return -1; }
int swapcontext(void *out, const void *in)
{
    (void)out; (void)in;
    errno = ENOSYS;
    return -1;
}
void makecontext(void *ctx, void (*func)(void), int count, ...)
{
    (void)ctx; (void)func; (void)count;
    errno = ENOSYS;
}
int dladdr(const void *addr, void *info) { (void)addr; (void)info; return 0; }
void *gethostbyname(const char *name) { (void)name; errno = ENOSYS; return NULL; }
int getnameinfo(const void *addr, unsigned len, char *host, unsigned hlen,
                char *service, unsigned slen, int flags)
{
    (void)addr; (void)len; (void)host; (void)hlen;
    (void)service; (void)slen; (void)flags;
    errno = ENOSYS;
    return -11;
}
void openlog(const char *ident, int options, int facility)
{
    (void)ident; (void)options; (void)facility;
    errno = ENOSYS;
}
void closelog(void) {}
void __syslog_chk(int priority, int flag, const char *fmt, ...)
{
    (void)priority; (void)flag; (void)fmt;
    errno = ENOSYS;
}
