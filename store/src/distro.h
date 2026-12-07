// Distribution de base sous Nébula Store : Debian (Nébula OS, l'ISO) ou Arch (CachyOS, EndeavourOS,
// Arch Linux…). Lu une fois dans /etc/os-release (ID et ID_LIKE) ; partagé par le store, nebula-helper
// et nebula-system (Qt Core seul, sans fichier .cpp).
//
// Tests : NEBULA_DISTRO=arch|debian force le choix, seulement pour un programme lancé SANS les droits
// root (le store en mode démo, nebula-helper --dry-run). Un programme root lit toujours le vrai système.
#pragma once
#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace distro {

enum class Base { Debian, Arch };

struct Info {
    Base base = Base::Debian;
    QString id;      // « cachyos », « arch », « endeavouros », « debian »…
    QString pretty;  // « CachyOS Linux », « Debian GNU/Linux 13 (trixie) »…
};

inline QString osReleaseValue(const QByteArray& text, const char* key) {
    const QByteArray prefix = QByteArray(key) + '=';
    for (const QByteArray& line : text.split('\n'))
        if (line.startsWith(prefix)) {
            QString v = QString::fromUtf8(line.mid(prefix.size())).trimmed();
            if (v.size() >= 2 && (v.startsWith('"') || v.startsWith('\'')) && v.endsWith(v.at(0))) v = v.mid(1, v.size() - 2);
            return v;
        }
    return {};
}

inline Info detect() {
    Info info;
    QFile f(QStringLiteral("/etc/os-release"));
    QByteArray text;
    if (f.open(QIODevice::ReadOnly)) text = f.read(16 * 1024);
    else if (QFile g(QStringLiteral("/usr/lib/os-release")); g.open(QIODevice::ReadOnly)) text = g.read(16 * 1024);
    info.id = osReleaseValue(text, "ID").toLower();
    info.pretty = osReleaseValue(text, "PRETTY_NAME");
    const QStringList like = osReleaseValue(text, "ID_LIKE").toLower().split(' ', Qt::SkipEmptyParts);
    if (info.id == QLatin1String("arch") || like.contains(QLatin1String("arch")))
        info.base = Base::Arch;
    else if (info.id.isEmpty() && QFileInfo::exists(QStringLiteral("/usr/bin/pacman")) &&
             !QFileInfo::exists(QStringLiteral("/usr/bin/apt-get")))
        info.base = Base::Arch;
#ifdef Q_OS_UNIX
    if (::geteuid() != 0) {
        const QByteArray forced = qgetenv("NEBULA_DISTRO");
        if (forced == "arch") {
            info.base = Base::Arch;
            if (info.id.isEmpty() || info.id == QLatin1String("debian")) info.id = QStringLiteral("cachyos");
            if (!info.pretty.contains(QLatin1String("Arch")) && !info.pretty.contains(QLatin1String("Cachy")))
                info.pretty = QStringLiteral("CachyOS");
        } else if (forced == "debian") {
            info.base = Base::Debian;
        }
    }
#endif
    if (info.pretty.isEmpty()) info.pretty = info.base == Base::Arch ? QStringLiteral("Arch Linux") : QStringLiteral("Debian");
    return info;
}

inline const Info& info() {
    static const Info i = detect();
    return i;
}
inline bool isArch() { return info().base == Base::Arch; }
inline bool isCachyOS() { return info().id == QLatin1String("cachyos"); }
// Nom affiché : « CachyOS », « EndeavourOS », « Debian »… (premier mot, sans version)
inline QString name() {
    if (info().id == QLatin1String("arch")) return QStringLiteral("Arch Linux");
    const QString first = info().pretty.section(' ', 0, 0);
    return first.isEmpty() ? info().pretty : first;
}

}  // namespace distro
