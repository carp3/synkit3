/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef unsigned int nfds_t;
struct pollfd { int fd; short events, revents; };
#define POLLRDNORM 0x0001
#define POLLOUT 0x0002
#define POLLWRNORM POLLOUT
#define POLLRDBAND 0x0004
#define POLLIN (POLLRDNORM | POLLRDBAND)
#define POLLPRI 0x0008
#define POLLWRBAND 0x0010
#define POLLERR 0x0020
#define POLLHUP 0x0040
#define POLLNVAL 0x1000
#define INFTIM (-1)
int poll(struct pollfd *, nfds_t, int);
#ifdef __cplusplus
}
#endif
