/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/socket.h>
#ifdef __cplusplus
extern "C" {
#endif
struct sockaddr_un { uint8_t sun_len; sa_family_t sun_family; char sun_path[104]; };
#define SUN_LEN(s) (sizeof(*(s)) - sizeof((s)->sun_path) + __builtin_strlen((s)->sun_path))
#ifdef __cplusplus
}
#endif
