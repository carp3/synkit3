// SPDX-License-Identifier: MIT
// Listens to items that the unit's services publish and to CAN messages. Read-only towards the car by design. It sends
// messages in three places only: to VS_CANShadow, which messages we want to hear (docs/can.md), to the unit's audio manager,
// to ask for the speakers (docs/audio.md), and to its camera program, to show the camera without reverse gear. The framework library is opened at run time, so a program still starts
// on a firmware without it. Interface worked out by experiment (names and call order), see docs/car-data.md.
#include "synkit/audio.h"
#include "countries.h"
#include "synkit/camera.h"
#include "synkit/can.h"
#include "synkit/synkit.h"
#include "screen.h"
#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

namespace {
struct Callback { void *const *table; unsigned buffer[4]; };       // what the framework expects as a callback object
typedef int (*Simple)(const char *, Callback *, Callback *, unsigned);
typedef int (*Subscribe)(void *, const char *, Callback *);
typedef unsigned (*Length)(void *);
typedef int (*Data)(void *, void *, unsigned, int);
typedef const char *(*Source)(void *);
typedef unsigned (*Command)(void *);
typedef int (*Attach)(void *, const char *, unsigned, Callback *, void *);
typedef void *(*Open)(const char *);
typedef int (*Send)(void *, const char *, unsigned, unsigned, const void *);
typedef int (*Close)(void *);
struct { Simple run; Subscribe subscribe; Length length; Data data; Source source; Command command; Attach attach; Open open; Send send; Close close; } fw;

pthread_mutex_t lock;
bool started, have_lock, listening;
const synkit_car NOTHING = {0, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, SYNKIT_TEMPERATURE_UNKNOWN, {-1, -1, -1, -1, -1, -1, -1, -1}, 0, 0, 0, -1, -1, -1, -1, -1, -1, "", "", "", 0};
synkit_car now = NOTHING;
char app[40];
void need_lock() { if (!have_lock) { pthread_mutex_init(&lock, 0); have_lock = true; } }
double seconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
// A short message to one of the unit's services. Framework names, not files: nothing is created.
int send(const char *to, unsigned command, unsigned size, const void *data, const char *from = app) {
    void *h = fw.open(to);
    if (!h) return -1;
    int r = fw.send(h, from, command, size, data);
    fw.close(h);
    return r;
}

const int MAX = 32, OWN_ITEMS = 10;                         // the app's, and the ones of synkit_car_start
struct Item { const char *name; synkit_watch_fn fn; void *user; } items[MAX + OWN_ITEMS];
int count;

int num(const unsigned char *b, unsigned n) { unsigned v = 0; for (unsigned i = 0; i < n && i < 4; i++) v |= (unsigned)b[i] << 8 * i; return (int)v; }
template <class F> void change(F f) {
    pthread_mutex_lock(&lock);
    synkit_car old = now; f(now);
    if (memcmp(&old, &now, sizeof old)) now.changes++;
    pthread_mutex_unlock(&lock);
}
// A message with another size than the known one means another firmware: say "unknown" rather than guess.
void on_gear(const char *, const void *d, unsigned n, void *) { int v = n == 4 ? num((const unsigned char *)d, 4) : -1; change([v](synkit_car &c) { c.reverse = v == 0 || v == 1 ? v : SYNKIT_UNKNOWN; }); }
void on_ignition(const char *, const void *d, unsigned n, void *) { int v = n == 4 ? num((const unsigned char *)d, 4) : -1; change([v](synkit_car &c) { c.ignition = v >= 0 && v <= 2 ? v : SYNKIT_UNKNOWN; }); }
void on_restriction(const char *, const void *d, unsigned n, void *) { int v = n == 1 ? *(const unsigned char *)d : -1; change([v](synkit_car &c) { c.driver_restricted = v == 0 || v == 1 ? v : SYNKIT_UNKNOWN; }); }
void on_clock(const char *, const void *d, unsigned n, void *) {
    const unsigned char *b = (const unsigned char *)d;
    if (n != 8 || b[2] < 1 || b[2] > 12 || b[3] < 1 || b[3] > 31 || b[4] > 23 || b[5] > 59 || b[6] > 60) return;
    change([b](synkit_car &c) { c.year = num(b, 2); c.month = b[2]; c.day = b[3]; c.hour = b[4]; c.minute = b[5]; c.second = b[6]; });
}

// 20 bytes: what the display shows (1 day and 2 night when the driver chose it, 3 day and 4 night when automatic, 0 not known
// yet), dim level, brightness setting, automatic dimming possible, and on
void on_dimming(const char *, const void *d, unsigned n, void *) { int v = n == 20 ? num((const unsigned char *)d, 4) : 0; change([v](synkit_car &c) { c.night = v >= 1 && v <= 4 ? v % 2 == 0 : SYNKIT_UNKNOWN; }); }
void on_distance_unit(const char *, const void *d, unsigned n, void *) { int v = n == 1 ? *(const unsigned char *)d : -1; change([v](synkit_car &c) { c.miles = v == 0 || v == 1 ? v : SYNKIT_UNKNOWN; }); }
void on_language(const char *, const void *d, unsigned n, void *) {
    static const struct { unsigned char number; char name[6]; } NAMES[] = {{2, "en-GB"}, {3, "en-US"}, {4, "de-DE"}, {5, "it-IT"}, {6, "fr-FR"}, {7, "fr-CA"},
        {8, "es-ES"}, {9, "es-MX"}, {10, "tr-TR"}, {11, "ru-RU"}, {12, "nl-NL"}, {14, "pl-PL"}, {15, "cs-CZ"}, {18, "sv-SE"}, {19, "da-DK"}, {20, "nb-NO"},
        {21, "fi-FI"}, {22, "pt-PT"}, {23, "pt-BR"}, {24, "ja-JP"}, {25, "en-AU"}, {26, "ko-KR"}, {27, "zh-CN"}, {28, "zh-TW"}, {29, "ar-SA"}, {31, "th-TH"}, {32, "en-IN"}};
    const char *name = "";
    for (auto &x : NAMES) if (n == 1 && x.number == *(const unsigned char *)d) name = x.name;
    change([name](synkit_car &c) { memset(c.language, 0, sizeof c.language); strcpy(c.language, name); });
}
void on_vehicle_name(const char *, const void *d, unsigned n, void *) {
    char name[sizeof now.vehicle_name] = ""; const char *b = (const char *)d; unsigned k = 0;
    if (n == 43) for (unsigned i = 0; i < n && b[i]; i++) if (k || b[i] != ' ') name[k++] = b[i];       // it begins with a space
    while (k && name[k - 1] == ' ') name[--k] = 0;
    change([&](synkit_car &c) { memcpy(c.vehicle_name, name, sizeof name); });
}
// The unit writes it to a text file when it starts: "export COUNTRY=474d", two letters as hexadecimal numbers
void read_country() {
    char line[128], code[4] = ""; unsigned v = 0;
    FILE *f = fopen("/tmp/ExportRegion.txt", "r");
    if (!f) return;
    while (fgets(line, sizeof line, f)) if (sscanf(line, "export COUNTRY=%x", &v) == 1) break;
    fclose(f);
    if (v >> 8 == '2' || v >> 8 == '3' || v >> 8 == '7' || v == 0x2020) v = 'U' << 8 | 'S';              // US forces and authorities
    for (const char *p = COUNTRIES; *p; p += 5) if ((unsigned)(p[0] << 8 | p[1]) == v) { code[0] = p[2]; code[1] = p[3]; break; }
    change([&](synkit_car &c) { memcpy(c.country, code, sizeof code); });
}

double position_time, speed_time;
// Once a second: whole degrees and their fraction, both negative in the south and west; at 32 unknown; heading; ...; at 48
// the compass direction. All zeros instead of the coordinates means that there is no position.
void on_position(const char *, const void *d, unsigned n, void *) {
    const unsigned char *b = (const unsigned char *)d;
    double lat = 0, lon = 0; int heading = -1, compass = -1;
    if (n == 56) {
        memcpy(&lat, b + 8, 8); memcpy(&lon, b + 24, 8);
        lat += num(b, 4); lon += num(b + 16, 4); heading = num(b + 36, 4); compass = num(b + 48, 4);
    }
    bool ok = n == 56 && (lat != 0 || lon != 0) && lat >= -90 && lat <= 90 && lon >= -180 && lon <= 180;
    change([=](synkit_car &c) {
        position_time = seconds();
        c.position_known = ok; c.latitude = ok ? lat : 0; c.longitude = ok ? lon : 0;
        c.heading = ok && heading >= 0 && heading <= 360 ? heading % 360 : SYNKIT_UNKNOWN;
        c.compass = ok && compass >= 0 && compass <= 7 ? compass : SYNKIT_UNKNOWN;
    });
}

// The speakers. Every source of the unit's audio manager belongs to one fixed program of Ford's; there is none for others.
// 0x71 belongs to the audio test program that is always running. It agrees to the connection and stays quiet, but it only
// confirms tests of its own; without a confirmation the manager gives up after ten seconds, so that is sent here.
enum { ASK = 0x10, CONFIRM = 0x12, GIVE_BACK = 0x20 };
bool wanted, granted, interrupted, source_seen;               // wanted: the app asked and has not given them back
int speakers_message(unsigned command) { unsigned m[5] = {SYNKIT_SOURCE_APP, 2, 0, 0, 0}; return send("AudioSrv_QUEUE", command, sizeof m, m) == 0 ? 0 : -1; }
bool interrupting(int source) { return (source >= 0x40 && source <= 0x47) || source == SYNKIT_SOURCE_VOICE || source == 0x51; }    // calls, voice
void on_source(const char *, const void *d, unsigned n, void *) {
    int v = n == 12 ? num((const unsigned char *)d, 4) : -1, say = 0;
    change([&](synkit_car &c) {
        c.audio_source = v;
        if (v == SYNKIT_SOURCE_APP) {
            if (wanted) { granted = true; interrupted = false; say = CONFIRM; }
            else if (!source_seen) say = GIVE_BACK;           // left over from an app that crashed
        } else if (granted) {
            if (interrupting(v)) interrupted = true;
            else if (interrupted) { interrupted = false; say = ASK; }     // the call is over: the unit does not come back by itself
            else wanted = granted = false;                    // the driver chose something else: that counts
        }
        source_seen = true;
    });
    if (say) speakers_message(say);
}

// The camera program has a "rear view camera on demand" of its own. It takes the request only under the name of Ford's user
// interface. "Off" in reverse makes the picture black for 0.3 seconds (measured), so it waits until reverse gear is out.
bool camera_wanted, camera_off_waits;
int camera_message(unsigned command) { unsigned none = 0; return send("CAMERA_MID", command, sizeof none, &none, "HMI_MID") == 0 ? 0 : -1; }

// While the camera is on for an installed app, this file says so: if the app crashes, its start script (tools/package.py)
// starts it once more with SYNKIT_CAMERA_OFF, only to take the request back.
void camera_note(bool on) {
    const char *f = getenv("SYNKIT_CAMERA_NOTE");
    if (!f) return;
    if (!on) remove(f);
    else if (FILE *o = fopen(f, "w")) fclose(o);
}

// CAN messages
const int CANS = 320;                                     // enough for every message in signals.c and some more
struct Can { unsigned id; int always; synkit_can_fn fn; void *user; unsigned long long last; } cans[CANS + 8];
int can_count;
const int OWN_CANS = 8;
struct CanEntry { unsigned id, when; unsigned char signals, pad[3]; unsigned signal[15]; };
struct CanRequest { unsigned char count, pad[3]; CanEntry entry[50]; };
const char *const CAN_SERVICE = "VS_CANShadow";
int can_request(unsigned command, const unsigned *ids, const int *always, int n) {
    static CanRequest r;                                    // too large for a thread's stack; callers hold can_lock
    memset(&r, 0, sizeof r);
    r.count = (unsigned char)n;
    for (int i = 0; i < n; i++) { r.entry[i].id = ids[i]; r.entry[i].when = always[i] ? 0 : 1; }
    return send(CAN_SERVICE, command, sizeof r, &r);
}
pthread_mutex_t can_lock;
struct MakeLock { MakeLock() { pthread_mutex_init(&can_lock, 0); } } make_lock;
int wants_always(unsigned id) { for (int i = 0; i < can_count; i++) if (cans[i].id == id && cans[i].always) return 1; return 0; }
int subscribe_all() {
    unsigned ids[50]; int always[50], n = 0, bad = 0;
    pthread_mutex_lock(&can_lock);
    listening = true;
    for (int i = 0; i < can_count; i++) {
        bool again = false;
        for (int k = 0; k < i; k++) again = again || cans[k].id == cans[i].id;
        if (!again) { ids[n] = cans[i].id; always[n++] = wants_always(cans[i].id); }
        if (n == 50 || (n && i == can_count - 1)) { bad |= can_request(0x543F, ids, always, n); n = 0; }
    }
    pthread_mutex_unlock(&can_lock);
    return bad;
}
int on_message(unsigned *, void *handle) {
    static unsigned char data[8192];
    const char *from = fw.source(handle);
    unsigned id = fw.command(handle), n = fw.length(handle);
    if (!from || strcmp(from, CAN_SERVICE) || n > sizeof data) return 0;
    if (n && fw.data(handle, data, n, 0) != 0) return 0;
    // One subscription serves everyone here who watches the message, so "on change" is decided here: by a checksum (FNV-1a).
    unsigned long long sum = 14695981039346656037ull;
    for (unsigned i = 0; i < n; i++) sum = (sum ^ data[i]) * 1099511628211ull;
    sum |= 1;                                               // 0 means: nothing received yet
    for (int i = 0;; i++) {
        pthread_mutex_lock(&can_lock);
        while (i < can_count && (cans[i].id != id || (!cans[i].always && cans[i].last == sum))) i++;
        Can c = i < can_count ? cans[i] : Can();
        if (c.fn) cans[i].last = sum;
        pthread_mutex_unlock(&can_lock);
        if (!c.fn) return 0;
        c.fn((int)(id >> 16), (int)(id & 0xffff), data, n, c.user);
    }
}

void on_speed(int, int, const void *d, unsigned n, void *) {
    float v = n == 20 ? synkit_can_float(d, n, 8) : -1;
    change([v](synkit_car &c) { speed_time = seconds(); c.speed = v >= 0 && v < 600 ? v : SYNKIT_UNKNOWN; });
}

// Ford's CAN service has one decoder per message and network, so a message means the same in every car; cars differ in which ones they send.
double temperature_time, parking_time[2];                    // parking: front, rear
void on_temperature(int, int, const void *d, unsigned n, void *) {
    float v = n == 16 ? synkit_can_float(d, n, 8) : 200;         // 87 and 87.5 stand for "unknown" and "faulty"
    change([v](synkit_car &c) { temperature_time = seconds(); c.outside_temperature = v >= -40 && v < 87 ? v : SYNKIT_TEMPERATURE_UNKNOWN; });
}
// Which parking messages count is one of the car's settings. Ford's diagnostics service lays them all out in shared memory,
// one byte each; every program of Ford's reads them there. 0: 0x3AA and 0x3AB, 1: 0x305 and 0x306, -1: not known (yet).
int parking_kind() {                                        // -1: not known, or no parking aid
    static int kind = -1;
    const int SIZE = 330, ENABLED = 4, KIND = 99;            // another size: another firmware, where the places may differ
    if (kind >= 0) return kind;
    int f = shm_open("/fs/tmpfs/VS_DIAG_SERVICE_CONFIG_SHARED_MEM", O_RDONLY, 0);
    if (f < 0) return -1;
    struct stat s;
    void *m = fstat(f, &s) == 0 && s.st_size == SIZE ? mmap(0, SIZE, PROT_READ, MAP_SHARED, f, 0) : MAP_FAILED;
    close(f);
    if (m == MAP_FAILED) return -1;
    const unsigned char *b = (const unsigned char *)m; int fitted = b[ENABLED];
    if (fitted == 1 && b[KIND] <= 1) kind = b[KIND];
    munmap(m, SIZE);
    change([fitted](synkit_car &c) { c.parking_aid = fitted <= 1 ? fitted : SYNKIT_UNKNOWN; });
    return kind;
}
// The two kinds count in opposite directions: 1 is touching in one, 31 in the other. Same seven steps for both.
int parking_step(int kind, int v) {
    if (kind == 0) return v == 0 ? 0 : v >= 12 ? 7 : v / 2 + 1;
    return v > 31 ? SYNKIT_UNKNOWN : v == 31 ? 1 : 7 - v / 6 + (v % 6 ? -1 : 0);
}
struct Parking { int id, kind; unsigned size; int first; unsigned char at[4]; };
const Parking PARKING[] = {{0x3AA, 0, 18, SYNKIT_PARK_FRONT_LEFT, {8, 9, 10, 13}}, {0x3AB, 0, 14, SYNKIT_PARK_REAR_LEFT, {3, 4, 5, 8}},
                           {0x305, 1, 8, SYNKIT_PARK_FRONT_LEFT, {0, 2, 3, 4}}, {0x306, 1, 5, SYNKIT_PARK_REAR_LEFT, {0, 2, 3, 4}}};
void on_parking(int, int id, const void *d, unsigned n, void *) {
    const unsigned char *b = (const unsigned char *)d;
    for (const Parking &p : PARKING) if (p.id == id && p.kind == parking_kind())
        change([&](synkit_car &c) {
            parking_time[p.first != 0] = seconds();
            for (int i = 0; i < 4; i++) c.parking[p.first + i] = n == p.size ? parking_step(p.kind, b[p.at[i]]) : SYNKIT_UNKNOWN;
        });
}

const int EVENTS = 64;
synkit_button events[EVENTS];
unsigned event_in, event_out;
void event(int id, int value) {
    pthread_mutex_lock(&lock);
    events[event_in++ % EVENTS] = {id, value};
    if (event_in - event_out > EVENTS) event_out = event_in - EVENTS;
    pthread_mutex_unlock(&lock);
}
// The faceplate reports up to four buttons at a time, each with a number and pressed (1) or released (0), and the knobs.
void on_faceplate(int, int, const void *d, unsigned n, void *) {
    static const unsigned char ID[] = {9, 8, 2, 3}, DOWN[] = {4, 5, 7, 6};
    static int held[4];
    const unsigned char *b = (const unsigned char *)d;
    if (n != 20) return;
    int down[4] = {0, 0, 0, 0};
    for (int i = 0; i < 4; i++) if (b[DOWN[i]] == 1) down[i] = b[ID[i]];
    for (int h : held) { bool still = false; for (int k : down) still = still || k == h; if (h && !still) event(h, 0); }
    for (int k : down) { bool before = false; for (int h : held) before = before || h == k; if (k && !before) event(k, 1); }
    memcpy(held, down, sizeof held);
    if (b[0]) event(SYNKIT_KNOB_VOLUME, (signed char)b[0]);
    if (b[1]) event(SYNKIT_KNOB_TUNE, (signed char)b[1]);
}
void on_wheel(int, int, const void *d, unsigned n, void *) {        // one byte per button: 1 pressed, 0 not, 0xFF not reported
    static bool held[14];
    if (n != 14) return;
    for (int i = 0; i < 14; i++) {
        bool down = ((const unsigned char *)d)[i] == 1;
        if (down != held[i]) event(SYNKIT_WHEEL_DOWN + i, held[i] = down);
    }
}

// One entry point per item: the framework hands the callback only its own handle, and copies the callback object, so
// the item number travels in the first word of the object's buffer (the only one in use).
int deliver(unsigned *buffer, void *handle) {
    static unsigned char data[4096];
    const Item &it = items[buffer[0]];
    unsigned n = fw.length(handle);
    if (n > sizeof data) return 0;
    if (n && fw.data(handle, data, n, 0) != 0) return 0;
    it.fn(it.name, data, n, it.user);
    return 0;
}
void manage(const unsigned *in, unsigned *out, int op) { if (op < 2) out[0] = in[0]; else if (op > 2) out[0] = 0; }
void *const deliver_table[] = {(void *)manage, (void *)deliver}, *const message_table[] = {(void *)manage, (void *)on_message};

int begin(unsigned *, void *handle) {
    read_country(); parking_kind();
    // The CAN service remembers a program by its name, even after it has died: start by cancelling what an earlier run asked for.
    Callback m = {message_table, {0, 0, 0, 0}};
    if (fw.attach(handle, "NS_ANY_SRC", 0xffffffff, &m, 0) != 0 || send(CAN_SERVICE, 0x5441, 0, 0) != 0 || subscribe_all() != 0)
        printf("synkit: no CAN messages on this firmware\n");
    for (int i = 0; i < count; i++) {
        Callback c = {deliver_table, {(unsigned)i, 0, 0, 0}};
        if (fw.subscribe(handle, items[i].name, &c) != 0) printf("synkit: the unit has no item %s\n", items[i].name);
    }
    change([](synkit_car &c) { c.connected = 1; });
    return 0;
}
int end(unsigned *, void *) { return 0; }
void *const begin_table[] = {(void *)manage, (void *)begin}, *const end_table[] = {(void *)manage, (void *)end};

void *thread(void *) {
    Callback a = {begin_table, {0, 0, 0, 0}}, b = {end_table, {0, 0, 0, 0}};
    fw.run(app, &a, &b, 0);
    change([](synkit_car &c) { unsigned n = c.changes; c = NOTHING; c.changes = n; });
    return 0;
}
void camera_off_if_due() {
    synkit_car c; synkit_car_get(&c);
    if (camera_off_waits && c.reverse == 0) { camera_off_waits = false; camera_message(63); camera_note(false); }
}
void clean_up() {                                           // before the program ends: leave nothing behind in the services
    static volatile int stage;                              // 0 not begun, 1 at it, 2 done; two threads can come here
    if (!listening) return;
    pthread_mutex_lock(&lock); bool first = stage == 0; if (first) stage = 1; pthread_mutex_unlock(&lock);
    if (!first) { while (stage != 2) usleep(20000); return; }
    synkit_speakers_release();
    synkit_camera_stop();
    // in reverse with the camera on: stay in the background, without a window, until the gear is changed
    char note[300]; snprintf(note, sizeof note, "%s/.waiting", synkit_app_dir());       // tells `synkit stop` not to kill it
    if (camera_off_waits) if (FILE *f = fopen(note, "w")) fclose(f);
    for (synkit_car c; camera_off_waits; usleep(100000)) { camera_off_if_due(); synkit_car_get(&c); if (c.reverse == SYNKIT_UNKNOWN) break; }
    remove(note);
    send(CAN_SERVICE, 0x5441, 0, 0);
    stage = 2;
}
void *ender(void *) {                                       // a program that is told to stop must still clean up
    while (!synkit_stop_wanted()) { usleep(100000); camera_off_if_due(); }
    for (int i = 0; i < 20 && synkit_stop_has_window(); i++) usleep(100000);    // it closes its window first
    clean_up();
    fflush(stdout);
    _exit(0);
}
void add(const char *name, synkit_watch_fn fn, void *user) { items[count].name = name; items[count].fn = fn; items[count++].user = user; }
}

extern "C" int synkit_watch(const char *item, synkit_watch_fn fn, void *user) {
    if (started || !item || !fn || count >= MAX) return -1;
    char *copy = (char *)malloc(strlen(item) + 1);
    if (!copy) return -1;
    strcpy(copy, item);
    add(copy, fn, user);
    return 0;
}

extern "C" int synkit_car_start(const char *name) {
    if (started) return now.connected || fw.run ? 0 : -1;
    started = true;
    need_lock();
    void *h = dlopen("/apps/lib/libNS_FrameworkUnified.so", RTLD_NOW | RTLD_GLOBAL);
    if (h) {
        fw.subscribe = (Subscribe)dlsym(h, "_Z36PasSubscribeNotificationWithCallbackPvPKcN5boost8functionIF10ePasStatusS_EEE");
        fw.length = (Length)dlsym(h, "_Z15PasGetMsgLengthPv");
        fw.data = (Data)dlsym(h, "_Z19PasGetMsgDataOfSizePvS_j17_ESMRetrieveTypes");
        fw.run = (Simple)dlsym(h, "_Z19PasSimpleDispatcherPKcN5boost8functionIF10ePasStatusPvEEES6_j");
        fw.source = (Source)dlsym(h, "_Z12PasGetMsgSrcPv");
        fw.command = (Command)dlsym(h, "_Z17PasGetMsgProtocolPv");
        fw.attach = (Attach)dlsym(h, "_Z29PasAttachCallbackToDispatcherPvPKcjN5boost8functionIF10ePasStatusS_EEES_");
        fw.open = (Open)dlsym(h, "McOpenSender");
        fw.send = (Send)dlsym(h, "McSend");
        fw.close = (Close)dlsym(h, "McClose");
    }
    if (!h || !fw.subscribe || !fw.length || !fw.data || !fw.source || !fw.command || !fw.attach || !fw.open || !fw.send || !fw.close || !fw.run) { fw.run = 0; printf("synkit: no car data on this firmware\n"); return -1; }
    if (getenv("SYNKIT_CAMERA_OFF")) { camera_message(63); usleep(200000); _exit(0); }      // run.sh, after a crash: see camera_note
    add("CANShadow/GearStateEvent", on_gear, 0);
    add("PwrMgr/IgnitionEvent", on_ignition, 0);
    add("HMI/HmiDriverRestrictionStatus", on_restriction, 0);
    add("VehicleSrv/ClockTime", on_clock, 0);
    add("NAV/NTFY_NavCurrentPositionData", on_position, 0);
    add("AUDIO/MODE_NOTIFICATION", on_source, 0);
    add("ILLUM/DimmingStatus", on_dimming, 0);
    add("HMI/HmiUpdateCurrentDistanceUnit", on_distance_unit, 0);
    add("HMI/HmiUpdateCurrLanguage", on_language, 0);
    add("HMI/HmiVehicleNamePlates", on_vehicle_name, 0);
    pthread_mutex_lock(&can_lock);
    cans[can_count++] = {0x20109, 1, on_speed, 0, 0};
    cans[can_count++] = {0x40002, 0, on_faceplate, 0, 0};
    cans[can_count++] = {0x20081, 0, on_wheel, 0, 0};
    cans[can_count++] = {0x203B3, 1, on_temperature, 0, 0};
    for (const Parking &p : PARKING) cans[can_count++] = {0x20000u | (unsigned)p.id, 1, on_parking, 0, 0};
    pthread_mutex_unlock(&can_lock);
    // Unique per app, and the same each time it starts (see begin). Do not run two copies of an app at once.
    char clean[20]; int n = 0;
    for (const char *p = name ? name : ""; *p && n < 19; p++) if ((*p | 32) >= 'a' && (*p | 32) <= 'z' || *p >= '0' && *p <= '9') clean[n++] = *p;
    clean[n] = 0;
    snprintf(app, sizeof app, "sk_%s", clean);
    atexit(clean_up);
    synkit_catch_stop_quietly();
    pthread_t t;
    if (pthread_create(&t, 0, thread, 0) != 0) { fw.run = 0; return -1; }
    pthread_detach(t);
    if (pthread_create(&t, 0, ender, 0) == 0) pthread_detach(t);
    return 0;
}

extern "C" void synkit_car_get(synkit_car *out) {
    if (!have_lock) { *out = now; return; }
    // these arrive all the time; when they stop, the last value is no longer true
    double t = seconds();
    change([t](synkit_car &c) {
        if (c.speed >= 0 && t - speed_time > 5) c.speed = SYNKIT_UNKNOWN;
        if (t - temperature_time > 30) c.outside_temperature = SYNKIT_TEMPERATURE_UNKNOWN;
        for (int i = 0; i < SYNKIT_PARK_SENSORS; i++) if (t - parking_time[i >= SYNKIT_PARK_REAR_LEFT] > 5) c.parking[i] = SYNKIT_UNKNOWN;
        if (c.position_known && t - position_time > 5) { c.position_known = 0; c.latitude = c.longitude = 0; c.heading = c.compass = SYNKIT_UNKNOWN; }
    });
    pthread_mutex_lock(&lock); *out = now; pthread_mutex_unlock(&lock);
}

extern "C" int synkit_can_watch(int bus, int id, int when, synkit_can_fn fn, void *user) {
    if (bus < 1 || bus > 15 || id < 0 || id > 0x7ff || !fn) return -1;
    unsigned full = (unsigned)bus << 16 | (unsigned)id; int r = -1;
    pthread_mutex_lock(&can_lock);
    if (can_count < CANS + (listening ? OWN_CANS : 0)) {
        cans[can_count++] = {full, when == SYNKIT_CAN_ALWAYS, fn, user, 0};
        int always = wants_always(full);
        r = !listening || can_request(0x543F, &full, &always, 1) == 0 ? 0 : -1;
        if (r) can_count--;
    }
    pthread_mutex_unlock(&can_lock);
    return r;
}
extern "C" void synkit_can_unwatch(int bus, int id) {
    unsigned full = (unsigned)bus << 16 | (unsigned)id; int n = 0, left = 0, always = 0;
    pthread_mutex_lock(&can_lock);
    for (int i = 0; i < can_count; i++) {
        bool own = cans[i].fn == on_speed || cans[i].fn == on_faceplate || cans[i].fn == on_wheel || cans[i].fn == on_temperature || cans[i].fn == on_parking;
        if (cans[i].id != full || own) { left += cans[i].id == full; cans[n++] = cans[i]; }
    }
    bool removed = n != can_count;
    can_count = n;
    if (removed && !left && listening) can_request(0x5440, &full, &always, 1);
    pthread_mutex_unlock(&can_lock);
}
extern "C" int synkit_can_u8(const void *d, unsigned size, unsigned at) { return at < size ? ((const unsigned char *)d)[at] : 0; }
extern "C" unsigned synkit_can_u32(const void *d, unsigned size, unsigned at) { unsigned v = 0; if (size >= 4 && at <= size - 4) memcpy(&v, (const char *)d + at, 4); return v; }
extern "C" float synkit_can_float(const void *d, unsigned size, unsigned at) { float v = 0; if (size >= 4 && at <= size - 4) memcpy(&v, (const char *)d + at, 4); return v; }

extern "C" int synkit_button_next(synkit_button *out) {
    if (!have_lock || !out) return 0;
    pthread_mutex_lock(&lock);
    int r = event_out != event_in;
    if (r) *out = events[event_out++ % EVENTS];
    pthread_mutex_unlock(&lock);
    return r;
}
extern "C" const char *synkit_button_name(int id) {
    static const struct { short id; const char *name; } names[] = {
        {1, "1"}, {2, "2"}, {3, "3"}, {4, "4"}, {5, "5"}, {6, "6"}, {7, "7"}, {8, "8"}, {9, "9"},
        {SYNKIT_BUTTON_RADIO, "radio"}, {SYNKIT_BUTTON_MENU, "menu"}, {SYNKIT_BUTTON_SOUND, "sound"}, {SYNKIT_BUTTON_PHONE, "phone"}, {SYNKIT_BUTTON_NAV, "nav"},
        {SYNKIT_BUTTON_POWER, "power"}, {SYNKIT_BUTTON_SEEK_DOWN, "seek_down"}, {SYNKIT_BUTTON_SEEK_UP, "seek_up"}, {SYNKIT_BUTTON_EJECT, "eject"},
        {SYNKIT_BUTTON_INFO, "info"}, {SYNKIT_BUTTON_MUTE, "mute"}, {SYNKIT_BUTTON_PLAY, "play"}, {SYNKIT_BUTTON_PAUSE, "pause"}, {SYNKIT_BUTTON_SOURCE, "source"},
        {SYNKIT_BUTTON_DISPLAY, "display"}, {SYNKIT_BUTTON_HOME, "home"}, {SYNKIT_BUTTON_PLAY_PAUSE, "play_pause"}, {SYNKIT_KNOB_VOLUME, "volume"}, {SYNKIT_KNOB_TUNE, "tune"},
        {SYNKIT_WHEEL_DOWN, "wheel_down"}, {SYNKIT_WHEEL_LEFT, "wheel_left"}, {SYNKIT_WHEEL_RIGHT, "wheel_right"}, {SYNKIT_WHEEL_UP, "wheel_up"}, {SYNKIT_WHEEL_OK, "wheel_ok"},
        {SYNKIT_WHEEL_MODE, "wheel_mode"}, {SYNKIT_WHEEL_SEEK_LEFT, "wheel_seek_left"}, {SYNKIT_WHEEL_SEEK_RIGHT, "wheel_seek_right"}, {SYNKIT_WHEEL_VOICE, "wheel_voice"},
        {SYNKIT_WHEEL_VOLUME_DOWN, "wheel_volume_down"}, {SYNKIT_WHEEL_VOLUME_UP, "wheel_volume_up"}, {SYNKIT_WHEEL_MEDIA, "wheel_media"},
        {SYNKIT_WHEEL_MUTE, "wheel_mute"}, {SYNKIT_WHEEL_PHONE, "wheel_phone"}};
    for (auto &n : names) if (n.id == id) return n.name;
    return "";
}

extern "C" int synkit_speakers_request(void) {
    if (!listening) return -1;
    change([](synkit_car &) { wanted = true; });
    if (speakers_message(ASK) == 0) return 0;
    change([](synkit_car &) { wanted = false; });
    return -1;
}
extern "C" void synkit_speakers_release(void) {
    bool had = false;
    if (!listening) return;
    change([&](synkit_car &) { had = wanted; wanted = granted = interrupted = false; });
    if (had) speakers_message(GIVE_BACK);
}
extern "C" int synkit_speakers(void) { synkit_car c; synkit_car_get(&c); return wanted && c.audio_source == SYNKIT_SOURCE_APP; }
extern "C" int synkit_audio_interrupted(void) { synkit_car c; synkit_car_get(&c); return interrupting(c.audio_source); }

extern "C" int synkit_camera_start(void) {
    if (!listening) return -1;
    if (camera_off_waits) { camera_off_waits = false; camera_wanted = true; return 0; }       // it is still on
    camera_wanted = true;
    if (camera_message(62) == 0) { camera_note(true); return 0; }
    camera_wanted = false;
    return -1;
}
extern "C" void synkit_camera_stop(void) {
    if (!listening || !camera_wanted) return;
    camera_wanted = false;
    camera_off_waits = true;
    camera_off_if_due();
}

extern "C" const char *synkit_firmware_version(void) {
    static char v[32];
    if (!v[0]) {
        const char *s = getenv("SYNKIT_FIRMWARE");
        if (s) { size_t n = 0; while (s[n] && (s[n] == '.' || (s[n] >= '0' && s[n] <= '9')) && n < sizeof v - 1) { v[n] = s[n]; n++; } v[n] = 0; }
    }
    return v;
}
extern "C" const char *synkit_app_dir(void) { const char *d = getenv("SYNKIT_APP_DIR"); return d ? d : "."; }

// Hooks and variables the framework looks up in the program that loads it.
#define SHOW __attribute__((visibility("default"), used))
extern "C" { SHOW unsigned g_PasLogParams[512]; SHOW unsigned g_PasVersion[16]; }
#define HOOK(n) SHOW int n(void *) { return 0; }
HOOK(PasOnDebugDump) HOOK(PasOnStop) HOOK(PasOnStart) HOOK(PasOnDestroy) HOOK(PasSSFrameworkInterface) HOOK(PasOnInitialization)
SHOW void *PasCreateStateMachine(void *) { return 0; }
