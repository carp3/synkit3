/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <time.h>
#include <sys/types.h>
#include <sys/select.h>
#ifdef __cplusplus
extern "C" {
#endif
struct timeval { time_t tv_sec; suseconds_t tv_usec; };
int gettimeofday(struct timeval *, void *);
struct timezone { int tz_minuteswest, tz_dsttime; };
int utimes(const char *, const struct timeval *);
#ifdef __cplusplus
}
#endif
