#define _GNU_SOURCE
#include <errno.h>
#include <grp.h>
#include <pwd.h>
#include <pthread.h>
#include <math.h>
#include <stdio.h>
#include <regex.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "coreutils ABI line %d failed\n", __LINE__); return 1; } } while (0)

static int cmp(const void *a, const void *b, void *order)
{
    return (*(const int *)a - *(const int *)b) * *(const int *)order;
}

static int check_spawn(void)
{
    int fds[2], status;
    pid_t child;
    char *args[] = {"printenv", "IRIS_CHILD", NULL};
    char *env[] = {"IRIS_CHILD=spawn", NULL};
    CHECK(pipe(fds) == 0);
    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attr;
    sigset_t defaults;
    sigemptyset(&defaults);
    sigaddset(&defaults, SIGPIPE);
    CHECK(!posix_spawnattr_init(&attr));
    CHECK(!posix_spawnattr_setsigdefault(&attr, &defaults));
    CHECK(!posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF));
    CHECK(!posix_spawn_file_actions_init(&actions));
    CHECK(!posix_spawn_file_actions_addclose(&actions, fds[0]));
    CHECK(!posix_spawn_file_actions_adddup2(&actions, fds[1], STDOUT_FILENO));
    CHECK(!posix_spawn_file_actions_addclose(&actions, fds[1]));
    CHECK(posix_spawn(&child, "/dev/null/missing", &actions, &attr, args, env) == ENOTDIR);
    CHECK(!posix_spawnp(&child, "printenv", &actions, &attr, args, env));
    close(fds[1]);
    char output[32];
    CHECK(read(fds[0], output, sizeof output) == 6 && !memcmp(output, "spawn\n", 6));
    close(fds[0]);
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && !WEXITSTATUS(status));
    CHECK(!posix_spawn_file_actions_destroy(&actions));
    CHECK(!posix_spawnattr_destroy(&attr));
    return 0;
}

#ifdef TEST_GNU_REGEX
static int check_regex(void)
{
    regex_t re = {0};
    struct re_registers regs = {0};
    reg_syntax_t old = re_set_syntax(RE_SYNTAX_POSIX_BASIC);
    const char pattern[] = "\\([a-z]\\+\\):[0-9]";
    CHECK(!re_compile_pattern(pattern, sizeof pattern-1, &re));
    const char text[] = "ab:1 cd:2";
    CHECK(re_search(&re, text, 9, 0, 9, &regs) == 0);
    CHECK(regs.start[1] == 0 && regs.end[1] == 2);
    CHECK(re_search(&re, text, 9, 9, -9, &regs) == 6);
    CHECK(re_match(&re, text, 9, 5, &regs) == 4);
    CHECK(regs.start[1] == 5 && regs.end[1] == 7);
    CHECK(re_match(&re, text, 9, 4, NULL) == -1);
    free(regs.start);
    free(regs.end);
    regfree(&re);
    re_set_syntax(old);
    return 0;
}
#endif

static int initialized;
static void initialize(void) { ++initialized; }

static int check_runtime(void)
{
    pthread_once_t once = PTHREAD_ONCE_INIT;
    CHECK(!pthread_once(&once, initialize));
    CHECK(!pthread_once(&once, initialize) && initialized == 1);
    pthread_key_t key;
    CHECK(!pthread_key_create(&key, NULL));
    CHECK(!pthread_getspecific(key));
    CHECK(!pthread_setspecific(key, &initialized));
    CHECK(pthread_getspecific(key) == &initialized);
    CHECK(!pthread_key_delete(key));

    void *mem = NULL;
    CHECK(posix_memalign(&mem, 3, 64) == EINVAL && !mem);
    CHECK(!posix_memalign(&mem, 64, 11) && mem && !((unsigned long)mem % 64));
    free(mem);
    char keybuf[5];
    CHECK(strxfrm(NULL, "iris", 0) == 4);
    CHECK(strxfrm(keybuf, "iris", sizeof keybuf) == 4 && !strcmp(keybuf, "iris"));
    CHECK(log2(8.0) == 3.0);
    int value, consumed;
    unsigned u;
    CHECK(fscanf(stdin, "%d:%*d:%u%n", &value, &u, &consumed) == 2);
    CHECK(value == -17 && u == 42 && consumed == 8);
    CHECK(fgetc(stdin) == '!');
    return 0;
}

int main(void)
{
    CHECK(!check_runtime());
    CHECK(!check_spawn());
#ifdef TEST_GNU_REGEX
    CHECK(!check_regex());
#endif
    int values[40], order = -1;
    for (int i = 0; i < 40; ++i) values[i] = (i*7)%40;
    qsort_r(values, 40, sizeof *values, cmp, &order);
    for (int i = 0; i < 40; ++i) CHECK(values[i] == 39-i);

    char buf[4096];
    CHECK(snprintf(buf, sizeof buf, "%.2Lf", 1.25L) == 4 && !strcmp(buf, "1.25"));
    struct passwd pw, *user;
    struct group gr, *group;
    CHECK(getpwnam_r("root", &pw, buf, 1, &user) == ERANGE && !user);
    CHECK(!getpwnam_r("root", &pw, buf, sizeof buf, &user) && user == &pw);
    CHECK(!strcmp(pw.pw_name, "root") && pw.pw_uid == 0);
    CHECK(getgrnam_r("root", &gr, buf, 1, &group) == ERANGE && !group);
    CHECK(!getgrnam_r("root", &gr, buf+1, sizeof buf-1, &group) && group == &gr);
    CHECK(!strcmp(gr.gr_name, "root") && gr.gr_gid == 0 && gr.gr_mem);

    size_t cap = 1;
    char *line = malloc(cap);
    CHECK(line && ungetc(':', stdin) == ':');
    CHECK(getdelim(&line, &cap, ':', stdin) == 1 && !strcmp(line, ":"));
    CHECK(getdelim(&line, &cap, ':', stdin) == 4 && !memcmp(line, "a\0b:", 4));
    CHECK(getdelim(&line, &cap, 0, stdin) == 4 && !memcmp(line, "end\0", 4));
    CHECK(getdelim(&line, &cap, 0, stdin) == 1 && !strcmp(line, "x"));
    CHECK(getdelim(&line, &cap, 0, stdin) == -1 && feof(stdin));
    free(line);
    return 0;
}
