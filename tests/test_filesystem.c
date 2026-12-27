#define _GNU_SOURCE
#include <dirent.h>
#include <fnmatch.h>
#include <sys/xattr.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#define CHECK(expr) do { if (!(expr)) { \
    fprintf(stderr, "filesystem line %d failed (%s), errno=%d\n", __LINE__, #expr, errno); \
    return 1; } } while (0)

static volatile sig_atomic_t caught;
static void handler(int sig) { caught = sig; }

int main(void)
{
    char buf[32];
    char *cwd = getcwd(NULL, 0);
    CHECK(cwd && cwd[0] == '/');
    CHECK(!getcwd(buf, 1) && errno == ERANGE);
    CHECK(!getcwd(buf, 0) && errno == EINVAL);
    DIR *dir = opendir(".");
    CHECK(dir);
    int root = dirfd(dir);
    struct stat st;
    CHECK(!stat("link", &st) && S_ISREG(st.st_mode) && st.st_size == 4);
    CHECK(!lstat("link", &st) && S_ISLNK(st.st_mode));
    CHECK(readlink("link", buf, 2) == 2 && !memcmp(buf, "da", 2));
    CHECK(readlinkat(root, "link", buf, sizeof buf) == 4 && !memcmp(buf, "data", 4));
    CHECK(!fstatat(root, "link", &st, AT_SYMLINK_NOFOLLOW) && S_ISLNK(st.st_mode));
    struct statx sx;
    CHECK(!statx(root, "link", 0, STATX_BASIC_STATS, &sx) && sx.stx_size == 4);
    CHECK(stat("missing", &st) == -1 && errno == ENOENT);
    CHECK(!opendir("data") && errno == ENOTDIR);
    int fd = openat(root, "data", O_RDONLY);
    CHECK(fd >= 0 && !fdopendir(fd) && errno == ENOTDIR);
    CHECK(!fstat(fd, &st) && sx.stx_ino == st.st_ino);
    CHECK(!faccessat(root, "data", R_OK, 0));
    if (!setxattr("data", "user.iris", "abc", 3, XATTR_CREATE)) {
        CHECK(fgetxattr(fd, "user.iris", buf, sizeof buf) == 3 && !memcmp(buf, "abc", 3));
        CHECK(llistxattr("data", NULL, 0) >= 10);
        CHECK(!fsetxattr(fd, "user.iris", "d", 1, XATTR_REPLACE));
        CHECK(getxattr("link", "user.iris", buf, sizeof buf) == 1 && buf[0] == 'd');
        CHECK(!lremovexattr("data", "user.iris"));
        CHECK(getxattr("data", "user.iris", NULL, 0) == -1 && errno == ENODATA);
    } else CHECK(errno == ENOTSUP);
    CHECK(!close(fd));
    CHECK(!fnmatch("file-[[:digit:]]*", "file-23", 0));
    CHECK(fnmatch("*", ".foo", FNM_PERIOD) == FNM_NOMATCH);
    CHECK(fnmatch("*", "a/b", FNM_PATHNAME) == FNM_NOMATCH);
    struct sigaction action = {0}, previous;
    action.sa_handler = handler;
    CHECK(!sigemptyset(&action.sa_mask));
    CHECK(!sigaddset(&action.sa_mask, SIGTERM));
    CHECK(sigismember(&action.sa_mask, SIGTERM) == 1);
    CHECK(!sigaction(SIGWINCH, &action, &previous));
    CHECK(!raise(SIGWINCH) && caught == SIGWINCH);
    CHECK(!sigaction(SIGWINCH, &previous, NULL));

    mode_t old = umask(0027);
    CHECK(!mkdirat(root, "sub", 0777));
    umask(old);
    CHECK(!stat("sub", &st) && S_ISDIR(st.st_mode) && (st.st_mode & 0777) == 0750);
    CHECK(!chmod("sub", 0700) && !chdir("sub"));
    CHECK(!fchdir(root));
    char *back = getcwd(NULL, 0);
    CHECK(back && !strcmp(cwd, back));
    free(cwd);
    free(back);

    fd = openat(root, "sub", O_DIRECTORY | O_RDONLY);
    CHECK(fd >= 0 && !fchmod(fd, 0755));
    DIR *sub = fdopendir(fd);
    CHECK(sub && dirfd(sub) == fd);
    CHECK(!closedir(sub) && fstat(fd, &st) == -1 && errno == EBADF);
    CHECK(!rmdir("sub"));

    for (int pass = 0; pass < 2; ++pass) {
        int found = 0, count = 0;
        errno = 0;
        struct dirent *entry;
        while ((entry = readdir(dir))) {
            if (!strcmp(entry->d_name, "data"))
                found = entry->d_ino == sx.stx_ino;
            ++count;
        }
        CHECK(!errno && found && count >= 404);
        rewinddir(dir);
    }
    CHECK(!closedir(dir));
    CHECK(!raise(0));
    pid_t child = fork();
    CHECK(child >= 0);
    if (!child)
        _exit(37);
    int status;
    CHECK(waitpid(child, &status, 0) == child && WIFEXITED(status) && WEXITSTATUS(status) == 37);
    puts("filesystem ok");
    return 0;
}
