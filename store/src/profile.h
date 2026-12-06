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
// Mémoire résidente du processus en Kio (Linux ; 0 ailleurs)
inline qint64 residentKiB() {
    QFile f(QStringLiteral("/proc/self/status"));
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return 0;
    while (!f.atEnd()) {
        const QByteArray l = f.readLine();
        if (l.startsWith("VmRSS:")) return l.mid(6).trimmed().split(' ').value(0).toLongLong();
    }
    return 0;
}
}  // namespace Profile
