/* SPDX-License-Identifier: MIT - what the compiler expects for `thread_local` / `__thread` (the unit has no support of its own),
 * and a larger default stack for threads. */
#include <errno.h>
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct Var { size_t size, align; uintptr_t index; const void *start; };       /* made by the compiler for each variable */
struct Dtor { void (*f)(void *); void *arg; struct Dtor *next; };
struct Thread { struct Dtor *dtors; size_t n; void **vars; };

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static pthread_key_t key;
static uintptr_t count;
static int have_key;

static void run_dtors(struct Thread *t) { while (t->dtors) { struct Dtor d = *t->dtors; free(t->dtors); t->dtors = d.next; d.f(d.arg); } }
/* also called before a thread's std::...at_thread_exit work, and at exit() for the thread that calls it */
void synkit_thread_dtors(void) { struct Thread *t = have_key ? pthread_getspecific(key) : 0; if (t) run_dtors(t); }
static void thread_end(void *p) {
    struct Thread *t = p;
    pthread_setspecific(key, t);                              /* the destructors may still use the variables */
    run_dtors(t);
    pthread_setspecific(key, 0);
    for (size_t i = 0; i < t->n; i++) if (t->vars[i]) free(((void **)t->vars[i])[-1]);
    free(t->vars); free(t);
}
static void init(void) { if (pthread_key_create(&key, thread_end)) abort(); have_key = 1; atexit(synkit_thread_dtors); }
static struct Thread *self(void) {
    pthread_once(&once, init);
    struct Thread *t = pthread_getspecific(key);
    if (!t) { t = calloc(1, sizeof *t); if (!t || pthread_setspecific(key, t)) abort(); }
    return t;
}
void *__emutls_get_address(struct Var *v) {
    uintptr_t i = __atomic_load_n(&v->index, __ATOMIC_ACQUIRE);
    if (!i) {
        pthread_mutex_lock(&lock);
        if (!(i = v->index)) { i = ++count; __atomic_store_n(&v->index, i, __ATOMIC_RELEASE); }
        pthread_mutex_unlock(&lock);
    }
    struct Thread *t = self();
    if (i > t->n) {
        size_t n = i + 15; void **p = realloc(t->vars, n * sizeof *p); if (!p) abort();
        memset(p + t->n, 0, (n - t->n) * sizeof *p); t->vars = p; t->n = n;
    }
    void **slot = &t->vars[i - 1];
    if (!*slot) {
        size_t align = v->align < sizeof(void *) ? sizeof(void *) : v->align;
        char *raw = malloc(v->size + align + sizeof(void *)); if (!raw) abort();
        char *p = (char *)(((uintptr_t)raw + sizeof(void *) + align - 1) & ~(uintptr_t)(align - 1));
        ((void **)p)[-1] = raw;
        if (v->start) memcpy(p, v->start, v->size); else memset(p, 0, v->size);
        *slot = p;
    }
    return *slot;
}
int __cxa_thread_atexit(void (*f)(void *), void *arg, void *dso) {
    (void)dso; struct Thread *t = self(); struct Dtor *d = malloc(sizeof *d); if (!d) return -1;
    d->f = f; d->arg = arg; d->next = t->dtors; t->dtors = d; return 0;
}

/* The unit gives a thread 128 KB of stack. Programs written for other systems need more; the linker sends their calls here
 * (--wrap). Memory is only taken when it is used. A program that sets a size itself gets that size. */
int __real_pthread_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
int __wrap_pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *arg) {
    pthread_attr_t own; size_t size = 0;
    if (a) { if (pthread_attr_getstacksize(a, &size) || size) return __real_pthread_create(t, a, f, arg); own = *a; }
    else pthread_attr_init(&own);
    pthread_attr_setstacksize(&own, 512 * 1024);
    return __real_pthread_create(t, &own, f, arg);
}
