/* SPDX-License-Identifier: MIT - compiler helpers that the unit's C library does not have */
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#define H __attribute__((visibility("hidden")))
#define A __attribute__((pcs("aapcs")))
#define V(n) \
    H void __aeabi_memcpy##n(void *d, const void *s, size_t l) { memcpy(d, s, l); } \
    H void __aeabi_memmove##n(void *d, const void *s, size_t l) { memmove(d, s, l); } \
    H void __aeabi_memset##n(void *d, size_t l, int c) { memset(d, c, l); } \
    H void __aeabi_memclr##n(void *d, size_t l) { memset(d, 0, l); }
V() V(4) V(8)

/* 64-bit integers <-> floating point, built from the 32-bit conversions the FPU has */
H A double __aeabi_ul2d(unsigned long long v) { return (double)(unsigned)(v >> 32) * 4294967296.0 + (double)(unsigned)v; }
H A double __aeabi_l2d(long long v) { return (double)(int)(v >> 32) * 4294967296.0 + (double)(unsigned)v; }
/* through double: may differ from the exact result in the last bit for numbers above 2^53 */
H A float __aeabi_ul2f(unsigned long long v) { return (float)__aeabi_ul2d(v); }
H A float __aeabi_l2f(long long v) { return (float)__aeabi_l2d(v); }
H A unsigned long long __aeabi_d2ulz(double d) {
    if (!(d >= 1)) return 0;
    if (d >= 18446744073709551616.0) return ~0ull;
    unsigned hi = (unsigned)(d * (1.0 / 4294967296.0));
    return (unsigned long long)hi << 32 | (unsigned)(d - (double)hi * 4294967296.0);
}
H A long long __aeabi_d2lz(double d) {
    if (d != d) return 0;
    if (d >= 9223372036854775808.0) return 0x7fffffffffffffffll;
    if (d <= -9223372036854775808.0) return -0x7fffffffffffffffll - 1;
    return d < 0 ? -(long long)__aeabi_d2ulz(-d) : (long long)__aeabi_d2ulz(d);
}
H A unsigned long long __aeabi_f2ulz(float f) { return __aeabi_d2ulz(f); }
H A long long __aeabi_f2lz(float f) { return __aeabi_d2lz(f); }

H void synkit_assert(const char *what, const char *file, int line) { printf("%s:%d: assertion failed: %s\n", file, line, what); fflush(0); abort(); }
