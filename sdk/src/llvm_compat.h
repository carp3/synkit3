// SPDX-License-Identifier: MIT - put in front of LLVM's libc++ sources when they are compiled for the unit
#pragma once
#include <errno.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#define REMOVE_ALL_USE_DIRECTORY_ITERATOR        /* the unit has no openat() and unlinkat() */
#ifdef __cplusplus
// std::filesystem wants times as timespec and sizes over 2 GB; the unit's stat has neither, its stat64 has the sizes
struct synkit_stat {
    dev_t st_dev; ino64_t st_ino; mode_t st_mode; nlink_t st_nlink; uid_t st_uid; gid_t st_gid; off64_t st_size; timespec st_mtim, st_atim;
    void operator=(const struct stat64 &s) {
        st_dev = s.st_dev; st_ino = s.st_ino; st_mode = s.st_mode; st_nlink = s.st_nlink; st_uid = s.st_uid; st_gid = s.st_gid; st_size = s.st_size;
        st_mtim = {(time_t)s.st_mtime, 0}; st_atim = {(time_t)s.st_atime, 0};
    }
};
inline int synkit_stat(const char *p, struct synkit_stat *to) { struct stat64 s; int r = stat64(p, &s); if (!r) *to = s; return r; }
inline int synkit_lstat(const char *p, struct synkit_stat *to) { struct stat64 s; int r = lstat64(p, &s); if (!r) *to = s; return r; }
inline int synkit_fstat(int f, struct synkit_stat *to) { struct stat64 s; int r = fstat64(f, &s); if (!r) *to = s; return r; }
#define stat synkit_stat
#define lstat synkit_lstat
#define fstat synkit_fstat
#endif
