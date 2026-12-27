#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

void *__memcpy_chk(void *dst, const void *src, size_t n, size_t capacity)
{
    if (n > capacity)
        abort();
    return memcpy(dst, src, n);
}

/* Iris printf does not implement the %n write conversion. */
int __vfprintf_chk(FILE *stream, int flag, const char *fmt, va_list args)
{
    (void)flag;
    return vfprintf(stream, fmt, args);
}

int __fprintf_chk(FILE *stream, int flag, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int result = __vfprintf_chk(stream, flag, fmt, args);
    va_end(args);
    return result;
}

int __printf_chk(int flag, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int result = __vfprintf_chk(stdout, flag, fmt, args);
    va_end(args);
    return result;
}

char *strerror_r(int error, char *buffer, size_t length)
{
    char *message = strerror(error);
    if (message || !length)
        return message;
    snprintf(buffer, length, "Unknown error %d", error);
    return buffer;
}

extern int __iris_ctype_latin1_enabled(void);

const unsigned short **__ctype_b_loc(void)
{
    /* glibc indexes by signed or unsigned char; entry -1 is EOF.
       The classification bits are stored in network byte order. */
    static unsigned short table[384];
    static const unsigned short *base = table + 128;
    static int previous = -1;
    int latin = __iris_ctype_latin1_enabled();
    if (previous != latin) {
        for (int c = 0; c < 256; ++c) {
            unsigned short mask = (!!isupper(c)) | (!!islower(c) << 1) |
                (!!isalpha(c) << 2) | (!!isdigit(c) << 3) |
                (!!isxdigit(c) << 4) | (!!isspace(c) << 5) |
                (!!isprint(c) << 6) | (!!isgraph(c) << 7) |
                (!!isblank(c) << 8) | (!!iscntrl(c) << 9) |
                (!!ispunct(c) << 10) | (!!isalnum(c) << 11);
            table[c + 128] = __builtin_bswap16(mask);
            if (c >= 128 && c < 255)
                table[c - 128] = table[c + 128];
        }
        previous = latin;
    }
    return &base;
}

size_t __ctype_get_mb_cur_max(void) { return 1; }
int iswprint(unsigned c) { return c < 256 && isprint((int)c); }
int mbsinit(const int *state) { return !state || !*state; }

size_t mbrtoc32(uint32_t *out, const char *s, size_t n, void *state)
{
    (void)state;
    if (!s)
        return 0;
    if (!n)
        return (size_t)-2;
    unsigned char c = *s;
    if (c >= 128 && !__iris_ctype_latin1_enabled()) {
        errno = EILSEQ;
        return (size_t)-1;
    }
    if (out)
        *out = c;
    return c != 0;
}

char *nl_langinfo(int item)
{
    extern const char *__iris_time_item(unsigned);
    if ((unsigned)item >> 16 == 2)
        return (char *)__iris_time_item(item & 65535);
    if (item == 14) /* CODESET */
        return __iris_ctype_latin1_enabled() ? "ISO-8859-1" : "ANSI_X3.4-1968";
    return "";
}

/* Single-byte locales without message catalogs. */
char *dcgettext(const char *domain, const char *message, int category)
{
    (void)domain;
    (void)category;
    return (char *)message;
}

char *textdomain(const char *name)
{
    static char *current;
    if (name) {
        char *copy = strdup(*name ? name : "messages");
        if (!copy)
            return NULL;
        free(current);
        current = copy;
    }
    return current ? current : "messages";
}

char *bindtextdomain(const char *domain, const char *path)
{
    (void)domain;
    return (char *)(path ? path : "/usr/share/locale");
}

char *stpcpy(char *dst, const char *src)
{
    size_t n = strlen(src);
    memcpy(dst, src, n + 1);
    return dst + n;
}

int __vsnprintf_chk(char *dst, size_t size, int flag, size_t capacity,
    const char *fmt, va_list args)
{
    (void)flag;
    if (size > capacity)
        abort();
    return vsnprintf(dst, size, fmt, args);
}

int __snprintf_chk(char *dst, size_t size, int flag, size_t capacity,
    const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int result = __vsnprintf_chk(dst, size, flag, capacity, fmt, args);
    va_end(args);
    return result;
}

ssize_t __read_chk(int fd, void *buffer, size_t size, size_t capacity)
{
    if (size > capacity)
        abort();
    return read(fd, buffer, size);
}

ssize_t __readlink_chk(const char *path, char *buffer, size_t size, size_t capacity)
{
    if (size > capacity)
        abort();
    return readlink(path, buffer, size);
}

int __vasprintf_chk(char **out, int flag, const char *fmt, va_list args)
{
    (void)flag;
    *out = NULL;
    va_list copy;
    va_copy(copy, args);
    int length = vsnprintf(NULL, 0, fmt, copy);
    va_end(copy);
    if (length < 0)
        return -1;
    size_t size = (size_t)length + 1;
    char *buf = malloc(size);
    if (!buf)
        return -1;
    if (vsnprintf(buf, size, fmt, args) != length) {
        free(buf);
        return -1;
    }
    *out = buf;
    return length;
}

void *memrchr(const void *data, int byte, size_t length)
{
    const unsigned char *p = data;
    while (length)
        if (p[--length] == (unsigned char)byte)
            return (void *)(p + length);
    return NULL;
}

void *rawmemchr(const void *data, int byte)
{
    const unsigned char *p = data;
    while (*p != (unsigned char)byte)
        ++p;
    return (void *)p;
}

int putchar(int c) { return fputc(c, stdout); }
size_t strnlen(const char *s, size_t limit)
{
    size_t n = 0;
    while (n < limit && s[n]) ++n;
    return n;
}

void *mempcpy(void *dst, const void *src, size_t n)
{
    return (char *)memcpy(dst, src, n) + n;
}

void *__mempcpy_chk(void *dst, const void *src, size_t n, size_t cap)
{
    return (char *)__memcpy_chk(dst, src, n, cap) + n;
}

void *__memmove_chk(void *dst, const void *src, size_t n, size_t cap)
{
    if (n > cap)
        abort();
    return memmove(dst, src, n);
}

void *__memset_chk(void *dst, int value, size_t n, size_t cap)
{
    if (n > cap)
        abort();
    return memset(dst, value, n);
}

char *__strcpy_chk(char *dst, const char *src, size_t cap)
{
    return __memcpy_chk(dst, src, strlen(src) + 1, cap);
}

char *__stpcpy_chk(char *dst, const char *src, size_t cap)
{
    size_t n = strlen(src);
    return (char *)__memcpy_chk(dst, src, n + 1, cap) + n;
}

size_t __fread_chk(void *dst, size_t cap, size_t width, size_t n, FILE *stream)
{
    if (width && n > cap / width)
        abort();
    return fread(dst, width, n, stream);
}

int __vsprintf_chk(char *dst, int flag, size_t cap, const char *fmt, va_list args)
{
    int n = __vsnprintf_chk(dst, cap, flag, cap, fmt, args);
    if (n >= 0 && (size_t)n >= cap) abort();
    return n;
}

int __sprintf_chk(char *dst, int flag, size_t cap, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = __vsprintf_chk(dst, flag, cap, fmt, args);
    va_end(args);
    return n;
}

int __asprintf_chk(char **dst, int flag, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = __vasprintf_chk(dst, flag, fmt, args);
    va_end(args);
    return n;
}

static const int **case_table(int upper)
{
    static int tables[2][384];
    static const int *base[2] = {tables[0] + 128, tables[1] + 128};
    static int previous = -1;
    int latin = __iris_ctype_latin1_enabled();
    if (previous != latin) {
        for (int i = -128; i < 256; ++i) {
            int c = i == EOF ? EOF : (unsigned char)i;
            tables[0][i + 128] = tolower(c);
            tables[1][i + 128] = toupper(c);
        }
        previous = latin;
    }
    return &base[upper];
}

const int **__ctype_tolower_loc(void) { return case_table(0); }
const int **__ctype_toupper_loc(void) { return case_table(1); }
int iswcntrl(unsigned c) { return c < 256 && iscntrl((int)c); }
int wcwidth(int c) { return !c ? 0 : iswprint(c) ? 1 : -1; }

static char c_locale;
void *uselocale(void *locale)
{
    static void *active = (void *)-1;
    if (locale && locale != (void *)-1 && locale != &c_locale) {
        errno = EINVAL;
        return NULL;
    }
    void *old = active;
    if (locale) active = locale;
    return old;
}

char *nl_langinfo_l(int item, void *locale)
{
    (void)locale;
    return nl_langinfo(item);
}

extern uintmax_t __isoc23_strtoumax(const char *, char **, int);
unsigned long __isoc23_strtoul(const char *s, char **end, int base)
{
    return __isoc23_strtoumax(s, end, base);
}

void *reallocarray(void *old, size_t n, size_t size)
{
    if (size && n > SIZE_MAX/size) { errno = ENOMEM; return NULL; }
    return realloc(old, n*size);
}
long __fdelt_chk(long fd)
{
    if ((unsigned long)fd >= 1024) abort();
    return fd/64;
}
char *__strncpy_chk(char *dst, const char *s, size_t n, size_t cap)
{
    if (n > cap) abort();
    return strncpy(dst, s, n);
}
char *__strcat_chk(char *dst, const char *s, size_t cap)
{
    size_t n = strnlen(dst, cap);
    if (n == cap || strlen(s) >= cap-n) abort();
    return strcat(dst, s);
}
int __isoc23_vsscanf(const char *s, const char *fmt, va_list ap)
{
    return vsscanf(s, fmt, ap);
}
int __isoc23_sscanf(const char *s, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int result = vsscanf(s, fmt, ap);
    va_end(ap);
    return result;
}
long double strtold(const char *s, char **end) { return strtod(s, end); }
int putc(int c, FILE *f) { return fputc(c, f); }
char *fgets_unlocked(char *s, int n, FILE *f) { return fgets(s, n, f); }
int strncasecmp(const char *a, const char *b, size_t n)
{
    while (n--) {
        int x = tolower((unsigned char)*a++), y = tolower((unsigned char)*b++);
        if (!x || x != y) return x-y;
    }
    return 0;
}
int strcasecmp(const char *a, const char *b) { return strncasecmp(a, b, SIZE_MAX); }
char *strcasestr(const char *s, const char *needle)
{
    size_t n = strlen(needle);
    if (!n) return (char *)s;
    for (; *s; ++s) if (!strncasecmp(s, needle, n)) return (char *)s;
    return NULL;
}
char *strchrnul(const char *s, int c)
{
    while (*s && *s != (char)c) ++s;
    return (char *)s;
}
char *dcngettext(const char *domain, const char *a, const char *b, unsigned long n, int category)
{
    return dcgettext(domain, n == 1 ? a : b, category);
}
char *strsignal(int sig)
{
    static char buf[48];
    static const char *const names[] = {
        NULL, "Hangup", "Interrupt", "Quit", "Illegal instruction", "Trace/breakpoint trap",
        "Aborted", "Bus error", "Floating point exception", "Killed", "User defined signal 1",
        "Segmentation fault", "User defined signal 2", "Broken pipe", "Alarm clock", "Terminated",
        "Stack fault", "Child exited", "Continued", "Stopped (signal)", "Stopped",
        "Stopped (tty input)", "Stopped (tty output)", "Urgent I/O condition",
        "CPU time limit exceeded", "File size limit exceeded", "Virtual timer expired",
        "Profiling timer expired", "Window changed", "I/O possible", "Power failure", "Bad system call"
    };
    if (sig > 0 && sig < 32) return (char *)names[sig];
    snprintf(buf, sizeof buf, "Unknown signal %d", sig);
    return buf;
}

extern __typeof__(__fread_chk) __fread_unlocked_chk __attribute__((alias("__fread_chk")));
int iswblank(unsigned c) { return c < 256 && isblank(c); }
int iswspace(unsigned c) { return c < 256 && isspace(c); }
int rpmatch(const char *s)
{
    if (*s == 'y' || *s == 'Y') return 1;
    if (*s == 'n' || *s == 'N') return 0;
    return -1;
}
void *__memset_explicit_chk(void *dst, int byte, size_t n, size_t capacity)
{
    if (n > capacity) abort();
    volatile unsigned char *p = dst;
    while (n--) *p++ = byte;
    return dst;
}

/* Iris has a single numeric convention. Only advertise C/POSIX locales. */
void *newlocale(int mask, const char *name, void *base)
{
    if (!name || mask < 0 || (mask & ~0x1fbf) || (base && base != &c_locale)) {
        errno = EINVAL;
        return NULL;
    }
    if (*name && strcmp(name, "C") && strcmp(name, "POSIX")) {
        errno = ENOENT;
        return NULL;
    }
    return &c_locale;
}
void freelocale(void *locale) { (void)locale; }
float strtof(const char *s, char **end) { return (float)strtod(s, end); }
double strtod_l(const char *s, char **end, void *locale)
{
    (void)locale;
    return strtod(s, end);
}
long double strtold_l(const char *s, char **end, void *locale)
{
    (void)locale;
    return strtold(s, end);
}

const char *strerrorname_np(int code)
{
#define NAME(e) [e] = #e
    static const char *const names[] = {
        [0] = "0",
        NAME(EPERM), NAME(ENOENT), NAME(ESRCH), NAME(EINTR), NAME(EIO),
        NAME(ENXIO), NAME(E2BIG), NAME(ENOEXEC), NAME(EBADF), NAME(ECHILD),
        NAME(EAGAIN), NAME(ENOMEM), NAME(EACCES), NAME(EFAULT), NAME(ENOTBLK),
        NAME(EBUSY), NAME(EEXIST), NAME(EXDEV), NAME(ENODEV), NAME(ENOTDIR),
        NAME(EISDIR), NAME(EINVAL), NAME(ENFILE), NAME(EMFILE), NAME(ENOTTY),
        NAME(ETXTBSY), NAME(EFBIG), NAME(ENOSPC), NAME(ESPIPE), NAME(EROFS),
        NAME(EMLINK), NAME(EPIPE), NAME(EDOM), NAME(ERANGE), NAME(EDEADLK),
        NAME(ENAMETOOLONG), NAME(ENOLCK), NAME(ENOSYS), NAME(ENOTEMPTY), NAME(ELOOP),
        NAME(ENOMSG), NAME(EIDRM), NAME(ECHRNG), NAME(EL2NSYNC), NAME(EL3HLT),
        NAME(EL3RST), NAME(ELNRNG), NAME(EUNATCH), NAME(ENOCSI), NAME(EL2HLT),
        NAME(EBADE), NAME(EBADR), NAME(EXFULL), NAME(ENOANO), NAME(EBADRQC),
        NAME(EBADSLT), NAME(EBFONT), NAME(ENOSTR), NAME(ENODATA), NAME(ETIME),
        NAME(ENOSR), NAME(ENONET), NAME(ENOPKG), NAME(EREMOTE), NAME(ENOLINK),
        NAME(EADV), NAME(ESRMNT), NAME(ECOMM), NAME(EPROTO), NAME(EMULTIHOP),
        NAME(EDOTDOT), NAME(EBADMSG), NAME(EOVERFLOW), NAME(ENOTUNIQ), NAME(EBADFD),
        NAME(EREMCHG), NAME(ELIBACC), NAME(ELIBBAD), NAME(ELIBSCN), NAME(ELIBMAX),
        NAME(ELIBEXEC), NAME(EILSEQ), NAME(ERESTART), NAME(ESTRPIPE), NAME(EUSERS),
        NAME(ENOTSOCK), NAME(EDESTADDRREQ), NAME(EMSGSIZE), NAME(EPROTOTYPE), NAME(ENOPROTOOPT),
        NAME(EPROTONOSUPPORT), NAME(ESOCKTNOSUPPORT), NAME(EOPNOTSUPP), NAME(EPFNOSUPPORT), NAME(EAFNOSUPPORT),
        NAME(EADDRINUSE), NAME(EADDRNOTAVAIL), NAME(ENETDOWN), NAME(ENETUNREACH), NAME(ENETRESET),
        NAME(ECONNABORTED), NAME(ECONNRESET), NAME(ENOBUFS), NAME(EISCONN), NAME(ENOTCONN),
        NAME(ESHUTDOWN), NAME(ETOOMANYREFS), NAME(ETIMEDOUT), NAME(ECONNREFUSED), NAME(EHOSTDOWN),
        NAME(EHOSTUNREACH), NAME(EALREADY), NAME(EINPROGRESS), NAME(ESTALE), NAME(EUCLEAN),
        NAME(ENOTNAM), NAME(ENAVAIL), NAME(EISNAM), NAME(EREMOTEIO), NAME(EDQUOT),
        NAME(ENOMEDIUM), NAME(EMEDIUMTYPE), NAME(ECANCELED), NAME(ENOKEY), NAME(EKEYEXPIRED),
        NAME(EKEYREVOKED), NAME(EKEYREJECTED), NAME(EOWNERDEAD), NAME(ENOTRECOVERABLE), NAME(ERFKILL),
        NAME(EHWPOISON),
    };
#undef NAME
    return (unsigned)code < sizeof names/sizeof *names ? names[code] : NULL;
}

size_t argz_count(const char *argz, size_t len)
{
    size_t count = 0;
    for (size_t i = 0; i < len; ++i) count += !argz[i];
    return count;
}
void argz_extract(const char *argz, size_t len, char **argv)
{
    for (size_t i = 0; i < len; ++i)
        if (!i || !argz[i-1]) *argv++ = (char *)argz+i;
}

extern unsigned long getauxval(unsigned long);
char *secure_getenv(const char *name)
{
    return getauxval(23 /* AT_SECURE */) ? NULL : getenv(name);
}

int strverscmp(const char *a, const char *b)
{
    size_t i = 0, start = 0;
    while (a[i] && a[i] == b[i]) {
        if (!isdigit((unsigned char)a[i])) start = i+1;
        ++i;
    }
    if (a[start] == '0' || b[start] == '0') {
        if (a[i] == '0' && b[i] != '0') return -1;
        if (b[i] == '0' && a[i] != '0') return 1;
        if (i > start) {
            if (isdigit((unsigned char)a[i]) && !isdigit((unsigned char)b[i])) return -1;
            if (isdigit((unsigned char)b[i]) && !isdigit((unsigned char)a[i])) return 1;
        }
    } else if (isdigit((unsigned char)a[start]) && isdigit((unsigned char)b[start])) {
        size_t x = strspn(a+i, "0123456789"), y = strspn(b+i, "0123456789");
        if (x != y) return x < y ? -1 : 1;
    }
    return (unsigned char)a[i] - (unsigned char)b[i];
}

extern void *aligned_alloc(size_t, size_t);
int posix_memalign(void **out, size_t alignment, size_t size)
{
    if (alignment < sizeof(void *) || (alignment & (alignment-1))) return EINVAL;
    int saved = errno;
    void *p = aligned_alloc(alignment, size);
    errno = saved;
    if (!p) return ENOMEM;
    *out = p;
    return 0;
}

size_t strxfrm(char *out, const char *s, size_t size)
{
    size_t n = strlen(s);
    if (size) memcpy(out, s, n < size ? n+1 : size);
    return n;
}

int __xpg_strerror_r(int error, char *out, size_t size)
{
    const char *s = strerror(error);
    size_t n = strlen(s);
    if (size) {
        size_t used = n < size ? n : size-1;
        memcpy(out, s, used);
        out[used] = 0;
    }
    return n < size ? 0 : ERANGE;
}

void setbuf(FILE *stream, char *buf)
{
    setvbuf(stream, buf, buf ? _IOFBF : _IONBF, BUFSIZ);
}

/* Like the string scanner, support decimal conversions and %n. Keep the
   first unmatched byte available for subsequent reads on pipes as well. */
int __isoc23_fscanf(FILE *stream, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int assigned = 0, consumed = 0;
    while (*fmt) {
        int space = isspace((unsigned char)*fmt);
        int conversion = *fmt == '%' && fmt[1] != '%';
        int skip = 0;
        if (conversion) {
            fmt++;
            if (*fmt == '*') { skip = 1; fmt++; }
            if (*fmt == 'n') {
                if (!skip) *va_arg(args, int *) = consumed;
                fmt++;
                continue;
            }
            if (*fmt != 'd' && *fmt != 'u') { errno = EINVAL; break; }
        } else if (*fmt == '%') fmt++;

        int c = fgetc(stream);
        if (space || conversion) {
            while (c != EOF && isspace(c)) {
                consumed++;
                c = fgetc(stream);
            }
        }
        if (space) {
            if (c != EOF) ungetc(c, stream);
            fmt++;
            continue;
        }
        if (c == EOF) {
            if (!assigned) assigned = EOF;
            break;
        }
        if (!conversion) {
            if (c != (unsigned char)*fmt) { ungetc(c, stream); break; }
            consumed++;
            fmt++;
            continue;
        }
        int negative = c == '-';
        if (negative || c == '+') {
            consumed++;
            c = fgetc(stream);
        }
        if (!isdigit(c)) {
            if (c != EOF) ungetc(c, stream);
            break;
        }
        unsigned value = 0;
        do {
            value = value * 10 + (c - '0');
            consumed++;
            c = fgetc(stream);
        } while (isdigit(c));
        if (c != EOF) ungetc(c, stream);
        if (!skip) {
            if (negative) value = -value;
            if (*fmt == 'u') *va_arg(args, unsigned *) = value;
            else *va_arg(args, int *) = (int)value;
            assigned++;
        }
        fmt++;
    }
    va_end(args);
    return assigned;
}
