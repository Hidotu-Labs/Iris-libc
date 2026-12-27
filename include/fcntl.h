#ifndef IRIS_FCNTL_H
#define IRIS_FCNTL_H

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_CREAT 0100
#define O_EXCL 0200
#define O_TRUNC 01000
#define O_APPEND 02000
#define O_ACCMODE 3
#define O_PATH 010000000
#define F_SETFD 2
#define F_GETFL 3
#define FD_CLOEXEC 1
#define O_CLOEXEC 02000000
#define O_NONBLOCK 04000
#define AT_EACCESS 0x200
#define AT_FDCWD (-100)
#define AT_SYMLINK_NOFOLLOW 0x100
#define AT_EMPTY_PATH 0x1000
#define O_DIRECTORY 0200000
#define O_TMPFILE (020000000 | O_DIRECTORY)

int open(const char *path, int flags, ...);
int openat(int fd, const char *path, int flags, ...);

#endif