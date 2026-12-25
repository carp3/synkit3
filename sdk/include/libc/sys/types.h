/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
typedef int ssize_t;
typedef int pid_t;
typedef int32_t off_t;
typedef int64_t off64_t;
typedef uint32_t mode_t;
typedef uint32_t useconds_t;
typedef int32_t suseconds_t;
typedef uint32_t time_t;
typedef uint32_t clock_t;
typedef int clockid_t;
typedef int timer_t;
typedef uint32_t ino_t;
typedef uint64_t ino64_t;
typedef uint32_t dev_t;
typedef uint32_t nlink_t;
typedef int32_t uid_t;
typedef int32_t gid_t;
typedef int32_t id_t;
typedef uint32_t key_t;
typedef uint32_t blksize_t;
typedef uint32_t blkcnt_t;
typedef uint64_t blkcnt64_t;
typedef uint32_t fsblkcnt_t;
typedef uint32_t fsfilcnt_t;
typedef char *caddr_t;
typedef unsigned char u_char;
typedef unsigned short u_short;
typedef unsigned int u_int;
typedef unsigned long u_long;
typedef uint8_t u_int8_t;
typedef uint16_t u_int16_t;
typedef uint32_t u_int32_t;
typedef uint64_t u_int64_t;
#ifdef __cplusplus
}
#endif
