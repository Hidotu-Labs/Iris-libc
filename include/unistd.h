#ifndef IRIS_UNISTD_H
#define IRIS_UNISTD_H

#include <stddef.h>
#include <sys/types.h>

#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2

ssize_t read(int file_descriptor, void *buffer, size_t count);
ssize_t write(int file_descriptor, const void *buffer, size_t count);
int close(int file_descriptor);
int unlink(const char *path);
int rmdir(const char *path);
int mkstemp(char *template_path);
int rename(const char *old_path, const char *new_path);
off_t lseek(int file_descriptor, off_t offset, int whence);
int ftruncate(int file_descriptor, off_t length);
int isatty(int file_descriptor);
_Noreturn void _exit(int status);
pid_t getpid(void);
int gethostname(char *name, size_t size);
int faccessat(int fd, const char *path, int mode, int flags);
pid_t tcgetpgrp(int fd);
#define F_OK 0
#define R_OK 4
#define W_OK 2
#define X_OK 1
int chdir(const char *path);
int fchdir(int fd);
char *getcwd(char *buffer, size_t size);
int chown(const char *path, uid_t owner, gid_t group);
int lchown(const char *path, uid_t owner, gid_t group);
int fchown(int fd, uid_t owner, gid_t group);
ssize_t readlink(const char *path, char *buffer, size_t size);
ssize_t readlinkat(int fd, const char *path, char *buffer, size_t size);
pid_t fork(void);

#endif