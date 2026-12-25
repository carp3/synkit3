// SPDX-License-Identifier: MIT - checks on the unit: C++ threads, locks, futures, exceptions between threads, thread_local
#include <atomic>
#include <barrier>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <exception>
#include <format>
#include <future>
#include <latch>
#include <mutex>
#include <numeric>
#include <semaphore>
#include <shared_mutex>
#include <stop_token>
#include <string>
#include <system_error>
#include <thread>
#include <vector>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
using namespace std; using namespace std::chrono; using namespace std::chrono_literals;

static atomic<int> good, bad;
#define OK(...) do { if (__VA_ARGS__) good++; else { bad++; printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); } } while (0)
template <class F> static long ms(F f) { auto t = steady_clock::now(); f(); return duration_cast<milliseconds>(steady_clock::now() - t).count(); }
template <class E, class F> static string caught(F f) { try { f(); } catch (const E &e) { return e.what(); } catch (...) { return "(other)"; } return "(nothing)"; }

static atomic<int> alive;                                   // counts objects, to see that nothing is lost or freed twice
struct Boom : runtime_error { int code; Boom(int c) : runtime_error("boom"), code(c) { alive++; } Boom(const Boom &o) : runtime_error(o), code(o.code) { alive++; } ~Boom() override { alive--; } };

static void threads() {
    int sum = 0; mutex m; vector<thread> v; for (int i = 0; i < 8; i++) v.emplace_back([&, i] { for (int k = 0; k < 3000; k++) { lock_guard l(m); sum += i; } }); for (auto &t : v) t.join(); OK(sum == 28 * 3000);
    thread t([](string a, unique_ptr<int> p, int &out) { out = a.size() + *p; }, "hello", make_unique<int>(5), ref(sum)); OK(t.joinable() && t.get_id() != this_thread::get_id()); t.join(); OK(sum == 10 && !t.joinable());
    OK(thread::hardware_concurrency() >= 1 && thread::hardware_concurrency() <= 8); long d = ms([] { this_thread::sleep_for(40ms); }); OK(d >= 39 && d < 300); this_thread::yield();
    OK(caught<system_error>([&] { t.join(); }).find("thread::join failed") == 0); atomic<bool> done{false}; thread([&] { done = true; }).detach(); for (int i = 0; i < 200 && !done; i++) this_thread::sleep_for(5ms); OK(done);
    thread big([&] { volatile char room[400 * 1024]; memset((void *)room, 1, sizeof room); sum = room[1000]; }); big.join(); OK(sum == 1);      // 512 KB of stack
    { jthread j([&](stop_token s) { while (!s.stop_requested()) this_thread::sleep_for(1ms); sum = 77; }); } OK(sum == 77);
    int e = 0; for (int i = 0; i < 300; i++) { thread x([&] { e++; }); x.join(); } OK(e == 300);                                              // nothing runs out
}
static void locks() {
    recursive_mutex r; r.lock(); OK(r.try_lock()); bool other = true; thread([&] { other = r.try_lock(); }).join(); OK(!other); r.unlock(); r.unlock(); thread([&] { other = r.try_lock(); if (other) r.unlock(); }).join(); OK(other);
    timed_mutex t; t.lock(); bool got = true; long d = 0; thread([&] { d = ms([&] { got = t.try_lock_for(50ms); }); }).join(); OK(!got && d >= 49 && d < 400); t.unlock(); OK(t.try_lock_for(1ms)); t.unlock();
    recursive_timed_mutex rt; rt.lock(); OK(rt.try_lock() && rt.try_lock_for(1ms)); thread([&] { got = rt.try_lock_for(20ms); }).join(); OK(!got); rt.unlock(); rt.unlock(); rt.unlock(); thread([&] { got = rt.try_lock(); if (got) rt.unlock(); }).join(); OK(got);
    shared_mutex s; atomic<int> in{0}, most{0}; vector<thread> v; int value = 0; bool torn = false;
    for (int i = 0; i < 4; i++) v.emplace_back([&] { for (int k = 0; k < 20; k++) { shared_lock l(s); int n = ++in; int o = most; while (n > o && !most.compare_exchange_weak(o, n)) {} int a = value; this_thread::sleep_for(1ms); if (a != value) torn = true; in--; } });
    for (int i = 0; i < 2; i++) v.emplace_back([&] { for (int k = 0; k < 20; k++) { unique_lock l(s); if (in) torn = true; value++; } }); for (auto &x : v) x.join(); OK(value == 40 && !torn && most > 1);
    shared_timed_mutex st; st.lock_shared(); OK(!st.try_lock_for(10ms) && st.try_lock_shared_for(10ms)); st.unlock_shared(); st.unlock_shared(); OK(st.try_lock()); st.unlock();
    mutex a, b; int n = 0; thread x([&] { for (int i = 0; i < 1000; i++) { scoped_lock l(a, b); n++; } }), y([&] { for (int i = 0; i < 1000; i++) { scoped_lock l(b, a); n++; } }); x.join(); y.join(); OK(n == 2000);
    once_flag f; atomic<int> runs{0}, tries{0}; v.clear(); for (int i = 0; i < 6; i++) v.emplace_back([&] { try { call_once(f, [&] { if (tries++ == 0) throw 1; this_thread::sleep_for(5ms); runs++; }); } catch (int) {} }); for (auto &q : v) q.join(); OK(runs == 1 && tries == 2);
}
static void waiting() {
    mutex m; condition_variable c; bool ready = false; unique_lock l(m);
    long d = ms([&] { OK(c.wait_for(l, 60ms) == cv_status::timeout); }); OK(d >= 59 && d < 400); d = ms([&] { OK(!c.wait_until(l, system_clock::now() + 40ms, [&] { return ready; })); }); OK(d >= 38 && d < 400);
    d = ms([&] { OK(c.wait_until(l, steady_clock::now() + 40ms) == cv_status::timeout); }); OK(d >= 39 && d < 400); OK(c.wait_for(l, -1s) == cv_status::timeout);
    thread t([&] { this_thread::sleep_for(20ms); { lock_guard g(m); ready = true; } c.notify_one(); }); d = ms([&] { OK(c.wait_for(l, 10s, [&] { return ready; })); }); OK(d >= 15 && d < 1000); t.join(); OK(l.owns_lock());
    ready = false; t = thread([&] { lock_guard g(m); ready = true; c.notify_all(); }); c.wait(l, [&] { return ready; }); t.join(); OK(ready);
    condition_variable_any any; shared_mutex s; shared_lock sl(s); d = ms([&] { OK(any.wait_for(sl, 30ms) == cv_status::timeout); }); OK(d >= 29 && d < 300);
    l.unlock(); ready = false; thread e([&] { unique_lock g(m); static thread_local string late = "x"; late += "y"; ready = true; notify_all_at_thread_exit(c, std::move(g)); }); l.lock(); c.wait(l, [&] { return ready; }); l.unlock(); e.join(); OK(ready);
}
static void exceptions() {
    { exception_ptr p; OK(!p && !current_exception()); try { throw Boom(3); } catch (...) { p = current_exception(); OK(p && p == current_exception()); } OK(alive == 1);
      for (int i = 0; i < 3; i++) try { rethrow_exception(p); } catch (Boom &b) { OK(b.code == 3 && !strcmp(b.what(), "boom") && current_exception() == p && uncaught_exceptions() == 0); }
      OK(alive == 1); exception_ptr q = p; p = nullptr; OK(alive == 1); try { rethrow_exception(q); } catch (const exception &x) { OK(!strcmp(x.what(), "boom")); q = nullptr; OK(alive == 1); } OK(alive == 0); }
    { exception_ptr p = make_exception_ptr(Boom(9)); OK(alive == 1); int seen = 0; try { try { rethrow_exception(p); } catch (...) { throw; } } catch (Boom &b) { seen = b.code; } OK(seen == 9 && alive == 1); } OK(alive == 0);
    { exception_ptr p; thread([&] { try { throw Boom(4); } catch (...) { p = current_exception(); } }).join(); int seen = 0; try { rethrow_exception(p); } catch (Boom &b) { seen = b.code; } OK(seen == 4); } OK(alive == 0);
    { exception_ptr p = make_exception_ptr(Boom(1)); vector<thread> v; atomic<int> n{0}; for (int i = 0; i < 4; i++) v.emplace_back([&, p] { for (int k = 0; k < 200; k++) try { rethrow_exception(p); } catch (Boom &) { n++; } }); for (auto &t : v) t.join(); OK(n == 800 && alive == 1); } OK(alive == 0);
    struct Watch { int *n; ~Watch() { *n = uncaught_exceptions(); } }; int during = -1; try { Watch w{&during}; throw 1; } catch (int) {} OK(during == 1); during = -1; try { Watch w{&during}; rethrow_exception(make_exception_ptr(1)); } catch (int) {} OK(during == 1 && uncaught_exceptions() == 0);
    string both; try { try { throw Boom(1); } catch (...) { throw_with_nested(runtime_error("outer")); } } catch (const exception &x) { both = x.what(); try { rethrow_if_nested(x); } catch (const exception &y) { both += y.what(); } } OK(both == "outerboom" && alive == 0);
    int v = 0; try { rethrow_exception(make_exception_ptr(42)); } catch (int i) { v = i; } OK(v == 42);
}
static void futures() {
    auto f = std::async(launch::async, [](int a, int b) { this_thread::sleep_for(20ms); return a * b; }, 6, 7); OK(f.wait_for(1ms) == future_status::timeout); OK(f.get() == 42 && !f.valid());
    auto x = async(launch::async, []() -> int { throw Boom(8); }); int code = 0; try { (void)x.get(); } catch (Boom &b) { code = b.code; } OK(code == 8); x = {}; OK(alive == 0);
    int ran = 0; auto z = async(launch::deferred, [&] { ran++; }); OK(z.wait_for(0s) == future_status::deferred && ran == 0); z.get(); OK(ran == 1);
    promise<string> p; auto pf = p.get_future(); thread t([&] { p.set_value("sent"); }); OK(pf.get() == "sent"); t.join(); OK(caught<future_error>([&] { p.set_value("again"); }).find("already has a result") != string::npos); OK(caught<future_error>([&] { (void)p.get_future(); }).find("already taken") != string::npos);
    future<void> b; { promise<void> q; b = q.get_future(); } try { b.get(); OK(false); } catch (const future_error &e) { OK(e.code() == future_errc::broken_promise && e.code().category() == future_category()); }
    promise<void> q; shared_future<void> s = q.get_future().share(); atomic<int> n{0}; vector<thread> v; for (int i = 0; i < 3; i++) v.emplace_back([&, s] { s.get(); n++; }); this_thread::sleep_for(5ms); OK(n == 0); q.set_value(); for (auto &w : v) w.join(); OK(n == 3);
    promise<void> r; auto rf = r.get_future(); atomic<bool> last{false}; thread e([&] { struct End { atomic<bool> *b; ~End() { this_thread::sleep_for(10ms); *b = true; } }; static thread_local End end{&last}; (void)end; r.set_value_at_thread_exit(); }); rf.get(); OK(last); e.join();
    packaged_task<int(int)> k([](int i) { return i + 1; }); auto kf = k.get_future(); thread(std::move(k), 9).join(); OK(kf.get() == 10);
}
static atomic<int> ended; struct Local { int v = 5; ~Local() { ended += v; } }; static thread_local Local local; static thread_local int count_ = 100; static thread_local struct alignas(64) { char c[64]; } wide; static __thread int plain = 7;
static void locals() {
    vector<thread> v; atomic<int> right{0}; for (int i = 0; i < 5; i++) v.emplace_back([&, i] { count_ += i; plain += i; local.v = 1; wide.c[63] = i; this_thread::sleep_for(3ms); if (count_ == 100 + i && plain == 7 + i && wide.c[63] == i && wide.c[0] == 0 && (uintptr_t)&wide % 64 == 0) right++; });
    for (auto &t : v) t.join(); OK(right == 5 && ended == 5 && count_ == 100 && plain == 7);
    atomic<int> made{0}; v.clear(); struct Slow { Slow(atomic<int> &m) { this_thread::sleep_for(10ms); m++; } }; for (int i = 0; i < 4; i++) v.emplace_back([&] { static Slow s(made); }); for (auto &t : v) t.join(); OK(made == 1);       // static in a function: once
}
static void errors() {
    error_code e = make_error_code(errc::no_such_file_or_directory); OK(e.message() == "No such file or directory" && e == errc::no_such_file_or_directory && e.category() == generic_category() && !strcmp(system_category().name(), "system"));
    OK(error_code(ENOENT, system_category()) == errc::no_such_file_or_directory && error_code(ENOENT, system_category()) != e); try { throw system_error(e, "open"); } catch (const runtime_error &x) { OK(string(x.what()) == "open: No such file or directory"); } OK(!error_code() && error_code().message() != "");
}
static void numbers() {
    OK(format("{} {:>5}|{:<4}|{:04x} {}", 1, "x", 'y', 255, true) == "1     x|y   |00ff true" && format("{:.2f} {} {:e} {:g}", 1.005, 0.1, 12345.678, 1e-7) == "1.00 0.1 1.234568e+04 1e-07" && format("{}", 1.5f) == "1.5" && format("{:%Y-%m-%d}", sys_days{2026y / 12 / 25}) == "2026-12-25");
    char b[64]; auto r = to_chars(b, b + 64, 1.0 / 3); OK(string(b, r.ptr) == "0.3333333333333333"); r = to_chars(b, b + 64, 1e300, chars_format::fixed); OK(r.ec == errc::value_too_large); r = to_chars(b, b + 64, 2.5, chars_format::fixed, 0); OK(string(b, r.ptr) == "2"); int n = 0; OK(from_chars("123x", "123x" + 3, n).ec == errc() && n == 123);
}
static void cxx20() {
    atomic<int> a{0}; thread t([&] { this_thread::sleep_for(10ms); a = 1; a.notify_one(); }); a.wait(0); OK(a == 1); t.join(); atomic<long long> w{5}; t = thread([&] { this_thread::sleep_for(10ms); w = 6; w.notify_all(); }); w.wait(5); OK(w == 6); t.join();
    latch l(3); vector<thread> v; atomic<int> n{0}; for (int i = 0; i < 3; i++) v.emplace_back([&] { n++; l.count_down(); }); l.wait(); OK(n == 3); for (auto &x : v) x.join();
    counting_semaphore<4> s(2); s.acquire(); s.acquire(); OK(!s.try_acquire()); long d = ms([&] { OK(!s.try_acquire_for(30ms)); }); OK(d >= 29 && d < 300); t = thread([&] { this_thread::sleep_for(5ms); s.release(); }); OK(s.try_acquire_for(5s)); t.join();
    int phases = 0, sum = 0; atomic<int> in{0}; barrier b(4, [&]() noexcept { phases++; sum += in.exchange(0); }); v.clear(); for (int i = 0; i < 4; i++) v.emplace_back([&] { for (int k = 0; k < 25; k++) { in++; b.arrive_and_wait(); } }); for (auto &x : v) x.join(); OK(phases == 25 && sum == 100);
}
static void clock_jump() {                                  // GPS sets the clock of a car: timeouts must not care. Runs only if the file below exists: it moves the unit's clock and back
    timespec now; clock_gettime(CLOCK_REALTIME, &now); mutex m; condition_variable c; unique_lock l(m); timespec ahead = now, behind = now; ahead.tv_sec += 7200; behind.tv_sec -= 7200; bool set = true;
    for (timespec *to : {&behind, &ahead}) { thread t([&] { this_thread::sleep_for(20ms); if (clock_settime(CLOCK_REALTIME, to)) set = false; }); long d = ms([&] { c.wait_for(l, 100ms, [] { return false; }); }); t.join(); clock_settime(CLOCK_REALTIME, &now); if (set) OK(d >= 95 && d < 500); }
    if (!set) printf("the clock could not be set here\n");
}
static void endings() {                                     // first of all: the unit refuses fork() in a program that has started a thread
    fflush(stdout); pid_t p = fork(); if (!p) { set_terminate([] { _exit(55); }); rethrow_exception(make_exception_ptr(1)); } int st = 0; waitpid(p, &st, 0); OK(WIFEXITED(st) && WEXITSTATUS(st) == 55);            // uncaught: std::terminate
    int f[2]; pipe(f); fflush(stdout); pid_t c = fork(); if (!c) { static int fd = f[1]; struct Say { ~Say() { write(fd, "!", 1); } }; static thread_local Say say; (void)say; exit(0); } close(f[1]); char b = 0; read(f[0], &b, 1); waitpid(c, 0, 0); close(f[0]); OK(b == '!');       // main's own, at exit
}
static void after_threads() { pid_t p = fork(); if (!p) _exit(0); OK(p == -1 && errno == ENOSYS); if (p > 0) waitpid(p, 0, 0); }
#define PART(f) do { int g = good, b = bad; long d = ms(f); printf("%-11s %d right, %d wrong, %ld ms\n", #f, good - g, bad - b, d); } while (0)
int main() {
    PART(endings); PART(errors); PART(threads); PART(locks); PART(waiting); PART(exceptions); PART(futures); PART(locals); PART(numbers); PART(cxx20); PART(after_threads); if (access("/fs/tmpfs/synkit-test-clock", F_OK) == 0) PART(clock_jump);
    printf("%s %d\n", bad ? "FAILED" : "PASS", bad ? (int)bad : (int)good); return bad != 0;
}
