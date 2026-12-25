// SPDX-License-Identifier: MIT
#pragma once
#include <QtCore/qobject.h>
#include <QtCore/qstring.h>
#include <map>
#include <string>

// Your C++ code, seen in main.qml as `backend`. Classes with Q_OBJECT belong in a header.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString summary READ summary NOTIFY summaryChanged)
public:
    QString summary() const;
    Q_INVOKABLE void add(const QString &word);
Q_SIGNALS:
    void summaryChanged();
private:
    std::map<std::string, int> counts;       // the standard C++17 library works
};
