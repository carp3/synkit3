// SPDX-License-Identifier: MIT
#include "greeter.h"
#include <stdio.h>
#include <synkit/qml.h>

QString Greeter::greet(int count) {
    printf("the button was tapped, count is %d\n", count);      // appears in the terminal of ./synkit run
    return QString::fromUtf8("Hello from C++, number ") + QString::number(count);
}

int main(int argc, char **argv) {
    synkit::QmlApp app(argc, argv);         // starts the unit's own Qt
    app.set("greeter", new Greeter);        // main.qml sees it as `greeter`
    return app.run("main.qml");             // shows the screen until the app is stopped
}
