// SPDX-License-Identifier: MIT
#include "backend.h"
#include <synkit/qml.h>

QString Backend::summary() const {
    std::string s;
    for (const auto &[word, n] : counts) s += (s.empty() ? "" : ",  ") + word + ": " + std::to_string(n);
    return QString::fromUtf8(s.c_str());
}

void Backend::add(const QString &word) {
    ++counts[word.toUtf8().constData()];
    Q_EMIT summaryChanged();
}

int main(int argc, char **argv) {
    synkit::QmlApp app(argc, argv);
    app.set("backend", new Backend);
    return app.run("main.qml");
}
