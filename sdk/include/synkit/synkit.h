/* SPDX-License-Identifier: MIT */
/**
 * @file synkit/synkit.h
 * @brief Information about the car and the unit, buttons, and the app itself.
 *
 * Nothing in this file changes anything in the car. A value the unit has not told us is #SYNKIT_UNKNOWN: always handle it.
 */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_car Car data
 * @brief Speed, ignition, gear, position, parking sensors and more, checked and with clear units.
 *
 * @code{.c}
 * #include <synkit/synkit.h>
 *
 * synkit_car_start("myapp");             // once, at the start; QML apps do this by themselves
 * synkit_car car;
 * synkit_car_get(&car);                  // whenever you like: the latest values
 * if (car.reverse == 1) { ... }
 * @endcode
 *
 * Where the values come from: docs/car-data.md. For everything else the car sends see @ref api_signals.
 * @{
 */

/** A value the unit has not told us (yet). */
#define SYNKIT_UNKNOWN (-1)

/** Values of synkit_car::ignition. */
enum synkit_ignition {
    SYNKIT_IGNITION_OFF = 0,        /**< off */
    SYNKIT_IGNITION_ACCESSORY = 1,  /**< accessory: radio on, engine off */
    SYNKIT_IGNITION_RUN = 2         /**< on */
};

/** Values of synkit_car::compass. */
enum synkit_direction { SYNKIT_NORTH, SYNKIT_NORTH_EAST, SYNKIT_EAST, SYNKIT_SOUTH_EAST, SYNKIT_SOUTH, SYNKIT_SOUTH_WEST, SYNKIT_WEST, SYNKIT_NORTH_WEST };

/** synkit_car::outside_temperature when it is not known, because -1 is a real temperature. */
#define SYNKIT_TEMPERATURE_UNKNOWN (-100.0f)

/** The parking sensors: places in synkit_car::parking. "Center" ones are the inner two of four. */
enum synkit_park_sensor { SYNKIT_PARK_FRONT_LEFT, SYNKIT_PARK_FRONT_LEFT_CENTER, SYNKIT_PARK_FRONT_RIGHT_CENTER, SYNKIT_PARK_FRONT_RIGHT,
       SYNKIT_PARK_REAR_LEFT, SYNKIT_PARK_REAR_LEFT_CENTER, SYNKIT_PARK_REAR_RIGHT_CENTER, SYNKIT_PARK_REAR_RIGHT,
       SYNKIT_PARK_SENSORS          /**< how many there are */
};

/** What is known about the car and the unit. Filled by synkit_car_get(). */
typedef struct synkit_car {
    int connected;          /**< 1: the unit's message system answers; 0: every value below is unknown */
    int ignition;           /**< one of #synkit_ignition */
    int reverse;            /**< 1: reverse gear engaged, 0: not */
    int driver_restricted;  /**< 1: the car is moving, the unit locks features that distract the driver; 0: not */
    int year;               /**< the unit's clock (local time): year, such as 2026 */
    int month;              /**< the unit's clock: 1 to 12 */
    int day;                /**< the unit's clock: 1 to 31 */
    int hour;               /**< the unit's clock: 0 to 23 */
    int minute;             /**< the unit's clock: 0 to 59 */
    int second;             /**< the unit's clock: 0 to 59 */
    float speed;            /**< km/h; below 0: unknown */
    float outside_temperature;    /**< degrees Celsius, or #SYNKIT_TEMPERATURE_UNKNOWN */
    int parking[SYNKIT_PARK_SENSORS]; /**< distance in steps, in the order of #synkit_park_sensor: 1 touching
                                 to 7 far, 0 nothing there; #SYNKIT_UNKNOWN: no such sensor, or the parking aid is not sending.
                                 A hint for a picture, never for anything about safety. */
    int position_known;     /**< 1: latitude and longitude are valid; 0: no GPS position */
    double latitude;        /**< degrees, south is negative; 0 while the position is unknown */
    double longitude;       /**< degrees, west is negative; 0 while the position is unknown */
    int heading;            /**< direction of travel in degrees, 0 north, 90 east; keeps its last value when standing */
    int compass;            /**< the same as one of eight directions: #synkit_direction */
    int audio_source;       /**< what the unit plays, as its number for it: #synkit_audio_source */
    int night;              /**< 1: the unit shows its dark look, 0: its bright one. Follows the light outside or the driver's choice */
    int miles;              /**< 1: the driver wants miles, 0: kilometres. `speed` is always in km/h */
    int parking_aid;        /**< 1: this car has one, 0: not */
    char language[8];       /**< language of the unit: "en-GB", "de-DE" ...; "" if unknown. The same letters as used on the web */
    char country[4];        /**< country the car was made for: "DE", "GB", "US" ...; "" if unknown */
    char vehicle_name[44];  /**< "Ford Fiesta"; "" if unknown */
    unsigned changes;       /**< grows with every change: compare it to see if anything is new */
} synkit_car;

/**
 * Starts listening, in a background thread. Calling it again does nothing.
 * @param app_name  name of your app: letters and digits. Every app needs its own.
 * @return 0, or -1 if the unit offers no car data (another firmware). The program can go on: all values stay unknown.
 */
int synkit_car_start(const char *app_name);

/**
 * Gives the latest values. Never waits. Callable from any thread, at any time.
 * @param[out] out  is filled with the values
 */
void synkit_car_get(synkit_car *out);

/** @} */

/**
 * @defgroup api_buttons Buttons and knobs
 * @brief Buttons on the faceplate and the steering wheel, and the two knobs.
 *
 * An app hears them together with Ford's software, which still does what the button is for. Which ones exist depends on the
 * car. Needs synkit_car_start().
 *
 * @code{.c}
 * synkit_button b;
 * while (synkit_button_next(&b))
 *     printf("%s %d\n", synkit_button_name(b.id), b.value);     // "seek_up 1", "seek_up 0", "volume 2"
 * @endcode
 * @{
 */

/** Buttons (`BUTTON`: faceplate, `WHEEL`: steering wheel) and knobs, for synkit_button::id. */
enum synkit_button_id {
    SYNKIT_BUTTON_1 = 1, SYNKIT_BUTTON_2, SYNKIT_BUTTON_3, SYNKIT_BUTTON_4, SYNKIT_BUTTON_5, SYNKIT_BUTTON_6, SYNKIT_BUTTON_7, SYNKIT_BUTTON_8, SYNKIT_BUTTON_9,
    SYNKIT_BUTTON_RADIO = 20, SYNKIT_BUTTON_MENU = 23, SYNKIT_BUTTON_SOUND = 24, SYNKIT_BUTTON_PHONE = 25, SYNKIT_BUTTON_NAV = 26, SYNKIT_BUTTON_POWER = 31,
    SYNKIT_BUTTON_SEEK_DOWN = 50, SYNKIT_BUTTON_SEEK_UP = 51, SYNKIT_BUTTON_EJECT = 52, SYNKIT_BUTTON_INFO = 55, SYNKIT_BUTTON_MUTE = 58,
    SYNKIT_BUTTON_PLAY = 76, SYNKIT_BUTTON_PAUSE = 77, SYNKIT_BUTTON_SOURCE = 79, SYNKIT_BUTTON_DISPLAY = 80, SYNKIT_BUTTON_HOME = 95, SYNKIT_BUTTON_PLAY_PAUSE = 102,
    SYNKIT_KNOB_VOLUME = 201, SYNKIT_KNOB_TUNE,
    SYNKIT_WHEEL_DOWN = 211, SYNKIT_WHEEL_LEFT, SYNKIT_WHEEL_RIGHT, SYNKIT_WHEEL_UP, SYNKIT_WHEEL_OK, SYNKIT_WHEEL_MODE, SYNKIT_WHEEL_SEEK_LEFT,
    SYNKIT_WHEEL_SEEK_RIGHT, SYNKIT_WHEEL_VOICE, SYNKIT_WHEEL_VOLUME_DOWN, SYNKIT_WHEEL_VOLUME_UP, SYNKIT_WHEEL_MEDIA, SYNKIT_WHEEL_MUTE, SYNKIT_WHEEL_PHONE
};
/** Something was pressed, released or turned. */
typedef struct synkit_button {
    int id;                 /**< which one: #synkit_button_id; another number is a button we have no name for */
    int value;              /**< button: 1 pressed, 0 released; knob: steps turned, negative to the left */
} synkit_button;

/**
 * Takes the next event since synkit_car_start(), oldest first. Never waits. Up to 64 events are kept; when nobody takes them
 * the oldest are dropped.
 * @param[out] out  is filled with the event
 * @return 1 if there was one, 0 if not
 */
int synkit_button_next(synkit_button *out);

/**
 * Name of a button or knob.
 * @param id  as in synkit_button::id
 * @return "radio", "seek_up", "wheel_ok", "volume" ..., or "" for a number without a name
 */
const char *synkit_button_name(int id);

/** @} */

/**
 * @defgroup api_items Other items of the unit
 * @brief For exploring: listen to anything the unit's services publish.
 * @{
 */

/**
 * Receives an item. Runs in the background thread, so be quick and store what you need.
 * @param item  name of the item
 * @param data  its raw bytes, valid only during the call
 * @param size  how many bytes
 * @param user  what you gave to synkit_watch()
 */
typedef void (*synkit_watch_fn)(const char *item, const void *data, unsigned size, void *user);

/**
 * Listens to an item. Call it before synkit_car_start(). The meaning of the bytes can differ between firmware versions.
 * @param item  name of the item, such as "ILLUM/DimmingStatus"
 * @param fn    is called each time it is published
 * @param user  is handed to fn
 * @return 0, or -1 if there is no room (32 items)
 */
int synkit_watch(const char *item, synkit_watch_fn fn, void *user);

/** @} */

/**
 * @defgroup api_app The app and the unit
 * @brief Firmware version and the app's own folder.
 * @{
 */

/**
 * The unit's firmware version.
 * @return text such as "3.4.23188", or "" if unknown
 */
const char *synkit_firmware_version(void);

/**
 * The folder with the app's own files: where the package was unpacked.
 * @return the path, without a slash at the end
 */
const char *synkit_app_dir(void);

/** @} */

#ifdef __cplusplus
}
#endif
