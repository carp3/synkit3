// SPDX-License-Identifier: MIT
// The compiled parts behind <thread>, <mutex>, <shared_mutex>, <condition_variable>, <future>, <system_error> and
// std::exception_ptr that the headers of LLVM's libc++ expect. Hidden, like everything in cxxrt.cpp.
#pragma clang diagnostic ignored "-Wpragma-clang-attribute"
#include <condition_variable>
#include <exception>
#include <future>
#include <mutex>
#include <shared_mutex>
#include <system_error>
#include <thread>
#include <vector>
#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>
#include <unwind.h>

extern "C" {
void synkit_thread_dtors(void);
int TimerTimeout(int clock, int states, const void *event, const uint64_t *time, uint64_t *left);   // the unit's own: limits the next wait
}

// ---- std::exception_ptr. The unit's C++ library starts a reference count of 1 for every thrown object, but
// destroys the object at the end of the catch without looking at it. So an object that is kept gets our clean-up function.
// The record it keeps in front of the object (sizes checked on the unit, tests/cxx):
namespace {
struct Record {
    const std::type_info *type; void (*destroy)(void *); void (*unexpected)(); void (*terminate)();
    Record *next; int handlers; Record *next_propagating; int propagating; _Unwind_Exception unwind;
};
struct Counted { int refs; int pad; Record r; };
static_assert(sizeof(Record) == 120 && sizeof(Counted) == 128, "record of the unit's C++ library");
struct Globals { Record *caught; unsigned uncaught; };
Counted *counted(void *object) { return (Counted *)object - 1; }
const char OWN[8] = {'G', 'N', 'U', 'C', 'C', '+', '+', 0}, DEPENDENT[8] = {'G', 'N', 'U', 'C', 'C', '+', '+', 1};
bool is(const Record *r, const char *c) { return memcmp(&r->unwind.exception_class, c, 8) == 0; }
}
extern "C" {
Globals *__cxa_get_globals();
void __cxa_free_exception(void *) throw();
void *__cxa_begin_catch(void *) throw();
Record *__cxa_allocate_dependent_exception();                                 // throws an object that another record owns
void __cxa_free_dependent_exception(Record *);
}
static void retain(void *o) { if (o) __atomic_add_fetch(&counted(o)->refs, 1, __ATOMIC_RELAXED); }
static void release(void *o) {
    if (!o || __atomic_sub_fetch(&counted(o)->refs, 1, __ATOMIC_ACQ_REL)) return;
    if (counted(o)->r.destroy) counted(o)->r.destroy(o);
    __cxa_free_exception(o);
}
static void own_done(_Unwind_Reason_Code, _Unwind_Exception *u) { release((Record *)(u + 1)); }
static void dependent_done(_Unwind_Reason_Code, _Unwind_Exception *u) {
    Record *r = (Record *)(u + 1) - 1; void *object = (void *)r->type;        // the first word of a dependent record is the object
    __cxa_free_dependent_exception(r); release(object);
}
namespace __cxxabiv1 {
extern "C" __cxa_exception *__cxa_init_primary_exception(void *object, std::type_info *type, void (*destroy)(void *)) throw() {
    Counted *c = counted(object); memset(c, 0, sizeof *c);
    __cxa_get_globals()->uncaught--;                                          // the unit counted it as thrown when it gave us the memory
    c->r.type = type; c->r.destroy = destroy; c->r.terminate = [] { std::terminate(); }; c->r.unexpected = c->r.terminate;
    memcpy(&c->r.unwind.exception_class, OWN, 8); c->r.unwind.exception_cleanup = own_done;
    return (__cxa_exception *)&c->r;
}
}
namespace std {
exception_ptr::exception_ptr(const exception_ptr &o) noexcept : __ptr_(o.__ptr_) { retain(__ptr_); }
exception_ptr &exception_ptr::operator=(const exception_ptr &o) noexcept { retain(o.__ptr_); void *old = __ptr_; __ptr_ = o.__ptr_; release(old); return *this; }
exception_ptr::~exception_ptr() noexcept { release(__ptr_); }
exception_ptr exception_ptr::__from_native_exception_pointer(void *o) noexcept { exception_ptr p; retain(o); p.__ptr_ = o; return p; }
exception_ptr current_exception() noexcept {
    Record *r = __cxa_get_globals()->caught; exception_ptr p;
    if (r && is(r, OWN)) { p.__ptr_ = r + 1; r->unwind.exception_cleanup = own_done; } else if (r && is(r, DEPENDENT)) p.__ptr_ = (void *)r->type;
    retain(p.__ptr_);
    return p;
}
void rethrow_exception(exception_ptr p) {
    void *o = p.__ptr_; if (!o) terminate();
    Record *r = __cxa_allocate_dependent_exception(); memset(r, 0, sizeof *r); retain(o);
    r->type = (const type_info *)o; r->terminate = [] { std::terminate(); }; r->unexpected = r->terminate;
    memcpy(&r->unwind.exception_class, DEPENDENT, 8); r->unwind.exception_cleanup = dependent_done;
    p = nullptr;                                                              // nothing below runs our destructors
    _Unwind_RaiseException(&r->unwind);
    __cxa_begin_catch(&r->unwind); terminate();                               // nobody catches it
}
int uncaught_exceptions() noexcept { return __cxa_get_globals()->uncaught; }
nested_exception::nested_exception() noexcept : __ptr_(current_exception()) {}
nested_exception::~nested_exception() noexcept {}
void nested_exception::rethrow_nested() const { if (!__ptr_) terminate(); rethrow_exception(__ptr_); }
}

_LIBCPP_BEGIN_NAMESPACE_STD
_LIBCPP_BEGIN_EXPLICIT_ABI_ANNOTATIONS
static void check(int error, const char *what) { if (error) __throw_system_error(error, what); }

// ---- error codes
error_category::~error_category() noexcept {}
error_condition error_category::default_error_condition(int v) const noexcept { return error_condition(v, *this); }
bool error_category::equivalent(int code, const error_condition &c) const noexcept { return default_error_condition(code) == c; }
bool error_category::equivalent(const error_code &code, int c) const noexcept { return *this == code.category() && code.value() == c; }
string __do_message::message(int v) const { return strerror(v); }
namespace {
struct Generic : __do_message { const char *name() const noexcept override { return "generic"; } };
struct System : __do_message {
    const char *name() const noexcept override { return "system"; }
    error_condition default_error_condition(int v) const noexcept override { return error_condition(v, generic_category()); }
};
struct Future : __do_message {
    const char *name() const noexcept override { return "future"; }
    string message(int v) const override {
        switch ((future_errc)v) {
        case future_errc::broken_promise: return "the promise was destroyed before it had a result";
        case future_errc::future_already_retrieved: return "the future was already taken";
        case future_errc::promise_already_satisfied: return "the promise already has a result";
        case future_errc::no_state: return "no promise belongs to this";
        }
        return "unknown future error";
    }
};
template <class T> const T &forever() { alignas(T) static char room[sizeof(T)]; static T *t = new (room) T; return *t; }   // still there when static objects end
}
const error_category &generic_category() noexcept { return forever<Generic>(); }
const error_category &system_category() noexcept { return forever<System>(); }
const error_category &future_category() noexcept { return forever<Future>(); }
string error_code::message() const { return category().message(value()); }
string error_condition::message() const { return category().message(value()); }
static string text(const error_code &e, string what) { if (e) { if (!what.empty()) what += ": "; what += e.message(); } return what; }
system_error::system_error(error_code e, const string &s) : runtime_error(text(e, s)), __ec_(e) {}
system_error::system_error(error_code e, const char *s) : runtime_error(text(e, s)), __ec_(e) {}
system_error::system_error(error_code e) : runtime_error(text(e, "")), __ec_(e) {}
system_error::system_error(int v, const error_category &c, const string &s) : system_error(error_code(v, c), s) {}
system_error::system_error(int v, const error_category &c, const char *s) : system_error(error_code(v, c), s) {}
system_error::system_error(int v, const error_category &c) : system_error(error_code(v, c)) {}
system_error::~system_error() noexcept {}
void __throw_system_error(int v, const char *what) { throw system_error(error_code(v, generic_category()), what); }

// ---- locks
mutex::~mutex() noexcept { pthread_mutex_destroy(&__m_); }
void mutex::lock() { check(pthread_mutex_lock(&__m_), "mutex lock failed"); }
bool mutex::try_lock() noexcept { return pthread_mutex_trylock(&__m_) == 0; }
void mutex::unlock() noexcept { pthread_mutex_unlock(&__m_); }
recursive_mutex::recursive_mutex() { check(__libcpp_recursive_mutex_init(&__m_), "recursive_mutex constructor failed"); }
recursive_mutex::~recursive_mutex() { pthread_mutex_destroy(&__m_); }
void recursive_mutex::lock() { check(pthread_mutex_lock(&__m_), "recursive_mutex lock failed"); }
bool recursive_mutex::try_lock() noexcept { return pthread_mutex_trylock(&__m_) == 0; }
void recursive_mutex::unlock() noexcept { pthread_mutex_unlock(&__m_); }

condition_variable::~condition_variable() { pthread_cond_destroy(&__cv_); }
void condition_variable::notify_one() noexcept { pthread_cond_signal(&__cv_); }
void condition_variable::notify_all() noexcept { pthread_cond_broadcast(&__cv_); }
void condition_variable::wait(unique_lock<mutex> &l) noexcept { if (!l.owns_lock() || pthread_cond_wait(&__cv_, l.mutex()->native_handle())) terminate(); }
// The time comes as a moment of the clock on the wall. That clock jumps when the unit gets the time from GPS, so what is
// left is measured here and waited for with the clock that never jumps.
void condition_variable::__do_timed_wait(unique_lock<mutex> &l, chrono::time_point<chrono::system_clock, chrono::nanoseconds> t) noexcept {
    if (!l.owns_lock()) terminate();
    long long left = (t - chrono::time_point_cast<chrono::nanoseconds>(chrono::system_clock::now())).count();
    const long long year = 365 * 86400 * 1000000000ll;
    if (left <= 0) return;
    uint64_t ns = left > year ? year : left;                                  // waking up early is allowed; callers look again
    const int CONDVAR = 1 << 14;                                              // the kind of waiting that is limited
    TimerTimeout(CLOCK_MONOTONIC, CONDVAR, nullptr, &ns, nullptr);
    int e = pthread_cond_wait(&__cv_, l.mutex()->native_handle());
    if (e && e != ETIMEDOUT) terminate();
}

timed_mutex::timed_mutex() : __locked_(false) {}
timed_mutex::~timed_mutex() { lock_guard<mutex> l(__m_); }
void timed_mutex::lock() { unique_lock<mutex> l(__m_); while (__locked_) __cv_.wait(l); __locked_ = true; }
bool timed_mutex::try_lock() noexcept { unique_lock<mutex> l(__m_, try_to_lock); if (!l.owns_lock() || __locked_) return false; return __locked_ = true; }
void timed_mutex::unlock() noexcept { lock_guard<mutex> l(__m_); __locked_ = false; __cv_.notify_one(); }
recursive_timed_mutex::recursive_timed_mutex() : __count_(0) {}
recursive_timed_mutex::~recursive_timed_mutex() { lock_guard<mutex> l(__m_); }
void recursive_timed_mutex::lock() {
    __thread_id me = this_thread::get_id(); unique_lock<mutex> l(__m_);
    if (me == __id_) { if (__count_ == ~size_t(0)) check(EAGAIN, "recursive_timed_mutex lock limit reached"); ++__count_; return; }
    while (__count_) __cv_.wait(l);
    __count_ = 1; __id_ = me;
}
bool recursive_timed_mutex::try_lock() noexcept {
    __thread_id me = this_thread::get_id(); unique_lock<mutex> l(__m_, try_to_lock);
    if (!l.owns_lock() || (__count_ && me != __id_) || __count_ == ~size_t(0)) return false;
    ++__count_; __id_ = me; return true;
}
void recursive_timed_mutex::unlock() noexcept { unique_lock<mutex> l(__m_); if (--__count_ == 0) { __id_ = __thread_id(); l.unlock(); __cv_.notify_one(); } }

// One writer or many readers. A writer that has announced itself keeps new readers out, waits at gate 2 for the last reader.
__shared_mutex_base::__shared_mutex_base() : __state_(0) {}
void __shared_mutex_base::lock() {
    unique_lock<mutex> l(__mut_); while (__state_ & __write_entered_) __gate1_.wait(l);
    __state_ |= __write_entered_; while (__state_ & __n_readers_) __gate2_.wait(l);
}
bool __shared_mutex_base::try_lock() { unique_lock<mutex> l(__mut_); if (__state_) return false; __state_ = __write_entered_; return true; }
void __shared_mutex_base::unlock() { lock_guard<mutex> l(__mut_); __state_ = 0; __gate1_.notify_all(); }
void __shared_mutex_base::lock_shared() { unique_lock<mutex> l(__mut_); while ((__state_ & __write_entered_) || __state_ == __n_readers_) __gate1_.wait(l); ++__state_; }
bool __shared_mutex_base::try_lock_shared() { unique_lock<mutex> l(__mut_); if ((__state_ & __write_entered_) || __state_ == __n_readers_) return false; ++__state_; return true; }
void __shared_mutex_base::unlock_shared() {
    lock_guard<mutex> l(__mut_); unsigned readers = (__state_ & __n_readers_) - 1; __state_ = (__state_ & __write_entered_) | readers;
    if (__state_ & __write_entered_) { if (!readers) __gate2_.notify_one(); } else if (readers == __n_readers_ - 1) __gate1_.notify_one();
}
shared_timed_mutex::shared_timed_mutex() {}
void shared_timed_mutex::lock() { __base_.lock(); }
bool shared_timed_mutex::try_lock() { return __base_.try_lock(); }
void shared_timed_mutex::unlock() { __base_.unlock(); }
void shared_timed_mutex::lock_shared() { __base_.lock_shared(); }
bool shared_timed_mutex::try_lock_shared() { return __base_.try_lock_shared(); }
void shared_timed_mutex::unlock_shared() { __base_.unlock_shared(); }

// std::call_once: if the function throws, the next caller tries again
static pthread_mutex_t once_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t once_done = PTHREAD_COND_INITIALIZER;
void __call_once(volatile once_flag::_State_type &flag, void *arg, void (*f)(void *)) {
    auto set = [&flag](once_flag::_State_type v) { pthread_mutex_lock(&once_lock); __atomic_store_n(&flag, v, __ATOMIC_RELEASE); pthread_mutex_unlock(&once_lock); pthread_cond_broadcast(&once_done); };
    pthread_mutex_lock(&once_lock);
    while (flag == once_flag::_Pending) pthread_cond_wait(&once_done, &once_lock);
    bool mine = flag == once_flag::_Unset; if (mine) flag = once_flag::_Pending;
    pthread_mutex_unlock(&once_lock);
    if (!mine) return;
    try { f(arg); } catch (...) { set(once_flag::_Unset); throw; }
    set(once_flag::_Complete);
}

// ---- threads
class __thread_struct_imp {
    vector<__assoc_sub_state *> states; vector<pair<condition_variable *, mutex *>> notify;
public:
    ~__thread_struct_imp() {
        synkit_thread_dtors();                                                // thread_local objects end before anybody hears of it
        for (auto &n : notify) { n.second->unlock(); n.first->notify_all(); }
        for (auto *s : states) { s->__make_ready(); s->__release_shared(); }
    }
    void add(condition_variable *c, mutex *m) { notify.push_back({c, m}); }
    void add(__assoc_sub_state *s) { states.push_back(s); s->__add_shared(); }
};
__thread_struct::__thread_struct() : __p_(new __thread_struct_imp) {}
__thread_struct::~__thread_struct() { delete __p_; }
void __thread_struct::notify_all_at_thread_exit(condition_variable *c, mutex *m) { __p_->add(c, m); }
void __thread_struct::__make_ready_at_thread_exit(__assoc_sub_state *s) { __p_->add(s); }
template class __thread_specific_ptr<__thread_struct>;
__thread_specific_ptr<__thread_struct> &__thread_local_data() { static auto *p = new __thread_specific_ptr<__thread_struct>; return *p; }
static __thread_struct *here() { auto &p = __thread_local_data(); if (!p.get()) p.set_pointer(new __thread_struct); return p.get(); }  // main has none yet
void notify_all_at_thread_exit(condition_variable &c, unique_lock<mutex> l) { here()->notify_all_at_thread_exit(&c, l.mutex()); l.release(); }

thread::~thread() { if (joinable()) terminate(); }
void thread::join() { int e = EINVAL; if (joinable()) { e = pthread_join(__t_, nullptr); if (!e) __t_ = _LIBCPP_NULL_THREAD; } check(e, "thread::join failed"); }
void thread::detach() { int e = EINVAL; if (joinable()) { e = pthread_detach(__t_); if (!e) __t_ = _LIBCPP_NULL_THREAD; } check(e, "thread::detach failed"); }
unsigned thread::hardware_concurrency() noexcept { long n = sysconf(_SC_NPROCESSORS_ONLN); return n < 0 ? 0 : n; }
namespace this_thread { void sleep_for(const chrono::nanoseconds &ns) { if (ns > chrono::nanoseconds::zero()) __libcpp_thread_sleep_for(ns); } }

// ---- futures
future_error::future_error(error_code e) : logic_error(e.message()), __ec_(e) {}
future_error::~future_error() noexcept {}
void __assoc_sub_state::__on_zero_shared() noexcept { delete this; }
void __assoc_sub_state::__make_ready() { lock_guard<mutex> l(__mut_); __state_ |= ready; __cv_.notify_all(); }
void __assoc_sub_state::set_value() { lock_guard<mutex> l(__mut_); if (__has_value()) __throw_future_error(future_errc::promise_already_satisfied); __state_ |= __constructed | ready; __cv_.notify_all(); }
void __assoc_sub_state::set_value_at_thread_exit() { lock_guard<mutex> l(__mut_); if (__has_value()) __throw_future_error(future_errc::promise_already_satisfied); __state_ |= __constructed; here()->__make_ready_at_thread_exit(this); }
void __assoc_sub_state::set_exception(exception_ptr p) { lock_guard<mutex> l(__mut_); if (__has_value()) __throw_future_error(future_errc::promise_already_satisfied); __exception_ = p; __state_ |= ready; __cv_.notify_all(); }
void __assoc_sub_state::set_exception_at_thread_exit(exception_ptr p) { lock_guard<mutex> l(__mut_); if (__has_value()) __throw_future_error(future_errc::promise_already_satisfied); __exception_ = p; here()->__make_ready_at_thread_exit(this); }
void __assoc_sub_state::__sub_wait(unique_lock<mutex> &l) {
    if (__is_ready()) return;
    if (__state_ & deferred) { __state_ &= ~deferred; l.unlock(); __execute(); l.lock(); }     // std::launch::deferred: it runs now
    else while (!__is_ready()) __cv_.wait(l);
}
void __assoc_sub_state::wait() { unique_lock<mutex> l(__mut_); __sub_wait(l); }
void __assoc_sub_state::copy() { unique_lock<mutex> l(__mut_); __sub_wait(l); if (__exception_ != nullptr) rethrow_exception(__exception_); }
void __assoc_sub_state::__execute() { __throw_future_error(future_errc::no_state); }

future<void>::future(__assoc_sub_state *s) : __state_(s) { s->__attach_future(); }
future<void>::~future() { if (__state_) __state_->__release_shared(); }
void future<void>::get() { future<void> last; last.swap(*this); last.__state_->copy(); }
promise<void>::promise() : __state_(new __assoc_sub_state) {}
promise<void>::~promise() {
    if (!__state_) return;
    if (!__state_->__has_value() && __state_->use_count() > 1) __state_->set_exception(make_exception_ptr(future_error(future_errc::broken_promise)));
    __state_->__release_shared();
}
static __assoc_sub_state *need(__assoc_sub_state *s) { if (!s) __throw_future_error(future_errc::no_state); return s; }
future<void> promise<void>::get_future() { return future<void>(need(__state_)); }
void promise<void>::set_value() { need(__state_)->set_value(); }
void promise<void>::set_exception(exception_ptr p) { need(__state_)->set_exception(p); }
void promise<void>::set_value_at_thread_exit() { need(__state_)->set_value_at_thread_exit(); }
void promise<void>::set_exception_at_thread_exit(exception_ptr p) { need(__state_)->set_exception_at_thread_exit(p); }
shared_future<void>::~shared_future() { if (__state_) __state_->__release_shared(); }
shared_future<void> &shared_future<void>::operator=(const shared_future &o) { if (o.__state_) o.__state_->__add_shared(); if (__state_) __state_->__release_shared(); __state_ = o.__state_; return *this; }
_LIBCPP_END_EXPLICIT_ABI_ANNOTATIONS
_LIBCPP_END_NAMESPACE_STD
