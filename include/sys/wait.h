#ifndef IRIS_SYS_WAIT_H
#define IRIS_SYS_WAIT_H

#include <sys/types.h>
#define WNOHANG 1
#define WUNTRACED 2
#define WCONTINUED 8
#define WIFEXITED(status) (((status) & 127) == 0)
#define WEXITSTATUS(status) (((status) >> 8) & 255)
pid_t waitpid(pid_t pid, int *status, int options);

#endif
