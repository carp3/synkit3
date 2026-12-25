/* SPDX-License-Identifier: MIT - the few calls and numbers of the unit's window library that synkit3 uses */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
int screen_create_context(void **, int);
int screen_create_window(void **, void *);
int screen_set_window_property_iv(void *, int, const int *);
int screen_get_window_property_iv(void *, int, int *);
int screen_create_window_buffers(void *, int);
int screen_create_event(void **);
int screen_get_event(void *, void *, unsigned long long);
int screen_get_event_property_iv(void *, int, int *);
enum { P_FORMAT = 14, P_POSITION = 35, P_SIZE = 40, P_TYPE = 47, P_USAGE = 48, P_VISIBLE = 51, P_ZORDER = 54 };
enum { USAGE_OPENGL_ES2 = 1 << 5, FORMAT_RGBX8888 = 9 };
enum { EVENT_NONE = 0, EVENT_TOUCH = 100, EVENT_MOVE = 101, EVENT_RELEASE = 102 };
/* Ford's HMI is at 100. Behind it: 1. */
enum { ORDER_FRONT = 300, ORDER_BEHIND = 1 };
/* 1 after SIGTERM or SIGINT, once synkit_catch_stop was called */
void synkit_catch_stop(void);
int synkit_stop_wanted(void);
void synkit_stop_corner(int x, int y);                         /* a finger came down here */
/* the same for a program without a window: car.cpp's thread ends it */
void synkit_catch_stop_quietly(void);
int synkit_stop_has_window(void);
#ifdef __cplusplus
}
#endif
