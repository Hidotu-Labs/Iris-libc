/* Single-byte C and Latin-1 locales. wchar_t is 32 bits on x86-64 Linux. */
#include <ctype.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern int __iris_ctype_latin1_enabled(void);
extern size_t mbrtoc32(uint32_t *, const char *, size_t, void *);
extern int wcwidth(int);

static int valid(unsigned c) { return c < 128 || (c < 256 && __iris_ctype_latin1_enabled()); }
unsigned btowc(int c) { return valid(c) ? (unsigned)c : UINT32_MAX; }
int wctob(unsigned c) { return valid(c) ? (int)c : -1; }
unsigned towupper(unsigned c) { return valid(c) ? (unsigned)toupper(c) : c; }
unsigned towlower(unsigned c) { return valid(c) ? (unsigned)tolower(c) : c; }
int iswalnum(unsigned c) { return valid(c) && isalnum(c); }
int iswupper(unsigned c) { return valid(c) && isupper(c); }
int iswlower(unsigned c) { return valid(c) && islower(c); }

static const struct { const char *name; int (*test)(int); } classes[] = {
    {"alpha", isalpha}, {"alnum", isalnum}, {"digit", isdigit}, {"blank", isblank},
    {"cntrl", iscntrl}, {"graph", isgraph}, {"lower", islower}, {"print", isprint},
    {"punct", ispunct}, {"space", isspace}, {"upper", isupper}, {"xdigit", isxdigit}
};
unsigned long wctype(const char *name)
{
    for (size_t i = 0; i < sizeof classes/sizeof *classes; ++i)
        if (!strcmp(name, classes[i].name)) return i+1;
    return 0;
}
int iswctype(unsigned c, unsigned long type)
{
    return valid(c) && type && type <= sizeof classes/sizeof *classes && classes[type-1].test(c);
}
size_t wcslen(const wchar_t *s)
{
    const wchar_t *p = s;
    while (*p) ++p;
    return p-s;
}
int wcswidth(const wchar_t *s, size_t n)
{
    size_t i = 0;
    while (i < n && s[i]) {
        if (wcwidth(s[i]) < 0) return -1;
        ++i;
    }
    return i;
}
wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n)
{
    for (size_t i = 0; i < n; ++i) if (s[i] == c) return (wchar_t *)(s+i);
    return NULL;
}
wchar_t *wcschr(const wchar_t *s, wchar_t c)
{
    while (*s && *s != c) ++s;
    return *s == c ? (wchar_t *)s : NULL;
}
wchar_t *wmemcpy(wchar_t *d, const wchar_t *s, size_t n) { return memcpy(d, s, n*sizeof *d); }
wchar_t *wcsdup(const wchar_t *s)
{
    size_t n = wcslen(s)+1;
    wchar_t *d = malloc(n*sizeof *d);
    return d ? wmemcpy(d, s, n) : NULL;
}
int wcsncmp(const wchar_t *a, const wchar_t *b, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
        if (!a[i]) break;
    }
    return 0;
}
int wcscmp(const wchar_t *a, const wchar_t *b) { return wcsncmp(a, b, SIZE_MAX); }
int wcscoll(const wchar_t *a, const wchar_t *b) { return wcscmp(a, b); }
size_t mbrtowc(wchar_t *out, const char *s, size_t n, void *state)
{
    return mbrtoc32((uint32_t *)out, s, n, state);
}
size_t __mbrlen(const char *s, size_t n, void *state) { return mbrtowc(NULL, s, n, state); }
int mbtowc(wchar_t *out, const char *s, size_t n)
{
    size_t r = mbrtowc(out, s, n, NULL);
    return r > 1 ? -1 : (int)r;
}
int mblen(const char *s, size_t n) { return mbtowc(NULL, s, n); }
size_t wcrtomb(char *out, wchar_t c, void *state)
{
    (void)state;
    if (!out) return 1;
    if (!valid(c)) { errno = EILSEQ; return SIZE_MAX; }
    *out = c;
    return 1;
}
int wctomb(char *out, wchar_t c) { return out ? (int)wcrtomb(out, c, NULL) : 0; }
size_t mbsnrtowcs(wchar_t *out, const char **src, size_t n, size_t len, void *state)
{
    size_t i = 0;
    while (i < n && (!out || i < len)) {
        size_t r = mbrtowc(out ? out+i : NULL, *src+i, 1, state);
        if (r != 1) {
            if (out) *src = r ? *src+i : NULL;
            return r ? SIZE_MAX : i;
        }
        ++i;
    }
    if (out) *src += i;
    return i;
}
size_t wcsnrtombs(char *out, const wchar_t **src, size_t n, size_t len, void *state)
{
    size_t i = 0;
    char tmp;
    while (i < n && (!out || i < len)) {
        wchar_t c = (*src)[i];
        size_t r = wcrtomb(out ? out+i : &tmp, c, state);
        if (r != 1 || !c) {
            if (out) *src = c ? *src+i : NULL;
            return c ? SIZE_MAX : i;
        }
        ++i;
    }
    if (out) *src += i;
    return i;
}
size_t mbsrtowcs(wchar_t *d, const char **s, size_t n, void *st)
{ return mbsnrtowcs(d, s, SIZE_MAX, n, st); }
size_t wcsrtombs(char *d, const wchar_t **s, size_t n, void *st)
{ return wcsnrtombs(d, s, SIZE_MAX, n, st); }
size_t mbstowcs(wchar_t *d, const char *s, size_t n) { return mbsrtowcs(d, &s, n, NULL); }
size_t wcstombs(char *d, const wchar_t *s, size_t n) { return wcsrtombs(d, &s, n, NULL); }
size_t __mbstowcs_chk(wchar_t *d, const char *s, size_t n, size_t cap)
{
    if (d && n > cap) abort();
    return mbstowcs(d, s, n);
}
size_t __mbsrtowcs_chk(wchar_t *d, const char **s, size_t n, void *st, size_t cap)
{
    if (d && n > cap) abort();
    return mbsrtowcs(d, s, n, st);
}
size_t __wcsrtombs_chk(char *d, const wchar_t **s, size_t n, void *st, size_t cap)
{
    if (d && n > cap) abort();
    return wcsrtombs(d, s, n, st);
}
size_t __wcrtomb_chk(char *d, wchar_t c, void *st, size_t cap)
{
    if (d && !cap) abort();
    return wcrtomb(d, c, st);
}
