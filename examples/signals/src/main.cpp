// SPDX-License-Identifier: MIT
// Everything the car sends, live. Tap "Hide these", then change one thing in the car (a door, a light): what shows up belongs to it.
// Packed with `synkit package --usb` it also writes all changes to results/signals.txt on the stick.
#include "watcher.h"
#include <synkit/qml.h>
#include <synkit/signals.h>
#include <algorithm>
#include <chrono>
#include <map>
#include <mutex>
#include <string>
#include <string.h>
#include <vector>

struct Entry { double value; unsigned order; int times; double written; };      // times: changes since the last "Hide these"
static std::mutex lock;
static std::map<std::string, Entry> values;      // "name@id" -> value, and when it changed
static unsigned order, hidden_up_to;
static const int BUSY = 5;                       // a clock or counter: changes all the time and is not what one looks for
static FILE *record;
static long written;

static double now() {
    static const auto start = std::chrono::steady_clock::now();
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}
static bool private_one(const char *name) {                                     // of the car's keys: nobody's business
    for (const char *w : {"RollCode", "Key", "Immo", "Fob"}) if (strstr(name, w)) return true;
    return false;
}
static void write(const char *what, double value) {                             // the lock is held
    if (private_one(what)) return;
    if (record && written < 4000000) written += fprintf(record, "%.1f %s %.9g\n", now(), what, value);
}
static void on_change(const char *name, int message, double value, void *) {    // in synkit's own thread
    char id[8]; snprintf(id, sizeof id, "@%03X", (unsigned)message);
    std::string key = std::string(name) + id;
    std::lock_guard<std::mutex> hold(lock);
    auto [at, first] = values.try_emplace(key, Entry{0, 0, 0, -1});
    Entry &e = at->second;
    e.value = value; e.order = ++order; e.times++;
    if (e.times < BUSY || now() - e.written >= 1) { write(key.c_str(), value); e.written = now(); }      // busy ones once a second
}

Watcher::Watcher() { connect(&timer, SIGNAL(timeout()), this, SLOT(update())); timer.start(250); }
bool Watcher::recording() const { return record != nullptr; }
void Watcher::quiet() {
    std::lock_guard<std::mutex> hold(lock);
    hidden_up_to = order;
    for (auto &v : values) if (v.second.times < BUSY) v.second.times = 0;
}
void Watcher::all() { std::lock_guard<std::mutex> hold(lock); hidden_up_to = 0; for (auto &v : values) v.second.times = 0; }
void Watcher::note(const QString &text) {
    std::lock_guard<std::mutex> hold(lock);
    if (record) { fprintf(record, "%.1f # %s\n", now(), text.toUtf8().constData()); fflush(record); }
}
void Watcher::update() {
    static synkit_car last; static bool started; synkit_car c; synkit_car_get(&c);           // synkit's own values, to compare them with the car
    std::vector<std::pair<std::string, Entry>> list;
    {
        std::lock_guard<std::mutex> hold(lock);
        count = (int)values.size();
        for (auto &v : values) if (v.second.order > hidden_up_to && (!hidden_up_to || v.second.times < BUSY)) list.push_back(v);
        auto own = [&](const char *what, double was, double is) { if (!started || was != is) write(what, is); };
        own("synkit:ignition", last.ignition, c.ignition); own("synkit:reverse", last.reverse, c.reverse); own("synkit:restricted", last.driver_restricted, c.driver_restricted);
        own("synkit:speed", (int)last.speed, (int)c.speed); own("synkit:temperature", (double)last.outside_temperature, (double)c.outside_temperature);
        for (int i = 0; i < SYNKIT_PARK_SENSORS; i++) own(("synkit:parking" + std::to_string(i)).c_str(), last.parking[i], c.parking[i]);
        last = c; started = true;
        if (record) fflush(record);
    }
    std::sort(list.begin(), list.end(), [](auto &a, auto &b) { return a.second.order > b.second.order; });
    QStringList fresh;
    for (size_t i = 0; i < list.size() && i < 8; i++)
        fresh << QString::fromUtf8(list[i].first.c_str()) + "  =  " + QString::number(list[i].second.value, 'g', 8);
    if (fresh != shown) { shown = fresh; Q_EMIT changed(); }
}

int main(int argc, char **argv) {
    if (const char *folder = getenv("SYNKIT_RESULTS")) {
        record = fopen((std::string(folder) + "/signals.txt").c_str(), "w");
        if (record) fprintf(record, "synkit3 car signals 1.0, firmware %s\n# seconds, name@message, value\n", synkit_firmware_version());
    }
    synkit_signal_on_change(on_change, 0);
    synkit_signal_watch("*");
    synkit::QmlApp app(argc, argv);
    app.set("watcher", new Watcher);
    int code = app.run("main.qml");
    std::lock_guard<std::mutex> hold(lock);
    if (record) { fprintf(record, "%.1f # end\n", now()); fclose(record); record = nullptr; }
    return code;
}
