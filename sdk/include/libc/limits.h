/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include_next <limits.h>      /* the compiler's: INT_MAX and so on */
#define PATH_MAX 1024
#define LINE_MAX 2048
#define ARG_MAX 61440
#define PIPE_BUF 5120
#define SSIZE_MAX 2147483647
#define PTHREAD_KEYS_MAX 128
#define PTHREAD_STACK_MIN 256
#define SEM_VALUE_MAX 1073741823
#ifndef NAME_MAX
#define NAME_MAX 255
#endif
#undef MB_LEN_MAX
#define MB_LEN_MAX 8
