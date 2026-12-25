/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
#define SIGHUP 1
#define SIGINT 2
#define SIGQUIT 3
#define SIGILL 4
#define SIGTRAP 5
#define SIGABRT 6
#define SIGIOT 6
#define SIGEMT 7
#define SIGFPE 8
#define SIGKILL 9
#define SIGBUS 10
#define SIGSEGV 11
#define SIGSYS 12
#define SIGPIPE 13
#define SIGALRM 14
#define SIGTERM 15
#define SIGUSR1 16
#define SIGUSR2 17
#define SIGCHLD 18
#define SIGPWR 19
#define SIGWINCH 20
#define SIGURG 21
#define SIGPOLL 22
#define SIGIO 22
#define SIGSTOP 23
#define SIGTSTP 24
#define SIGCONT 25
#define SIGTTIN 26
#define SIGTTOU 27
#define SIGVTALRM 28
#define SIGPROF 29
#define SIGXCPU 30
#define SIGXFSZ 31
#define SIGRTMIN 41
#define SIGRTMAX 56
#define NSIG 57
typedef int sig_atomic_t;
typedef struct { long bits[2]; } sigset_t;
union sigval { int sival_int; void *sival_ptr; };
typedef struct {
    int si_signo, si_code, si_errno;
    union {
        int _synkit_size[7];
        struct { pid_t pid; union { struct { uid_t uid; union sigval value; } kill; struct { clock_t utime; int status; clock_t stime; } child; } u; } proc;
        struct { int fault, trap; void *addr; } fault;
    } _synkit;
} siginfo_t;
#define si_pid _synkit.proc.pid
#define si_uid _synkit.proc.u.kill.uid
#define si_value _synkit.proc.u.kill.value
#define si_status _synkit.proc.u.child.status
#define si_addr _synkit.fault.addr
#define SI_USER 0
#define SI_QUEUE (-2)
#define SI_TIMER (-3)
#define CLD_EXITED 1
#define CLD_KILLED 2
struct sigaction { union { void (*handler)(int); void (*action)(int, siginfo_t *, void *); } _synkit; int sa_flags; sigset_t sa_mask; };
#define sa_handler _synkit.handler
#define sa_sigaction _synkit.action
#define SA_NOCLDSTOP 1
#define SA_SIGINFO 2
#define SA_RESETHAND 4
#define SA_NODEFER 0x10
#define SA_NOCLDWAIT 0x20
/* there is no SA_RESTART: calls that wait end with EINTR */
struct sigevent {
    int sigev_notify;
    union { int signo; void (*function)(union sigval); } _synkit1;
    union sigval sigev_value;
    union { short code; void *attributes; } _synkit2;
};
#define sigev_signo _synkit1.signo
#define sigev_notify_function _synkit1.function
#define sigev_notify_attributes _synkit2.attributes
#define SIGEV_NONE 0
#define SIGEV_SIGNAL 1
#define SIGEV_THREAD 7
enum { SIG_BLOCK, SIG_UNBLOCK, SIG_SETMASK };
#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)
struct timespec;
int sigemptyset(sigset_t *);
int sigfillset(sigset_t *);
int sigaddset(sigset_t *, int);
int sigdelset(sigset_t *, int);
int sigismember(const sigset_t *, int);
int sigprocmask(int, const sigset_t *, sigset_t *);
int pthread_sigmask(int, const sigset_t *, sigset_t *);
int sigaction(int, const struct sigaction *, struct sigaction *);
int sigpending(sigset_t *);
int sigsuspend(const sigset_t *);
int sigwait(const sigset_t *, int *);
int sigwaitinfo(const sigset_t *, siginfo_t *);
int sigtimedwait(const sigset_t *, siginfo_t *, const struct timespec *);
int sigqueue(pid_t, int, const union sigval);
int kill(pid_t, int);
int killpg(pid_t, int);
int pthread_kill(int, int);
int raise(int);
void (*signal(int, void (*)(int)))(int);
#ifdef __cplusplus
}
#endif
