// SPDX-License-Identifier: MIT
// Runs on the unit and checks what synkit3's own runtime provides. Ends with "PASS n" or "FAIL ...".
#include <algorithm>
#include <chrono>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
#include <signal.h>
#include <semaphore.h>
#include <dlfcn.h>
#include <sys/time.h>
#include <synkit/audio.h>
#include <synkit/can.h>
#include <synkit/signals.h>
#include <synkit/usb.h>
#include <synkit/synkit.h>

static int passed, failed;
#define CHECK(e) do { if (e) passed++; else { failed++; printf("FAILED line %d: %s\n", __LINE__, #e); } } while (0)
template <class E, class F> static bool throws(F f) { try { f(); } catch (const E &e) { return e.what()[0] != 0; } catch (...) {} return false; }

static int order_seen;
struct Early { int v; Early() : v(41) { order_seen++; } } static early;
static volatile double big = 1234567890123.0, small_neg = -5.75, huge = 1e19;
static volatile long long ll = -1234567890123ll; static volatile unsigned long long ull = 0xfedcba9876543210ull;

static pthread_mutex_t lock; static pthread_cond_t cond; static int total, ready;
static void *worker(void *) { for (int i = 0; i < 20000; i++) { pthread_mutex_lock(&lock); total++; pthread_mutex_unlock(&lock); }
    pthread_mutex_lock(&lock); ready++; pthread_cond_signal(&cond); pthread_mutex_unlock(&lock); return (void *)7; }

static void cxx() {
    CHECK(early.v == 41 && order_seen == 1);
    std::string s = "short"; s += std::string(100, 'x'); s.insert(0, ">"); CHECK(s.size() == 106 && s.find("tx") == 5);
    CHECK("a" + std::string("b") + 'c' == "abc"); CHECK(std::to_string(-42) + std::to_string(18446744073709551615ull) == "-4218446744073709551615");
    CHECK(std::stoi("123") == 123 && std::stoi("-ff", nullptr, 16) == -255 && std::stod("2.5") == 2.5);
    CHECK(throws<std::invalid_argument>([] { (void)std::stoi("x"); })); CHECK(throws<std::out_of_range>([] { (void)std::stoi("99999999999"); }));
    CHECK(throws<std::out_of_range>([] { std::vector<int> v(3); (void)v.at(5); })); CHECK(throws<std::length_error>([] { std::string x; x.reserve(x.max_size() + 1); })); CHECK(throws<std::length_error>([] { std::vector<int> v; v.reserve(0x7fffffffu); }));
    CHECK(throws<std::logic_error>([] { throw std::domain_error("d"); })); CHECK(throws<std::exception>([] { throw std::runtime_error(std::string("r")); }));
    try { throw std::runtime_error("keep me"); } catch (std::runtime_error &e) { std::runtime_error copy = e; CHECK(std::string(copy.what()) == "keep me"); }
    CHECK(throws<std::bad_optional_access>([] { (void)std::optional<int>().value(); })); CHECK(throws<std::bad_function_call>([] { std::function<void()>()(); }));
    CHECK(throws<std::bad_alloc>([] { static void *volatile q = ::operator new(0xf0000000u); (void)q; })); CHECK(throws<std::bad_alloc>([] { volatile int n = -1; delete[] new int[n]; }));
    std::vector<int> v; for (int i = 0; i < 1000; i++) v.push_back(i * 7919 % 1000); std::sort(v.begin(), v.end()); CHECK(v[0] == 0 && v[999] == 999);
    std::map<std::string, int> m; std::unordered_map<std::string, int> h; for (int i = 0; i < 500; i++) { m[std::to_string(i)] = i; h[std::to_string(i)] = i; } CHECK(m.size() == 500 && m["77"] == 77 && h.size() == 500 && h["499"] == 499);
    auto p = std::make_shared<std::string>("shared"); std::weak_ptr<std::string> w = p; CHECK(w.lock()); CHECK(p.use_count() == 1); p.reset(); CHECK(!w.lock());
    std::variant<int, std::string> x = std::string("v"); CHECK(std::get<1>(x) == "v");
    int n = 0; std::function<int(int)> f = [&n](int a) { return n += a; }; f(3); CHECK(f(4) == 7);
    struct A { virtual ~A() {} }; struct B : A { int k = 5; }; std::unique_ptr<A> a(new B); CHECK(dynamic_cast<B *>(a.get())->k == 5); static int once = early.v + 1; CHECK(once == 42);
}
static void numbers() {
    CHECK((long long)big == 1234567890123ll); CHECK((long long)small_neg == -5); CHECK((unsigned long long)huge == 10000000000000000000ull);
    CHECK((double)ll == -1234567890123.0); CHECK((double)ull == 18364758544493064720.0); CHECK((float)ll == -1234567890123.0f); CHECK((long long)(float)-3.5f == -3);
    CHECK(ll / 1000 == -1234567890ll && ll % 1000 == -123 && ull / 10 == 1836475854449306472ull && ull % 10 == 0); CHECK((ull >> 13) == 0x7f6e5d4c3b2a1ull);
    CHECK(fabs(sin(1.0) - 0.8414709848078965) < 1e-12 && sqrtf(2.0f) > 1.41421f); char b[64]; snprintf(b, sizeof b, "%d %.3f %s %lld", 5, 2.5, "x", ll); CHECK(!strcmp(b, "5 2.500 x -1234567890123"));
}
static void system_calls() {
    pthread_mutex_init(&lock, 0); pthread_cond_init(&cond, 0); pthread_t t[4]; for (auto &i : t) CHECK(pthread_create(&i, 0, worker, 0) == 0);
    pthread_mutex_lock(&lock); while (ready < 4) pthread_cond_wait(&cond, &lock); pthread_mutex_unlock(&lock);
    void *r = 0; for (auto i : t) pthread_join(i, &r); CHECK(r == (void *)7 && total == 80000);
    char path[] = "/fs/tmpfs/synkit-selftest", b[16] = ""; int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644); CHECK(fd >= 0 && write(fd, "hello", 5) == 5); close(fd);
    fd = open(path, O_WRONLY | O_APPEND); CHECK(write(fd, "!", 1) == 1); close(fd); fd = open(path, O_RDONLY); CHECK(read(fd, b, 16) == 6 && !strcmp(b, "hello!") && lseek(fd, 1, SEEK_SET) == 1); close(fd);
    errno = 0; CHECK(open(path, O_CREAT | O_EXCL | O_WRONLY, 0644) == -1 && errno == EEXIST); CHECK(unlink(path) == 0); errno = 0; CHECK(open(path, O_RDONLY) == -1 && errno == ENOENT);
    int s = socket(AF_INET, SOCK_STREAM, 0), c = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a = {}; a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = htons(47123); a.sin_addr.s_addr = inet_addr("127.0.0.1");
    CHECK(bind(s, (sockaddr *)&a, sizeof a) == 0 && listen(s, 1) == 0 && connect(c, (sockaddr *)&a, sizeof a) == 0); int k = accept(s, 0, 0); CHECK(send(c, "net", 4, 0) == 4 && recv(k, b, 16, 0) == 4 && !strcmp(b, "net")); close(k); close(c); close(s);
    timespec t0, t1; clock_gettime(CLOCK_MONOTONIC, &t0); usleep(200000); clock_gettime(CLOCK_MONOTONIC, &t1); double d = (t1.tv_sec - t0.tv_sec) + (t1.tv_nsec - t0.tv_nsec) / 1e9; CHECK(d > 0.15 && d < 2);
    time_t zero = 86400; tm g; CHECK(gmtime_r(&zero, &g) && g.tm_year == 70 && g.tm_mday == 2 && g.tm_hour == 0 && g.tm_wday == 5);
}
static pthread_key_t key; static int t_dummy; static volatile int signals, key_ended;
static void ports() {               // the calls that ported programs like to use
    pthread_mutex_t m; pthread_mutexattr_t ma; CHECK(pthread_mutexattr_init(&ma) == 0 && pthread_mutexattr_settype(&ma, PTHREAD_MUTEX_RECURSIVE) == 0 && pthread_mutex_init(&m, &ma) == 0);
    CHECK(pthread_mutex_lock(&m) == 0 && pthread_mutex_trylock(&m) == 0 && pthread_mutex_unlock(&m) == 0); pthread_t t; void *r = 0;
    pthread_create(&t, 0, [](void *u) { return (void *)(long)pthread_mutex_trylock((pthread_mutex_t *)u); }, &m); pthread_join(t, &r); CHECK(r == (void *)EBUSY); pthread_mutex_unlock(&m);
    CHECK(pthread_key_create(&key, [](void *) { key_ended++; }) == 0 && pthread_setspecific(key, &key) == 0); pthread_attr_t pa; CHECK(pthread_attr_init(&pa) == 0 && pthread_attr_setstacksize(&pa, 65536) == 0 && pthread_attr_setdetachstate(&pa, PTHREAD_CREATE_JOINABLE) == 0);
    pthread_create(&t, &pa, [](void *) -> void * { void *before = pthread_getspecific(key); pthread_setspecific(key, &t_dummy); return before; }, 0); pthread_join(t, &r); CHECK(r == 0 && key_ended == 1 && pthread_getspecific(key) == &key);
    CHECK(pthread_create(&t, &pa, [](void *) -> void * { return 0; }, 0) == 0 && pthread_join(t, 0) == 0); pthread_attr_setdetachstate(&pa, PTHREAD_CREATE_DETACHED); CHECK(pthread_create(&t, &pa, [](void *) -> void * { usleep(200000); return 0; }, 0) == 0 && pthread_join(t, 0) != 0);
    sem_t s; CHECK(sem_init(&s, 0, 1) == 0 && sem_wait(&s) == 0); errno = 0; CHECK(sem_trywait(&s) == -1 && errno == EAGAIN && sem_post(&s) == 0 && sem_trywait(&s) == 0);
    timespec w; clock_gettime(CLOCK_REALTIME, &w); w.tv_sec++; errno = 0; CHECK(sem_timedwait(&s, &w) == -1 && errno == ETIMEDOUT); timeval v; CHECK(gettimeofday(&v, 0) == 0 && v.tv_sec >= w.tv_sec && v.tv_sec <= w.tv_sec + 1 && v.tv_usec < 1000000);
    for (int n : {SIGHUP, SIGQUIT, SIGALRM, SIGUSR1, SIGUSR2, SIGCHLD, SIGWINCH, SIGVTALRM, SIGPROF}) { signals = 0; signal(n, [](int got) { signals = got; }); raise(n); CHECK(signals == n); signal(n, SIG_DFL); }
    sigset_t set, old; CHECK(sigemptyset(&set) == 0 && sigaddset(&set, SIGUSR1) == 0 && sigismember(&set, SIGUSR1) == 1 && sigismember(&set, SIGUSR2) == 0); signal(SIGUSR1, [](int got) { signals = got; });
    signals = 0; CHECK(pthread_sigmask(SIG_BLOCK, &set, &old) == 0); raise(SIGUSR1); CHECK(signals == 0); CHECK(pthread_sigmask(SIG_SETMASK, &old, 0) == 0 && signals == SIGUSR1); signal(SIGUSR1, SIG_DFL);
    void *l = dlopen("libm.so.2", RTLD_NOW | RTLD_LOCAL); CHECK(l && dlsym(l, "sin"));
}
static volatile int speed_size, speed_count, speed_changes, outside_size;
static void can_calls() {
    unsigned char b[] = {1, 2, 3, 4, 0, 0, 0x80, 0x3f}; CHECK(synkit_can_u8(b, 8, 1) == 2 && synkit_can_u8(b, 8, 8) == 0 && synkit_can_u32(b, 8, 0) == 0x04030201u && synkit_can_u32(b, 8, 5) == 0 && synkit_can_u32(b, 3, 0) == 0 && synkit_can_float(b, 8, 4) == 1.0f && synkit_can_float(b, 8, 0xfffffffe) == 0);
    auto none = [](int, int, const void *, unsigned, void *) {}; CHECK(synkit_can_watch(0, 0x109, SYNKIT_CAN_ALWAYS, none, 0) == -1 && synkit_can_watch(2, 0x800, SYNKIT_CAN_ALWAYS, none, 0) == -1 && synkit_can_watch(2, 0x109, SYNKIT_CAN_ALWAYS, 0, 0) == -1);
    CHECK(synkit_can_watch(2, 0x109, SYNKIT_CAN_ALWAYS, [](int bus, int id, const void *, unsigned n, void *u) { if (bus == 2 && id == 0x109 && u == &speed_size) { speed_size = (int)n; speed_count++; } }, (void *)&speed_size) == 0);
    CHECK(synkit_can_watch(2, 0x109, SYNKIT_CAN_ON_CHANGE, [](int, int, const void *, unsigned, void *) { speed_changes++; }, 0) == 0);
    synkit_button e; CHECK(synkit_button_next(&e) == 0); CHECK(!strcmp(synkit_button_name(SYNKIT_BUTTON_SEEK_UP), "seek_up") && !strcmp(synkit_button_name(SYNKIT_WHEEL_PHONE), "wheel_phone") && !*synkit_button_name(12345));
    CHECK(synkit_speakers_request() == -1 && synkit_speakers() == 0 && synkit_audio_interrupted() == 0);
}
static void can_messages() {        // the car stands still: the same speed message again and again
    for (int i = 0; i < 60 && speed_count < 4; i++) usleep(100000);
    CHECK(speed_size == 20 && speed_count >= 4 && speed_changes == 1);
    CHECK(synkit_can_watch(2, 0x3B3, SYNKIT_CAN_ON_CHANGE, [](int, int, const void *, unsigned n, void *) { outside_size = (int)n; }, 0) == 0);     // while running
    for (int i = 0; i < 200 && !outside_size; i++) usleep(100000);       // sent rarely
    if (outside_size != 16) printf("outside_size %d\n", outside_size);
    CHECK(outside_size == 16); synkit_can_unwatch(2, 0x3B3);
    synkit_can_unwatch(2, 0x109); int n = speed_count; usleep(1500000); CHECK(speed_count <= n + 1);
    synkit_car c; synkit_car_get(&c); CHECK(c.speed >= 0 && c.speed < 1);         // the library's own subscription goes on
}
int main(int argc, char **argv) {
    CHECK(argc == 1 && strstr(argv[0], "selftest")); CHECK(getenv("SYNKIT_APP_DIR") && access((std::string(synkit_app_dir()) + "/selftest").c_str(), F_OK) == 0);
    synkit_car c; synkit_car_get(&c); CHECK(c.outside_temperature == SYNKIT_TEMPERATURE_UNKNOWN && c.parking[0] == SYNKIT_UNKNOWN && c.parking[SYNKIT_PARK_SENSORS - 1] == SYNKIT_UNKNOWN); CHECK(c.connected == 0 && c.reverse == SYNKIT_UNKNOWN && c.hour == SYNKIT_UNKNOWN);
    cxx(); numbers(); system_calls(); ports(); can_calls();
    CHECK(synkit_watch("CANShadow/Availability", [](const char *, const void *, unsigned n, void *u) { *(volatile int *)u = (int)n; }, &ready) == 0);
    ready = 0; CHECK(synkit_car_start("selftest") == 0); CHECK(synkit_watch("late", [](const char *, const void *, unsigned, void *) {}, 0) == -1);
    for (int i = 0; i < 200; i++) { synkit_car_get(&c); if (c.connected && c.hour >= 0 && c.ignition >= 0 && c.reverse >= 0 && c.driver_restricted >= 0 && ready) break; usleep(100000); }
    printf("car: connected %d ignition %d reverse %d restricted %d clock %04d-%02d-%02d %02d:%02d:%02d, firmware '%s'\n", c.connected, c.ignition, c.reverse, c.driver_restricted, c.year, c.month, c.day, c.hour, c.minute, c.second, synkit_firmware_version());
    CHECK(c.connected && c.hour >= 0 && c.ignition >= 0 && c.reverse >= 0 && c.driver_restricted >= 0); CHECK(ready == 4);
    can_messages(); synkit_car_get(&c); printf("speed %.1f km/h, position %s %.4f %.4f, heading %d, compass %d, audio source 0x%x\n", (double)c.speed, c.position_known ? "known" : "unknown", c.latitude, c.longitude, c.heading, c.compass, c.audio_source); CHECK(c.audio_source >= 0);
    static synkit_usb_device usb[SYNKIT_USB_MAX]; int devices = synkit_usb_list(usb, SYNKIT_USB_MAX); CHECK(devices >= 0 && devices <= SYNKIT_USB_MAX && synkit_usb_list(usb, 0) == 0);
    bool sound = true; for (int i = 0; i < synkit_usb_list(usb, SYNKIT_USB_MAX); i++) { sound = sound && usb[i].vendor > 0 && usb[i].bus > 0 && usb[i].number > 0 && usb[i].folders <= SYNKIT_USB_FOLDERS; for (int k = 0; k < usb[i].folders; k++) sound = sound && usb[i].folder[k].path[0] == '/' && access(usb[i].folder[k].path, R_OK) == 0; }
    CHECK(sound); CHECK(!strcmp(synkit_usb_type_name(SYNKIT_USB_STORAGE), "storage") && !strcmp(synkit_usb_type_name(SYNKIT_USB_OTHER), "other") && !strcmp(synkit_usb_type_name((synkit_usb_type)99), "unknown"));
    // by name, from the table `synkit setup` made from a firmware package (without one it is empty): message 0x109, whichever signal of it comes first
    int mine = -1; for (int i = 0; i < synkit_signal_count() && mine < 0; i++) if (synkit_signal_message(i) == 0x109) mine = i;
    bool table = synkit_signal_count() > 0; if (!table) printf("no signals by name: set up without a firmware package\n");
    CHECK(mine >= 0 || !table); CHECK(synkit_signal_name(-1)[0] == 0 && synkit_signal_name(synkit_signal_count())[0] == 0);
    CHECK(synkit_signal_watch("no such signal") == -1); CHECK(synkit_signal(synkit_signal_name(mine), -7) == -7);
    CHECK(synkit_signal_watch(synkit_signal_name(mine)) >= 1 || !table);
    for (int i = 0; i < 50 && table && synkit_signal(synkit_signal_name(mine), -7) == -7; i++) usleep(100000);
    CHECK(synkit_signal(synkit_signal_name(mine), -7) >= 0 || !table); CHECK(synkit_signal_changes() > 0 || !table); CHECK(synkit_signal("no such signal", 5) == 5);
    bool sensors = true; for (int v : c.parking) sensors = sensors && v >= SYNKIT_UNKNOWN && v <= 7;
    CHECK(c.night >= 0 && c.night <= 1 && c.miles >= 0 && c.miles <= 1 && c.parking_aid >= 0); CHECK(strlen(c.language) == 5 && strlen(c.country) == 2 && strlen(c.vehicle_name) > 3 && c.vehicle_name[0] != ' ');
    CHECK(sensors); CHECK(c.outside_temperature >= -40 && c.outside_temperature < 87);
    if (failed) printf("FAIL %d of %d\n", failed, passed + failed); else printf("PASS %d\n", passed);
    return failed ? 1 : 0;
}
