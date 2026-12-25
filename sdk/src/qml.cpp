// SPDX-License-Identifier: MIT
#include "synkit/qml.h"
#include "qml_car.h"
#include "screen.h"
#include "synkit/can.h"
#include "synkit/signals.h"
#include "synkit/usb.h"
#include <unistd.h>
#include <QtCore/qelapsedtimer.h>
#include <QtCore/qcoreapplication.h>
#include <QtCore/qlist.h>
#include <QtCore/qstring.h>
#include <QtGui/qevent.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

// Qt Quick and Qt Gui: only what is used here, declared by hand (sizes are larger than the real objects)
class QWindow { public: unsigned long winId() const; };
class QGuiApplication { char room[64]; public: QGuiApplication(int &, char **, int = 0x050603); static int exec(); static QList<QWindow *> allWindows(); };
class QQuickWindow { public: void update(); };
class QQmlContext { public: void setContextProperty(const QString &, QObject *); };
class QQmlEngine { public: QQmlContext *rootContext() const; };
class QQmlApplicationEngine { char room[64]; public: explicit QQmlApplicationEngine(QObject * = nullptr); void load(const QString &); };

SynkitCar::SynkitCar(QObject *parent) : QObject(parent), stopping(false), signals_seen(0) {
    synkit_catch_stop();
    synkit_car_get(&c);
    connect(&timer, SIGNAL(timeout()), this, SLOT(poll()));
    timer.start(100);
    connect(&fast, SIGNAL(timeout()), this, SLOT(pollEvents()));
    fast.start(30);
}
// The newest record of each watched message waits here for Qt's thread: a screen has no use for the ones in between.
static const int CAN_MAX = 32, CAN_SIZE = 256;
static struct { int bus, id; unsigned size; bool used, fresh; unsigned char data[CAN_SIZE]; } can[CAN_MAX];
struct CanLock { pthread_mutex_t m; CanLock() { pthread_mutex_init(&m, 0); } };
static CanLock can_lock;
static void on_can(int bus, int id, const void *data, unsigned size, void *) {
    if (size > CAN_SIZE) return;
    pthread_mutex_lock(&can_lock.m);
    for (auto &m : can) if (m.used && m.bus == bus && m.id == id) { memcpy(m.data, data, size); m.size = size; m.fresh = true; }
    pthread_mutex_unlock(&can_lock.m);
}
bool SynkitCar::watchCan(int bus, int id) {
    int free_place = -1; bool known = false;
    pthread_mutex_lock(&can_lock.m);
    for (int i = CAN_MAX - 1; i >= 0; i--) { if (!can[i].used) free_place = i; else if (can[i].bus == bus && can[i].id == id) known = true; }
    if (!known && free_place >= 0) { can[free_place].bus = bus; can[free_place].id = id; can[free_place].used = true; can[free_place].fresh = false; }
    pthread_mutex_unlock(&can_lock.m);
    if (known) return true;
    if (free_place < 0) return false;
    if (synkit_can_watch(bus, id, SYNKIT_CAN_ON_CHANGE, on_can, 0) == 0) return true;
    unwatchCan(bus, id);
    return false;
}
void SynkitCar::unwatchCan(int bus, int id) {
    synkit_can_unwatch(bus, id);
    pthread_mutex_lock(&can_lock.m);
    for (auto &m : can) if (m.bus == bus && m.id == id) m.used = false;
    pthread_mutex_unlock(&can_lock.m);
}
bool SynkitCar::watch(const QString &name) { return synkit_signal_watch(name.toUtf8().constData()) > 0; }
QVariant SynkitCar::value(const QString &name) const {
    const double none = -1e300; double v = synkit_signal(name.toUtf8().constData(), none);
    return v == none ? QVariant() : QVariant(v);
}
void SynkitCar::pollEvents() {
    if (unsigned n = synkit_signal_changes(); n != signals_seen) { signals_seen = n; Q_EMIT signalsChanged(); }
    synkit_button b;
    while (synkit_button_next(&b)) {
        QString name = QString::fromLatin1(synkit_button_name(b.id));
        if (name.isEmpty()) name = QLatin1String("button_") + QString::number(b.id);
        if (b.id == SYNKIT_KNOB_VOLUME || b.id == SYNKIT_KNOB_TUNE) Q_EMIT knobTurned(name, b.value);
        else if (b.value) Q_EMIT buttonPressed(name);
        else Q_EMIT buttonReleased(name);
    }
    for (int i = 0; i < CAN_MAX; i++) {
        QVariantList bytes; int bus = 0, id = 0;
        pthread_mutex_lock(&can_lock.m);
        bool fresh = can[i].used && can[i].fresh;
        if (fresh) { can[i].fresh = false; bus = can[i].bus; id = can[i].id; for (unsigned k = 0; k < can[i].size; k++) bytes.append(QVariant((int)can[i].data[k])); }
        pthread_mutex_unlock(&can_lock.m);
        if (fresh) Q_EMIT canMessage(bus, id, bytes);
    }
}
static synkit_usb_device usb[SYNKIT_USB_MAX];
static int usb_count;
void SynkitCar::pollUsb() {
    static synkit_usb_device now[SYNKIT_USB_MAX];
    int n = synkit_usb_list(now, SYNKIT_USB_MAX);
    if (n < 0) n = 0;
    if (n == usb_count && !memcmp(now, usb, sizeof *usb * (unsigned)n)) return;
    memcpy(usb, now, sizeof usb); usb_count = n;
    Q_EMIT usbDevicesChanged();
}
QVariantList SynkitCar::usbDevices() {
    if (!usb_timer.isActive()) {
        int n = synkit_usb_list(usb, SYNKIT_USB_MAX); usb_count = n < 0 ? 0 : n;
        connect(&usb_timer, SIGNAL(timeout()), this, SLOT(pollUsb())); usb_timer.start(1000);
    }
    QVariantList list;
    for (int i = 0; i < usb_count; i++) {
        const synkit_usb_device &d = usb[i];
        QVariantList folders; QVariantMap m;
        for (int k = 0; k < d.folders; k++) {
            const synkit_usb_folder &f = d.folder[k]; QVariantMap o;
            o["path"] = QString::fromUtf8(f.path); o["label"] = QString::fromUtf8(f.label); o["format"] = QString::fromUtf8(f.format);
            o["size"] = (double)f.size; o["readOnly"] = f.read_only != 0;
            folders.append(QVariant(o));
        }
        m["type"] = QString::fromLatin1(synkit_usb_type_name(d.type)); m["name"] = QString::fromUtf8(d.name); m["maker"] = QString::fromUtf8(d.maker);
        m["vendor"] = d.vendor; m["product"] = d.product; m["folders"] = QVariant(folders);
        list.append(QVariant(m));
    }
    return list;
}
QString SynkitCar::compass() const {
    static const char *const names[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return QLatin1String(c.compass >= 0 && c.compass <= 7 ? names[c.compass] : "");
}
static void set_windows(int property, int value) {
    Q_FOREACH (QWindow *w, QGuiApplication::allWindows()) {
        screen_set_window_property_iv((void *)w->winId(), property, &value);
        // the display follows with the next frame, which an idle user interface would not draw
        if (reinterpret_cast<QObject *>(w)->inherits("QQuickWindow")) reinterpret_cast<QQuickWindow *>(w)->update();
    }
}
static void order(bool behind) { set_windows(P_ZORDER, behind ? ORDER_BEHIND : ORDER_FRONT); }
void SynkitCar::poll() {
    if (stopping) { QCoreApplication::quit(); return; }
    if (synkit_stop_wanted()) { stopping = true; set_windows(P_VISIBLE, 0); return; }     // quit after that frame
    synkit_car n; synkit_car_get(&n);
    if (n.changes == c.changes) return;
    synkit_car old = c; c = n;
    if (old.reverse != c.reverse) order(c.reverse == 1);      // the rear camera must stay visible
    if (old.connected != c.connected || old.ignition != c.ignition || old.reverse != c.reverse || old.driver_restricted != c.driver_restricted) Q_EMIT changed();
    if (old.second != c.second || old.minute != c.minute || old.hour != c.hour) Q_EMIT clockChanged();
    if (old.speed != c.speed) Q_EMIT speedChanged();
    if (old.outside_temperature != c.outside_temperature) Q_EMIT outsideTemperatureChanged();
    if (memcmp(old.parking, c.parking, sizeof c.parking)) Q_EMIT parkingChanged();
    if (old.position_known != c.position_known || old.latitude != c.latitude || old.longitude != c.longitude || old.heading != c.heading || old.compass != c.compass) Q_EMIT positionChanged();
    if (old.audio_source != c.audio_source) Q_EMIT audioSourceChanged();
    if (old.night != c.night || old.miles != c.miles || old.parking_aid != c.parking_aid || strcmp(old.language, c.language) || strcmp(old.country, c.country) || strcmp(old.vehicle_name, c.vehicle_name)) Q_EMIT settingsChanged();
}

// sees every touch before the app's own QML does, and takes nothing away from it
class CornerFilter : public QObject {
    bool eventFilter(QObject *to, QEvent *e) override {
        if (e->type() == QEvent::MouseButtonPress && to->inherits("QWindow")) {
            QPointF p = static_cast<QMouseEvent *>(e)->localPos();
            synkit_stop_corner((int)p.x(), (int)p.y());
        } else if (e->type() == QEvent::TouchBegin && to->inherits("QWindow")) {
            const QList<QTouchEvent::TouchPoint> &points = static_cast<QTouchEvent *>(e)->touchPoints();
            if (!points.isEmpty()) synkit_stop_corner((int)points.first().pos().x(), (int)points.first().pos().y());
        }
        return false;
    }
};

namespace synkit {
struct QmlApp::Private { QGuiApplication app; QQmlApplicationEngine engine; Private(int &c, char **v) : app(c, v) {} QQmlContext *root() { return reinterpret_cast<QQmlEngine *>(&engine)->rootContext(); } };
QmlApp::QmlApp(int &argc, char **argv) {
    synkit_car_start(argc > 0 && strrchr(argv[0], '/') ? strrchr(argv[0], '/') + 1 : "qml");
    d = new Private(argc, argv);
    set("car", new SynkitCar);
    QCoreApplication::instance()->installEventFilter(new CornerFilter);
}
void QmlApp::set(const char *name, QObject *object) { d->root()->setContextProperty(QString::fromUtf8(name), object); }
int QmlApp::run(const char *file) {
    QString path = file[0] == '/' ? QString::fromUtf8(file) : QString::fromUtf8(synkit_app_dir()) + QLatin1Char('/') + QString::fromUtf8(file);
    d->engine.load(path);
    if (QGuiApplication::allWindows().isEmpty()) { printf("synkit: %s has no visible window (see the messages above)\n", path.toUtf8().constData()); return 1; }
    order(false);
    int code = QGuiApplication::exec();
    set_windows(P_VISIBLE, 0);                  // after Qt.quit() too: without one more frame the last picture would stay on the display
    QElapsedTimer t; t.start();
    while (t.elapsed() < 250) { QCoreApplication::processEvents(); usleep(10000); }
    return code;
}
}
