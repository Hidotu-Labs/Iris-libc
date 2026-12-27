#ifndef IRIS_SYS_STAT_H
#define IRIS_SYS_STAT_H

#include <sys/types.h>
#include <time.h>
#include <linux/stat.h>

#if defined(__linux__) && defined(__x86_64__) && !defined(__ILP32__)
struct stat {
    dev_t st_dev;
    ino_t st_ino;
    nlink_t st_nlink;
    mode_t st_mode;
    uid_t st_uid;
    gid_t st_gid;
    unsigned int __pad;
    dev_t st_rdev;
    off_t st_size;
    blksize_t st_blksize;
    blkcnt_t st_blocks;
    struct timespec st_atim, st_mtim, st_ctim;
    long __reserved[3];
};
#define st_atime st_atim.tv_sec
#define st_mtime st_mtim.tv_sec
#define st_ctime st_ctim.tv_sec

int stat(const char *path, struct stat *buf);
int lstat(const char *path, struct stat *buf);
int fstat(int fd, struct stat *buf);
int fstatat(int fd, const char *path, struct stat *buf, int flags);
int statx(int fd, const char *path, int flags, unsigned mask, struct statx *buf);
int mkdir(const char *path, mode_t mode);
int mkdirat(int fd, const char *path, mode_t mode);
int chmod(const char *path, mode_t mode);
int fchmod(int fd, mode_t mode);
int lchmod(const char *path, mode_t mode);
mode_t umask(mode_t mode);
#endif
#endif
