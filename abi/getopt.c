#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int optind = 1, opterr = 1, optopt;
char *optarg;

struct option {
    const char *name;
    int has_arg;
    int *flag;
    int val;
};

static const char *next;
static int first, last;

/* Rotate processed options ahead of skipped operands, preserving order. */
static void reverse(char **args, int begin, int end)
{
    while (begin < --end) {
        char *tmp = args[begin];
        args[begin++] = args[end];
        args[end] = tmp;
    }
}

static void exchange(char **args)
{
    if (first < last && last < optind) {
        reverse(args, first, last);
        reverse(args, last, optind);
        reverse(args, first, optind);
        first += optind - last;
    } else if (first == last) {
        first = optind;
    }
    last = optind;
}

int getopt_long(int argc, char **argv, const char *spec, const struct option *opts,
    int *index)
{
    optarg = NULL;
    if (!optind || optind < last || !first) {
        if (!optind)
            optind = 1;
        next = NULL;
        first = last = optind;
    }
    int strict = *spec == '+' || getenv("POSIXLY_CORRECT") != NULL;
    int operands = *spec == '-';
    if (*spec == '+' || operands)
        ++spec;
    int report = opterr && *spec != ':';
    if (!next || !*next) {
        exchange(argv);
        while (optind < argc && (argv[optind][0] != '-' || !argv[optind][1])) {
            if (operands) {
                optarg = argv[optind++];
                first = last = optind;
                return 1;
            }
            if (strict)
                return -1;
            ++optind;
        }
        last = optind;
        if (optind == argc || !strcmp(argv[optind], "--")) {
            if (optind < argc) {
                ++optind;
                exchange(argv);
            }
            optind = first;
            return -1;
        }
        char *arg = argv[optind++];
        if (arg[1] == '-' && opts) {
            char *name = arg + 2;
            size_t n = strcspn(name, "=");
            int found = -1;
            for (int i = 0; opts[i].name; ++i) {
                if (strncmp(name, opts[i].name, n))
                    continue;
                if (!opts[i].name[n]) {
                    found = i;
                    break;
                }
                found = found == -1 ? i : -2;
            }
            if (found < 0) {
                if (report)
                    fprintf(stderr, "%s: unrecognized option '%s'\n", argv[0], arg);
                optopt = 0;
                return '?';
            }
            const struct option *o = &opts[found];
            if (name[n]) {
                if (!o->has_arg) {
                    optopt = o->val;
                    return '?';
                }
                optarg = name + n + 1;
            } else if (o->has_arg == 1) {
                if (optind == argc) {
                    optopt = o->val;
                    return *spec == ':' ? ':' : '?';
                }
                optarg = argv[optind++];
            }
            if (index)
                *index = found;
            if (!o->flag)
                return o->val;
            *o->flag = o->val;
            return 0;
        }
        next = arg + 1;
    }
    int c = (unsigned char)*next++;
    const char *entry = strchr(spec, c);
    if (!entry || c == ':') {
        if (report)
            fprintf(stderr, "%s: invalid option -- '%c'\n", argv[0], c);
        optopt = c;
        return '?';
    }
    if (entry[1] == ':') {
        if (*next)
            optarg = (char *)next;
        else if (entry[2] != ':') {
            if (optind == argc) {
                optopt = c;
                return *spec == ':' ? ':' : '?';
            }
            optarg = argv[optind++];
        }
        next = NULL;
    }
    return c;
}
