#include <errno.h>
#include <grp.h>
#include <limits.h>
#include <stdint.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int parse_id(const char *s, unsigned *id)
{
    char *end;
    if (*s < '0' || *s > '9')
        return 0;
    unsigned long value = strtoul(s, &end, 10);
    if (*end || value >= UINT_MAX)
        return 0;
    *id = value;
    return 1;
}

/* The two databases have separate storage so callers can use the results
   of a passwd and group lookup simultaneously. */
static FILE *database[2];
static const char *db_path(int group) { return group ? "/etc/group" : "/etc/passwd"; }

struct record {
    char *line;
    size_t capacity;
    struct passwd pw;
    struct group gr;
    char **members;
};

static void *read_record(const char *name, unsigned id, int group, struct record *r)
{
    int saved = errno;
    int iterate = !name && id == UINT_MAX;
    FILE *file = iterate ? database[group] : NULL;
    if (!file) file = fopen(db_path(group), "r");
    if (iterate) database[group] = file;
    if (!file)
        return NULL;
    void *result = NULL;
    ssize_t n;
    errno = 0;
    while ((n = getline(&r->line, &r->capacity, file)) >= 0) {
        char *fields[7] = {0}, *s = r->line;
        if (!n || *s == '#')
            continue;
        if (s[n-1] == '\n')
            s[n-1] = 0;
        int count = group ? 4 : 7;
        for (int i = 0; i < count; ++i) {
            fields[i] = s;
            s = strchr(s, ':');
            if (!s)
                break;
            *s++ = 0;
        }
        unsigned key, gid;
        if (!fields[count-1] || !parse_id(fields[2], &key) ||
            (!iterate && (name ? strcmp(name, fields[0]) != 0 : id != key)))
            continue;
        if (!group) {
            if (!parse_id(fields[3], &gid))
                continue;
            r->pw = (struct passwd){fields[0], fields[1], key, gid, fields[4], fields[5], fields[6]};
            result = &r->pw;
        } else {
            size_t slots = 2;
            for (s = fields[3]; *s; ++s)
                slots += *s == ',';
            char **list = realloc(r->members, slots * sizeof(*list));
            if (!list)
                break;
            r->members = list;
            char *state = NULL;
            size_t used = 0;
            for (s = strtok_r(fields[3], ",", &state); s; s = strtok_r(NULL, ",", &state))
                r->members[used++] = s;
            r->members[used] = NULL;
            r->gr = (struct group){fields[0], fields[1], key, r->members};
            result = &r->gr;
        }
        break;
    }
    int error = errno;
    if (!iterate) fclose(file);
    errno = result || !error ? saved : error;
    return result;
}

static void *lookup(const char *name, unsigned id, int group)
{
    static struct record records[2];
    return read_record(name, id, group, &records[group]);
}

/* Pack the matching record in caller storage, including an aligned
   pointer array for group members. Leave the shared iterators untouched. */
static int lookup_r(const char *name, int group, void *entry, char *buf,
    size_t size, int *found)
{
    struct record r = {0};
    int saved = errno;
    errno = 0;
    void *match = read_record(name, 0, group, &r);
    int error = match ? 0 : errno;
    if (match) {
        char *last = group ? r.gr.gr_passwd : r.pw.pw_shell;
        size_t n = 0;
        if (group)
            while (r.members[n]) last = r.members[n++];
        size_t bytes = (size_t)(last - r.line) + strlen(last) + 1;
        size_t skip = group ? (-(uintptr_t)buf % _Alignof(char *)) : 0;
        size_t pointers = group ? (n+1)*sizeof(char *) : 0;
        if (size < skip + pointers || size - skip - pointers < bytes) {
            error = ERANGE;
        } else {
            char *text = buf + skip + pointers;
            memcpy(text, r.line, bytes);
#define FIELD(p) (text + ((p) - r.line))
            if (group) {
                char **members = (void *)(buf+skip);
                for (size_t i = 0; i < n; ++i) members[i] = FIELD(r.members[i]);
                members[n] = NULL;
                *(struct group *)entry = (struct group){text, FIELD(r.gr.gr_passwd),
                    r.gr.gr_gid, members};
            } else {
                *(struct passwd *)entry = (struct passwd){text, FIELD(r.pw.pw_passwd),
                    r.pw.pw_uid, r.pw.pw_gid, FIELD(r.pw.pw_gecos), FIELD(r.pw.pw_dir),
                    FIELD(r.pw.pw_shell)};
            }
#undef FIELD
        }
    }
    *found = match && !error;
    free(r.line);
    free(r.members);
    errno = saved;
    return error;
}

int getpwnam_r(const char *name, struct passwd *entry, char *buf, size_t size,
    struct passwd **result)
{
    int found;
    int error = lookup_r(name, 0, entry, buf, size, &found);
    *result = found ? entry : NULL;
    return error;
}

int getgrnam_r(const char *name, struct group *entry, char *buf, size_t size,
    struct group **result)
{
    int found;
    int error = lookup_r(name, 1, entry, buf, size, &found);
    *result = found ? entry : NULL;
    return error;
}

struct passwd *getpwuid(uid_t id) { return id == UINT_MAX ? NULL : lookup(NULL, id, 0); }
struct passwd *getpwnam(const char *name) { return lookup(name, 0, 0); }
struct group *getgrgid(gid_t id) { return id == UINT_MAX ? NULL : lookup(NULL, id, 1); }
struct group *getgrnam(const char *name) { return lookup(name, 0, 1); }

static void close_db(int group)
{
    if (database[group]) fclose(database[group]);
    database[group] = NULL;
}
void endpwent(void) { close_db(0); }
void endgrent(void) { close_db(1); }
void setpwent(void) { endpwent(); database[0] = fopen(db_path(0), "r"); }
void setgrent(void) { endgrent(); database[1] = fopen(db_path(1), "r"); }
struct passwd *getpwent(void) { return lookup(NULL, UINT_MAX, 0); }
struct group *getgrent(void) { return lookup(NULL, UINT_MAX, 1); }

int getgrouplist(const char *name, gid_t primary, gid_t *groups, int *count)
{
    int capacity = *count, used = 1;
    if (capacity > 0) groups[0] = primary;
    setgrent();
    struct group *g;
    while ((g = getgrent())) {
        if (g->gr_gid == primary) continue;
        for (char **m = g->gr_mem; *m; ++m) {
            if (strcmp(name, *m)) continue;
            if (used < capacity) groups[used] = g->gr_gid;
            ++used;
            break;
        }
    }
    endgrent();
    *count = used;
    return used > capacity ? -1 : used;
}
