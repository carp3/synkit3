/* SPDX-License-Identifier: MIT */
/**
 * @file synkit/camera.h
 * @brief The picture of the rear view camera.
 */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_camera Rear view camera
 * @brief The camera's picture inside your app, also without reverse gear. **Experimental**, tested in the emulator only.
 *
 * Ford's camera program sets up the camera hardware, which then writes every picture into the same place in memory. This
 * reads it there. It changes nothing, and Ford's own camera screen keeps working. Only for units with an analogue rear
 * camera. In reverse the picture is there by itself; at other times call synkit_camera_start().
 *
 * @warning People rely on this picture to not hit anyone. Show it unaltered and without delay, never an old one as if it
 * were live, and read about synkit_gfx_stay_in_reverse().
 * @{
 */

/** Size of a picture. */
enum synkit_camera_size {
    SYNKIT_CAMERA_WIDTH = 720,              /**< pixels in a line */
    SYNKIT_CAMERA_HEIGHT = 480,             /**< lines */
    SYNKIT_CAMERA_BYTES = 720 * 480 * 2     /**< bytes of a whole picture */
};

/**
 * Switches the camera on without reverse gear, with the camera program's own "on demand" request. Needs synkit_car_start(), and
 * works a moment later: wait for synkit_camera_frame(). Ford's camera screen opens too, behind your app.
 * @return 0 if asked, else -1
 */
int synkit_camera_start(void);

/**
 * Takes the request back; also happens when the app ends. Ford's camera screen closes. In
 * reverse gear this waits until the gear is changed, because it would interrupt the picture; an app that ends then stays in
 * the background, without a window, until it is done.
 */
void synkit_camera_stop(void);

/**
 * Opens the picture for reading.
 * @return 0, or -1 if this unit has no running camera hardware
 */
int synkit_camera_open(void);

/**
 * Copies the picture if it is a new one. About 25 to 30 pictures per second.
 * @param[out] picture  is filled in the format UYVY: 4 bytes (U, Y left, V, Y right) for two pixels, BT.601
 * @return 1: a new picture. 0: nothing new since the last call. -1: no camera
 */
int synkit_camera_frame(unsigned char picture[SYNKIT_CAMERA_BYTES]);

/**
 * Tells whether the picture is live.
 * @return 1 while synkit_camera_frame() keeps finding new pictures (the last one less than 0.3 seconds ago), else 0
 */
int synkit_camera_live(void);

/** Ends reading. The camera itself is switched off with synkit_camera_stop(). */
void synkit_camera_close(void);

/** @} */

#ifdef __cplusplus
}
#endif
