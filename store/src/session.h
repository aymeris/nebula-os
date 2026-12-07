// Session graphique sous Nébula Store : KDE Plasma (Nébula OS, CachyOS KDE) ou Hyprland (CachyOS
// Hyprland, Caelestia…). Le store, nebula-system et nebula-helper choisissent ici les programmes à
// lancer (terminal, explorateur, gestionnaire des tâches, fond d'écran) au lieu de supposer Plasma.
// Qt Core seul, sans fichier .cpp.
#pragma once
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace session {

inline QString desktops() { return QString::fromUtf8(qgetenv("XDG_CURRENT_DESKTOP")).toLower(); }
inline bool isHyprland() { return desktops().contains(QLatin1String("hyprland")) || qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE"); }
inline bool isPlasma() {
    return !isHyprland() && (desktops().contains(QLatin1String("kde")) || qgetenv("KDE_FULL_SESSION") == "true");
}
inline bool has(const QString& program) { return !QStandardPaths::findExecutable(program).isEmpty(); }
inline bool hasCaelestia() { return has(QStringLiteral("caelestia")); }

// Terminal qui garde la fenêtre ouverte après la commande : Konsole sous Plasma ; sous Hyprland foot
// (Caelestia), kitty, Alacritty, puis Konsole. Vide si aucun n'est installé.
inline QStringList terminal(const QStringList& command) {
    struct Term { const char* exe; QStringList before; };
    const QList<Term> terms = {
        {"konsole", {"--hold", "-e"}}, {"foot", {"--hold"}}, {"kitty", {"--hold"}}, {"alacritty", {"--hold", "-e"}}};
    QList<Term> order = terms;
    if (!isPlasma()) order.append(order.takeFirst());  // Hyprland : Konsole en dernier recours
    for (const Term& t : order)
        if (has(t.exe)) return QStringList{QString::fromLatin1(t.exe)} + t.before + command;
    return {};
}

// Explorateur de fichiers : Dolphin s'il est là, sinon celui choisi par l'utilisateur (xdg-open).
inline QStringList fileManager(const QString& dir) {
    if (has(QStringLiteral("dolphin")) && (isPlasma() || !has(QStringLiteral("xdg-open")))) return {QStringLiteral("dolphin"), dir};
    return {QStringLiteral("xdg-open"), dir};
}

// Gestionnaire des tâches : celui de Plasma, Mission Center, ou btop / htop dans un terminal.
inline QStringList taskManager() {
    const QString plasmaMonitor = QStringLiteral("plasma-systemmonitor");
    if (isPlasma() && has(plasmaMonitor)) return {plasmaMonitor};
    if (has(QStringLiteral("missioncenter"))) return {QStringLiteral("missioncenter")};
    for (const char* top : {"btop", "htop"})
        if (has(QString::fromLatin1(top)))
            if (const QStringList t = terminal({QString::fromLatin1(top)}); !t.isEmpty()) return t;
    if (has(plasmaMonitor)) return {plasmaMonitor};
    return {};
}

// Fond d'écran sous Hyprland : Caelestia, swww ou hyprpaper (vide : rien de connu, ou session Plasma).
inline QStringList hyprWallpaper(const QString& file) {
    if (!isHyprland()) return {};
    if (hasCaelestia()) return {QStringLiteral("caelestia"), QStringLiteral("wallpaper"), QStringLiteral("-f"), file};
    if (has(QStringLiteral("swww"))) return {QStringLiteral("swww"), QStringLiteral("img"), file};
    if (has(QStringLiteral("hyprctl"))) return {QStringLiteral("hyprctl"), QStringLiteral("hyprpaper"), QStringLiteral("reload"), QStringLiteral(",") + file};
    return {};
}

// Lance un programme détaché (nouvelle session) ; false si la liste est vide ou le lancement échoue.
inline bool launch(const QStringList& argv) { return !argv.isEmpty() && QProcess::startDetached(argv.first(), argv.mid(1)); }

// Agent polkit : c'est lui qui affiche la demande de mot de passe des actions root (pkexec). Plasma en
// lance un ; une session Hyprland n'en a pas toujours. S'il n'y en a aucun, le premier installé est lancé.
inline bool polkitAgentRunning() {
#ifdef Q_OS_UNIX
    const uint uid = ::getuid();
    QDirIterator it(QStringLiteral("/proc"), QDir::Dirs | QDir::NoDotAndDotDot);
    while (it.hasNext()) {
        const QString dir = it.next();
        if (QFileInfo(dir).ownerId() != uid) continue;
        QFile f(dir + QStringLiteral("/cmdline"));
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QString exe = QFileInfo(QString::fromUtf8(f.read(512).split('\0').value(0))).fileName().toLower();
        if ((exe.contains(QLatin1String("polkit")) && exe.contains(QLatin1String("agent"))) || exe.contains(QLatin1String("policykit")))
            return true;
    }
#endif
    return false;
}
inline void ensurePolkitAgent() {
    if (isPlasma() || polkitAgentRunning()) return;
    // lancé directement : il hérite de l'affichage (WAYLAND_DISPLAY) de cette session
    for (const char* exe : {"/usr/lib/hyprpolkitagent/hyprpolkitagent", "/usr/libexec/hyprpolkitagent",
                            "/usr/lib/polkit-kde-authentication-agent-1", "/usr/libexec/polkit-kde-authentication-agent-1",
                            "/usr/lib/polkit-gnome/polkit-gnome-authentication-agent-1"})
        if (QFileInfo(QString::fromLatin1(exe)).isExecutable() && QProcess::startDetached(QString::fromLatin1(exe), {})) return;
    // sinon son service utilisateur (sessions lancées par uwsm, qui transmettent l'affichage à systemd)
    for (const char* unit : {"hyprpolkitagent.service", "plasma-polkit-agent.service"})
        if (QFileInfo::exists(QStringLiteral("/usr/lib/systemd/user/") + QString::fromLatin1(unit)) &&
            QProcess::execute(QStringLiteral("systemctl"), {QStringLiteral("--user"), QStringLiteral("start"), QString::fromLatin1(unit)}) == 0)
            return;
}

}  // namespace session
