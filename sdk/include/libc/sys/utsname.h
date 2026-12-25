/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif
struct utsname { char sysname[257], nodename[257], release[257], version[257], machine[257]; };
int uname(struct utsname *);
#ifdef __cplusplus
}
#endif
