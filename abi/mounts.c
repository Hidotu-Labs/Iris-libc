#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct mntent {
    char *device, *directory, *type, *options;
    int frequency, pass;
};

FILE *setmntent(const char *path, const char *mode) { return fopen(path, mode); }
int endmntent(FILE *file)
{
    if (file) fclose(file);
    return 1;
}

static void unescape(char *p)
{
    char *dst = p;
    while (*p) {
        if (*p == '\\' && p[1] >= '0' && p[1] <= '3' &&
            p[2] >= '0' && p[2] <= '7' && p[3] >= '0' && p[3] <= '7') {
            *dst++ = (p[1]-'0')*64 + (p[2]-'0')*8 + p[3]-'0';
            p += 4;
        } else *dst++ = *p++;
    }
    *dst = 0;
}

struct mntent *getmntent(FILE *file)
{
    static char *line;
    static size_t capacity;
    static struct mntent entry;
    while (getline(&line, &capacity, file) >= 0) {
        char *fields[6] = {0}, *save;
        int n = 0;
        for (char *s = strtok_r(line, " \t\n", &save); s && n < 6;
             s = strtok_r(NULL, " \t\n", &save)) {
            if (*s == '#') break;
            unescape(s);
            fields[n++] = s;
        }
        if (n < 4) continue;
        entry = (struct mntent){fields[0], fields[1], fields[2], fields[3],
            n > 4 ? atoi(fields[4]) : 0, n > 5 ? atoi(fields[5]) : 0};
        return &entry;
    }
    return NULL;
}

char *hasmntopt(const struct mntent *entry, const char *key)
{
    size_t n = strlen(key);
    for (char *p = entry->options; p && *p; ) {
        if (!strncmp(p, key, n) && (!p[n] || p[n] == ',' || p[n] == '=')) return p;
        p = strchr(p, ',');
        if (p) ++p;
    }
    return NULL;
}
