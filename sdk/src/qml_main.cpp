// SPDX-License-Identifier: MIT - main program of apps that are only QML
#include "synkit/qml.h"
int main(int argc, char **argv) { synkit::QmlApp app(argc, argv); return app.run("main.qml"); }
