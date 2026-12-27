#if defined(__linux__) && defined(__x86_64__) && !defined(__ILP32__)
#include <asm/unistd.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/xattr.h>
#include <unistd.h>

_Static_assert(sizeof(struct stat) == 144 && offsetof(struct stat, st_atim) == 72,
    "x86-64 Linux stat layout");
_Static_assert(sizeof(struct dirent) == 280 && offsetof(struct dirent, d_name) == 19,
    "x86-64 Linux dirent layout");

#include "linux_x86_64_syscall.h"
#include "syscall_result.h"

int fstatat(int fd, const char *path, struct stat *buf, int flags)
{
    return syscall_result(linux_syscall4(__NR_newfstatat, fd, (long)path, (long)buf, flags));
}

int stat(const char *path, struct stat *buf)
{
    return fstatat(AT_FDCWD, path, buf, 0);
}

int lstat(const char *path, struct stat *buf)
{
    return fstatat(AT_FDCWD, path, buf, AT_SYMLINK_NOFOLLOW);
}

int fstat(int fd, struct stat *buf)
{
    return syscall_result(linux_syscall2(__NR_fstat, fd, (long)buf));
}

int statx(int fd, const char *path, int flags, unsigned mask, struct statx *buf)
{
    return syscall_result(linux_syscall5(__NR_statx, fd, (long)path, flags, mask, (long)buf));
}

int openat(int fd, const char *path, int flags, ...)
{
    mode_t mode = 0;
    if ((flags & O_CREAT) || (flags & O_TMPFILE) == O_TMPFILE) {
        va_list ap;
        va_start(ap, flags);
        mode = va_arg(ap, mode_t);
        va_end(ap);
    }
    return syscall_result(linux_syscall4(__NR_openat, fd, (long)path, flags, mode));
}

int mkdirat(int fd, const char *path, mode_t mode)
{
    return syscall_result(linux_syscall3(__NR_mkdirat, fd, (long)path, mode));
}

int mkdir(const char *path, mode_t mode)
{
    return mkdirat(AT_FDCWD, path, mode);
}

mode_t umask(mode_t mode)
{
    return syscall_result(linux_syscall1(__NR_umask, mode));
}

int chmod(const char *path, mode_t mode)
{
    return syscall_result(linux_syscall2(__NR_chmod, (long)path, mode));
}

int fchmod(int fd, mode_t mode)
{
    return syscall_result(linux_syscall2(__NR_fchmod, fd, mode));
}

int lchmod(const char *path, mode_t mode)
{
    /* Never fall back to chmod, which would follow the link. */
#ifdef __NR_fchmodat2
    int r = syscall_result(linux_syscall4(__NR_fchmodat2, AT_FDCWD, (long)path, mode, AT_SYMLINK_NOFOLLOW));
    if (r != -1 || errno != ENOSYS)
        return r;
#else
    (void)path;
    (void)mode;
#endif
    errno = ENOTSUP;
    return -1;
}

int chown(const char *path, uid_t uid, gid_t gid)
{
    return syscall_result(linux_syscall3(__NR_chown, (long)path, uid, gid));
}

int lchown(const char *path, uid_t uid, gid_t gid)
{
    return syscall_result(linux_syscall3(__NR_lchown, (long)path, uid, gid));
}

int fchown(int fd, uid_t uid, gid_t gid)
{
    return syscall_result(linux_syscall3(__NR_fchown, fd, uid, gid));
}

ssize_t readlinkat(int fd, const char *path, char *buf, size_t size)
{
    return syscall_result(linux_syscall4(__NR_readlinkat, fd, (long)path, (long)buf, size));
}

ssize_t readlink(const char *path, char *buf, size_t size)
{
    return readlinkat(AT_FDCWD, path, buf, size);
}

int chdir(const char *path)
{
    return syscall_result(linux_syscall1(__NR_chdir, (long)path));
}

int fchdir(int fd)
{
    return syscall_result(linux_syscall1(__NR_fchdir, fd));
}

char *getcwd(char *buf, size_t size)
{
    if (buf && !size) {
        errno = EINVAL;
        return NULL;
    }
    size_t capacity = size ? size : 4096;
    char *path = buf ? buf : malloc(capacity);
    if (!path)
        return NULL;
    long n = syscall_result(linux_syscall2(__NR_getcwd, (long)path, capacity));
    if (n > 0 && path[0] == '/')
        return path;
    int error = n < 0 ? errno : ENOENT;
    if (!buf)
        free(path);
    errno = error;
    return NULL;
}

struct iris_dir {
    int fd;
    size_t pos, end;
    _Alignas(struct dirent) unsigned char data[8192];
};

static DIR *new_dir(int fd)
{
    DIR *dir = malloc(sizeof(*dir));
    if (dir) {
        dir->fd = fd;
        dir->pos = dir->end = 0;
    }
    return dir;
}

DIR *opendir(const char *path)
{
    int fd = open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NONBLOCK);
    if (fd < 0)
        return NULL;
    DIR *dir = new_dir(fd);
    if (!dir) {
        int error = errno;
        close(fd);
        errno = error;
    }
    return dir;
}

DIR *fdopendir(int fd)
{
    struct stat st;
    if (fstat(fd, &st) < 0)
        return NULL;
    if (!S_ISDIR(st.st_mode)) {
        errno = ENOTDIR;
        return NULL;
    }
    long flags = syscall_result(linux_syscall2(__NR_fcntl, fd, F_GETFL));
    if (flags < 0)
        return NULL;
    if ((flags & O_PATH) || (flags & O_ACCMODE) == O_WRONLY) {
        errno = EBADF;
        return NULL;
    }
    DIR *dir = new_dir(fd);
    if (dir && syscall_result(linux_syscall3(__NR_fcntl, fd, F_SETFD, FD_CLOEXEC)) < 0) {
        int error = errno;
        free(dir);
        errno = error;
        return NULL;
    }
    return dir;
}

int dirfd(DIR *dir)
{
    return dir->fd;
}

struct dirent *readdir(DIR *dir)
{
    if (dir->pos == dir->end) {
        int saved = errno;
        long n = syscall_result(linux_syscall3(__NR_getdents64, dir->fd, (long)dir->data, sizeof dir->data));
        if (n <= 0) {
            if (!n || errno == ENOENT)
                errno = saved;
            return NULL;
        }
        dir->pos = 0;
        dir->end = n;
    }
    /* Linux getdents64 and glibc dirent have the same variable record layout. */
    struct dirent *entry = (struct dirent *)(dir->data + dir->pos);
    dir->pos += entry->d_reclen;
    return entry;
}

void rewinddir(DIR *dir)
{
    if (lseek(dir->fd, 0, 0) >= 0)
        dir->pos = dir->end = 0;
}

int closedir(DIR *dir)
{
    int fd = dir->fd;
    free(dir);
    return close(fd);
}

pid_t fork(void)
{
    extern void __iris_reset_temp_candidates(void);
    pid_t pid = syscall_result(linux_syscall0(__NR_fork));
    if (pid == 0)
        __iris_reset_temp_candidates();
    return pid;
}

pid_t waitpid(pid_t pid, int *status, int options)
{
    return syscall_result(linux_syscall4(__NR_wait4, pid, (long)status, options, 0));
}

int raise(int sig)
{
    long tid = syscall_result(linux_syscall0(__NR_gettid));
    return syscall_result(linux_syscall3(__NR_tgkill, getpid(), tid, sig));
}

#define XATTR_OPS(prefix, type) \
ssize_t prefix##getxattr(type file, const char *name, void *data, size_t size) \
{ \
    return syscall_result(linux_syscall4(__NR_##prefix##getxattr, (long)file, (long)name, (long)data, size)); \
} \
ssize_t prefix##listxattr(type file, char *names, size_t size) \
{ \
    return syscall_result(linux_syscall3(__NR_##prefix##listxattr, (long)file, (long)names, size)); \
} \
int prefix##setxattr(type file, const char *name, const void *data, size_t size, int flags) \
{ \
    return syscall_result(linux_syscall5(__NR_##prefix##setxattr, (long)file, (long)name, (long)data, size, flags)); \
} \
int prefix##removexattr(type file, const char *name) \
{ \
    return syscall_result(linux_syscall2(__NR_##prefix##removexattr, (long)file, (long)name)); \
}

XATTR_OPS(, const char *)
XATTR_OPS(l, const char *)
XATTR_OPS(f, int)

int faccessat(int fd, const char *path, int mode, int flags)
{
    if (!flags)
        return syscall_result(linux_syscall3(__NR_faccessat, fd, (long)path, mode));
    return syscall_result(linux_syscall4(__NR_faccessat2, fd, (long)path, mode, flags));
}

int clock_gettime(int id, struct timespec *time)
{
    return syscall_result(linux_syscall2(__NR_clock_gettime, id, (long)time));
}

int gethostname(char *name, size_t size)
{
    char fields[6][65];
    if (syscall_result(linux_syscall1(__NR_uname, (long)fields)) < 0)
        return -1;
    for (size_t i = 0; i < size; ++i) {
        if (!(name[i] = fields[1][i]))
            return 0;
    }
    errno = ENAMETOOLONG;
    return -1;
}

pid_t tcgetpgrp(int fd)
{
    pid_t group;
    if (syscall_result(linux_syscall3(__NR_ioctl, fd, 0x540f /* TIOCGPGRP */, (long)&group)) < 0)
        return -1;
    return group;
}
#endif

#ifdef IRIS_SHARED
extern __typeof__(fstat) fstat64 __attribute__((alias("fstat")));
#endif
