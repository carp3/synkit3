/* SPDX-License-Identifier: MIT - program entry. The loader passes: r0 = function to call at exit; stack = argc, argv, 0,
   environment, 0, auxiliary vector. */
#include <stdio.h>
void _init_libc(int, char **, char **, void *, void (*)(void));
void exit(int) __attribute__((noreturn));
int atexit(void (*)(void));
int main(int, char **, char **);
typedef void (*fn)(void);
extern fn __init_array_start[] __attribute__((weak, visibility("hidden"))), __init_array_end[] __attribute__((weak, visibility("hidden")));
extern fn __fini_array_start[] __attribute__((weak, visibility("hidden"))), __fini_array_end[] __attribute__((weak, visibility("hidden")));

static void at_end(void) { for (fn *f = __fini_array_end; f != __fini_array_start;) (*--f)(); }

__attribute__((used, noreturn, visibility("hidden"))) void synkit_start(long *sp, void (*at_exit)(void)) {
    int argc = (int)sp[0];
    char **argv = (char **)(sp + 1), **env = argv + argc + 1, **aux = env;
    while (*aux++) {}
    _init_libc(argc, argv, env, aux, at_exit);
    atexit(at_end);
    setvbuf(stdout, 0, _IOLBF, 0);              /* messages appear line by line, also in a log file */
    for (fn *f = __init_array_start; f != __init_array_end; f++) (*f)();
    exit(main(argc, argv, env));
}
__attribute__((naked, noreturn)) void _start(void) {
    __asm__("mov r1, r0\n mov r0, sp\n bic sp, sp, #7\n bl synkit_start\n");
}
