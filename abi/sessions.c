#include <errno.h>
#include <fcntl.h>
#include <pwd.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

/* The x86-64 Linux utmpx file format uses a 32-bit timestamp. */
struct session {
    short type;
    int pid;
    char tty[32], id[4], user[32], host[256];
    int status, session, seconds, micros, address[4];
    char reserved[20];
};
_Static_assert(sizeof(struct session) == 384, "utmpx record size");
static char database[4096] = "/var/run/utmp";
static FILE *records;

void endutxent(void)
{
    if (records) fclose(records);
    records = NULL;
}
int utmpxname(const char *name)
{
    if (!name || !*name) { errno = EINVAL; return -1; }
    if (strlen(name) >= sizeof database) { errno = ENAMETOOLONG; return -1; }
    endutxent();
    strcpy(database, name);
    return 0;
}
void setutxent(void)
{
    if (records) rewind(records);
    else records = fopen(database, "re");
}
struct session *getutxent(void)
{
    static struct session current;
    if (!records) setutxent();
    if (records && fread(&current, sizeof current, 1, records) == 1) return &current;
    return NULL;
}

char *getlogin(void)
{
    static char login[256];
    char buf[32];
    int fd = open("/proc/self/loginuid", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        ssize_t n = read(fd, buf, sizeof buf-1);
        close(fd);
        if (n > 0) {
            buf[n] = 0;
            struct passwd *pw = getpwuid(strtoul(buf, NULL, 10));
            if (pw && strlen(pw->pw_name) < sizeof login)
                return strcpy(login, pw->pw_name);
        }
    }
    errno = ENXIO;
    return NULL;
}

long gethostid(void)
{
    int32_t id;
    int fd = open("/etc/hostid", O_RDONLY | O_CLOEXEC);
    if (fd >= 0) {
        ssize_t n = read(fd, &id, sizeof id);
        close(fd);
        if (n == sizeof id) return id;
    }
    char host[256], *line = NULL;
    if (gethostname(host, sizeof host)) return 0;
    FILE *f = fopen("/etc/hosts", "re");
    if (!f) return 0;
    size_t cap = 0;
    uint32_t addr = 0;
    while (getline(&line, &cap, f) >= 0) {
        line[strcspn(line, "#")] = 0;
        char *state, *ip = strtok_r(line, " \t\n", &state);
        if (!ip) continue;
        unsigned a, b, c, d;
        if (sscanf(ip, "%u.%u.%u.%u", &a, &b, &c, &d) != 4 || (a|b|c|d) > 255)
            continue;
        for (char *s; (s = strtok_r(NULL, " \t\n", &state)); )
            if (!strcmp(s, host)) { addr = c | d<<8 | a<<16 | b<<24; break; }
        if (addr) break;
    }
    free(line);
    fclose(f);
    return (int32_t)addr;
}
