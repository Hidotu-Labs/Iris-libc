#define _GNU_SOURCE
#include "bench_common.h"

#if defined(__linux__) && defined(__x86_64__) && !defined(__ILP32__)

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define OPS(X) \
    X(stat) X(lstat) X(fstat) X(fstatat) X(statx) X(openat) X(close) \
    X(mkdir) X(mkdirat) X(rmdir) X(umask) X(chmod) X(fchmod) X(lchmod) \
    X(chown) X(lchown) X(fchown) X(readlink) X(readlinkat) X(chdir) \
    X(fchdir) X(getcwd) X(opendir) X(fdopendir) X(dirfd) X(readdir) \
    X(rewinddir) X(closedir) X(fork) X(waitpid) X(raise)

#define DECLARE(name) extern __typeof__(name) iris_##name;
OPS(DECLARE)
#define FIELD(name) __typeof__(name) *name;
struct operations { OPS(FIELD) };
#define HOST(name) .name = name,
#define IRIS(name) .name = iris_##name,
static const struct operations host = { OPS(HOST) };
static const struct operations iris = { OPS(IRIS) };

static char sandbox[] = "/tmp/iris-fs-XXXXXX";
static int root = -1, file = -1;
static volatile size_t sink;

static void cleanup(void)
{
    if (root >= 0) {
        unlinkat(root, "child", AT_REMOVEDIR);
        unlinkat(root, "link", 0);
        unlinkat(root, "file", 0);
        close(root);
    }
    if (file >= 0)
        close(file);
    chdir("/");
    rmdir(sandbox);
}

static void fail(const char *name)
{
    fprintf(stderr, "%s failed during filesystem benchmark (errno %d)\n", name, errno);
    exit(1);
}

#define CHECK(expr) do { if (!(expr)) fail(#expr); } while (0)

static void setup(void)
{
    CHECK(mkdtemp(sandbox));
    CHECK(atexit(cleanup) == 0);
    root = open(sandbox, O_DIRECTORY | O_RDONLY);
    CHECK(root >= 0 && fchdir(root) == 0);
    file = open("file", O_RDWR | O_CREAT | O_EXCL, 0600);
    CHECK(file >= 0 && symlink("file", "link") == 0);
}

static void report(const char *label, size_t count,
    size_t (*run)(const struct operations *, size_t))
{
    double samples[2][TRIALS];
    const struct operations *libs[] = { &host, &iris };
    for (size_t trial = 0; trial < TRIALS; ++trial) {
        for (size_t pass = 0; pass < 2; ++pass) {
            size_t which = (trial + pass) % 2;
            struct timespec start, end;
            CHECK(clock_gettime(CLOCK_MONOTONIC, &start) == 0);
            size_t result = run(libs[which], count);
            CHECK(clock_gettime(CLOCK_MONOTONIC, &end) == 0);
            samples[which][trial] = elapsed_nanoseconds(start, end) / count;
            sink += result;
        }
    }
    double baseline = median(samples[0]), candidate = median(samples[1]);
    printf("| %-30s | %12.2f | %12.2f | %8.2fx |\n",
        label, baseline, candidate, baseline / candidate);
}

#define REPEAT(name, expression) \
    static size_t run_##name(const struct operations *ops, size_t n) \
    { \
        for (size_t i = 0; i < n; ++i) { CHECK(expression); } \
        return n; \
    }

static struct stat st;
static struct statx sx;
static char buf[4096];
REPEAT(stat, ops->stat("file", &st) == 0)
REPEAT(lstat, ops->lstat("link", &st) == 0)
REPEAT(fstat, ops->fstat(file, &st) == 0)
REPEAT(fstatat, ops->fstatat(root, "file", &st, 0) == 0)
REPEAT(statx, ops->statx(root, "file", 0, STATX_BASIC_STATS, &sx) == 0)
REPEAT(readlink, ops->readlink("link", buf, sizeof buf) == 4)
REPEAT(readlinkat, ops->readlinkat(root, "link", buf, sizeof buf) == 4)
REPEAT(chdir, ops->chdir(".") == 0)
REPEAT(fchdir, ops->fchdir(root) == 0)
REPEAT(getcwd, ops->getcwd(buf, sizeof buf) == buf)
REPEAT(mkdir, ops->mkdir("child", 0700) == 0 && ops->rmdir("child") == 0)
REPEAT(mkdirat, ops->mkdirat(root, "child", 0700) == 0 && ops->rmdir("child") == 0)
REPEAT(chmod, ops->chmod("file", 0600) == 0)
REPEAT(fchmod, ops->fchmod(file, 0600) == 0)
REPEAT(lchmod, ops->lchmod("link", 0600) < 0 && (errno == ENOTSUP || errno == ENOSYS))
REPEAT(chown, ops->chown("file", (uid_t)-1, (gid_t)-1) == 0)
REPEAT(fchown, ops->fchown(file, (uid_t)-1, (gid_t)-1) == 0)
REPEAT(lchown, ops->lchown("link", (uid_t)-1, (gid_t)-1) == 0)
REPEAT(umask, ops->umask(0077) == 0077)
REPEAT(raise, ops->raise(0) == 0)

static size_t run_openat(const struct operations *ops, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        int fd = ops->openat(root, "file", O_RDONLY);
        CHECK(fd >= 0 && ops->close(fd) == 0);
    }
    return n;
}

static size_t run_opendir(const struct operations *ops, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        DIR *dir = ops->opendir(".");
        CHECK(dir && ops->dirfd(dir) >= 0 && ops->closedir(dir) == 0);
    }
    return n;
}

static size_t run_fdopendir(const struct operations *ops, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        int fd = ops->openat(root, ".", O_RDONLY | O_DIRECTORY);
        CHECK(fd >= 0);
        DIR *dir = ops->fdopendir(fd);
        CHECK(dir && ops->closedir(dir) == 0);
    }
    return n;
}

static size_t run_scan(const struct operations *ops, size_t n)
{
    DIR *dir = ops->opendir(".");
    CHECK(dir);
    size_t total = 0;
    for (size_t i = 0; i < n; ++i) {
        ops->rewinddir(dir);
        errno = 0;
        while (ops->readdir(dir))
            ++total;
        CHECK(errno == 0);
    }
    CHECK(total == 4 * n && ops->closedir(dir) == 0);
    return total;
}

static size_t run_fork(const struct operations *ops, size_t n)
{
    for (size_t i = 0; i < n; ++i) {
        pid_t child = ops->fork();
        if (!child)
            _exit(0);
        CHECK(child > 0);
        int status;
        pid_t result;
        do {
            result = ops->waitpid(child, &status, 0);
        } while (result < 0 && errno == EINTR);
        CHECK(result == child && WIFEXITED(status) && WEXITSTATUS(status) == 0);
    }
    return n;
}

int main(void)
{
    setup();
    printf("Filesystem and process calls vs %s (median of %d trials)\n", BENCH_LIBC_NAME, TRIALS);
    printf("| %-30s | %12s | %12s | %9s |\n",
        "Operation", "libc ns/op", "Iris ns/op", "speedup");
#define BENCH(name) report(#name, 2000, run_##name)
    BENCH(stat);
    BENCH(lstat);
    BENCH(fstat);
    BENCH(fstatat);
    BENCH(statx);
    BENCH(readlink);
    BENCH(readlinkat);
    BENCH(getcwd);
    BENCH(chdir);
    BENCH(fchdir);
    report("openat+close", 1000, run_openat);
    report("opendir+dirfd+closedir", 1000, run_opendir);
    report("openat+fdopendir+closedir", 1000, run_fdopendir);
    report("rewinddir+readdir (4 entries)", 1000, run_scan);
    report("mkdir+rmdir", 64, run_mkdir);
    report("mkdirat+rmdir", 64, run_mkdirat);
    mode_t old = umask(0077);
    BENCH(umask);
    umask(old);
    BENCH(chmod);
    BENCH(fchmod);
    report("lchmod (link error)", 1000, run_lchmod);
    BENCH(chown);
    BENCH(lchown);
    BENCH(fchown);
    report("raise(0)", 2000, run_raise);
    report("fork+waitpid", 12, run_fork);
    fprintf(stderr, "filesystem benchmark checksum: %zu\n", sink);
    return 0;
}
#else
#include <stdio.h>
int main(void)
{
    puts("Filesystem benchmarks require x86-64 Linux (LP64).");
    return 0;
}
#endif
