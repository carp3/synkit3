/* SPDX-License-Identifier: MIT
 * Prints CAN messages when they change, with a mark under the bytes that are new. Edit LIST, run it, do something in the
 * car, and see which bytes move: that is how to find out what a message means. Ctrl+C ends it. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <synkit/can.h>
#include <synkit/synkit.h>

static const struct { int bus, id; const char *what; } LIST[] = {
    {2, 0x109, "speed"}, {2, 0x3B3, "outside temperature"}, {2, 0x202, ""}, {2, 0x204, ""}, {2, 0x081, "steering wheel"}, {4, 0x002, "faceplate"},
};
enum { COUNT = sizeof LIST / sizeof LIST[0] };
static unsigned char last[COUNT][256];
static unsigned seen[COUNT];

static void show(int bus, int id, const void *data, unsigned size, void *user) {
    int n = (int)(long)user;
    const unsigned char *b = data;
    if (size > 256) return;
    printf("%d:%03X %-20s", bus, id, LIST[n].what);
    for (unsigned i = 0; i < size; i++) printf("%s%02x", i % 4 ? "" : " ", b[i]);
    if (seen[n] == size) {
        printf("\n%26s", "");
        for (unsigned i = 0; i < size; i++) printf("%s%s", i % 4 ? "" : " ", b[i] != last[n][i] ? "^^" : "  ");
    }
    printf("\n");
    fflush(stdout);
    memcpy(last[n], b, size); seen[n] = size;
}
int main(void) {
    for (int i = 0; i < COUNT; i++)
        if (synkit_can_watch(LIST[i].bus, LIST[i].id, SYNKIT_CAN_ON_CHANGE, show, (void *)(long)i)) printf("cannot watch %d:%03X\n", LIST[i].bus, LIST[i].id);
    if (synkit_car_start("canwatch")) return 1;
    for (;;) sleep(1);
}
