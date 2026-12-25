/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif
char *basename(char *);
char *dirname(char *);
#ifdef __cplusplus
}
#endif
