/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
struct lconv {
    char *currency_symbol, *int_curr_symbol, *mon_decimal_point, *mon_grouping, *mon_thousands_sep, *negative_sign, *positive_sign;
    char frac_digits, int_frac_digits, n_cs_precedes, n_sep_by_space, n_sign_posn, p_cs_precedes, p_sep_by_space, p_sign_posn;
    char int_n_cs_precedes, int_n_sep_by_space, int_n_sign_posn, int_p_cs_precedes, int_p_sep_by_space, int_p_sign_posn;
    char *decimal_point, *grouping, *thousands_sep;
    void *_synkit_more[16];
};
#define LC_COLLATE 1
#define LC_CTYPE 2
#define LC_MONETARY 4
#define LC_NUMERIC 8
#define LC_TIME 16
#define LC_MESSAGES 32
#define LC_ALL 63
char *setlocale(int, const char *);
struct lconv *localeconv(void);
#ifdef __cplusplus
}
#endif
