// SPDX-License-Identifier: MIT
// The compiled parts behind C++20's atomic wait/notify, <latch>, <semaphore>, <stop_token> and <barrier>. The unit has no
// "wait until this memory changes", so waiting threads share a table of condition variables, chosen by address.
#pragma clang diagnostic ignored "-Wpragma-clang-attribute"
#include <atomic>
#include <barrier>
#include <condition_variable>
#include <mutex>
#include <semaphore>
#include <string.h>
#include <time.h>

extern "C" int TimerTimeout(int clock, int states, const void *event, const uint64_t *time, uint64_t *left);   // the unit's own: limits the next wait

_LIBCPP_BEGIN_NAMESPACE_STD
_LIBCPP_BEGIN_EXPLICIT_ABI_ANNOTATIONS
namespace {
struct Place { pthread_mutex_t m; pthread_cond_t c; __cxx_contention_t changes; };
Place places[] = {
#define P {PTHREAD_MUTEX_INITIALIZER, PTHREAD_COND_INITIALIZER, 0},
#define P4 P P P P
    P4 P4 P4 P4 P4 P4 P4 P4
};
Place &at(const void *p) { size_t a = (size_t)p >> 3; return places[(a ^ (a >> 5) ^ (a >> 10)) % (sizeof places / sizeof *places)]; }
void changed(const void *p) { Place &x = at(p); pthread_mutex_lock(&x.m); x.changes++; pthread_mutex_unlock(&x.m); pthread_cond_broadcast(&x.c); }   // others may share the place: wake all
}
__cxx_contention_t __atomic_monitor_global(const void *p) noexcept { Place &x = at(p); pthread_mutex_lock(&x.m); auto n = x.changes; pthread_mutex_unlock(&x.m); return n; }
void __atomic_wait_global_table(const void *p, __cxx_contention_t seen) noexcept { Place &x = at(p); pthread_mutex_lock(&x.m); while (x.changes == seen) pthread_cond_wait(&x.c, &x.m); pthread_mutex_unlock(&x.m); }
void __atomic_notify_one_global_table(const void *p) noexcept { changed(p); }
void __atomic_notify_all_global_table(const void *p) noexcept { changed(p); }
template <size_t N> void __atomic_wait_native(const void *p, const void *old) noexcept {
    static_assert(N == 8); long long was; memcpy(&was, old, 8);
    Place &x = at(p); pthread_mutex_lock(&x.m); while (__atomic_load_n((const long long *)p, __ATOMIC_SEQ_CST) == was) pthread_cond_wait(&x.c, &x.m); pthread_mutex_unlock(&x.m);
}
// with a time limit; returning early is allowed, the caller looks at the value and the clock again
static void limited(Place &x, uint64_t ns) { TimerTimeout(CLOCK_MONOTONIC, 1 << 14, nullptr, &ns, nullptr); pthread_cond_wait(&x.c, &x.m); }
void __atomic_wait_global_table_with_timeout(const void *p, __cxx_contention_t seen, uint64_t ns) noexcept { Place &x = at(p); pthread_mutex_lock(&x.m); if (x.changes == seen && ns) limited(x, ns); pthread_mutex_unlock(&x.m); }
template <size_t N> void __atomic_wait_native_with_timeout(const void *p, const void *old, uint64_t ns) noexcept {
    static_assert(N == 8); long long was; memcpy(&was, old, 8);
    Place &x = at(p); pthread_mutex_lock(&x.m); if (__atomic_load_n((const long long *)p, __ATOMIC_SEQ_CST) == was && ns) limited(x, ns); pthread_mutex_unlock(&x.m);
}
template void __atomic_wait_native_with_timeout<8>(const void *, const void *, uint64_t) noexcept;
template <size_t N> void __atomic_notify_one_native(const void *p) noexcept { changed(p); }
template <size_t N> void __atomic_notify_all_native(const void *p) noexcept { changed(p); }
template void __atomic_wait_native<8>(const void *, const void *) noexcept;
template void __atomic_notify_one_native<8>(const void *) noexcept;
template void __atomic_notify_all_native<8>(const void *) noexcept;

// std::barrier: a counter; the last one to arrive runs the completion function and lets the others go (in <barrier>)
class __barrier_algorithm_base { public: ptrdiff_t &expected; ptrdiff_t arrived = 0; pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER; explicit __barrier_algorithm_base(ptrdiff_t &e) : expected(e) {} };
__barrier_algorithm_base *__construct_barrier_algorithm_base(ptrdiff_t &e) { return new __barrier_algorithm_base(e); }
bool __arrive_barrier_algorithm_base(_LIBCPP_NOESCAPE __barrier_algorithm_base *b, __barrier_phase_t) noexcept {
    pthread_mutex_lock(&b->m); bool last = ++b->arrived == b->expected; if (last) b->arrived = 0; pthread_mutex_unlock(&b->m); return last;
}
void __destroy_barrier_algorithm_base(_LIBCPP_NOESCAPE __barrier_algorithm_base *b) noexcept { pthread_mutex_destroy(&b->m); delete b; }
_LIBCPP_END_EXPLICIT_ABI_ANNOTATIONS
_LIBCPP_END_NAMESPACE_STD
