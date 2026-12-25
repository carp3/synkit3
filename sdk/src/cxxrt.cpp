// SPDX-License-Identifier: MIT
// The compiled parts of LLVM's libc++ that its headers expect. Everything here is hidden: the unit's own C++ library has
// classes with the same names (std::logic_error) but another layout, and must never see ours.
#pragma clang diagnostic ignored "-Wpragma-clang-attribute"
#include <algorithm>
#include <any>
#include <chrono>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <variant>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>

_LIBCPP_BEGIN_NAMESPACE_STD
_LIBCPP_BEGIN_EXPLICIT_ABI_ANNOTATIONS
template class basic_string<char>;
template string operator+(const char *, const string &);

// std::sort of plain numbers
template <class Comp, class It> void __sort(It first, It last, Comp) {
    __less<> less;                               // Comp is only a name here, without a comparison of its own
    auto depth = 2 * std::__bit_log2(static_cast<size_t>(last - first) | 1);
    std::__introsort<_ClassicAlgPolicy, __less<> &, It, __use_branchless_sort<__less<>, It>>(first, last, less, depth);
}
#define SORT(T) template void __sort<__less<T> &, T *>(T *, T *, __less<T> &);
SORT(char) SORT(wchar_t) SORT(signed char) SORT(unsigned char) SORT(short) SORT(unsigned short) SORT(int) SORT(unsigned)
SORT(long) SORT(unsigned long) SORT(long long) SORT(unsigned long long) SORT(float) SORT(double) SORT(long double)

[[noreturn]] void __throw_runtime_error(const char *what) { throw runtime_error(what); }
void __libcpp_verbose_abort(const char *format, ...) noexcept { va_list a; va_start(a, format); vprintf(format, a); va_end(a); fflush(0); abort(); }

template <class T, class F> static T parse(const char *what, const string &s, size_t *end, F f) {
    char *e; const char *b = s.c_str(); int old = errno; errno = 0;
    T v = f(b, &e); int err = errno; errno = old;
    if (err == ERANGE) throw out_of_range(string(what) + ": out of range");
    if (e == b) throw invalid_argument(string(what) + ": no conversion");
    if (end) *end = e - b;
    return v;
}
int stoi(const string &s, size_t *e, int b) { long v = stol(s, e, b); return (int)v; }   // int and long have the same range
long stol(const string &s, size_t *e, int b) { return parse<long>("stol", s, e, [b](const char *p, char **q) { return strtol(p, q, b); }); }
unsigned long stoul(const string &s, size_t *e, int b) { return parse<unsigned long>("stoul", s, e, [b](const char *p, char **q) { return strtoul(p, q, b); }); }
long long stoll(const string &s, size_t *e, int b) { return parse<long long>("stoll", s, e, [b](const char *p, char **q) { return strtoll(p, q, b); }); }
unsigned long long stoull(const string &s, size_t *e, int b) { return parse<unsigned long long>("stoull", s, e, [b](const char *p, char **q) { return strtoull(p, q, b); }); }
double stod(const string &s, size_t *e) { return parse<double>("stod", s, e, [](const char *p, char **q) { return strtod(p, q); }); }
float stof(const string &s, size_t *e) { return (float)stod(s, e); }
template <class T> static string print(const char *f, T v) { char b[400]; int n = snprintf(b, sizeof b, f, v); return string(b, n < 0 ? 0 : n); }
string to_string(int v) { return print("%d", v); }
string to_string(unsigned v) { return print("%u", v); }
string to_string(long v) { return print("%ld", v); }
string to_string(unsigned long v) { return print("%lu", v); }
string to_string(long long v) { return print("%lld", v); }
string to_string(unsigned long long v) { return print("%llu", v); }
string to_string(float v) { return print("%f", (double)v); }
string to_string(double v) { return print("%f", v); }

// shared_ptr
__shared_count::~__shared_count() {}
__shared_weak_count::~__shared_weak_count() {}
void __shared_weak_count::__release_weak() noexcept { if (__libcpp_atomic_refcount_decrement(__shared_weak_owners_) == -1) __on_zero_shared_weak(); }
__shared_weak_count *__shared_weak_count::lock() noexcept {
    long n = __atomic_load_n(&__shared_owners_, __ATOMIC_SEQ_CST);
    while (n != -1) if (__atomic_compare_exchange_n(&__shared_owners_, &n, n + 1, false, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST)) return this;
    return nullptr;
}
const void *__shared_weak_count::__get_deleter(const type_info &) const noexcept { return nullptr; }
bad_weak_ptr::~bad_weak_ptr() noexcept {}
const char *bad_weak_ptr::what() const noexcept { return "bad_weak_ptr"; }
bad_function_call::~bad_function_call() noexcept {}
const char *bad_function_call::what() const noexcept { return "bad_function_call"; }

// sizes of hash tables
size_t __next_prime(size_t n) {
    if (n <= 2) return n;
    for (n |= 1;; n += 2) { bool ok = true; for (size_t i = 3; i * i <= n && i < 65536; i += 2) if (n % i == 0) { ok = false; break; } if (ok) return n; }
}
size_t __hash_memory(_LIBCPP_NOESCAPE const void *p, size_t n) noexcept { const unsigned char *b = (const unsigned char *)p; size_t h = 2166136261u; while (n--) h = (h ^ *b++) * 16777619u; return h; }

namespace chrono {
static nanoseconds now(int clock) { timespec t; clock_gettime(clock, &t); return seconds(t.tv_sec) + nanoseconds(t.tv_nsec); }
system_clock::time_point system_clock::now() noexcept { return time_point(duration_cast<duration>(chrono::now(CLOCK_REALTIME))); }
time_t system_clock::to_time_t(const time_point &t) noexcept { return (time_t)duration_cast<seconds>(t.time_since_epoch()).count(); }
system_clock::time_point system_clock::from_time_t(time_t t) noexcept { return system_clock::time_point(seconds(t)); }
steady_clock::time_point steady_clock::now() noexcept { return time_point(chrono::now(CLOCK_MONOTONIC)); }
}
_LIBCPP_END_EXPLICIT_ABI_ANNOTATIONS
_LIBCPP_END_NAMESPACE_STD

namespace std {
// messages of the standard exceptions: a counted copy
struct Msg { int refs; char text[1]; };
static Msg *msg(const char *t) { return (Msg *)(t - offsetof(Msg, text)); }
__libcpp_refstring::__libcpp_refstring(const char *s) { size_t n = strlen(s); Msg *m = (Msg *)::operator new(sizeof(Msg) + n); m->refs = 1; memcpy(m->text, s, n + 1); __imp_ = m->text; }
__libcpp_refstring::__libcpp_refstring(const __libcpp_refstring &o) noexcept : __imp_(o.__imp_) { __atomic_add_fetch(&msg(__imp_)->refs, 1, __ATOMIC_RELAXED); }
__libcpp_refstring &__libcpp_refstring::operator=(const __libcpp_refstring &o) noexcept {
    Msg *old = msg(__imp_); __imp_ = o.__imp_; __atomic_add_fetch(&msg(__imp_)->refs, 1, __ATOMIC_RELAXED);
    if (__atomic_sub_fetch(&old->refs, 1, __ATOMIC_ACQ_REL) == 0) ::operator delete(old);
    return *this;
}
__libcpp_refstring::~__libcpp_refstring() { Msg *m = msg(__imp_); if (__atomic_sub_fetch(&m->refs, 1, __ATOMIC_ACQ_REL) == 0) ::operator delete(m); }
#define BASE(c) c::c(const string &s) : __imp_(s.c_str()) {} c::c(const char *s) : __imp_(s) {} \
    c::c(const c &o) noexcept : exception(o), __imp_(o.__imp_) {} c &c::operator=(const c &o) noexcept { __imp_ = o.__imp_; return *this; } \
    c::~c() noexcept {} const char *c::what() const noexcept { return __imp_.c_str(); }
bad_alloc::bad_alloc() noexcept {}                       // the unit has the rest of this class, not its constructor
bad_array_new_length::bad_array_new_length() noexcept {}
bad_array_new_length::~bad_array_new_length() noexcept {}
const char *bad_array_new_length::what() const noexcept { return "bad_array_new_length"; }
void __throw_bad_alloc() { throw bad_alloc(); }
BASE(logic_error) BASE(runtime_error)
bad_cast::bad_cast() noexcept {}                         // like bad_alloc
bad_typeid::bad_typeid() noexcept {}
domain_error::~domain_error() noexcept {}
invalid_argument::~invalid_argument() noexcept {}
length_error::~length_error() noexcept {}
out_of_range::~out_of_range() noexcept {}
range_error::~range_error() noexcept {}
overflow_error::~overflow_error() noexcept {}
underflow_error::~underflow_error() noexcept {}
bad_optional_access::~bad_optional_access() noexcept {}
const char *bad_optional_access::what() const noexcept { return "bad_optional_access"; }
const char *bad_variant_access::what() const noexcept { return "bad_variant_access"; }
const char *__bad_variant_access_with_msg::what() const noexcept { return "bad_variant_access"; }
const char *bad_any_cast::what() const noexcept { return "bad_any_cast"; }
}
