/* Use a small launcher so that Python's resident set before exec cannot
   dominate the child's high-water mark. Linux wait4 reports RSS in KiB. */
#define _GNU_SOURCE
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    pid_t parent = getpid();
    int status;
    struct rusage usage;
    struct timespec start, end;
    if (clock_gettime(CLOCK_MONOTONIC, &start)) return 1;
    pid_t pid = fork();
    if (pid < 0) return 1;
    if (!pid) {
        /* A benchmark timeout kills the launcher. Stop its command too. */
        if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent) _exit(127);
        execv(argv[2], argv + 2);
        perror("execv");
        _exit(127);
    }
    while (wait4(pid, &status, 0, &usage) < 0) {
        if (errno != EINTR) return 1;
    }
    if (clock_gettime(CLOCK_MONOTONIC, &end)) return 1;
    long long ns = (end.tv_sec - start.tv_sec) * 1000000000LL + end.tv_nsec - start.tv_nsec;
    FILE *out = fopen(argv[1], "w");
    if (!out) return 1;
    int written = fprintf(out, "%lld %ld\n", ns, usage.ru_maxrss);
    if (fclose(out) || written < 0) return 1;
    if (WIFSIGNALED(status)) {
        raise(WTERMSIG(status));
        return 128 + WTERMSIG(status);
    }
    return WEXITSTATUS(status);
}
