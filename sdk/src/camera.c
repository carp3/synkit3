/* SPDX-License-Identifier: MIT
   Reads (never writes) two registers of the processor's camera receiver, whose layout is public (Linux: omap4iss), to learn
   where the pictures are, and then the picture. */
#include "synkit/camera.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
void *mmap_device_memory(void *, unsigned size, int protection, int flags, unsigned long long physical);
int munmap_device_memory(void *, unsigned size);
enum { READ_ONLY = 0x100, NO_CACHE = 0x800, PAGE = 4096 };
enum { RECEIVER = 0x52000000, CLOCK_STATE = 0x88 / 4, CONTEXT_ON = 0x1070 / 4, LINE_BYTES = 0x1078 / 4, ADDRESS = 0x107c / 4 };
static volatile const unsigned *reg;
static const unsigned char *picture;
static unsigned where, last_sum;
static double last_new;
static double seconds(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
static void *map(unsigned physical, unsigned size) {
    void *p = mmap_device_memory(0, size, READ_ONLY | NO_CACHE, 0, physical);
    return p == (void *)-1 ? 0 : p;
}
static int find(void) {                                      /* the address can change when the camera program starts again */
    if (!reg || !reg[CLOCK_STATE] || !(reg[CONTEXT_ON] & 1) || reg[LINE_BYTES] != SYNKIT_CAMERA_WIDTH * 2) return -1;
    unsigned a = reg[ADDRESS];
    if (a < 0x80000000u || a > 0xffffffffu - SYNKIT_CAMERA_BYTES) return -1;     /* not in the unit's memory */
    if (a != where || !picture) {
        if (picture) munmap_device_memory((void *)picture, SYNKIT_CAMERA_BYTES);
        picture = map(a, SYNKIT_CAMERA_BYTES); where = a;
    }
    return picture ? 0 : -1;
}
int synkit_camera_open(void) {
    if (!reg) reg = map(RECEIVER, 2 * PAGE);
    if (find() == 0) return 0;
    printf("synkit: no camera picture on this unit\n");
    return -1;
}
int synkit_camera_frame(unsigned char *out) {
    if (!out || find()) return -1;
    unsigned sum = 0;                                         /* a camera's picture is never twice exactly the same */
    for (int i = 0; i < SYNKIT_CAMERA_BYTES; i += 1021) sum = sum * 31 + picture[i];
    if (sum == last_sum) return 0;
    last_sum = sum;
    memcpy(out, picture, SYNKIT_CAMERA_BYTES);
    last_new = seconds();
    return 1;
}
int synkit_camera_live(void) { return last_new > 0 && seconds() - last_new < 0.3; }
void synkit_camera_close(void) {
    if (picture) munmap_device_memory((void *)picture, SYNKIT_CAMERA_BYTES);
    if (reg) munmap_device_memory((void *)reg, 2 * PAGE);
    picture = 0; reg = 0; last_new = 0;
}
