// SPDX-License-Identifier: MIT
/**
 * @file synkit/qml.h
 * @brief Start a QML user interface on the unit's own Qt 5.6.3 (C++).
 */
#pragma once
#include <QtCore/qobject.h>

/** The C++ part of synkit3. */
namespace synkit {
/**
 * @defgroup api_qml QML apps in C++
 * @brief Starts a QML user interface on the unit's own Qt 5.6.3. What QML sees of the car: docs/qml.md.
 *
 * @code{.cpp}
 * #include <synkit/qml.h>
 *
 * int main(int argc, char **argv) {
 *     synkit::QmlApp app(argc, argv);
 *     app.set("backend", new Backend);       // optional: your QObject, seen in QML as `backend`
 *     return app.run("main.qml");            // file in the app's folder
 * }
 * @endcode
 * @{
 */

/** A program with a QML user interface. Make one, at the start of main(). It calls synkit_car_start() by itself. */
class QmlApp {
public:
    /**
     * Prepares Qt and the object `car`.
     * @param argc  from main()
     * @param argv  from main()
     */
    QmlApp(int &argc, char **argv);

    /**
     * Makes one of your objects visible in QML: its properties, signals, slots and Q_INVOKABLE functions. Call it before run().
     * @param name    its name in QML
     * @param object  the object; it must live as long as the program
     */
    void set(const char *name, QObject *object);

    /**
     * Shows the user interface and returns when it is closed.
     * @param file  the QML file, seen from the app's folder. Its outermost element must be a Window
     * @return the program's exit code; 1 if the file has no visible window (the reason is printed)
     */
    int run(const char *file);
private:
    QmlApp(const QmlApp &);
    struct Private;
    Private *d;
};
/** @} */
}
