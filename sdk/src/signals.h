/* SPDX-License-Identifier: MIT
 * The table of the car's signals. `synkit setup` makes it (tools/signals.py) as out/signals.c. */
#pragma once
struct Message { short bus, id, size; int first, count; };       /* size: the record has at least this many bytes */
struct Signal {
    const char *name;
    char kind;              /* B b H s I l: whole numbers of 1, 2, 4 bytes, without and with sign; h i: high byte first; f d */
    unsigned char at, shift;
    unsigned mask;          /* 0: the whole field */
    char sent;              /* how to see that the car sent it. 0: cannot be seen, 1: bit flag_bit of byte flag_at, 2: value differs from absent */
    unsigned char flag_at, flag_bit;
    double absent;
};
extern const struct Message synkit_messages[];
extern const struct Signal synkit_signals[];
extern const int synkit_message_count, synkit_signal_total;
