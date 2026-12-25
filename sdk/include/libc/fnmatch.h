/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif
#define FNM_NOMATCH 1
#define FNM_PATHNAME 1
#define FNM_PERIOD 2
#define FNM_NOESCAPE 4
int fnmatch(const char *, const char *, int);
#ifdef __cplusplus
}
#endif
