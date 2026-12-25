/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif
typedef long long jmp_buf[34];                                   /* 272 bytes */
typedef jmp_buf sigjmp_buf;
int _setjmp(jmp_buf) __attribute__((returns_twice));
void __sigjmp_prolog(sigjmp_buf, int);                           /* notes the signal mask, or that it is not to be restored */
void longjmp(jmp_buf, int) __attribute__((noreturn));
void _longjmp(jmp_buf, int) __attribute__((noreturn));
void siglongjmp(sigjmp_buf, int) __attribute__((noreturn));
#define sigsetjmp(env, savemask) (__sigjmp_prolog((env), (savemask)), _setjmp(env))
#define setjmp(env) sigsetjmp(env, 1)
#ifdef __cplusplus
}
#endif
