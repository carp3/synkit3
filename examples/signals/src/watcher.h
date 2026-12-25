// SPDX-License-Identifier: MIT
#pragma once
#include <QtCore/qobject.h>
#include <QtCore/qstringlist.h>
#include <QtCore/qtimer.h>

// What changed last, newest first, for main.qml; and a recording of it, when the app runs from a USB stick
class Watcher : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList lines READ lines NOTIFY changed)
    Q_PROPERTY(int known READ known NOTIFY changed)
    Q_PROPERTY(bool recording READ recording CONSTANT)
public:
    Watcher();
    QStringList lines() const { return shown; }
    int known() const { return count; }
    bool recording() const;
    Q_INVOKABLE void quiet();                    // empty the list and leave out what changes all the time: then only new things show up
    Q_INVOKABLE void all();
    Q_INVOKABLE void note(const QString &text);  // a line of its own in the recording
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void update();
private:
    QStringList shown;
    int count = 0;
    QTimer timer;
};
