// SPDX-License-Identifier: MIT
#pragma once
#include <QtCore/qobject.h>
#include <QtCore/qstring.h>

// A C++ object that the QML file can use. Q_OBJECT makes that possible: the moc tool reads this header and writes the
// extra code Qt needs.
class Greeter : public QObject {
    Q_OBJECT
public:
    Q_INVOKABLE QString greet(int count);
};
