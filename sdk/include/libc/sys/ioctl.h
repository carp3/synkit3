/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; };
#define FIONREAD 0x4004667f
#define FIONBIO 0x8004667e
#define TIOCGWINSZ 0x40087468
#define TIOCSWINSZ 0x80087467
#define SIOCGIFFLAGS 0xc0906911u
#define SIOCGIFADDR 0xc0906921u
#define SIOCGIFBRDADDR 0xc0906923u
#define SIOCGIFNETMASK 0xc0906925u
#define SIOCGIFCONF 0xc0086926u
int ioctl(int, int, ...);
#ifdef __cplusplus
}
#endif
