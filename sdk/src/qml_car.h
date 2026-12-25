// SPDX-License-Identifier: MIT
#pragma once
#include <QtCore/qobject.h>
#include <QtCore/qtimer.h>
#include <QtCore/qvariant.h>
#include "synkit/synkit.h"
// the object QML sees as `car`
class SynkitCar : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool connected READ connected NOTIFY changed)
    Q_PROPERTY(int ignition READ ignition NOTIFY changed)
    Q_PROPERTY(bool reverse READ reverse NOTIFY changed)
    Q_PROPERTY(bool driverRestricted READ driverRestricted NOTIFY changed)
    Q_PROPERTY(int hour READ hour NOTIFY clockChanged)
    Q_PROPERTY(int minute READ minute NOTIFY clockChanged)
    Q_PROPERTY(int second READ second NOTIFY clockChanged)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(bool outsideTemperatureKnown READ outsideTemperatureKnown NOTIFY outsideTemperatureChanged)
    Q_PROPERTY(double outsideTemperature READ outsideTemperature NOTIFY outsideTemperatureChanged)
    Q_PROPERTY(QVariantList parking READ parking NOTIFY parkingChanged)      // 8 numbers in the order of SYNKIT_PARK_...
    Q_PROPERTY(bool positionKnown READ positionKnown NOTIFY positionChanged)
    Q_PROPERTY(double latitude READ latitude NOTIFY positionChanged)
    Q_PROPERTY(double longitude READ longitude NOTIFY positionChanged)
    Q_PROPERTY(int heading READ heading NOTIFY positionChanged)
    Q_PROPERTY(QString compass READ compass NOTIFY positionChanged)
    Q_PROPERTY(QVariantList usbDevices READ usbDevices NOTIFY usbDevicesChanged)
    Q_PROPERTY(int audioSource READ audioSource NOTIFY audioSourceChanged)
    Q_PROPERTY(bool night READ night NOTIFY settingsChanged)                 // unknown counts as day, kilometres and no parking aid
    Q_PROPERTY(bool miles READ miles NOTIFY settingsChanged)
    Q_PROPERTY(bool parkingAid READ parkingAid NOTIFY settingsChanged)
    Q_PROPERTY(QString language READ language NOTIFY settingsChanged)
    Q_PROPERTY(QString country READ country NOTIFY settingsChanged)
    Q_PROPERTY(QString vehicleName READ vehicleName NOTIFY settingsChanged)
    Q_PROPERTY(QString firmware READ firmware CONSTANT)
public:
    explicit SynkitCar(QObject *parent = nullptr);
    bool connected() const { return c.connected == 1; }
    int ignition() const { return c.ignition; }
    bool reverse() const { return c.reverse == 1; }
    bool driverRestricted() const { return c.driver_restricted != 0; }     // unknown counts as restricted
    int hour() const { return c.hour; }
    int minute() const { return c.minute; }
    int second() const { return c.second; }
    double speed() const { return c.speed; }
    bool outsideTemperatureKnown() const { return c.outside_temperature > SYNKIT_TEMPERATURE_UNKNOWN; }
    double outsideTemperature() const { return c.outside_temperature; }
    QVariantList parking() const { QVariantList l; for (int i = 0; i < SYNKIT_PARK_SENSORS; i++) l.append(c.parking[i]); return l; }
    bool positionKnown() const { return c.position_known == 1; }
    double latitude() const { return c.latitude; }
    double longitude() const { return c.longitude; }
    int heading() const { return c.heading; }
    QString compass() const;
    QVariantList usbDevices();              // [{type, name, maker, vendor, product, folders: [{path, label, format, size, readOnly}]}]
    int audioSource() const { return c.audio_source; }
    // CAN messages for apps that are only QML: each one arrives as the signal canMessage
    Q_INVOKABLE bool watchCan(int bus, int id);
    Q_INVOKABLE void unwatchCan(int bus, int id);
    // the car's signals by name (synkit/signals.h). value() is undefined while unknown; use it with onSignalsChanged
    Q_INVOKABLE bool watch(const QString &name);
    Q_INVOKABLE QVariant value(const QString &name) const;
    bool night() const { return c.night == 1; }
    bool miles() const { return c.miles == 1; }
    bool parkingAid() const { return c.parking_aid == 1; }
    QString language() const { return QString::fromLatin1(c.language); }
    QString country() const { return QString::fromLatin1(c.country); }
    QString vehicleName() const { return QString::fromUtf8(c.vehicle_name); }
    QString firmware() const { return QString::fromLatin1(synkit_firmware_version()); }
Q_SIGNALS:
    void changed();
    void clockChanged();
    void speedChanged();
    void outsideTemperatureChanged();
    void parkingChanged();
    void positionChanged();
    void audioSourceChanged();
    void settingsChanged();
    void buttonPressed(const QString &name);        // "radio", "wheel_ok" ... (synkit_button_name)
    void buttonReleased(const QString &name);
    void knobTurned(const QString &name, int steps);
    void signalsChanged();
    void usbDevicesChanged();
    void canMessage(int bus, int id, const QVariantList &bytes);
private Q_SLOTS:
    void poll();
    void pollEvents();
    void pollUsb();
private:
    synkit_car c;
    QTimer timer, fast;
    bool stopping;
    unsigned signals_seen;
    QTimer usb_timer;                       // runs once an app has asked for the list
};
