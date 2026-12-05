// Chronomètre de démarrage : NEBULA_PROFILE=fichier.txt nebula-store
#pragma once
#include <QElapsedTimer>
#include <QFile>
#include <QTextStream>

namespace Profile {
inline QElapsedTimer& clock() {
    static QElapsedTimer t = [] { QElapsedTimer e; e.start(); return e; }();
    return t;
}
inline void mark(const char* what) {
    static const QString path = qEnvironmentVariable("NEBULA_PROFILE");
    if (path.isEmpty()) return;
    QFile f(path);
    if (f.open(QIODevice::Append | QIODevice::Text))
        QTextStream(&f) << QString::number(clock().nsecsElapsed() / 1e6, 'f', 1) << " ms  " << what << "\n";
}
}  // namespace Profile
