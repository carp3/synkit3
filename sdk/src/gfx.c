/* SPDX-License-Identifier: MIT */
#include "synkit/gfx.h"
#include "synkit/synkit.h"
#include "synkit/camera.h"
#include "screen.h"
#include <EGL/egl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
static void *ctx, *win, *event;
static EGLDisplay dpy;
static EGLSurface surface;
static int behind, camera_app;
void synkit_gfx_stay_in_reverse(int on) { camera_app = on; }
static struct timespec last;

static int fail(const char *what) { printf("synkit: %s failed (EGL error 0x%x)\n", what, dpy ? eglGetError() : 0); return -1; }

int synkit_gfx_open(int *width, int *height) {
    int v, size[2] = {0, 0};
    if (screen_create_context(&ctx, 0) || screen_create_window(&win, ctx) || screen_create_event(&event)) return fail("opening a window");
    v = USAGE_OPENGL_ES2; screen_set_window_property_iv(win, P_USAGE, &v);
    v = FORMAT_RGBX8888; screen_set_window_property_iv(win, P_FORMAT, &v);
    v = ORDER_FRONT; screen_set_window_property_iv(win, P_ZORDER, &v);
    screen_get_window_property_iv(win, P_SIZE, size);           /* a new window is as large as the screen */
    if (size[0] < 100 || size[1] < 100) { size[0] = 800; size[1] = 480; screen_set_window_property_iv(win, P_SIZE, size); }
    if (screen_create_window_buffers(win, 2)) return fail("creating window buffers");
    static const EGLint want[] = {EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
                                  EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 16, EGL_NONE}, version[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLConfig config; EGLint n = 0;
    dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (!eglInitialize(dpy, 0, 0) || !eglChooseConfig(dpy, want, &config, 1, &n) || n < 1) return fail("OpenGL ES setup");
    EGLContext c = eglCreateContext(dpy, config, EGL_NO_CONTEXT, version);
    surface = eglCreateWindowSurface(dpy, config, (EGLNativeWindowType)win, 0);
    if (!eglMakeCurrent(dpy, surface, surface, c)) return fail("OpenGL ES start");
    synkit_catch_stop();
    if (width) *width = size[0];
    if (height) *height = size[1];
    return 0;
}

static void collect_touches(void);
void synkit_gfx_swap(void) {
    collect_touches();
    synkit_car car; synkit_car_get(&car);
    int hide = car.reverse == 1 && !(camera_app && synkit_camera_live());
    if (hide != behind) { int z = hide ? ORDER_BEHIND : ORDER_FRONT; screen_set_window_property_iv(win, P_ZORDER, &z); behind = hide; }
    int stop = synkit_stop_wanted(), off = 0;
    if (stop) screen_set_window_property_iv(win, P_VISIBLE, &off);
    eglSwapBuffers(dpy, surface);
    if (stop) exit(0);
    /* the car's display paces the swap; the emulator does not, so never go faster than one frame in 15 ms */
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    int us = (int)(t.tv_sec - last.tv_sec) * 1000000 + (int)(t.tv_nsec - last.tv_nsec) / 1000;
    if (last.tv_sec && us >= 0 && us < 15000) { usleep(15000 - us); clock_gettime(CLOCK_MONOTONIC, &t); }
    last = t;
}

/* touches wait here: synkit_gfx_swap looks at them too, for apps that never ask */
static synkit_touch waiting[64];
static unsigned first_in, first_out;
static int next_touch(synkit_touch *out) {
    for (;;) {
        int type = EVENT_NONE, pos[2] = {0, 0};
        if (screen_get_event(ctx, event, 0) || screen_get_event_property_iv(event, P_TYPE, &type) || type == EVENT_NONE) return 0;
        if (type < EVENT_TOUCH || type > EVENT_RELEASE) continue;
        screen_get_event_property_iv(event, P_POSITION, pos);
        out->type = type - EVENT_TOUCH + SYNKIT_TOUCH_DOWN; out->x = pos[0]; out->y = pos[1];
        if (out->type == SYNKIT_TOUCH_DOWN) synkit_stop_corner(out->x, out->y);
        return 1;
    }
}
static void collect_touches(void) {
    synkit_touch t;
    while (next_touch(&t)) {
        if (first_in - first_out == 64) first_out++;           /* nobody asks: forget the oldest */
        waiting[first_in++ % 64] = t;
    }
}
int synkit_gfx_touch(synkit_touch *out) {
    collect_touches();
    if (first_in == first_out) return 0;
    *out = waiting[first_out++ % 64];
    return 1;
}
