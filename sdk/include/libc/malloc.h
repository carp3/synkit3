/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stdlib.h>
#ifdef __cplusplus
extern "C" {
#endif
struct mallinfo { int arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost; };
void *memalign(size_t, size_t);
struct mallinfo mallinfo(void);
#ifdef __cplusplus
}
#endif
