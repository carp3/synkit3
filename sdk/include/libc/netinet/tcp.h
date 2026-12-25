/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#define TCP_NODELAY 1
#define TCP_MAXSEG 2
#define TCP_KEEPALIVE 4
#ifdef __cplusplus
}
#endif
