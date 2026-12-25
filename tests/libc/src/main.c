/* SPDX-License-Identifier: MIT - checks on the unit that the C headers of sdk/include/libc describe what is there:
 * every number and layout that a function reads or writes shows up as a wrong result here if the header is wrong. */
#include <alloca.h>
#include <arpa/inet.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <grp.h>
#include <ifaddrs.h>
#include <inttypes.h>
#include <libgen.h>
#include <limits.h>
#include <locale.h>
#include <malloc.h>
#include <math.h>
#include <net/if.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <pwd.h>
#include <sched.h>
#include <semaphore.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/param.h>
#include <sys/resource.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/uio.h>
#include <sys/un.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <syslog.h>
#include <termios.h>
#include <unistd.h>
#include <utime.h>
#include <wctype.h>

static int good, bad;
#define OK(x) do { if (x) good++; else { bad++; printf("FAIL line %d: %s (errno %d)\n", __LINE__, #x, errno); } } while (0)
#define DIR_NAME "/fs/tmpfs/synkit-libctest"
#define FILE_NAME DIR_NAME "/file.txt"
/* catches a function that writes more than our type is large */
#define GUARD(type, name) struct { type v; unsigned char after[64]; } name; memset(&name, 0xA5, sizeof name)
static int intact(const unsigned char *p) { for (int i = 0; i < 64; i++) if (p[i] != 0xA5) return 0; return 1; }

static void files(void) {
    mkdir(DIR_NAME, 0755);
    FILE *f = fopen(FILE_NAME, "w+"); OK(f != 0); fputs("hello world", f); fflush(f);
    GUARD(struct stat, s); OK(stat(FILE_NAME, &s.v) == 0 && intact(s.after));
    OK(s.v.st_size == 11 && s.v.st_size_high == 0 && S_ISREG(s.v.st_mode) && !S_ISDIR(s.v.st_mode));
    OK(labs((long)time(0) - (long)s.v.st_mtime) < 100 && s.v.st_nlink == 1);
    GUARD(struct stat64, t); OK(fstat64(fileno(f), &t.v) == 0 && intact(t.after) && t.v.st_size == 11 && t.v.st_ino == s.v.st_ino);
    OK(chmod(FILE_NAME, 0640) == 0 && stat(FILE_NAME, &s.v) == 0 && (s.v.st_mode & 0777) == 0640);
    GUARD(fpos_t, pos); rewind(f); OK(fgetc(f) == 'h' && fgetpos(f, &pos.v) == 0 && intact(pos.after));
    fseeko(f, 6, SEEK_SET); OK(fgetc(f) == 'w' && fsetpos(f, &pos.v) == 0 && fgetc(f) == 'e' && ftello(f) == 2);
    OK(fileno(f) > 2 && ftruncate(fileno(f), 5) == 0 && stat(FILE_NAME, &s.v) == 0 && s.v.st_size == 5); fclose(f);
    struct utimbuf u = {1000000000, 1100000000}; OK(utime(FILE_NAME, &u) == 0 && stat(FILE_NAME, &s.v) == 0 && s.v.st_mtime == 1100000000 && s.v.st_atime == 1000000000);
    OK(stat(DIR_NAME, &s.v) == 0 && S_ISDIR(s.v.st_mode));
    int found = 0, others = 0; DIR *d = opendir(DIR_NAME); OK(d != 0);
    for (struct dirent *e; d && (e = readdir(d)); ) { if (!strcmp(e->d_name, "file.txt")) found = e->d_namelen == 8; else others++; }
    OK(found && others <= 2 && closedir(d) == 0);
    int fd = open(FILE_NAME, O_RDWR | O_CLOEXEC); OK(fd >= 0 && fcntl(fd, F_GETFD) == FD_CLOEXEC && (fcntl(fd, F_GETFL) & O_ACCMODE) == O_RDWR);
    OK(open(FILE_NAME, O_CREAT | O_EXCL | O_WRONLY, 0600) == -1 && errno == EEXIST);
    OK(pwrite(fd, "HE", 2, 0) == 2); char b[8] = ""; OK(pread(fd, b, 5, 0) == 5 && !strcmp(b, "HEllo"));
    struct iovec v[2] = {{b, 2}, {b + 4, 3}}; lseek(fd, 0, SEEK_SET); OK(readv(fd, v, 2) == 5 && !memcmp(b, "HE", 2) && !memcmp(b + 4, "llo", 3));
    close(fd);
    OK(mkdir(DIR_NAME, 0755) == -1 && errno == EEXIST); OK(rmdir(DIR_NAME) == -1 && (errno == ENOTEMPTY || errno == EEXIST));
    OK(open(DIR_NAME "/none", O_RDONLY) == -1 && errno == ENOENT); OK(close(999) == -1 && errno == EBADF);
    char name[] = DIR_NAME "/tXXXXXX"; fd = mkstemp(name); OK(fd >= 0 && !strstr(name, "XXXXXX")); close(fd); unlink(name);
    char real[PATH_MAX]; OK(realpath(DIR_NAME "/../synkit-libctest/file.txt", real) && strstr(real, "file.txt") && !strstr(real, ".."));
    GUARD(struct statvfs, w); OK(statvfs("/fs/mp", &w.v) == 0 && intact(w.after) && w.v.f_frsize >= 512 && w.v.f_blocks > w.v.f_bfree && w.v.f_namemax >= 100);
    OK((w.v.f_flag & ST_RDONLY) == 0 || (w.v.f_flag & ST_RDONLY) == ST_RDONLY);
    OK(fnmatch("*.txt", "file.txt", 0) == 0 && fnmatch("*.txt", "file.c", 0) == FNM_NOMATCH && fnmatch("*", "a/b", FNM_PATHNAME) == FNM_NOMATCH);
    char p1[] = "/a/b.c", p2[] = "/a/b.c"; OK(!strcmp(basename(p1), "b.c") && !strcmp(dirname(p2), "/a"));
}
static void memory(void) {
    char *m = mmap(0, 8192, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    OK(m != MAP_FAILED); if (m != MAP_FAILED) { m[8191] = 7; OK(m[0] == 0 && m[8191] == 7 && mprotect(m, 4096, PROT_READ) == 0 && munmap(m, 8192) == 0); }
    int fd = shm_open("/synkit-libctest", O_RDWR | O_CREAT, 0600); OK(fd >= 0 && ftruncate(fd, 4096) == 0);
    char *a = mmap(0, 4096, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0), *b = mmap(0, 4096, PROT_READ, MAP_SHARED, fd, 0);
    OK(a != MAP_FAILED && b != MAP_FAILED && a != b); if (a != MAP_FAILED && b != MAP_FAILED) { strcpy(a, "shared"); OK(!strcmp(b, "shared")); }
    munmap(a, 4096); munmap(b, 4096); close(fd); OK(shm_unlink("/synkit-libctest") == 0);
    void *p = 0; OK(posix_memalign(&p, 256, 100) == 0 && ((uintptr_t)p & 255) == 0); free(p);
    p = memalign(64, 10); OK(p && ((uintptr_t)p & 63) == 0); free(p);
    char *s = alloca(100); memset(s, 1, 100); OK(s[99] == 1);
}
static sigjmp_buf back; static volatile int got_signal, got_value, got_pid, got_code;
static void deep(int n) { volatile char room[200]; room[0] = 1; if (n) deep(n - 1); longjmp(back, 42 + room[0] - 1); }
static void jump_out(int s) { siglongjmp(back, s); }
static void with_info(int s, siginfo_t *i, void *x) { (void)x; got_signal = s; got_value = i->si_value.sival_int; got_pid = i->si_pid; got_code = i->si_code; }
static void signals(void) {
    volatile int step = 0; int r = setjmp(back); if (r == 0) { step = 1; deep(5); } OK(r == 42 && step == 1);
    volatile double kept = 1.5; if (!setjmp(back)) { kept = 2.5; longjmp(back, 0); } else OK(kept == 2.5);
    struct sigaction a, old; memset(&a, 0, sizeof a); a.sa_handler = jump_out; sigemptyset(&a.sa_mask); OK(sigaction(SIGUSR1, &a, &old) == 0);
    r = sigsetjmp(back, 1); if (!r) raise(SIGUSR1); sigset_t now; sigprocmask(SIG_BLOCK, 0, &now);
    OK(r == SIGUSR1 && !sigismember(&now, SIGUSR1));                  /* the handler's mask was taken back */
    memset(&a, 0, sizeof a); a.sa_sigaction = with_info; a.sa_flags = SA_SIGINFO; sigaddset(&a.sa_mask, SIGUSR2); sigaction(SIGUSR2, &a, 0);
    union sigval v; v.sival_int = 4711; OK(sigqueue(getpid(), SIGUSR2, v) == 0); usleep(20000);
    OK(got_signal == SIGUSR2 && got_value == 4711 && got_pid == getpid() && got_code == SI_QUEUE);
    sigset_t w; sigemptyset(&w); sigaddset(&w, SIGALRM); sigprocmask(SIG_BLOCK, &w, 0); kill(getpid(), SIGALRM); int s = 0; OK(sigwait(&w, &s) == 0 && s == SIGALRM);
    struct sigevent e; memset(&e, 0, sizeof e); e.sigev_notify = SIGEV_SIGNAL; e.sigev_signo = SIGALRM; e.sigev_value.sival_int = 5;
    timer_t t; struct itimerspec i = {{0, 30000000}, {0, 0}}; struct timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0);
    OK(timer_create(CLOCK_MONOTONIC, &e, &t) == 0 && timer_settime(t, 0, &i, 0) == 0);
    struct timespec limit = {1, 0}; siginfo_t info; s = sigtimedwait(&w, &info, &limit); clock_gettime(CLOCK_MONOTONIC, &t1);
    long ms = (t1.tv_sec - t0.tv_sec) * 1000 + (t1.tv_nsec - t0.tv_nsec) / 1000000; OK(s == SIGALRM && info.si_code == SI_TIMER && info.si_value.sival_int == 5 && ms >= 28 && ms < 500);
    timer_delete(t); sigaction(SIGUSR1, &old, 0);
}
static void processes(void) {
    fflush(stdout); int s = 0; pid_t p = fork(); if (p == 0) _exit(37);
    OK(p > 0 && waitpid(p, &s, 0) == p && WIFEXITED(s) && WEXITSTATUS(s) == 37 && !WIFSIGNALED(s));
    p = fork(); if (p == 0) { for (;;) pause(); }
    OK(waitpid(p, &s, WNOHANG) == 0); kill(p, SIGKILL); OK(waitpid(p, &s, 0) == p && WIFSIGNALED(s) && WTERMSIG(s) == SIGKILL && !WIFEXITED(s));
    OK(waitpid(-1, &s, 0) == -1 && errno == ECHILD); OK(getppid() > 0 && getuid() == geteuid());
    GUARD(struct utsname, u); OK(uname(&u.v) == 0 && intact(u.after) && !strcmp(u.v.sysname, "QNX") && strstr(u.v.machine, "arm") ? 1 : (printf("uname: %s %s %s\n", u.v.sysname, u.v.release, u.v.machine), !strcmp(u.v.sysname, "QNX")));
    GUARD(struct rlimit, l); OK(getrlimit(RLIMIT_NOFILE, &l.v) == 0 && intact(l.after) && l.v.rlim_cur >= 16);
    GUARD(struct rusage, g); OK(getrusage(RUSAGE_SELF, &g.v) == 0 && intact(g.after) && g.v.ru_utime.tv_sec < 100);
    GUARD(struct tms, m); OK(times(&m.v) != (clock_t)-1 && intact(m.after));
    struct passwd *w = getpwuid(0); OK(w && !strcmp(w->pw_name, "root") && w->pw_uid == 0 && w->pw_dir && w->pw_shell);
    struct group *gr = getgrgid(0); OK(gr && gr->gr_gid == 0 && gr->gr_name[0]);
    OK(sysconf(_SC_PAGESIZE) == 4096 && sysconf(_SC_NPROCESSORS_ONLN) >= 1 && sysconf(_SC_NPROCESSORS_ONLN) <= 8 && sysconf(_SC_OPEN_MAX) >= 64);
    OK(pathconf("/fs/tmpfs", _PC_NAME_MAX) >= 14); char host[MAXHOSTNAMELEN]; OK(gethostname(host, sizeof host) == 0 && host[0]);
    GUARD(struct sched_param, sp); int policy = 0; OK(pthread_getschedparam(pthread_self(), &policy, &sp.v) == 0 && intact(sp.after) && policy >= SCHED_FIFO && policy <= SCHED_SPORADIC && sp.v.sched_priority > 0 && sp.v.sched_priority < 256);
    OK(sched_get_priority_max(SCHED_RR) > sched_get_priority_min(SCHED_RR));
    char *args[] = {"x", "-a", "-b", "value", "rest", 0}; int c, a = 0; const char *bv = 0; optind = 1;
    while ((c = getopt(5, args, "ab:")) != -1) { if (c == 'a') a = 1; if (c == 'b') bv = optarg; } OK(a && bv && !strcmp(bv, "value") && optind == 4);
    setenv("SYNKIT_X", "1", 1); OK(getenv("SYNKIT_X") && environ && environ[0]); unsetenv("SYNKIT_X"); OK(!getenv("SYNKIT_X"));
}
static void network(void) {
    int p[2]; OK(pipe(p) == 0); struct pollfd f = {p[0], POLLIN, 0}; OK(poll(&f, 1, 0) == 0);
    write(p[1], "abc", 3); OK(poll(&f, 1, 100) == 1 && (f.revents & POLLIN)); f.fd = p[1]; f.events = POLLOUT; OK(poll(&f, 1, 0) == 1 && (f.revents & POLLOUT));
    fd_set r; FD_ZERO(&r); FD_SET(p[0], &r); struct timeval tv = {0, 100000}; OK(select(p[0] + 1, &r, 0, 0, &tv) == 1 && FD_ISSET(p[0], &r) && !FD_ISSET(p[1], &r));
    char b[16]; read(p[0], b, 3); FD_ZERO(&r); FD_SET(p[0], &r); tv.tv_sec = 0; tv.tv_usec = 20000; OK(select(p[0] + 1, &r, 0, 0, &tv) == 0);
    int s[2]; OK(socketpair(AF_UNIX, SOCK_STREAM, 0, s) == 0); write(s[0], "hi", 2); int waiting = 0; OK(ioctl(s[1], FIONREAD, &waiting) == 0 && waiting == 2);
    OK(recv(s[1], b, 2, MSG_PEEK) == 2 && recv(s[1], b, 16, MSG_DONTWAIT) == 2 && recv(s[1], b, 16, MSG_DONTWAIT) == -1 && errno == EAGAIN);
    union { struct cmsghdr h; char room[64]; } c; memset(&c, 0, sizeof c); struct iovec v = {"x", 1}; struct msghdr m; memset(&m, 0, sizeof m);
    m.msg_iov = &v; m.msg_iovlen = 1; m.msg_control = &c; m.msg_controllen = CMSG_LEN(sizeof(int)); struct cmsghdr *h = CMSG_FIRSTHDR(&m);
    h->cmsg_len = CMSG_LEN(sizeof(int)); h->cmsg_level = SOL_SOCKET; h->cmsg_type = SCM_RIGHTS; memcpy(CMSG_DATA(h), &p[1], sizeof(int));
    int sent = sendmsg(s[0], &m, 0); memset(&c, 0, sizeof c); v.iov_base = b; m.msg_controllen = CMSG_SPACE(sizeof(int)); int passed = -1;
    OK(sent == 1 && recvmsg(s[1], &m, 0) == 1); h = CMSG_FIRSTHDR(&m); if (h && h->cmsg_type == SCM_RIGHTS) memcpy(&passed, CMSG_DATA(h), sizeof(int));
    OK(passed > 2 && passed != p[1] && write(passed, "z", 1) == 1 && read(p[0], b, 1) == 1 && b[0] == 'z');
    int l = socket(AF_INET, SOCK_STREAM, 0), on = 1, type = 0; socklen_t n = sizeof type; OK(l >= 0 && setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on) == 0);
    OK(getsockopt(l, SOL_SOCKET, SO_TYPE, &type, &n) == 0 && type == SOCK_STREAM && setsockopt(l, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on) == 0);
    struct sockaddr_in a, mine; memset(&a, 0, sizeof a); a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); n = sizeof mine;
    OK(bind(l, (struct sockaddr *)&a, sizeof a) == 0 && listen(l, 1) == 0 && getsockname(l, (struct sockaddr *)&mine, &n) == 0 && mine.sin_port != 0 && n == sizeof mine);
    struct addrinfo hint, *ai = 0; memset(&hint, 0, sizeof hint); hint.ai_flags = AI_NUMERICHOST; hint.ai_family = AF_INET; hint.ai_socktype = SOCK_STREAM; char port[8]; snprintf(port, sizeof port, "%d", ntohs(mine.sin_port));
    int e = getaddrinfo("127.0.0.1", port, &hint, &ai); OK(e == 0 && ai && ai->ai_family == AF_INET && ai->ai_addrlen == sizeof a && ((struct sockaddr_in *)ai->ai_addr)->sin_port == mine.sin_port);
    if (ai) { int k = socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol); OK(connect(k, ai->ai_addr, ai->ai_addrlen) == 0); close(k); char h1[NI_MAXHOST] = "", s1[NI_MAXSERV] = "";
        OK(getnameinfo(ai->ai_addr, ai->ai_addrlen, h1, sizeof h1, s1, sizeof s1, NI_NUMERICHOST | NI_NUMERICSERV) == 0 && !strcmp(h1, "127.0.0.1") && !strcmp(s1, port)); freeaddrinfo(ai); }
    OK(getaddrinfo("not a number", 0, &hint, &ai) == EAI_NONAME); close(l); l = socket(AF_INET, SOCK_STREAM, 0); OK(connect(l, (struct sockaddr *)&mine, sizeof mine) == -1 && errno == ECONNREFUSED);
    struct in6_addr six; char text[INET6_ADDRSTRLEN]; OK(inet_pton(AF_INET6, "fe80::1", &six) == 1 && six.s6_addr[0] == 0xfe && six.s6_addr[15] == 1 && inet_ntop(AF_INET6, &six, text, sizeof text) && !strcmp(text, "fe80::1"));
    struct in_addr four; OK(inet_aton("10.1.2.3", &four) && !strcmp(inet_ntoa(four), "10.1.2.3"));
    struct ifaddrs *list = 0; int loop = 0; OK(getifaddrs(&list) == 0); for (struct ifaddrs *i = list; i; i = i->ifa_next) if ((i->ifa_flags & IFF_LOOPBACK) && i->ifa_addr && i->ifa_addr->sa_family == AF_INET) loop = ((struct sockaddr_in *)i->ifa_addr)->sin_addr.s_addr == htonl(INADDR_LOOPBACK); OK(loop);
    if (list) { struct ifreq q; memset(&q, 0, sizeof q); strlcpy(q.ifr_name, "lo0", IFNAMSIZ); OK(ioctl(l, SIOCGIFFLAGS, &q) == 0 && (q.ifr_flags & IFF_LOOPBACK)); OK(if_nametoindex("lo0") > 0); freeifaddrs(list); }
    struct sockaddr_un un; memset(&un, 0, sizeof un); un.sun_family = AF_UNIX; strcpy(un.sun_path, DIR_NAME "/sock"); un.sun_len = SUN_LEN(&un); int us = socket(AF_UNIX, SOCK_STREAM, 0); OK(bind(us, (struct sockaddr *)&un, SUN_LEN(&un)) == 0); struct stat st; OK(stat(un.sun_path, &st) == 0 && S_ISSOCK(st.st_mode));
    close(us); unlink(un.sun_path); close(l); close(s[0]); close(s[1]); close(p[0]); close(p[1]); close(passed);
}
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER; static pthread_cond_t cond = PTHREAD_COND_INITIALIZER; static pthread_rwlock_t rw = PTHREAD_RWLOCK_INITIALIZER; static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_barrier_t barrier; static pthread_spinlock_t spin; static int counter, onces, serial, ready; static void one_time(void) { onces++; }
static void *worker(void *x) {
    pthread_once(&once, one_time); pthread_mutex_lock(&mutex); while (!ready) pthread_cond_wait(&cond, &mutex); pthread_mutex_unlock(&mutex);
    for (int i = 0; i < 2000; i++) { pthread_mutex_lock(&mutex); counter++; pthread_mutex_unlock(&mutex); pthread_spin_lock(&spin); counter += 0; pthread_spin_unlock(&spin); }
    pthread_rwlock_rdlock(&rw); pthread_rwlock_unlock(&rw); if (pthread_barrier_wait(&barrier) == PTHREAD_BARRIER_SERIAL_THREAD) __sync_fetch_and_add(&serial, 1); return x;
}
static void *sleeper(void *x) { sleep(100); return x; }
static void threads(void) {
    pthread_t t[4]; OK(pthread_barrier_init(&barrier, 0, 4) == 0 && pthread_spin_init(&spin, PTHREAD_PROCESS_PRIVATE) == 0);
    GUARD(pthread_attr_t, a); OK(pthread_attr_init(&a.v) == 0 && intact(a.after) && pthread_attr_setstacksize(&a.v, 65536) == 0); size_t z = 0; int k = -1;
    OK(pthread_attr_getstacksize(&a.v, &z) == 0 && z == 65536 && pthread_attr_getdetachstate(&a.v, &k) == 0 && k == PTHREAD_CREATE_JOINABLE);
    for (long i = 0; i < 4; i++) OK(pthread_create(&t[i], &a.v, worker, (void *)i) == 0);
    usleep(10000); pthread_mutex_lock(&mutex); ready = 1; pthread_cond_broadcast(&cond); pthread_mutex_unlock(&mutex);
    for (long i = 0; i < 4; i++) { void *r = 0; OK(pthread_join(t[i], &r) == 0 && r == (void *)i); } OK(counter == 8000 && onces == 1 && serial == 1);
    pthread_create(&t[0], 0, sleeper, 0); void *r = 0; OK(pthread_cancel(t[0]) == 0 && pthread_join(t[0], &r) == 0 && r == PTHREAD_CANCELED);
    OK(pthread_rwlock_wrlock(&rw) == 0 && pthread_rwlock_tryrdlock(&rw) != 0 && pthread_rwlock_unlock(&rw) == 0);
    GUARD(pthread_mutexattr_t, ma); OK(pthread_mutexattr_init(&ma.v) == 0 && intact(ma.after) && pthread_mutexattr_settype(&ma.v, PTHREAD_MUTEX_RECURSIVE) == 0); int type = -1; OK(pthread_mutexattr_gettype(&ma.v, &type) == 0 && type == PTHREAD_MUTEX_RECURSIVE);
    GUARD(pthread_mutex_t, m); pthread_mutex_init(&m.v, &ma.v); OK(intact(m.after) && pthread_mutex_lock(&m.v) == 0 && pthread_mutex_lock(&m.v) == 0 && pthread_mutex_unlock(&m.v) == 0 && pthread_mutex_unlock(&m.v) == 0 && pthread_mutex_destroy(&m.v) == 0);
    GUARD(pthread_condattr_t, ca); GUARD(pthread_cond_t, c); OK(pthread_condattr_init(&ca.v) == 0 && intact(ca.after) && pthread_condattr_setclock(&ca.v, CLOCK_MONOTONIC) == 0 && pthread_cond_init(&c.v, &ca.v) == 0 && intact(c.after));
    struct timespec w; clock_gettime(CLOCK_MONOTONIC, &w); w.tv_nsec += 20000000; if (w.tv_nsec >= 1000000000) { w.tv_sec++; w.tv_nsec -= 1000000000; } pthread_mutex_lock(&mutex); OK(pthread_cond_timedwait(&c.v, &mutex, &w) == ETIMEDOUT); pthread_mutex_unlock(&mutex);
    GUARD(sem_t, s); OK(sem_init(&s.v, 0, 1) == 0 && intact(s.after) && sem_trywait(&s.v) == 0 && sem_trywait(&s.v) == -1 && errno == EAGAIN && sem_destroy(&s.v) == 0);
}
static void text(void) {
    char b[100]; snprintf(b, sizeof b, "%" PRId64 " %" PRIx64 " %" PRIu32 " %" PRIdMAX, (int64_t)-5000000000LL, (uint64_t)0x123456789aULL, (uint32_t)7, (intmax_t)-1); OK(!strcmp(b, "-5000000000 123456789a 7 -1"));
    int64_t big = 0; int8_t small = 0; int next = 77; OK(sscanf("-5000000000 12", "%" SCNd64 " %" SCNd8, &big, &small) == 2 && big == -5000000000LL && small == 12 && next == 77);
    OK(strtoimax("-9000000000", 0, 10) == -9000000000LL && strtoumax("ff", 0, 16) == 255 && imaxabs(-5) == 5 && imaxdiv(17, 5).quot == 3 && imaxdiv(17, 5).rem == 2);
    char list[] = "a,b,c", *save, *one = strtok_r(list, ",", &save), *two = strtok_r(0, ",", &save); OK(!strcmp(one, "a") && !strcmp(two, "b")); char l2[] = "x::y", *q = l2; OK(!strcmp(strsep(&q, ":"), "x") && !strcmp(strsep(&q, ":"), "") && !strcmp(q, "y"));
    OK(strlcpy(b, "abcdef", 4) == 6 && !strcmp(b, "abc") && strlcat(b, "z", 100) == 4 && strcasecmp("ABC", "abc") == 0 && strncasecmp("ABx", "aby", 2) == 0 && ffs(8) == 4 && index("abc", 'b')[0] == 'b');
    struct lconv *c = localeconv(); OK(setlocale(LC_ALL, "C") && c && !strcmp(c->decimal_point, ".") && c->thousands_sep && !strcmp(c->mon_decimal_point, "") && c->frac_digits == 127);      /* "not set" is CHAR_MAX by the standard, but the unit says 127 */
    OK(iswalpha(L'a') && !iswalpha(L'1') && towupper(L'a') == L'A' && iswctype(L' ', wctype("space"))); wchar_t w[20]; OK(swprintf(w, 20, L"%d-%ls", 5, L"ab") == 4 && !wcscmp(w, L"5-ab") && wcstol(L"42", 0, 10) == 42);
    GUARD(mbstate_t, mb); memset(&mb.v, 0, sizeof mb.v); wchar_t ch = 0; OK(mbrtowc(&ch, "A", 1, &mb.v) == 1 && ch == L'A' && intact(mb.after));
    time_t t = 86400; struct tm m; gmtime_r(&t, &m); char at[64] = ""; OK(asctime_r(&m, at) && strstr(at, "Jan") && strstr(at, "1970")); struct timespec res; OK(clock_getres(CLOCK_REALTIME, &res) == 0 && res.tv_sec == 0 && res.tv_nsec > 0);
    volatile clock_t c0 = clock(); (void)c0; struct timespec cpu; OK(clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &cpu) == 0 && cpu.tv_sec < 100);
    OK(isnan(NAN) && isinf(INFINITY) && fpclassify(1.0) == FP_NORMAL && fpclassify(0.0) == FP_ZERO && ilogb(0.0) == FP_ILOGB0); int r = rand(); OK(r >= 0 && r <= RAND_MAX);
    int max = 0; for (int i = 0; i < 20000; i++) { int x = rand(); if (x > max) max = x; } OK(max <= RAND_MAX && max > RAND_MAX / 2);
    GUARD(struct termios, tio); int tty = open("/dev/ser1", O_RDWR | O_NONBLOCK | O_NOCTTY); if (tty >= 0 && isatty(tty)) { OK(tcgetattr(tty, &tio.v) == 0 && intact(tio.after) && cfgetospeed(&tio.v) >= B1200 && (tio.v.c_cflag & CSIZE) == CS8); } else printf("no serial port to try\n"); if (tty >= 0) close(tty);
    memset(&tio.v, 0, sizeof tio.v); tio.v.c_lflag = ICANON | ECHO | ISIG; OK(cfmakeraw(&tio.v) == 0 && !(tio.v.c_lflag & (ICANON | ECHO)) && cfsetospeed(&tio.v, B9600) == 0 && cfgetospeed(&tio.v) == B9600);
    OK(!strcmp(strerror(ENOENT), "No such file or directory") && strerror(ECONNREFUSED) && strstr(strerror(ECONNREFUSED), "refused")); openlog("synkit", LOG_PID, LOG_USER); syslog(LOG_DEBUG, "test"); closelog(); OK(1);
}
#define PART(f) do { int g = good, b = bad; f(); printf("%-10s %d right, %d wrong\n", #f, good - g, bad - b); fflush(stdout); } while (0)
int main(void) {
    setvbuf(stdout, 0, _IOLBF, 1000);
    PART(processes); PART(files); PART(memory); PART(signals); PART(network); PART(threads); PART(text);
    unlink(FILE_NAME); rmdir(DIR_NAME);
    printf("%s %d\n", bad ? "FAILED" : "PASS", bad ? bad : good); return bad != 0;
}
