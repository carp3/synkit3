/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR 2
#define O_APPEND 8
#define O_NONBLOCK 0x80
#define O_CREAT 0x100
#define O_TRUNC 0x200
#define O_EXCL 0x400
#define O_NOCTTY 0x800
#define O_DSYNC 0x10
#define O_SYNC 0x20
#define O_RSYNC 0x40
#define O_CLOEXEC 0x2000
#define O_LARGEFILE 0x8000
#define O_ACCMODE 3
#define F_DUPFD 0
#define F_GETFD 1
#define F_SETFD 2
#define F_GETFL 3
#define F_SETFL 4
#define F_SETLK 6
#define F_SETLKW 7
#define F_GETLK 14
#define FD_CLOEXEC 1
#define F_RDLCK 1
#define F_WRLCK 2
#define F_UNLCK 3
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
struct flock { int16_t l_type, l_whence; int32_t l_zero1; off_t l_start; int32_t l_start_high; off_t l_len; int32_t l_len_high; pid_t l_pid; uint32_t l_sysid; };
int fcntl(int, int, ...);
int creat(const char *, mode_t);
int open64(const char *, int, ...);
int open(const char *, int, ...);
#ifdef __cplusplus
}
#endif
