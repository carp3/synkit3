/* SPDX-License-Identifier: MIT - synkit3: our own text. Names from the public POSIX and C standards; numbers and layouts
   are what the unit uses (checked by comparison and by tests/libc on the unit). No text comes from QNX headers. */
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>
#define STDIN_FILENO 0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#ifndef SEEK_SET
#define SEEK_SET 0
#define SEEK_CUR 1
#define SEEK_END 2
#endif
int close(int);
ssize_t read(int, void *, size_t);
ssize_t write(int, const void *, size_t);
off_t lseek(int, off_t, int);
off64_t lseek64(int, off64_t, int);
int unlink(const char *);
int rmdir(const char *);
int access(const char *, int);
int chdir(const char *);
char *getcwd(char *, size_t);
int dup(int);
int dup2(int, int);
int pipe(int *);
pid_t getpid(void);
pid_t getppid(void);
pid_t getpgrp(void);
int setpgid(pid_t, pid_t);
pid_t setsid(void);
uid_t getuid(void);
uid_t geteuid(void);
gid_t getgid(void);
gid_t getegid(void);
int setuid(uid_t);
int setgid(gid_t);
pid_t fork(void);
pid_t vfork(void) __attribute__((returns_twice));
int execl(const char *, const char *, ...);
int execle(const char *, const char *, ...);
int execlp(const char *, const char *, ...);
int execv(const char *, char *const *);
int execve(const char *, char *const *, char *const *);
int execvp(const char *, char *const *);
void _exit(int) __attribute__((noreturn));
extern char **environ;
unsigned alarm(unsigned);
int pause(void);
int nice(int);
int ftruncate(int, off_t);
int ftruncate64(int, off64_t);
int truncate(const char *, off_t);
int link(const char *, const char *);
int symlink(const char *, const char *);
ssize_t readlink(const char *, char *, size_t);
int fsync(int);
int fdatasync(int);
void sync(void);
int isatty(int);
char *ttyname(int);
int gethostname(char *, size_t);
int chown(const char *, uid_t, gid_t);
int fchown(int, uid_t, gid_t);
int lchown(const char *, uid_t, gid_t);
ssize_t pread(int, void *, size_t, off_t);
ssize_t pwrite(int, const void *, size_t, off_t);
ssize_t pread64(int, void *, size_t, off64_t);
ssize_t pwrite64(int, const void *, size_t, off64_t);
int lockf(int, int, off_t);
int fchdir(int);
int chroot(const char *);
int getpagesize(void);
pid_t tcgetpgrp(int);
int tcsetpgrp(int, pid_t);
void swab(const void *, void *, ssize_t);
int getopt(int, char *const *, const char *);
extern char *optarg;
extern int optind, opterr, optopt;
long sysconf(int);
long pathconf(const char *, int);
long fpathconf(int, int);
#define _SC_ARG_MAX 1
#define _SC_CLK_TCK 3
#define _SC_OPEN_MAX 5
#define _SC_PAGESIZE 11
#define _SC_PAGE_SIZE _SC_PAGESIZE
#define _SC_GETPW_R_SIZE_MAX 41
#define _SC_THREADS 48
#define _SC_LINE_MAX 81
#define _SC_NPROCESSORS_CONF 90
#define _SC_NPROCESSORS_ONLN 91
#define _SC_PHYS_PAGES 93
#define _SC_HOST_NAME_MAX 154
#define _PC_LINK_MAX 1
#define _PC_NAME_MAX 4
#define _PC_PATH_MAX 5
#define _PC_PIPE_BUF 6
#define F_ULOCK 0
#define F_LOCK 1
#define F_TLOCK 2
#define F_TEST 3
#define _POSIX_VERSION 200112L
unsigned sleep(unsigned);
int usleep(useconds_t);
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4
#ifdef __cplusplus
}
#endif
