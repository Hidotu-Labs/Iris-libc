/* Single-threaded x86-64 Linux process creation for the shared ABI. */
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;
extern int execve(const char *, char *const [], char *const []);
extern int pipe2(int *, int);
extern int fcntl(int, int, long);
extern int dup2(int, int);
extern int setpgid(pid_t, pid_t);
extern int setgid(gid_t);
extern int setuid(uid_t);
extern gid_t getgid(void);
extern uid_t getuid(void);

static int execute(const char *path, char *const argv[], char *const env[], int shell)
{
    execve(path, argv, env);
    if (!shell || errno != ENOEXEC) return -1;
    size_t n = 0;
    while (argv[n]) ++n;
    char **args = malloc((n+3)*sizeof *args);
    if (!args) return -1;
    args[0] = "/bin/sh";
    args[1] = (char *)path;
    if (n) memcpy(args+2, argv+1, n*sizeof *args);
    else args[2] = NULL;
    execve(args[0], args, env);
    int error = errno;
    free(args);
    errno = error;
    return -1;
}

static int search_path(const char *file, char *const argv[], char *const env[], int shell)
{
    if (!*file) { errno = ENOENT; return -1; }
    if (strchr(file, '/')) return execute(file, argv, env, shell);
    const char *dir = getenv("PATH");
    if (!dir) dir = "/bin:/usr/bin";
    char path[4096];
    size_t len = strlen(file);
    if (len >= sizeof path) { errno = ENAMETOOLONG; return -1; }
    int denied = 0;
    for (;;) {
        size_t n = strcspn(dir, ":");
        if (n + !!n + len < sizeof path) {
            memcpy(path, dir, n);
            if (n) path[n] = '/';
            memcpy(path+n+!!n, file, len+1);
            execute(path, argv, env, shell);
            if (errno == EACCES) denied = 1;
            else if (errno != ENOENT && errno != ENOTDIR) return -1;
        }
        if (!dir[n]) break;
        dir += n+1;
    }
    errno = denied ? EACCES : ENOENT;
    return -1;
}
int execvp(const char *file, char *const argv[]) { return search_path(file, argv, environ, 1); }

/* The public structures have glibc's LP64 layout. The actions themselves
   are private to the implementation that allocates them. */
typedef struct {
    short flags;
    pid_t pgrp;
    sigset_t defaults, mask;
    int reserved[18];
} Attributes;
typedef struct { int fd, target; } Action;
typedef struct { int capacity, used; Action *list; int reserved[16]; } Actions;
_Static_assert(sizeof(Attributes) == 336 && sizeof(Actions) == 80, "spawn ABI");

int posix_spawnattr_init(Attributes *a) { memset(a, 0, sizeof *a); return 0; }
int posix_spawnattr_destroy(Attributes *a) { (void)a; return 0; }
int posix_spawnattr_setflags(Attributes *a, short flags)
{
    if (flags & ~(1|2|4|8|64)) return EINVAL;
    a->flags = flags;
    return 0;
}
int posix_spawnattr_setsigdefault(Attributes *a, const sigset_t *set)
{ a->defaults = *set; return 0; }
int posix_spawnattr_setsigmask(Attributes *a, const sigset_t *set)
{ a->mask = *set; return 0; }
int posix_spawnattr_setpgroup(Attributes *a, pid_t group)
{ a->pgrp = group; return 0; }
int posix_spawn_file_actions_init(Actions *a) { memset(a, 0, sizeof *a); return 0; }
int posix_spawn_file_actions_destroy(Actions *a) { free(a->list); return 0; }

static int add_action(Actions *a, int fd, int target)
{
    if (fd < 0) return EBADF;
    if (a->used == a->capacity) {
        if (a->capacity > INT_MAX-8) return ENOMEM;
        Action *p = realloc(a->list, (a->capacity+8)*sizeof *p);
        if (!p) return ENOMEM;
        a->list = p;
        a->capacity += 8;
    }
    a->list[a->used++] = (Action){fd, target};
    return 0;
}
int posix_spawn_file_actions_addclose(Actions *a, int fd) { return add_action(a, fd, -1); }
int posix_spawn_file_actions_adddup2(Actions *a, int fd, int target)
{ return target < 0 ? EBADF : add_action(a, fd, target); }

static int prepare(const Actions *actions, const Attributes *attr)
{
    if (attr) {
        int flags = attr->flags;
        if ((flags & 1) && (setgid(getgid()) || setuid(getuid()))) return errno;
        if ((flags & 2) && setpgid(0, attr->pgrp)) return errno;
        if (flags & 4) {
            struct sigaction reset = {0};
            for (int i = 1; i <= 64; ++i)
                if (i != 9 && i != 19 && sigismember(&attr->defaults, i) &&
                    sigaction(i, &reset, NULL)) return errno;
        }
        if ((flags & 8) && sigprocmask(SIG_SETMASK, &attr->mask, NULL)) return errno;
    }
    for (int i = 0; actions && i < actions->used; ++i) {
        Action a = actions->list[i];
        if (a.target < 0) close(a.fd);
        else if (a.fd == a.target) {
            if (fcntl(a.fd, F_SETFD, 0) < 0) return errno;
        } else if (dup2(a.fd, a.target) < 0) return errno;
    }
    return 0;
}

static int spawn(pid_t *pid, const char *file, const Actions *actions,
                 const Attributes *attr, char *const argv[], char *const env[], int search)
{
    /* The child's error pipe closes automatically on successful exec.
       Keep its write end out of the descriptor actions. */
    int pipefd[2];
    if (pipe2(pipefd, O_CLOEXEC)) return errno;
    int writer = pipefd[1];
    for (int i = 0; actions && i < actions->used; ++i) {
        Action a = actions->list[i];
        if (a.fd != writer && a.target != writer) continue;
        int moved = fcntl(writer, 1030 /* F_DUPFD_CLOEXEC */, writer+1);
        if (moved < 0) {
            int error = errno;
            close(writer);
            close(pipefd[0]);
            return error;
        }
        close(writer);
        writer = moved;
        i = -1;
    }
    pid_t child = fork();
    int error = errno;
    if (!child) {
        close(pipefd[0]);
        error = prepare(actions, attr);
        if (!error) {
            if (search) search_path(file, argv, env, 0);
            else execve(file, argv, env);
            error = errno;
        }
        while (write(writer, &error, sizeof error) < 0 && errno == EINTR) {}
        _exit(127);
    }
    close(writer);
    if (child < 0) { close(pipefd[0]); return error; }
    ssize_t n;
    do n = read(pipefd[0], &error, sizeof error); while (n < 0 && errno == EINTR);
    if (n < 0) error = errno;
    close(pipefd[0]);
    if (n) {
        while (waitpid(child, NULL, 0) < 0 && errno == EINTR) {}
        return error;
    }
    if (pid) *pid = child;
    return 0;
}
int posix_spawn(pid_t *pid, const char *path, const Actions *a, const Attributes *attr,
                char *const argv[], char *const env[])
{ return spawn(pid, path, a, attr, argv, env, 0); }
int posix_spawnp(pid_t *pid, const char *file, const Actions *a, const Attributes *attr,
                 char *const argv[], char *const env[])
{ return spawn(pid, file, a, attr, argv, env, 1); }
