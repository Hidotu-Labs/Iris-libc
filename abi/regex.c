/* Bash passes POSIX extended expressions and reads re_nsub directly.
   PCRE2 covers common EREs, with Perl precedence for alternatives. */
#ifdef IRIS_PCRE2
#define _GNU_SOURCE
#define PCRE2_CODE_UNIT_WIDTH 8
#include <pcre2.h>
#include <regex.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

extern int madvise(void *, size_t, int);
int posix_madvise(void *addr, size_t len, int advice)
{
    int saved = errno;
    int error = advice != 4 && madvise(addr, len, advice) ? errno : 0;
    errno = saved;
    return error;
}

int regcomp(regex_t *re, const char *pattern, int flags)
{
    memset(re, 0, sizeof *re);
    if (!(flags & REG_EXTENDED)) return REG_BADPAT;
    int error;
    size_t pos;
    uint32_t options = PCRE2_NEVER_UTF | PCRE2_NEVER_UCP;
    if (flags & REG_ICASE) options |= PCRE2_CASELESS;
    options |= flags & REG_NEWLINE ? PCRE2_MULTILINE : PCRE2_DOTALL | PCRE2_DOLLAR_ENDONLY;
    pcre2_code *code = pcre2_compile((PCRE2_SPTR)pattern, PCRE2_ZERO_TERMINATED,
                                     options, &error, &pos, NULL);
    if (!code) return error == PCRE2_ERROR_HEAP_FAILED ? REG_ESPACE : REG_BADPAT;
    uint32_t groups;
    pcre2_pattern_info(code, PCRE2_INFO_CAPTURECOUNT, &groups);
    re->buffer = (void *)code;
    re->re_nsub = groups;
    re->no_sub = !!(flags & REG_NOSUB);
    return 0;
}

int regexec(const regex_t *re, const char *s, size_t n, regmatch_t matches[restrict n], int flags)
{
    pcre2_code *code = (void *)re->buffer;
    uint32_t opts = 0;
    if (flags & REG_NOTBOL) opts |= PCRE2_NOTBOL;
    if (flags & REG_NOTEOL) opts |= PCRE2_NOTEOL;
    size_t start = 0, end;
    if (flags & REG_STARTEND) {
        if (!matches || matches[0].rm_so < 0 || matches[0].rm_eo < matches[0].rm_so)
            return REG_BADPAT;
        start = matches[0].rm_so;
        end = matches[0].rm_eo;
    } else end = strlen(s);
    pcre2_match_data *data = pcre2_match_data_create_from_pattern(code, NULL);
    if (!data) return REG_ESPACE;
    int rc = pcre2_match(code, (PCRE2_SPTR)s, end, start, opts, data, NULL);
    if (rc >= 0 && !re->no_sub) {
        size_t *offsets = pcre2_get_ovector_pointer(data);
        for (size_t i = 0; i < n; ++i) {
            if (i >= (size_t)rc || offsets[2*i] == PCRE2_UNSET)
                matches[i] = (regmatch_t){-1,-1};
            else matches[i] = (regmatch_t){offsets[2*i], offsets[2*i+1]};
        }
    }
    pcre2_match_data_free(data);
    return rc >= 0 ? 0 : rc == PCRE2_ERROR_NOMATCH ? REG_NOMATCH : REG_ESPACE;
}

size_t regerror(int error, const regex_t *re, char *out, size_t n)
{
    (void)re;
    const char *msg = error == REG_NOMATCH ? "No match" :
        error == REG_ESPACE ? "Memory exhausted" : "Invalid regular expression";
    return snprintf(out, n, "%s", msg)+1;
}

void regfree(regex_t *re)
{
    pcre2_code_free((void *)re->buffer);
    re->buffer = NULL;
}

reg_syntax_t re_syntax_options;

reg_syntax_t re_set_syntax(reg_syntax_t syntax)
{
    reg_syntax_t old = re_syntax_options;
    re_syntax_options = syntax;
    return old;
}

/* Convert common GNU basic and Emacs operators to PCRE2 spelling.
   Bracket expressions keep their own quoting rules. */
static size_t convert(const char *pattern, size_t n, char *out, reg_syntax_t syntax)
{
    int bracket = 0;
    size_t used = 0;
    for (size_t i = 0; i < n; ++i) {
        char c = pattern[i];
        int escaped = c == '\\' && i+1 < n;
        if (escaped) c = pattern[++i];
        if (!escaped) {
            if (c == '[') bracket = 1;
            else if (c == ']') bracket = 0;
        }
        if (!bracket) {
            if (c == '(' || c == ')') escaped ^= !(syntax & RE_NO_BK_PARENS);
            if (c == '|') escaped ^= !(syntax & RE_NO_BK_VBAR);
            if (c == '+' || c == '?') escaped ^= !!(syntax & RE_BK_PLUS_QM);
            if (c == '{' || c == '}') {
                if (!(syntax & RE_INTERVALS)) escaped = 1;
                else escaped ^= !(syntax & RE_NO_BK_BRACES);
            }
            if (escaped && (c == '<' || c == '>')) c = 'b';
            if (escaped && c == '`') c = 'A';
            if (escaped && c == '\'') c = 'z';
        }
        if (escaped) out[used++] = '\\';
        out[used++] = c;
    }
    return used;
}

const char *re_compile_pattern(const char *pattern, size_t n, regex_t *re)
{
    if (n > (SIZE_MAX-1)/2) return "Pattern too large";
    char *text = malloc(n*2+1);
    if (!text) return "Memory exhausted";
    reg_syntax_t syntax = re_syntax_options;
    n = convert(pattern, n, text, syntax);
    uint32_t opts = PCRE2_NEVER_UTF | PCRE2_NEVER_UCP | PCRE2_MULTILINE;
    if (syntax & RE_DOT_NEWLINE) opts |= PCRE2_DOTALL;
    if (syntax & RE_ICASE) opts |= PCRE2_CASELESS;
    int error;
    size_t pos;
    pcre2_code *code = pcre2_compile((PCRE2_SPTR)text, n, opts, &error, &pos, NULL);
    free(text);
    if (!code) return "Invalid regular expression";
    uint32_t groups, empty;
    pcre2_pattern_info(code, PCRE2_INFO_CAPTURECOUNT, &groups);
    pcre2_pattern_info(code, PCRE2_INFO_MATCHEMPTY, &empty);
    re->buffer = (void *)code;
    re->syntax = syntax;
    re->re_nsub = groups;
    re->regs_allocated = REGS_UNALLOCATED;
    re->fastmap_accurate = 0;
    re->can_be_null = !!empty;
    re->no_sub = !!(syntax & RE_NO_SUB);
    re->not_bol = re->not_eol = 0;
    re->newline_anchor = 1;
    return NULL;
}

int re_compile_fastmap(regex_t *re)
{
    if (!re->fastmap || !re->buffer) return -2;
    const unsigned char *bitmap = NULL;
    pcre2_pattern_info((void *)re->buffer, PCRE2_INFO_FIRSTBITMAP, &bitmap);
    for (unsigned i = 0; i < 256; ++i)
        re->fastmap[i] = !bitmap || re->can_be_null || (bitmap[i/8] & (1U << (i%8)));
    re->fastmap_accurate = 1;
    return 0;
}

static int captures(regex_t *re, struct re_registers *regs, pcre2_match_data *data, int count)
{
    unsigned n = re->re_nsub+2;
    if (n < RE_NREGS) n = RE_NREGS;
    if (re->regs_allocated == REGS_UNALLOCATED ||
        (re->regs_allocated == REGS_REALLOCATE && regs->num_regs < n)) {
        regoff_t *start = malloc(n*sizeof *start), *end = malloc(n*sizeof *end);
        if (!start || !end) { free(start); free(end); return -2; }
        if (re->regs_allocated == REGS_REALLOCATE) {
            free(regs->start);
            free(regs->end);
        }
        *regs = (struct re_registers){n, start, end};
        re->regs_allocated = REGS_REALLOCATE;
    }
    const size_t *offsets = pcre2_get_ovector_pointer(data);
    for (unsigned i = 0; i < regs->num_regs; ++i) {
        int present = i < (unsigned)count && offsets[2*i] != PCRE2_UNSET;
        regs->start[i] = present ? (int)offsets[2*i] : -1;
        regs->end[i] = present ? (int)offsets[2*i+1] : -1;
    }
    return 0;
}

static int find_match(regex_t *re, const char *text, int len, int start, int range,
                      struct re_registers *regs, int anchored)
{
    if (start < 0 || start > len) return -1;
    pcre2_code *code = (void *)re->buffer;
    pcre2_match_data *data = pcre2_match_data_create_from_pattern(code, NULL);
    if (!data) return -2;
    long limit = (long)start+range;
    uint32_t opts = (re->not_bol ? PCRE2_NOTBOL : 0) | (re->not_eol ? PCRE2_NOTEOL : 0);
    if (anchored || range < 0) opts |= PCRE2_ANCHORED;
    int result = -1;
    /* Negative ranges search right to left, including overlapping matches. */
    for (int i = start; i >= 0; --i) {
        int rc = pcre2_match(code, (PCRE2_SPTR)text, len, i, opts, data, NULL);
        if (rc == PCRE2_ERROR_NOMATCH) {
            if (range >= 0 || i <= limit) break;
            continue;
        }
        if (rc < 0) { result = -2; break; }
        const size_t *offsets = pcre2_get_ovector_pointer(data);
        if (range >= 0 && (long)offsets[0] > limit) break;
        result = anchored ? (int)(offsets[1]-offsets[0]) : (int)offsets[0];
        if (regs && !re->no_sub && captures(re, regs, data, rc)) result = -2;
        break;
    }
    pcre2_match_data_free(data);
    return result;
}

int re_search(regex_t *re, const char *text, int len, int start, int range,
              struct re_registers *regs)
{ return find_match(re, text, len, start, range, regs, 0); }

int re_match(regex_t *re, const char *text, int len, int start, struct re_registers *regs)
{ return find_match(re, text, len, start, 0, regs, 1); }
#endif
