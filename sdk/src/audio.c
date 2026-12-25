/* SPDX-License-Identifier: MIT
   The layout of the parameter and status blocks was found by watching which values the unit's own player passes and how
   they change while playing. */
#include "synkit/audio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
int snd_pcm_open(void **, int card, int device, int mode);
int snd_pcm_plugin_params(void *, void *);
int snd_pcm_plugin_setup(void *, void *);
int snd_pcm_plugin_prepare(void *, int);
int snd_pcm_plugin_status(void *, void *);
int snd_pcm_plugin_write(void *, const void *, int);
int snd_pcm_plugin_playback_drain(void *);
int snd_pcm_plugin_flush(void *, int);
int snd_pcm_close(void *);
enum { WORDS = 300, MODE = 1, INTERLEAVED = 6, FORMAT = 7, RATE = 8, VOICES = 9, START = 118, STOP = 119, FRAG = 122, FRAGS_MIN = 123, FRAGS_MAX = 124,
       GOT_FRAG = 114, GOT_FRAGS = 115 };
enum { STATE = 2, PLAYED = 3, PREPARED = 2, RUNNING = 3, BROKE_OFF = 4 };
struct synkit_audio { void *pcm; int channels, size, frags, fill, dropouts; unsigned written; float volume, wanted; short *buf; };

static int state(synkit_audio *a, unsigned *played) {
    int s[WORDS]; memset(s, 0, sizeof s);
    if (snd_pcm_plugin_status(a->pcm, s) != 0) return 0;
    if (played) *played = (unsigned)s[PLAYED];
    return s[STATE];
}
static int prepare(synkit_audio *a) { a->written = 0; return snd_pcm_plugin_prepare(a->pcm, 0); }

synkit_audio *synkit_audio_open_with(const synkit_audio_options *o) {
    if (!o || o->rate < 8000 || o->rate > 48000 || o->channels < 1 || o->channels > 2 || o->latency_ms < 0) return 0;
    int ms = !o->latency_ms ? 200 : o->latency_ms < 50 ? 50 : o->latency_ms > 1000 ? 1000 : o->latency_ms;
    synkit_audio *a = calloc(1, sizeof *a);
    if (!a) return 0;
    if (snd_pcm_open(&a->pcm, 1, 1, 1) != 0) { printf("synkit: no sound card\n"); free(a); return 0; }
    int p[WORDS], got[WORDS];
    memset(p, 0, sizeof p); memset(got, 0, sizeof got);
    p[MODE] = 1; p[INTERLEAVED] = 1; p[FORMAT] = 4 /* 16 bit, little endian */; p[RATE] = o->rate; p[VOICES] = o->channels;
    p[START] = 2 /* when the buffer is full */; p[STOP] = 1; p[FRAG] = 4096; p[FRAGS_MIN] = 1;
    p[FRAGS_MAX] = (ms + 8) / 16 - 2;                    /* pieces of 16 ms (some rates 20); the card adds one to this, buf is another */
    a->channels = o->channels; a->volume = a->wanted = 1;
    if (snd_pcm_plugin_params(a->pcm, p) == 0 && prepare(a) == 0 && snd_pcm_plugin_setup(a->pcm, got) == 0
        && got[GOT_FRAG] > 0 && got[GOT_FRAG] <= 65536 && got[GOT_FRAG] % (2 * o->channels) == 0 && got[GOT_FRAGS] > 0 && (a->buf = malloc(got[GOT_FRAG]))) {
        a->size = got[GOT_FRAG]; a->frags = got[GOT_FRAGS];
        return a;
    }
    printf("synkit: the sound card refused %d Hz, %d channels\n", o->rate, o->channels);
    snd_pcm_close(a->pcm); free(a);
    return 0;
}
synkit_audio *synkit_audio_open(int rate, int channels) { synkit_audio_options o = {rate, channels, 0}; return synkit_audio_open_with(&o); }

static int put(synkit_audio *a) {                            /* one full piece to the card */
    int samples = a->size / 2;
    float to = synkit_audio_interrupted() ? 0 : a->wanted, step = (to - a->volume) / samples;
    if (a->volume != 1 || to != 1)                       /* changes glide over one piece: no clicks */
        for (int i = 0; i < samples; i++) a->buf[i] = (short)(a->buf[i] * (a->volume + step * i));
    a->volume = to;
    a->fill = 0;
    int r = snd_pcm_plugin_write(a->pcm, a->buf, a->size), s = 0;
    /* a busy unit sometimes says "try again" although we asked it to wait for room: wait here, two seconds at most */
    for (int i = 0; r != a->size && r <= 0 && (s = state(a, 0)) == RUNNING && i < 400; i++) { usleep(5000); r = snd_pcm_plugin_write(a->pcm, a->buf, a->size); }
    if (r != a->size) {
        if (s == RUNNING || s == PREPARED) return -1;
        if (s == BROKE_OFF) a->dropouts++;
        if (prepare(a) != 0 || snd_pcm_plugin_write(a->pcm, a->buf, a->size) != a->size) return -1;
    }
    a->written += a->size;
    return 0;
}
static int feed(synkit_audio *a, const short *s, const float *f, int frames) {
    if (!a || frames < 0) return -1;
    int left = frames * a->channels;
    while (left > 0) {
        int have = a->fill / 2, n = a->size / 2 - have;
        if (n > left) n = left;
        if (s) { memcpy(a->buf + have, s, n * 2); s += n; }
        else for (int i = 0; i < n; i++) { float v = *f++; a->buf[have + i] = v >= 1 ? 32767 : v <= -1 ? -32767 : v == v ? (short)(v * 32767) : 0; }
        a->fill += n * 2; left -= n;
        if (a->fill == a->size && put(a)) return -1;
    }
    return frames;
}
int synkit_audio_write(synkit_audio *a, const short *samples, int frames) { return samples ? feed(a, samples, 0, frames) : -1; }
int synkit_audio_write_float(synkit_audio *a, const float *samples, int frames) { return samples ? feed(a, 0, samples, frames) : -1; }

static int waiting(synkit_audio *a) {                        /* bytes in the card's buffer */
    unsigned played = 0;
    int s = state(a, &played), n = s == RUNNING ? (int)(a->written - played) : s == PREPARED ? (int)a->written : 0;
    return n < 0 ? 0 : n;
}
int synkit_audio_delay(synkit_audio *a) { return a ? (waiting(a) + a->fill) / 2 / a->channels : 0; }
int synkit_audio_room(synkit_audio *a) {
    if (!a) return 0;
    int free_pieces = a->frags - (waiting(a) + a->size - 1) / a->size;
    if (free_pieces < 0) free_pieces = 0;
    return (free_pieces * a->size + a->size - a->fill) / 2 / a->channels - 1;
}
int synkit_audio_dropouts(synkit_audio *a) { return a ? a->dropouts : 0; }
void synkit_audio_volume(synkit_audio *a, float v) { if (a) a->wanted = v >= 1 ? 1 : v > 0 ? v : 0; }
int synkit_audio_drain(synkit_audio *a) {
    if (!a) return -1;
    if (a->fill) { memset((char *)a->buf + a->fill, 0, a->size - a->fill); if (put(a)) return -1; }     /* whole pieces only */
    if (!a->written) return 0;
    int r = snd_pcm_plugin_flush(a->pcm, 0);             /* the names are what they are: "flush" plays out ... */
    return prepare(a) == 0 && r == 0 ? 0 : -1;
}
int synkit_audio_stop(synkit_audio *a) {
    if (!a) return -1;
    a->fill = 0;
    int r = snd_pcm_plugin_playback_drain(a->pcm);       /* ... and "drain" throws away */
    return prepare(a) == 0 && r == 0 ? 0 : -1;
}
void synkit_audio_close(synkit_audio *a) {
    if (!a) return;
    synkit_audio_drain(a);
    snd_pcm_close(a->pcm); free(a->buf); free(a);
}
