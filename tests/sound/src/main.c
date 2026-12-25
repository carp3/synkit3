/* SPDX-License-Identifier: MIT - exercises synkit/audio.h: about five seconds of sound with gaps, then PASS or FAIL */
#include <math.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include <synkit/audio.h>
#include <synkit/synkit.h>
static int bad;
#define CHECK(e) do { if (!(e)) { bad++; printf("FAILED line %d: %s\n", __LINE__, #e); } } while (0)
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
static float block[4800 * 2];
static short whole[4800 * 2];
/* seconds of a tone: left at hz, right one and a half times that */
static int tone(synkit_audio *a, int rate, int channels, float hz, float seconds, int as_float) {
    static int at; int left = (int)(rate * seconds);
    while (left > 0) {
        int n = left < 480 ? left : 480;
        for (int i = 0; i < n; i++, at++) for (int c = 0; c < channels; c++) {
            float v = 0.3f * sinf(6.2831853f * hz * (c ? 1.5f : 1.0f) * (float)(at % rate) / (float)rate);
            block[i * channels + c] = v; whole[i * channels + c] = (short)(v * 32767);
        }
        int r = as_float ? synkit_audio_write_float(a, block, n) : synkit_audio_write(a, whole, n);
        if (r != n) return -1;
        left -= n;
    }
    return 0;
}
int main(void) {
    CHECK(!synkit_audio_open(4000, 2) && !synkit_audio_open(48000, 3) && !synkit_audio_open_with(0));
    synkit_audio *a = synkit_audio_open(48000, 2);
    if (!a) return 1;
    int room = synkit_audio_room(a);
    CHECK(room > 48000 * 0.15 && room < 48000 * 0.3 && synkit_audio_delay(a) == 0);
    double t = now();
    CHECK(tone(a, 48000, 2, 440, 1.0f, 0) == 0);                                        /* 1: 440/660 Hz, one second */
    int delay = synkit_audio_delay(a); double spent = now() - t;
    printf("room %d frames; after 1 s of sound: %.2f s passed, %d frames waiting\n", room, spent, delay);
    CHECK(delay > 48000 * 0.1 && delay < 48000 * 0.3 && spent > 0.6 && spent < 1.1);
    CHECK(synkit_audio_drain(a) == 0 && synkit_audio_delay(a) == 0 && now() - t > 0.85 && now() - t < 1.4);
    usleep(300000);
    synkit_audio_volume(a, 0.25f);
    CHECK(tone(a, 48000, 2, 440, 0.5f, 1) == 0 && synkit_audio_drain(a) == 0);              /* 2: a quarter as loud, half a second */
    usleep(300000);
    synkit_audio_volume(a, 1);
    CHECK(tone(a, 48000, 2, 440, 0.05f, 0) == 0 && synkit_audio_drain(a) == 0);             /* 3: shorter than the buffer */
    usleep(300000);
    CHECK(tone(a, 48000, 2, 440, 0.5f, 0) == 0); t = now(); CHECK(synkit_audio_stop(a) == 0 && now() - t < 0.2 && synkit_audio_delay(a) == 0);   /* 4: cut */
    CHECK(synkit_audio_dropouts(a) == 0);
    usleep(300000);
    CHECK(tone(a, 48000, 2, 440, 0.4f, 0) == 0); usleep(600000); CHECK(tone(a, 48000, 2, 440, 0.4f, 0) == 0);     /* 5: too slow, goes on */
    printf("dropouts %d\n", synkit_audio_dropouts(a));
    CHECK(synkit_audio_dropouts(a) == 1);
    synkit_audio_close(a);
    synkit_audio_options game = {22050, 1, 60};
    a = synkit_audio_open_with(&game);                                                       /* 6: mono, other rate, short latency */
    CHECK(a && synkit_audio_room(a) <= 22050 * 0.085);
    if (a) { CHECK(tone(a, 22050, 1, 440, 0.5f, 0) == 0 && synkit_audio_dropouts(a) == 0); synkit_audio_close(a); }
    printf(bad ? "FAIL %d\n" : "PASS\n", bad);
    return bad != 0;
}
