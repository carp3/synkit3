/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
/* the _high halves count for very large disks */
struct statvfs {
    uint32_t f_bsize, f_frsize;
    fsblkcnt_t f_blocks, f_blocks_high, f_bfree, f_bfree_high, f_bavail, f_bavail_high;
    fsfilcnt_t f_files, f_files_high, f_ffree, f_ffree_high, f_favail, f_favail_high;
    uint32_t f_fsid; char f_basetype[16]; uint32_t f_flag, f_namemax, f_filler[21];
};
#define ST_RDONLY 1
#define ST_NOSUID 4
int statvfs(const char *, struct statvfs *);
int fstatvfs(int, struct statvfs *);
#ifdef __cplusplus
}
#endif
