/* SPDX-License-Identifier: MIT - the car's signals by name, see synkit/signals.h */
#include <synkit/signals.h>
#include <synkit/can.h>
#include "signals.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct Value { double v; char known, wanted; } *values;          /* one per signal, from the first watch on */
static char *watched;                                                   /* one per message */
static unsigned changes;
static synkit_signal_fn tell; static void *tell_user;

static double field(const struct Signal *s, const unsigned char *d) {
    d += s->at;
    float f; double g; short h; int i;
    switch (s->kind) {
        case 'B': return d[0];
        case 'b': return (signed char)d[0];
        case 'H': return (unsigned)(d[0] | d[1] << 8);
        case 's': h = (short)(d[0] | d[1] << 8); return h;
        case 'h': return (unsigned)(d[0] << 8 | d[1]);
        case 'I': return (unsigned)d[0] | (unsigned)d[1] << 8 | (unsigned)d[2] << 16 | (unsigned)d[3] << 24;
        case 'i': return (unsigned)d[3] | (unsigned)d[2] << 8 | (unsigned)d[1] << 16 | (unsigned)d[0] << 24;
        case 'l': memcpy(&i, d, 4); return i;
        case 'f': memcpy(&f, d, 4); return f;
        case 'd': memcpy(&g, d, 8); return g;
    }
    return 0;
}
static void got(int bus, int id, const void *data, unsigned size, void *user) {
    const struct Message *m = user; const unsigned char *d = data;
    if (size < (unsigned)m->size || size > (unsigned)m->size + 7) return;     /* another firmware: rather nothing than nonsense */
    for (int i = m->first; i < m->first + m->count; i++) {
        const struct Signal *s = &synkit_signals[i];
        if (s->sent == 1 && !(d[s->flag_at] >> s->flag_bit & 1)) continue;    /* not in this message: the last value stays */
        double v = field(s, d);
        if (s->sent == 2 && v == s->absent) continue;
        if (v != v) continue;
        if (s->mask) v = (unsigned)v >> s->shift & s->mask;
        pthread_mutex_lock(&lock);
        struct Value *x = &values[i]; int now = x->wanted && (!x->known || x->v != v);
        x->v = v; x->known = 1; if (now) changes++;
        synkit_signal_fn fn = now ? tell : 0; void *u = tell_user;
        pthread_mutex_unlock(&lock);
        if (fn) fn(s->name, id, v, u);
    }
    (void)bus;
}
/* does signal i, of message m, have this name? */
static int is(const char *name, int i, const struct Message *m) {
    const char *at = strchr(name, '@'); size_t n = at ? (size_t)(at - name) : strlen(name);
    return !strncmp(synkit_signals[i].name, name, n) && !synkit_signals[i].name[n] && (!at || strtol(at + 1, 0, 16) == m->id);
}
int synkit_signal_watch(const char *name) {
    int found = 0, all; if (!name) return -1;
    all = !strcmp(name, "*");
    pthread_mutex_lock(&lock);
    if (!values) { values = calloc((size_t)synkit_signal_total + 1, sizeof *values); watched = calloc((size_t)synkit_message_count + 1, 1); }
    int ok = values && watched;
    pthread_mutex_unlock(&lock);
    for (int k = 0; ok && k < synkit_message_count; k++) {
        const struct Message *m = &synkit_messages[k]; int here = 0;
        pthread_mutex_lock(&lock);
        for (int i = m->first; i < m->first + m->count; i++) if (all || is(name, i, m)) { here++; values[i].wanted = 1; if (values[i].known) changes++; }
        int ask = here && !watched[k]; if (ask) watched[k] = 1;
        pthread_mutex_unlock(&lock);
        if (ask && synkit_can_watch(m->bus, m->id, SYNKIT_CAN_ON_CHANGE, got, (void *)m)) { watched[k] = 0; here = 0; }
        found += here;
    }
    return found ? found : -1;
}
double synkit_signal(const char *name, double unknown) {
    double r = unknown; if (!name) return r;
    pthread_mutex_lock(&lock);
    for (int k = 0, done = 0; values && k < synkit_message_count && !done; k++) {
        const struct Message *m = &synkit_messages[k]; if (!watched[k]) continue;
        for (int i = m->first; i < m->first + m->count; i++) if (values[i].known && is(name, i, m)) { r = values[i].v; done = 1; break; }
    }
    pthread_mutex_unlock(&lock);
    return r;
}
unsigned synkit_signal_changes(void) { pthread_mutex_lock(&lock); unsigned r = changes; pthread_mutex_unlock(&lock); return r; }
void synkit_signal_on_change(synkit_signal_fn fn, void *user) { pthread_mutex_lock(&lock); tell = fn; tell_user = user; pthread_mutex_unlock(&lock); }
int synkit_signal_count(void) { return synkit_signal_total; }
const char *synkit_signal_name(int i) { return i >= 0 && i < synkit_signal_total ? synkit_signals[i].name : ""; }
int synkit_signal_message(int i) { for (int k = 0; k < synkit_message_count; k++) if (i >= synkit_messages[k].first && i < synkit_messages[k].first + synkit_messages[k].count) return synkit_messages[k].id; return 0; }
