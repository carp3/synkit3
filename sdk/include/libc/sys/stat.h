/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
struct stat {
    ino_t st_ino; uint32_t st_ino_high;
    off_t st_size; int32_t st_size_high;                        /* for files over 2 GB use stat64 */
    dev_t st_dev, st_rdev;
    uid_t st_uid; gid_t st_gid;
    time_t st_mtime, st_atime, st_ctime;
    mode_t st_mode;
    nlink_t st_nlink;
    blksize_t st_blocksize;
    int32_t st_nblocks;
    blksize_t st_blksize;
    blkcnt_t st_blocks; uint32_t st_blocks_high;
};
struct stat64 {
    ino64_t st_ino;
    off64_t st_size;
    dev_t st_dev, st_rdev;
    uid_t st_uid; gid_t st_gid;
    time_t st_mtime, st_atime, st_ctime;
    mode_t st_mode;
    nlink_t st_nlink;
    blksize_t st_blocksize;
    int32_t st_nblocks;
    blksize_t st_blksize;
    blkcnt64_t st_blocks;
};
#define S_IFMT 0170000
#define S_IFIFO 0010000
#define S_IFCHR 0020000
#define S_IFDIR 0040000
#define S_IFBLK 0060000
#define S_IFREG 0100000
#define S_IFLNK 0120000
#define S_IFSOCK 0140000
#define S_ISFIFO(m) (((m) & S_IFMT) == S_IFIFO)
#define S_ISCHR(m) (((m) & S_IFMT) == S_IFCHR)
#define S_ISDIR(m) (((m) & S_IFMT) == S_IFDIR)
#define S_ISBLK(m) (((m) & S_IFMT) == S_IFBLK)
#define S_ISREG(m) (((m) & S_IFMT) == S_IFREG)
#define S_ISLNK(m) (((m) & S_IFMT) == S_IFLNK)
#define S_ISSOCK(m) (((m) & S_IFMT) == S_IFSOCK)
#define S_ISUID 04000
#define S_ISGID 02000
#define S_ISVTX 01000
#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRWXG 070
#define S_IRGRP 040
#define S_IWGRP 020
#define S_IXGRP 010
#define S_IRWXO 07
#define S_IROTH 04
#define S_IWOTH 02
#define S_IXOTH 01
int stat(const char *, struct stat *);
int fstat(int, struct stat *);
int lstat(const char *, struct stat *);
int stat64(const char *, struct stat64 *);
int fstat64(int, struct stat64 *);
int lstat64(const char *, struct stat64 *);
int mkdir(const char *, mode_t);
int mkfifo(const char *, mode_t);
int mknod(const char *, mode_t, dev_t);
int chmod(const char *, mode_t);
int fchmod(int, mode_t);
mode_t umask(mode_t);
#ifdef __cplusplus
}
#endif
