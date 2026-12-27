#include <ctype.h>
#include <fnmatch.h>
#include <string.h>

static int fold(unsigned char c, int flags)
{
    return flags & FNM_CASEFOLD ? tolower(c) : c;
}

static int literal(const char **p, int flags)
{
    if (**p == '\\' && !(flags & FNM_NOESCAPE) && (*p)[1])
        ++*p;
    return fold(*(*p)++, flags);
}

static int bracket(const char **pattern, unsigned char c, int flags)
{
    const char *p = *pattern;
    int invert = *p == '!' || *p == '^';
    p += invert;
    int hit = 0;
    do {
        if (!*p)
            return c == '[';
        if (p[0] == '[' && p[1] == ':') {
            const char *end = strstr(p + 2, ":]");
            if (!end)
                return c == '[';
#define CLASS(name) if (end - p == (int)sizeof(#name) + 1 && \
    !strncmp(p + 2, #name, sizeof(#name)-1)) hit |= !!is##name(c)
            CLASS(alpha); CLASS(alnum); CLASS(digit); CLASS(space); CLASS(upper);
            CLASS(lower); CLASS(print); CLASS(punct); CLASS(cntrl); CLASS(xdigit);
            CLASS(blank); CLASS(graph);
#undef CLASS
            p = end + 2;
        } else {
            int lo = literal(&p, flags), hi = lo;
            if (*p == '-' && p[1] && p[1] != ']') {
                ++p;
                hi = literal(&p, flags);
            }
            hit |= lo <= fold(c, flags) && fold(c, flags) <= hi;
        }
    } while (*p != ']');
    *pattern = p + 1;
    return hit != invert;
}

int fnmatch(const char *pattern, const char *name, int flags)
{
    const char *s = name, *p = pattern, *star = NULL, *retry = NULL;
    while (*s) {
        int slash = (flags & FNM_PATHNAME) && *s == '/';
        int dot = (flags & FNM_PERIOD) && *s == '.' &&
            (s == name || ((flags & FNM_PATHNAME) && s[-1] == '/'));
        if (!*p && *s == '/' && (flags & FNM_LEADING_DIR))
            return 0;
        if (*p == '*') {
            if (dot)
                return FNM_NOMATCH;
            while (*p == '*')
                ++p;
            star = p;
            retry = s;
            continue;
        }
        int hit = 0;
        if (*p == '?' || *p == '[') {
            char op = *p++;
            hit = !dot && !slash && (op == '?' || bracket(&p, *s, flags));
        } else if (*p && !(*p == '\\' && !(flags & FNM_NOESCAPE) && !p[1])) {
            hit = literal(&p, flags) == fold(*s, flags);
        }
        if (hit) {
            if (slash)
                star = NULL;
            ++s;
        } else if (star && (!(flags & FNM_PATHNAME) || *retry != '/')) {
            p = star;
            s = ++retry;
        } else {
            return FNM_NOMATCH;
        }
    }
    while (*p == '*')
        ++p;
    return *p ? FNM_NOMATCH : 0;
}
