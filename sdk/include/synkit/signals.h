/* SPDX-License-Identifier: MIT */
/**
 * @file synkit/signals.h
 * @brief Read everything the car sends to the unit, by name.
 */
#pragma once
#include "synkit/synkit.h"
#ifdef __cplusplus
extern "C" {
#endif

/**
 * @defgroup api_signals Car signals by name
 * @brief Over 1,000 signals: doors, lights, tyres, engine, climate and more.
 *
 * @code{.c}
 * synkit_signal_watch("FuelLvl_Pc_Dsply");
 * synkit_car_start("myapp");
 * ...
 * double fuel = synkit_signal("FuelLvl_Pc_Dsply", -1);        // -1: not known
 * @endcode
 *
 * It is all inside your program. Nothing has to be installed on the unit, and nothing is sent to the car.
 *
 * The names are Ford's own. `./synkit signals tire` lists those with "tire" in them. The list is made from your firmware
 * package when you run `synkit setup`. No car sends all of them: one that yours does not send stays unknown.
 * docs/signals.md says what the numbers mean, as far as that is known. For values with a clear meaning see @ref api_car.
 * @{
 */

/**
 * Asks for a signal, before or after synkit_car_start().
 * @param name  the signal; "*" asks for all
 * @return how many signals have that name (the same one can be in several messages, and cars differ in which they use), or
 *         -1 if there is none
 */
int synkit_signal_watch(const char *name);

/**
 * The last value the car sent.
 * @param name     the signal. With the message's CAN id behind an at sign ("Name\@3B3") only the one from that message
 * @param unknown  what to return while the value is not known
 * @return the value, or `unknown`
 */
double synkit_signal(const char *name, double unknown);

/**
 * Tells whether anything is new.
 * @return a number that goes up whenever a watched signal has changed
 */
unsigned synkit_signal_changes(void);

/**
 * Receives every change. Runs in the background thread: be quick.
 * @param name     the signal
 * @param message  CAN id of the message it was in
 * @param value    its new value
 * @param user     what you gave to synkit_signal_on_change()
 */
typedef void (*synkit_signal_fn)(const char *name, int message, double value, void *user);

/**
 * Has a function called for every change of a watched signal. There is one function per program.
 * @param fn    the function, or 0 to end it
 * @param user  is handed to fn
 */
void synkit_signal_on_change(synkit_signal_fn fn, void *user);

/**
 * Length of the whole list of signals.
 * @return how many there are
 */
int synkit_signal_count(void);

/**
 * Name of a signal in the list.
 * @param i  0 to synkit_signal_count() - 1
 * @return its name
 */
const char *synkit_signal_name(int i);

/**
 * The message a signal in the list belongs to.
 * @param i  0 to synkit_signal_count() - 1
 * @return the message's CAN id
 */
int synkit_signal_message(int i);

/** @} */

#ifdef __cplusplus
}
#endif
