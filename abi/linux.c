#include <asm/unistd.h>
#include <errno.h>
#include <unistd.h>

static long result(long r)
{
    if ((unsigned long)r >= (unsigned long)-4095) {
        errno = -r;
        return -1;
    }
    return r;
}

/* Pass the third register through unchanged for both integer and pointer
   arguments. For two-argument commands the kernel ignores that register. */
int fcntl(int fd, int cmd, long arg)
{
    long r;
    __asm__ volatile("syscall" : "=a"(r)
        : "a"(__NR_fcntl), "D"(fd), "S"(cmd), "d"(arg)
        : "rcx", "r11", "memory");
    return result(r);
}

int getpagesize(void) { return 4096; }


int pipe(int *fds)
{
    long r;
    __asm__ volatile("syscall" : "=a"(r)
        : "a"(__NR_pipe), "D"(fds) : "rcx", "r11", "memory");
    return result(r);
}

int posix_fadvise(int fd, off_t offset, off_t length, int advice)
{
    long r;
    register long fourth __asm__("r10") = advice;
    __asm__ volatile("syscall" : "=a"(r)
        : "a"(__NR_fadvise64), "D"(fd), "S"(offset), "d"(length), "r"(fourth)
        : "rcx", "r11", "memory");
    return -r; /* POSIX returns the error number directly. */
}

static ssize_t transfer(long nr, int in, off_t *src, int out, off_t *dst,
    size_t size, unsigned flags)
{
    long r;
    register off_t *fourth __asm__("r10") = dst;
    register size_t fifth __asm__("r8") = size;
    register long sixth __asm__("r9") = flags;
    __asm__ volatile("syscall" : "=a"(r)
        : "a"(nr), "D"(in), "S"(src), "d"(out), "r"(fourth), "r"(fifth), "r"(sixth)
        : "rcx", "r11", "memory");
    return result(r);
}

ssize_t splice(int in, off_t *src, int out, off_t *dst, size_t size, unsigned flags)
{
    return transfer(__NR_splice, in, src, out, dst, size, flags);
}

ssize_t copy_file_range(int in, off_t *src, int out, off_t *dst, size_t size, unsigned flags)
{
    return transfer(__NR_copy_file_range, in, src, out, dst, size, flags);
}

off_t lseek64(int fd, off_t offset, int whence)
{
    return lseek(fd, offset, whence);
}

/* x86-64's integer calling convention supplies the optional arguments in
   the same positions as a fixed-arity call. Unused registers are ignored. */
long syscall(long nr, long a, long b, long c, long d, long e, long f)
{
    long r;
    register long fourth __asm__("r10") = d;
    register long fifth __asm__("r8") = e;
    register long sixth __asm__("r9") = f;
    __asm__ volatile("syscall" : "=a"(r)
        : "a"(nr), "D"(a), "S"(b), "d"(c), "r"(fourth), "r"(fifth), "r"(sixth)
        : "rcx", "r11", "memory");
    return result(r);
}

int pipe2(int *fds, int flags) { return syscall(__NR_pipe2, (long)fds, flags, 0, 0, 0, 0); }
int capget(void *hdr, void *data) { return syscall(__NR_capget, (long)hdr, (long)data, 0, 0, 0, 0); }
int capset(void *hdr, const void *data) { return syscall(__NR_capset, (long)hdr, (long)data, 0, 0, 0, 0); }
int chroot(const char *dir) { return syscall(__NR_chroot, (long)dir, 0, 0, 0, 0, 0); }
int sched_yield(void) { return syscall(__NR_sched_yield, 0, 0, 0, 0, 0, 0); }
int setgid(gid_t id) { return syscall(__NR_setgid, id, 0, 0, 0, 0, 0); }
int setuid(uid_t id) { return syscall(__NR_setuid, id, 0, 0, 0, 0, 0); }
int setgroups(size_t n, const gid_t *ids) { return syscall(__NR_setgroups, n, (long)ids, 0, 0, 0, 0); }

int execve(const char *path, char *const argv[], char *const env[])
{
    return syscall(__NR_execve, (long)path, (long)argv, (long)env, 0, 0, 0);
}

int prctl(int op, long a, long b, long c, long d)
{
    return syscall(__NR_prctl, op, a, b, c, d, 0);
}

#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <time.h>
#include <sys/stat.h>

/* Linux x86-64 uses the same register arguments and structure layouts
   for these calls as the public ABI. */
#define CALL0(name) syscall(__NR_##name, 0, 0, 0, 0, 0, 0)
#define CALL1(name,a) syscall(__NR_##name, (long)(a), 0, 0, 0, 0, 0)
#define CALL2(name,a,b) syscall(__NR_##name, (long)(a), (long)(b), 0, 0, 0, 0)
#define CALL3(name,a,b,c) syscall(__NR_##name, (long)(a), (long)(b), (long)(c), 0, 0, 0)
int dup(int fd) { return CALL1(dup, fd); }
int dup2(int fd, int dest) { return CALL2(dup2, fd, dest); }
int access(const char *p, int mode) { return CALL2(access, p, mode); }
int eaccess(const char *p, int mode) { return faccessat(AT_FDCWD, p, mode, AT_EACCESS); }
int link(const char *a, const char *b) { return CALL2(link, a, b); }
int memfd_create(const char *name, unsigned flags) { return CALL2(memfd_create, name, flags); }
pid_t getppid(void) { return CALL0(getppid); }
pid_t getpgrp(void) { return CALL0(getpgrp); }
int setpgid(pid_t pid, pid_t group) { return CALL2(setpgid, pid, group); }
uid_t getuid(void) { return CALL0(getuid); }
gid_t getgid(void) { return CALL0(getgid); }
uid_t geteuid(void) { return CALL0(geteuid); }
gid_t getegid(void) { return CALL0(getegid); }
int getgroups(int count, gid_t *list) { return CALL2(getgroups, count, list); }
int getresgid(gid_t *r, gid_t *e, gid_t *s) { return CALL3(getresgid, r, e, s); }
int getresuid(uid_t *r, uid_t *e, uid_t *s) { return CALL3(getresuid, r, e, s); }
int setresgid(gid_t r, gid_t e, gid_t s) { return CALL3(setresgid, r, e, s); }
int setresuid(uid_t r, uid_t e, uid_t s) { return CALL3(setresuid, r, e, s); }
int setfsuid(uid_t id) { return CALL1(setfsuid, id); }
int setfsgid(gid_t id) { return CALL1(setfsgid, id); }
int getrlimit(int resource, void *limit) { return CALL2(getrlimit, resource, limit); }
int setrlimit(int resource, const void *limit) { return CALL2(setrlimit, resource, limit); }
int getrusage(int who, void *usage) { return CALL2(getrusage, who, usage); }
int gettimeofday(void *tv, void *tz) { return CALL2(gettimeofday, tv, tz); }
int setitimer(int which, const void *timer, void *old) { return CALL3(setitimer, which, timer, old); }
unsigned alarm(unsigned seconds) { return CALL1(alarm, seconds); }
int nanosleep(const struct timespec *req, struct timespec *rem) { return CALL2(nanosleep, req, rem); }
unsigned sleep(unsigned seconds)
{
    struct timespec t = {seconds, 0};
    return nanosleep(&t, &t) ? t.tv_sec : 0;
}
int socket(int domain, int type, int protocol) { return CALL3(socket, domain, type, protocol); }
int connect(int fd, const void *addr, unsigned len) { return CALL3(connect, fd, addr, len); }
int getpeername(int fd, void *addr, unsigned *len) { return CALL3(getpeername, fd, addr, len); }
int kill(pid_t pid, int sig) { return CALL2(kill, pid, sig); }
int killpg(pid_t group, int sig)
{
    if (group < 0) { errno = EINVAL; return -1; }
    return kill(-group, sig);
}
int sigdelset(sigset_t *set, int sig)
{
    if ((unsigned)sig-1 >= 64) { errno = EINVAL; return -1; }
    set->words[0] &= ~(1UL << (sig-1));
    return 0;
}
int __libc_current_sigrtmin(void) { return 34; }
int __libc_current_sigrtmax(void) { return 64; }
int poll(void *fds, unsigned long count, int timeout) { return CALL3(poll, fds, count, timeout); }
int select(int n, void *r, void *w, void *x, void *tv)
{
    return syscall(__NR_select, n, (long)r, (long)w, (long)x, (long)tv, 0);
}
int pselect(int n, void *r, void *w, void *x, const struct timespec *t, const sigset_t *mask)
{
    struct timespec timeout;
    if (t) timeout = *t;
    struct { const sigset_t *mask; size_t bytes; } arg = {mask, 8};
    return syscall(__NR_pselect6, n, (long)r, (long)w, (long)x,
        t ? (long)&timeout : 0, (long)&arg);
}
int tcsetpgrp(int fd, pid_t group) { return CALL3(ioctl, fd, 0x5410, &group); }
int tcflow(int fd, int action) { return CALL3(ioctl, fd, 0x540a, action); }
int tcflush(int fd, int queue) { return CALL3(ioctl, fd, 0x540b, queue); }
char *ttyname(int fd)
{
    static char path[4096];
    char name[64];
    if (!isatty(fd)) return NULL;
    snprintf(name, sizeof name, "/proc/self/fd/%d", fd);
    ssize_t n = readlink(name, path, sizeof path-1);
    if (n < 0) return NULL;
    path[n] = 0;
    return path;
}
ssize_t getrandom(void *dst, size_t n, unsigned flags) { return CALL3(getrandom, dst, n, flags); }
unsigned arc4random(void)
{
    unsigned v;
    for (size_t i = 0; i < sizeof v;) {
        ssize_t n = getrandom((char *)&v+i, sizeof v-i, 0);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) abort();
        i += n;
    }
    return v;
}

static char *temp_name(char *path, int directory)
{
    size_t len = strlen(path);
    if (len < 6 || strcmp(path+len-6, "XXXXXX")) { errno = EINVAL; return NULL; }
    for (int i = 0; i < 128; ++i) {
        for (size_t j = len-6; j < len; ++j)
            path[j] = "abcdefghijklmnopqrstuvwxyz0123456789"[arc4random()%36];
        if (directory) {
            if (!mkdir(path, 0700)) return path;
            if (errno != EEXIST) return NULL;
        } else {
            struct stat st;
            if (lstat(path, &st)) return errno == ENOENT ? path : NULL;
        }
    }
    errno = EEXIST;
    return NULL;
}
char *mkdtemp(char *path) { return temp_name(path, 1); }
char *mktemp(char *path)
{
    if (!temp_name(path, 0)) *path = 0;
    return path;
}
int getdtablesize(void)
{
    unsigned long limit[2];
    if (getrlimit(7, limit)) return -1;
    return limit[0] > INT_MAX ? INT_MAX : (int)limit[0];
}
long sysconf(int key)
{
    switch (key) {
    case 0: return 131072; /* ARG_MAX minimum */
    case 1: case 4: {
        unsigned long limit[2];
        if (getrlimit(key == 1 ? 6 : 7, limit) || limit[0] == ~0UL) return -1;
        return limit[0];
    }
    case 2: return 100; /* CLK_TCK */
    case 3: return 65536;
    case 5: return 16;
    case 6: case 7: return 1;
    case 29: return 200809;
    case 30: return 4096;
    default: errno = EINVAL; return -1;
    }
}
long pathconf(const char *path, int key)
{
    if (access(path, F_OK)) return -1;
    switch (key) {
    case 3: return 255;
    case 4: case 5: return 4096;
    default: errno = EINVAL; return -1;
    }
}
size_t confstr(int key, char *buf, size_t size)
{
    const char path[] = "/bin:/usr/bin";
    if (key) { errno = EINVAL; return 0; }
    if (size) {
        size_t n = size < sizeof path ? size : sizeof path;
        memcpy(buf, path, n);
        buf[n-1] = 0;
    }
    return sizeof path;
}

int sysinfo(void *buf) { return CALL1(sysinfo, buf); }
int uname(void *buf) { return CALL1(uname, buf); }
int euidaccess(const char *path, int mode) { return eaccess(path, mode); }
int fstatfs(int fd, void *buf) { return CALL2(fstatfs, fd, buf); }
int fsync(int fd) { return CALL1(fsync, fd); }
int fdatasync(int fd) { return CALL1(fdatasync, fd); }
int syncfs(int fd) { return CALL1(syncfs, fd); }
void sync(void) { CALL0(sync); }
int pause(void) { return CALL0(pause); }
int clock_getres(int clock, struct timespec *t) { return CALL2(clock_getres, clock, t); }
int clock_settime(int clock, const struct timespec *t) { return CALL2(clock_settime, clock, t); }
int settimeofday(const void *tv, const void *tz) { return CALL2(settimeofday, tv, tz); }
int utimensat(int fd, const char *path, const struct timespec *ts, int flags)
{
    if (!path) { errno = EINVAL; return -1; }
    return syscall(__NR_utimensat, fd, (long)path, (long)ts, flags, 0, 0);
}
int futimens(int fd, const struct timespec *ts)
{
    if (fd < 0) { errno = EBADF; return -1; }
    return CALL3(utimensat, fd, 0, ts);
}
int inotify_init(void) { return CALL0(inotify_init); }
int inotify_add_watch(int fd, const char *path, unsigned mask)
{ return CALL3(inotify_add_watch, fd, path, mask); }
int inotify_rm_watch(int fd, int wd) { return CALL2(inotify_rm_watch, fd, wd); }
ssize_t vmsplice(int fd, const void *iov, size_t n, unsigned flags)
{ return syscall(__NR_vmsplice, fd, (long)iov, n, flags, 0, 0); }
int __openat_2(int fd, const char *path, int flags)
{
    if ((flags & O_CREAT) || (flags & O_TMPFILE) == O_TMPFILE) abort();
    return openat(fd, path, flags);
}
int fchmodat(int fd, const char *path, mode_t mode, int flags)
{
    if (!flags) return CALL3(fchmodat, fd, path, mode);
#ifdef __NR_fchmodat2
    int r = syscall(__NR_fchmodat2, fd, (long)path, mode, flags, 0, 0);
    if (!r || errno != ENOSYS) return r;
#endif
    errno = ENOTSUP;
    return -1;
}
int fchownat(int fd, const char *path, uid_t uid, gid_t gid, int flags)
{ return syscall(__NR_fchownat, fd, (long)path, uid, gid, flags, 0); }
int unlinkat(int fd, const char *path, int flags) { return CALL3(unlinkat, fd, path, flags); }
int symlinkat(const char *target, int fd, const char *path)
{ return CALL3(symlinkat, target, fd, path); }
int linkat(int a, const char *src, int b, const char *dst, int flags)
{ return syscall(__NR_linkat, a, (long)src, b, (long)dst, flags, 0); }
int renameat(int a, const char *src, int b, const char *dst)
{ return syscall(__NR_renameat, a, (long)src, b, (long)dst, 0, 0); }
int renameat2(int a, const char *src, int b, const char *dst, unsigned flags)
{ return syscall(__NR_renameat2, a, (long)src, b, (long)dst, flags, 0); }
int mknodat(int fd, const char *path, mode_t mode, dev_t dev)
{
    if (dev > UINT_MAX) { errno = EINVAL; return -1; }
    return syscall(__NR_mknodat, fd, (long)path, mode, dev, 0, 0);
}
int mknod(const char *path, mode_t mode, dev_t dev)
{ return mknodat(AT_FDCWD, path, mode, dev); }
int mkfifo(const char *path, mode_t mode) { return mknod(path, 0010000 | mode, 0); }

int mkfifoat(int fd, const char *path, mode_t mode)
{ return mknodat(fd, path, 0010000 | mode, 0); }
int fallocate(int fd, int mode, off_t offset, off_t size)
{ return syscall(__NR_fallocate, fd, mode, offset, size, 0, 0); }
ssize_t __readlinkat_chk(int fd, const char *path, char *dst, size_t n, size_t capacity)
{
    if (n > capacity) abort();
    return readlinkat(fd, path, dst, n);
}
char *canonicalize_file_name(const char *path)
{
    int fd = open(path, O_PATH | O_CLOEXEC);
    if (fd < 0) return NULL;
    char link[64], buffer[4096];
    snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
    ssize_t n = readlink(link, buffer, sizeof buffer);
    int error = errno;
    close(fd);
    if (n < 0) { errno = error; return NULL; }
    if ((size_t)n == sizeof buffer) { errno = ENAMETOOLONG; return NULL; }
    buffer[n] = 0;
    return strdup(buffer);
}

#include <asm/statfs.h>
long fpathconf(int fd, int key)
{
    struct statfs fs;
    if (fstatfs(fd, &fs)) return -1;
    switch (key) {
    case 3: return fs.f_namelen;
    case 4: case 5: return 4096;
    case 7: return 1;
    default: errno = EINVAL; return -1;
    }
}
int statfs(const char *path, struct statfs *fs) { return CALL2(statfs, path, fs); }
struct iris_statvfs {
    unsigned long block, fragment, blocks, free, avail, files, ffree, favail;
    unsigned long id, flags, name_max;
    unsigned type, spare[5];
};
int statvfs(const char *path, struct iris_statvfs *out)
{
    struct statfs s;
    if (statfs(path, &s)) return -1;
    *out = (struct iris_statvfs){s.f_bsize, s.f_frsize, s.f_blocks, s.f_bfree,
        s.f_bavail, s.f_files, s.f_ffree, s.f_ffree, 0, s.f_flags & ~32UL,
        s.f_namelen, s.f_type, {0}};
    memcpy(&out->id, &s.f_fsid, sizeof s.f_fsid);
    return 0;
}
int sched_getscheduler(pid_t pid) { return CALL1(sched_getscheduler, pid); }
int sched_getaffinity(pid_t pid, size_t size, void *set)
{
    long n = CALL3(sched_getaffinity, pid, size, set);
    if (n < 0) return -1;
    memset((char *)set+n, 0, size-n);
    return 0;
}
void *__sched_cpualloc(size_t n)
{
    if (n > (size_t)-1 - 63) { errno = ENOMEM; return NULL; }
    return calloc((n+63)/64, 8);
}
void __sched_cpufree(void *set) { free(set); }
int __sched_cpucount(size_t size, const unsigned char *set)
{
    int count = 0;
    for (size_t i = 0; i < size; ++i)
        for (unsigned bits = set[i]; bits; bits &= bits-1) ++count;
    return count;
}

int getpriority(int which, unsigned id)
{
    long priority = CALL2(getpriority, which, id);
    return priority < 0 ? -1 : 20-priority;
}
int setpriority(int which, unsigned id, int priority)
{ return CALL3(setpriority, which, id, priority); }

int timespec_get(struct timespec *ts, int base)
{
    return base == 1 && !clock_gettime(CLOCK_REALTIME, ts) ? base : 0;
}

int sigfillset(sigset_t *set)
{
    sigemptyset(set);
    set->words[0] = ~((1UL << 31) | (1UL << 32));
    return 0;
}
int sigsuspend(const sigset_t *set) { return CALL2(rt_sigsuspend, set, 8); }

/* Kernel timers deliver a signal or no notification. SIGEV_THREAD needs
   a userspace thread dispatcher and is not available. */
int timer_create(int clock, const int *event, void **timer)
{
    int id;
    if (!timer) { errno = EINVAL; return -1; }
    if (event && event[3] == 2) { errno = ENOTSUP; return -1; }
    if (CALL3(timer_create, clock, event, &id)) return -1;
    *timer = (void *)(long)id;
    return 0;
}
int timer_settime(void *timer, int flags, const void *value, void *old)
{ return syscall(__NR_timer_settime, (long)timer, flags, (long)value, (long)old, 0, 0); }
int timer_delete(void *timer) { return CALL1(timer_delete, timer); }

int madvise(void *addr, size_t len, int advice)
{
    return syscall(__NR_madvise, (long)addr, len, advice, 0, 0, 0);
}
int mlock(const void *addr, size_t len)
{
    return syscall(__NR_mlock, (long)addr, len, 0, 0, 0, 0);
}
int shmget(int key, size_t size, int flags)
{
    return syscall(__NR_shmget, key, size, flags, 0, 0, 0);
}
void *shmat(int id, const void *addr, int flags)
{
    return (void *)syscall(__NR_shmat, id, (long)addr, flags, 0, 0, 0);
}
int shmdt(const void *addr)
{
    return syscall(__NR_shmdt, (long)addr, 0, 0, 0, 0, 0);
}
int accept(int fd, void *addr, unsigned *len)
{
    return syscall(__NR_accept, fd, (long)addr, (long)len, 0, 0, 0);
}
int bind(int fd, const void *addr, unsigned len)
{
    return syscall(__NR_bind, fd, (long)addr, len, 0, 0, 0);
}
int listen(int fd, int backlog)
{
    return syscall(__NR_listen, fd, backlog, 0, 0, 0, 0);
}
int shutdown(int fd, int how)
{
    return syscall(__NR_shutdown, fd, how, 0, 0, 0, 0);
}
int getsockname(int fd, void *addr, unsigned *len)
{
    return syscall(__NR_getsockname, fd, (long)addr, (long)len, 0, 0, 0);
}
int getsockopt(int fd, int level, int opt, void *value, unsigned *len)
{
    return syscall(__NR_getsockopt, fd, level, opt, (long)value, (long)len, 0);
}
int setsockopt(int fd, int level, int opt, const void *value, unsigned len)
{
    return syscall(__NR_setsockopt, fd, level, opt, (long)value, len, 0);
}
ssize_t recvfrom(int fd, void *buf, size_t n, int flags, void *addr, unsigned *len)
{
    return syscall(__NR_recvfrom, fd, (long)buf, n, flags, (long)addr, (long)len);
}
ssize_t sendto(int fd, const void *buf, size_t n, int flags, const void *addr, unsigned len)
{
    return syscall(__NR_sendto, fd, (long)buf, n, flags, (long)addr, len);
}
ssize_t send(int fd, const void *buf, size_t n, int flags)
{
    return sendto(fd, buf, n, flags, NULL, 0);
}
ssize_t recvmsg(int fd, void *msg, int flags)
{
    return syscall(__NR_recvmsg, fd, (long)msg, flags, 0, 0, 0);
}
ssize_t sendmsg(int fd, const void *msg, int flags)
{
    return syscall(__NR_sendmsg, fd, (long)msg, flags, 0, 0, 0);
}
int recvmmsg(int fd, void *msgs, unsigned count, int flags, void *timeout)
{
    return syscall(__NR_recvmmsg, fd, (long)msgs, count, flags, (long)timeout, 0);
}
int sendmmsg(int fd, void *msgs, unsigned count, int flags)
{
    return syscall(__NR_sendmmsg, fd, (long)msgs, count, flags, 0, 0);
}
