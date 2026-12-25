/* SPDX-License-Identifier: MIT - ending on request: the window goes away before the program does */
#include "screen.h"
#include <signal.h>
#include <stdlib.h>
#include <time.h>
static volatile int wanted;
static void on_signal(int s) { (void)s; wanted = 1; signal(SIGTERM, SIG_DFL); }     /* a second one ends it at once */
static int window;
void synkit_catch_stop(void) { window = 1; signal(SIGTERM, on_signal); signal(SIGINT, on_signal); }
void synkit_catch_stop_quietly(void) { if (!window) { signal(SIGTERM, on_signal); signal(SIGINT, on_signal); } }   /* a program without a window: car.cpp ends it */
int synkit_stop_has_window(void) { return window; }
int synkit_stop_wanted(void) { return wanted; }

/* An app started from the unit's Custom Apps menu covers the whole screen. Two quick taps in the top left corner end it,
   as they do for the other apps of that menu. Only there (its start script sets SYNKIT_EXIT_CORNER). */
void synkit_stop_corner(int x, int y) {
    static struct timespec last;
    static int allowed = -1;
    if (allowed < 0) allowed = getenv("SYNKIT_EXIT_CORNER") != 0;
    if (!allowed) return;
    if (x >= 60 || y >= 60) { last.tv_sec = 0; return; }
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    long ms = (t.tv_sec - last.tv_sec) * 1000L + (t.tv_nsec - last.tv_nsec) / 1000000;
    if (last.tv_sec && ms < 60) return;                      /* Qt reports one tap as touch and as mouse */
    if (last.tv_sec && ms < 700) wanted = 1;
    last = t;
}
