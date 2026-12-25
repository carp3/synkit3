/* SPDX-License-Identifier: MIT */
/**
 * @file synkit/gfx.h
 * @brief A full-screen window for OpenGL ES 2, with touch.
 */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_gfx Window and touch
 * @brief A full-screen window for OpenGL ES 2, with touch.
 *
 * Use it from one thread. Include `<GLES2/gl2.h>` for the drawing calls. While reverse gear is engaged the window goes behind
 * Ford's own screen, so that the camera picture stays visible (needs synkit_car_start()). QML apps do not need any of this.
 *
 * @code{.c}
 * int width, height;
 * if (synkit_gfx_open(&width, &height)) return 1;
 * for (;;) {
 *     synkit_touch t;
 *     while (synkit_gfx_touch(&t)) { ... }
 *     glClear(GL_COLOR_BUFFER_BIT);
 *     ...
 *     synkit_gfx_swap();
 * }
 * @endcode
 * @{
 */

/**
 * Opens the window.
 * @param[out] width   its width in pixels
 * @param[out] height  its height in pixels
 * @return 0, or -1 (the reason is printed)
 */
int synkit_gfx_open(int *width, int *height);

/**
 * Shows the frame; at most about 60 per second. Ends the program (exit 0) when the unit asks it to stop (SIGTERM).
 */
void synkit_gfx_swap(void);

/**
 * Only for apps that show the rear view camera themselves (synkit/camera.h). Normally synkit_gfx_swap() puts the app behind Ford's
 * camera screen in reverse. After `synkit_gfx_stay_in_reverse(1)` it stays in front, but only while synkit_camera_frame() delivers
 * new pictures; when they stop, Ford's screen shows again.
 * @warning Your app must then really draw the picture, large and in every frame. A program that hangs cannot step aside: keep
 * the drawing loop free of anything that waits.
 * @param on  1: stay in front, 0: step aside as usual
 */
void synkit_gfx_stay_in_reverse(int on);

/** Values of synkit_touch::type. */
enum synkit_touch_type {
    SYNKIT_TOUCH_DOWN = 1,          /**< a finger touches the screen */
    SYNKIT_TOUCH_MOVE = 2,          /**< it moves */
    SYNKIT_TOUCH_UP = 3             /**< it leaves the screen */
};

/** A touch on the screen. */
typedef struct synkit_touch {
    int type;                       /**< #SYNKIT_TOUCH_DOWN, #SYNKIT_TOUCH_MOVE or #SYNKIT_TOUCH_UP */
    int x;                          /**< pixels from the left */
    int y;                          /**< pixels from the top */
} synkit_touch;

/**
 * Takes the next touch, oldest first. Never waits.
 * @param[out] out  is filled with the touch
 * @return 1: got one, 0: none waiting
 */
int synkit_gfx_touch(synkit_touch *out);

/** @} */

#ifdef __cplusplus
}
#endif
