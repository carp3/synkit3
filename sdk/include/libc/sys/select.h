/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#include <time.h>
struct timeval;
#ifdef __cplusplus
extern "C" {
#endif
#define FD_SETSIZE 256
#define NFDBITS 32
typedef struct fd_set { uint32_t fds_bits[FD_SETSIZE / NFDBITS]; } fd_set;
#define FD_SET(fd, set) ((void)((set)->fds_bits[(unsigned)(fd) / NFDBITS] |= 1u << ((unsigned)(fd) % NFDBITS)))
#define FD_CLR(fd, set) ((void)((set)->fds_bits[(unsigned)(fd) / NFDBITS] &= ~(1u << ((unsigned)(fd) % NFDBITS))))
#define FD_ISSET(fd, set) (((set)->fds_bits[(unsigned)(fd) / NFDBITS] >> ((unsigned)(fd) % NFDBITS)) & 1u)
#define FD_ZERO(set) ((void)__builtin_memset((set), 0, sizeof(fd_set)))
int select(int, fd_set *, fd_set *, fd_set *, struct timeval *);
#ifdef __cplusplus
}
#endif
