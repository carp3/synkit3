/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#undef assert
#ifdef NDEBUG
#define assert(e) ((void)0)
#else
#ifdef __cplusplus
extern "C"
#endif
void synkit_assert(const char *, const char *, int) __attribute__((noreturn));
#define assert(e) ((e) ? (void)0 : synkit_assert(#e, __FILE__, __LINE__))
#endif
