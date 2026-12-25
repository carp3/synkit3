/* SPDX-License-Identifier: MIT */
/**
 * @file synkit/can.h
 * @brief Listen to messages of the car's networks (CAN).
 */
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_can CAN messages
 * @brief Listen to messages of the car's networks. Most apps do not need it: @ref api_signals reads the same data by name.
 *
 * An app does not touch the network. Ford's service VS_CANShadow receives the messages the unit knows about, takes each one
 * apart and hands the result to every program that asked for it. synkit_can_watch() asks. Nothing is ever sent to the car.
 *
 * So the data is not the 8 bytes from the wire: it is Ford's own record for that message, with one field per signal
 * (whole numbers of 1, 2 or 4 bytes, or float), low byte first. Its size and layout differ from message to message and
 * can differ between firmware versions. **Always check `size`.** docs/can.md lists the ones we know and how to find more.
 *
 * @code{.c}
 * static void speed(int bus, int id, const void *data, unsigned size, void *user) {
 *     if (size == 20) printf("%.1f km/h\n", synkit_can_float(data, size, 8));
 * }
 *
 * synkit_can_watch(2, 0x109, SYNKIT_CAN_ON_CHANGE, speed, 0);
 * synkit_car_start("myapp");
 * @endcode
 * @{
 */

/** When synkit_can_watch() reports a message. */
enum synkit_can_when {
    SYNKIT_CAN_ON_CHANGE = 0,       /**< only when the content changed */
    SYNKIT_CAN_ALWAYS = 1           /**< each time it is received */
};

/**
 * Receives a message. Runs in the background thread, so be quick and store what you need.
 * @param bus   which network
 * @param id    the message's CAN id
 * @param data  Ford's record for it, valid only during the call
 * @param size  how many bytes
 * @param user  what you gave to synkit_can_watch()
 */
typedef void (*synkit_can_fn)(int bus, int id, const void *data, unsigned size, void *user);

/**
 * Asks for a message, before or after synkit_car_start(). One that the unit does not know, or that your car does not send,
 * simply never arrives.
 * @param bus   2 for most of the car's messages, see docs/can.md
 * @param id    the CAN id, such as 0x109
 * @param when  #SYNKIT_CAN_ON_CHANGE or #SYNKIT_CAN_ALWAYS
 * @param fn    is called with each message
 * @param user  is handed to fn
 * @return 0, or -1 if the numbers make no sense, the list is full (320) or the unit refused
 */
int synkit_can_watch(int bus, int id, int when, synkit_can_fn fn, void *user);

/**
 * Stops listening to a message. The function may still be running for a last one when this returns.
 * @param bus  as given to synkit_can_watch()
 * @param id   as given to synkit_can_watch()
 */
void synkit_can_unwatch(int bus, int id);

/**
 * Reads a field of 1 byte from a record.
 * @param data    the record
 * @param size    its size
 * @param offset  where the field starts, in bytes
 * @return the number, 0 to 255; 0 if the field lies outside the record
 */
int synkit_can_u8(const void *data, unsigned size, unsigned offset);

/**
 * Reads a whole number of 4 bytes from a record.
 * @param data    the record
 * @param size    its size
 * @param offset  where the field starts, in bytes
 * @return the number; 0 if the field lies outside the record
 */
unsigned synkit_can_u32(const void *data, unsigned size, unsigned offset);

/**
 * Reads a float from a record.
 * @param data    the record
 * @param size    its size
 * @param offset  where the field starts, in bytes
 * @return the number; 0 if the field lies outside the record
 */
float synkit_can_float(const void *data, unsigned size, unsigned offset);

/** @} */

#ifdef __cplusplus
}
#endif
