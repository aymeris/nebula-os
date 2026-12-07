// Nébula OS — outils du système (C++ / Qt Core) : un seul programme, plusieurs commandes.
//
// Installé en /usr/lib/nebula/nebula-system ; chaque commande y est aussi un lien symbolique
// (/usr/lib/nebula/snapshots → nebula-system…), ce qui garde les chemins des services systemd,
// de nebula-helper et de l'autostart :
//
//   snapshots setup|status|create [texte]|undo   instantanés Btrfs (snapper)       root
//   system-setup        dépôt Nébula + instantanés, à chaque démarrage           root
//   report              « Signaler un problème » (rapport anonyme)               root (pkexec)
//   autotune            optimisation selon le matériel, à chaque démarrage       root
//   autotune-session    optimisation dans la session, à la connexion             utilisateur
//   firstboot           pare-feu et profil d'énergie (premier démarrage)         root
//   flatpak-firstboot   données Flathub et applications préinstallées            root
//   install-osint       boîte à outils OSINT (construction de l'ISO, store)      root
//   screen-colors       vibrance, température et contraste de l'écran (store)    utilisateur
//
// Appel direct : nebula-system <commande> [arguments].
// Aucun shell : chaque programme externe est lancé avec une liste d'arguments (QProcess).
// Tests : NEBULA_SNAP_ROOT / NEBULA_SNAP_CONFIG (instantanés sur un autre volume Btrfs),
//         NEBULA_ROOT + DRY_RUN=1 (autotune sur un faux système), NEBULA_SLEEP (session).

#include <QCoreApplication>
#include <QList>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QSysInfo>
#include <QTemporaryDir>
#include <QThread>

#include <cerrno>
#include <cstdio>
#include <fcntl.h>
#include <pwd.h>
#include <sys/stat.h>
#include <unistd.h>
#include <functional>
#include <vector>

#include "deploy.h"
#include "screencolors.h"
#include "clitr.h"  // messages en anglais : T("…"), dictionnaire /usr/share/nebula/i18n/cli-en.json
#include "distro.h"
#include "session.h"  // Plasma ou Hyprland : terminal, explorateur, gestionnaire des tâches

namespace {

// ───────────────────────────────────────────────────────────── utilitaires

void print(const QString& s) {
    std::fputs(s.toUtf8().constData(), stdout);
    std::fflush(stdout);
}
void say(const QString& s) { print("\n▸ " + s + "\n"); }
void warn(const QString& s) { print("⚠ " + s + "\n"); }
int fail(const QString& s) {
    print("✗ " + s + "\n");
    return 1;
}
// Texte de T() ou littéral : converti ici, une seule fois, et non à chaque appel (binaire plus petit)
__attribute__((noinline)) void print(const char* s) { print(QString::fromUtf8(s)); }
__attribute__((noinline)) void say(const char* s) { say(QString::fromUtf8(s)); }
__attribute__((noinline)) void warn(const char* s) { warn(QString::fromUtf8(s)); }
__attribute__((noinline)) int fail(const char* s) { return fail(QString::fromUtf8(s)); }

bool has(const QString& cmd) { return !QStandardPaths::findExecutable(cmd).isEmpty(); }
bool isDir(const QString& p) { return QFileInfo(p).isDir(); }
// comme « [ -e ] » mais vrai aussi pour un lien cassé
bool present(const QString& p) {
    const QFileInfo i(p);
    return i.exists() || i.isSymLink();
}
QString envOr(const char* name, const QString& def) {
    const QString v = qEnvironmentVariable(name);
    return v.isEmpty() ? def : v;
}

// /proc et /sys annoncent une taille nulle : lecture jusqu'à la fin du fichier
QByteArray readFile(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}
QString readText(const QString& path) { return QString::fromUtf8(readFile(path)).trimmed(); }

constexpr QFileDevice::Permissions kMode644 =
    QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther;
constexpr QFileDevice::Permissions kMode755 = kMode644 | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther;

bool saveFile(const QString& path, const QByteArray& data, QFileDevice::Permissions mode = kMode644) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) return false;
    return QFile::setPermissions(path, mode);
}
// N'écrit que si le contenu change ; vrai = fichier modifié
bool writeIfChanged(const QString& path, const QString& content) {
    QByteArray cur = readFile(path);
    while (cur.endsWith('\n')) cur.chop(1);
    if (QFileInfo::exists(path) && cur == content.toUtf8()) return false;
    return saveFile(path, content.toUtf8() + '\n');
}
void touch(const QString& path) {
    QFile f(path);
    if (f.open(QIODevice::Append)) f.close();
}
QStringList entries(const QString& dir, const QStringList& filters = {}) {
    return QDir(dir).entryList(filters, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System | QDir::Hidden, QDir::Name);
}

// ── programmes externes ──
enum class Ch { Show, Quiet, Capture };  // affiché, jeté, ou capturé (stderr capturé = fusionné)
struct Result {
    int code = 127;  // 127 : introuvable, 124 : délai dépassé
    QByteArray out;
    bool ok() const { return code == 0; }
};

Result exec(const QStringList& argv, Ch out = Ch::Show, Ch err = Ch::Show, int timeoutMs = -1) {
    Result r;
    if (argv.isEmpty()) return r;
    QProcess p;
    p.setStandardInputFile(QProcess::nullDevice());
    if (out == Ch::Capture && err == Ch::Capture) p.setProcessChannelMode(QProcess::MergedChannels);
    else if (out == Ch::Show && err == Ch::Show) p.setProcessChannelMode(QProcess::ForwardedChannels);
    else if (out == Ch::Show) p.setProcessChannelMode(QProcess::ForwardedOutputChannel);
    else if (err == Ch::Show) p.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    if (out == Ch::Quiet) p.setStandardOutputFile(QProcess::nullDevice());
    if (err == Ch::Quiet) p.setStandardErrorFile(QProcess::nullDevice());
    std::fflush(stdout);
    p.start(argv.first(), argv.mid(1));
    if (!p.waitForStarted(15000)) return r;
    if (!p.waitForFinished(timeoutMs)) {
        p.kill();
        p.waitForFinished(3000);
        r.code = 124;
    } else {
        r.code = p.exitStatus() == QProcess::NormalExit ? p.exitCode() : 128;
    }
    if (out == Ch::Capture) r.out = p.readAllStandardOutput();
    return r;
}
int run(const QStringList& argv) { return exec(argv).code; }
bool quiet(const QStringList& argv) { return exec(argv, Ch::Quiet, Ch::Quiet).ok(); }
QString capture(const QStringList& argv) { return QString::fromUtf8(exec(argv, Ch::Capture, Ch::Quiet).out).trimmed(); }

QStringList splitLines(const QString& text) {
    QStringList l = text.split('\n');
    if (!l.isEmpty() && l.last().isEmpty()) l.removeLast();
    return l;
}
QString joinLines(const QStringList& l) { return l.isEmpty() ? QString() : l.join('\n') + '\n'; }
QString head(const QString& text, int n) { return joinLines(splitLines(text).mid(0, n)); }
QString tail(const QString& text, int n) {
    const QStringList l = splitLines(text);
    return joinLines(l.mid(qMax(0, int(l.size()) - n)));
}
// grep -E [-A after] : lignes qui correspondent (et les « after » suivantes), groupes séparés par « -- »
QString grep(const QString& text, const QRegularExpression& re, int after = 0) {
    const QStringList l = splitLines(text);
    QString out;
    int last = -1, until = -1;
    for (int i = 0; i < l.size(); ++i) {
        if (re.match(l[i]).hasMatch()) {
            if (after > 0 && last >= 0 && i > last + 1) out += "--\n";
            until = i + after;
        }
        if (i <= until) {
            out += l[i] + '\n';
            last = i;
        }
    }
    return out;
}

// ───────────────────────────────────────────────────────────── snapshots
// L'installateur met le système sur Btrfs, en sous-volumes : @ (le système), @home (vos
// fichiers), @cache et @log. Seul @ est photographié : revenir en arrière ne touche jamais à
// vos documents. Avant chaque mise à jour, snapper prend un instantané « avant » puis
// « après » (crochet /etc/apt/apt.conf.d/80snapper sur Debian, paquet snap-pac sur Arch).

struct Snap {
    QString mnt = envOr("NEBULA_SNAP_ROOT", "/");
    QString cfg = envOr("NEBULA_SNAP_CONFIG", "root");
    bool test = !qEnvironmentVariable("NEBULA_SNAP_ROOT").isEmpty();

    QStringList snapper(const QStringList& a) const { return QStringList{"snapper", "--no-dbus", "-c", cfg} + a; }
    QString fstype() const { return capture({"findmnt", "-no", "FSTYPE", mnt}); }
    bool onBtrfs() const { return fstype() == QLatin1String("btrfs"); }
    bool ready() const { return has("snapper") && QFileInfo::exists("/etc/snapper/configs/" + cfg); }
};

int needReady(const Snap& s) {
    if (isDir("/run/live") && !s.test)
        return fail(T("Session live (clé USB) : les points de restauration seront disponibles après l'installation de Nébula OS."));
    if (!s.onBtrfs())
        return fail(T("Le système n'est pas installé sur Btrfs : les instantanés ne sont pas disponibles.\n"
                    "  (Choisissez « btrfs » dans l'installateur pour en profiter : c'est le choix par défaut.)"));
    if (!s.ready()) return fail(T("Les instantanés ne sont pas encore prêts (redémarrez l'ordinateur)."));
    return 0;
}

void listSnapshots(const Snap& s) {
    say(T("Points de restauration"));
    if (!exec(s.snapper({"list", "--columns", "number,type,date,description"}), Ch::Show, Ch::Quiet).ok())
        run(s.snapper({"list"}));
}

int snapshots(const QStringList& args) {
    const Snap s;
    static const QRegularExpression cfgRe(QStringLiteral("^[A-Za-z0-9_-][A-Za-z0-9_.-]{0,63}$"));
    if (!cfgRe.match(s.cfg).hasMatch() || !s.mnt.startsWith('/')) {
        std::fputs(T("snapshots : NEBULA_SNAP_ROOT / NEBULA_SNAP_CONFIG invalides\n"), stderr);
        return 2;
    }
    const QString cmd = args.value(0, "status");

    if (cmd == "setup") {
        if (isDir("/run/live") || !s.onBtrfs() || !has("snapper") || s.ready()) return 0;
        // /.snapshots peut déjà exister (sous-volume laissé par une installation précédente)
        QString base = s.mnt;
        while (base.endsWith('/')) base.chop(1);
        const QString dir = base + "/.snapshots";
        if (isDir(dir) && QDir(dir).isEmpty(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System))
            if (!quiet({"btrfs", "subvolume", "delete", dir})) QDir().rmdir(dir);
        if (run(s.snapper({"create-config", s.mnt})) != 0) return fail(T("snapper create-config a échoué"));
        // Pas d'instantané toutes les heures (le disque se remplirait) : seulement avant/après
        // chaque mise à jour, et les plus anciens sont supprimés automatiquement.
        run(s.snapper({"set-config", "TIMELINE_CREATE=no", "NUMBER_CLEANUP=yes", "NUMBER_LIMIT=12",
                       "NUMBER_LIMIT_IMPORTANT=4", "SPACE_LIMIT=0.3", "FREE_LIMIT=0.2"}));
        run(s.snapper({"create", "-c", "number", "-u", "important=yes", "-d", T("Installation de Nébula OS")}));
        quiet({"systemctl", "enable", "--now", "snapper-cleanup.timer"});
        quiet({"systemctl", "disable", "--now", "snapper-timeline.timer"});
        print(T("Instantanés Btrfs prêts\n"));
        return 0;
    }
    if (cmd == "status") {
        const QString fs = s.fstype();
        if (fs != QLatin1String("btrfs")) {
            print(T("Système de fichiers : ") + fs + T(" — instantanés indisponibles (Btrfs requis).\n"));
            return 0;
        }
        if (!s.ready()) {
            print(T("Instantanés : en préparation (au prochain démarrage).\n"));
            return 0;
        }
        listSnapshots(s);
        return 0;
    }
    if (cmd == "create") {
        if (const int e = needReady(s)) return e;
        QString desc = args.value(1).simplified().left(200);
        if (desc.isEmpty()) desc = T("Point de restauration manuel");
        say(T("Création d'un point de restauration"));
        const Result r = exec(s.snapper({"create", "-c", "number", "-u", "important=yes", "-p", "-d", desc}), Ch::Capture, Ch::Show);
        if (!r.ok()) return fail(T("Échec de la création"));
        print(T("✓ Instantané n° ") + QString::fromUtf8(r.out).trimmed() + " : « " + desc + " »\n");
        listSnapshots(s);
        return 0;
    }
    if (cmd == "undo") {
        if (const int e = needReady(s)) return e;
        // dernier couple « avant / après » (une mise à jour)
        QString pre, post;
        static const QRegularExpression num(QStringLiteral("^[0-9]+$"));
        const QString csv = QString::fromUtf8(
            exec(s.snapper({"--csvout", "list", "--columns", "number,type,pre-number"}), Ch::Capture, Ch::Quiet).out);
        for (const QString& line : splitLines(csv)) {
            const QStringList f = line.split(',');
            if (f.size() >= 3 && num.match(f[0]).hasMatch() && f[1] == QLatin1String("post") && num.match(f[2]).hasMatch()) {
                pre = f[2];
                post = f[0];
            }
        }
        if (post.isEmpty()) return fail(T("Aucune mise à jour à annuler : pas encore d'instantané « avant / après »."));
        QString what;
        const QString desc = QString::fromUtf8(
            exec(s.snapper({"--csvout", "list", "--columns", "number,date,description"}), Ch::Capture, Ch::Quiet).out);
        for (const QString& line : splitLines(desc))
            if (line.section(',', 0, 0) == pre) {
                what = line.section(',', 1);
                break;
            }
        say(T("Annulation de la mise à jour : instantanés ") + pre + " → " + post + " (" + what + ")");
        // filet de sécurité : l'état actuel est gardé, l'annulation elle-même peut être annulée
        const QString safe = QString::fromUtf8(
            exec(s.snapper({"create", "-c", "number", "-p", "-d", T("Avant l'annulation de la mise à jour ") + pre + ".." + post}),
                 Ch::Capture, Ch::Show).out).trimmed();
        if (!safe.isEmpty()) print(T("État actuel sauvegardé (instantané n° ") + safe + ").\n");
        if (run(s.snapper({"undochange", pre + ".." + post})) != 0)
            return fail(T("L'annulation a échoué (voir le journal ci-dessus)"));
        say(T("Mise à jour annulée"));
        print(T("Redémarrez l'ordinateur pour terminer (le noyau et les services reprennent leur version d'avant).\n"
              "Vos fichiers personnels (dossier /home) n'ont pas été touchés.\n"));
        return 0;
    }
    std::fputs(T("usage : snapshots setup | status | create [texte] | undo\n"), stderr);
    return 2;
}

// ───────────────────────────────────────────────────────────── system-setup
// Réglages du système installé, vérifiés à chaque démarrage (rapide, sans effet si tout est
// déjà en place) : dépôt Nébula activé dès que sa clé est là, instantanés Btrfs préparés.

int systemSetup(const QStringList&) {
    if (isDir("/run/live")) return 0;  // session « live » : rien à faire
    const QString key = "/usr/share/keyrings/nebula-archive-keyring.gpg", tpl = "/usr/share/nebula/nebula.sources",
                  src = "/etc/apt/sources.list.d/nebula.sources", off = "/var/lib/nebula/repo-disabled";
    if (QFileInfo(key).size() > 0 && QFileInfo::exists(tpl) && !present(src) && !present(off)) {
        const QByteArray data = readFile(tpl);
        if (!data.isEmpty() && saveFile(src, data)) print(T("Dépôt Nébula OS activé\n"));
    }
    snapshots({"setup"});
    return 0;
}

// ───────────────────────────────────────────────────────────── report
// « Signaler un problème » : un seul fichier texte avec ce qu'il faut pour comprendre une panne
// (matériel, pilotes, erreurs récentes), sans données personnelles : nom de l'ordinateur,
// noms d'utilisateur, adresses IP et MAC, numéros de série, identifiants de disques, réseaux
// Wi-Fi et adresses e-mail. Enregistré sur le Bureau de l'utilisateur ; rien n'est envoyé.

QString anonymize(QString t) {
    struct Rule {
        const char* re;
        const char* to;
    };
    // [^…\n] : une règle ne déborde jamais sur la ligne suivante (comme sed, ligne par ligne)
    static const Rule rules[] = {
        {R"(([0-9a-fA-F]{2}[:-]){5}[0-9a-fA-F]{2})", T("<adresse-MAC>")},
        {R"(\b([0-9]{1,3}\.){3}[0-9]{1,3}\b)", T("<adresse-IP>")},
        {R"(\b([0-9a-fA-F]{1,4}:){4,7}[0-9a-fA-F]{1,4}\b)", T("<adresse-IPv6>")},
        {R"(\b[0-9a-fA-F]{1,4}::[0-9a-fA-F:]*)", T("<adresse-IPv6>")},
        {R"([A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,})", T("<e-mail>")},
        {R"(\b[0-9a-fA-F]{8}-([0-9a-fA-F]{4}-){3}[0-9a-fA-F]{12}\b)", T("<identifiant>")},
        {R"((([Ss]erial|SerialNumber|serial_number|iSerial)[^:=\n]*[:=] *)[^ \n]+)", T("\\1<numéro-de-série>")},
        {R"(([Ss][Ss][Ii][Dd][^:=\n]*[:=] *)('[^'\n]*'|"[^"\n]*"|[^ ,\n]+))", T("\\1<réseau-wifi>")},
    };
    for (const Rule& r : rules) t.replace(QRegularExpression(QString::fromUtf8(r.re)), QString::fromUtf8(r.to));
    // « nebula » est le nom générique de la session live : on le garde (sinon « nebula-perf » serait abîmé)
    const QString host = QSysInfo::machineHostName();
    if (!host.isEmpty() && host != QLatin1String("nebula"))
        t.replace(QRegularExpression("\\b" + QRegularExpression::escape(host) + "\\b"), "<ordinateur>");
    // comptes humains (UID 1000 à 59999) : nom et dossier personnel remplacés
    for (const QString& line : splitLines(QString::fromUtf8(readFile("/etc/passwd")))) {
        const QStringList f = line.split(':');
        if (f.size() < 7) continue;
        bool ok = false;
        const uint uid = f[2].toUInt(&ok);
        if (!ok || uid < 1000 || uid >= 60000) continue;
        const QString& name = f[0];
        const QString& home = f[5];
        if (name.size() < 2 || name == QLatin1String("nebula")) continue;
        if (home.size() > 1) t.replace(home, "/home/<utilisateur>");
        t.replace(QRegularExpression("\\b" + QRegularExpression::escape(name) + "\\b"), "<utilisateur>");
    }
    return t;
}

struct ReportText {
    QString text;
    void section(const QString& title) { text += "\n\n════════ " + title + " ════════\n"; }
    void block(const QString& title, const QString& body) {
        text += "\n── " + title + '\n' + head(body, 400);
    }
    // n'échoue jamais ; 20 s maximum par commande
    QString cmd(const QStringList& argv, Ch err = Ch::Capture) {
        const Result r = exec(argv, Ch::Capture, err, 20000);
        if (r.code == 127 && r.out.isEmpty()) return "(" + argv.first() + T(" : commande indisponible)\n");
        return QString::fromUtf8(r.out);
    }
    void run(const QString& title, const QStringList& argv) { block(title, cmd(argv)); }
};

int report(const QStringList&) {
    qputenv("LC_ALL", "C.UTF-8");
    // utilisateur qui a demandé le rapport (pkexec) : le fichier est pour lui
    bool ok = false;
    uid_t uid = qEnvironmentVariable("PKEXEC_UID").toUInt(&ok);
    if (!ok) uid = ::getuid();
    const passwd* pw = ::getpwuid(uid);
    if (!pw || !pw->pw_dir || !isDir(QFile::decodeName(pw->pw_dir))) {
        std::fputs(T("✗ Dossier personnel introuvable\n"), stderr);
        return 1;
    }
    const QString userName = QFile::decodeName(pw->pw_name);
    const QString home = QFileInfo(QFile::decodeName(pw->pw_dir)).canonicalFilePath();
    // Bureau de l'utilisateur, seulement s'il est bien dans son dossier et à lui (jamais ailleurs)
    QString dest = home;
    const QString desktop = QFileInfo(capture({"runuser", "-u", userName, "--", "xdg-user-dir", "DESKTOP"})).canonicalFilePath();
    if (!desktop.isEmpty() && desktop.startsWith(home + '/') && isDir(desktop) && QFileInfo(desktop).ownerId() == uid)
        dest = desktop;

    ReportText r;
    r.text = T("Rapport Nébula OS — ") + QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm") +
             T("\nDonnées personnelles retirées automatiquement. Relisez-le avant de le partager.\n");
    r.section(T("Système"));
    r.block("Version", QString::fromUtf8(readFile("/etc/os-release")));
    if (QFileInfo::exists("/usr/share/nebula/package-version"))
        r.block("Nébula OS", QString::fromUtf8(readFile("/usr/share/nebula/package-version")));
    r.run(T("Noyau"), {"uname", "-srvm"});
    r.run("Sessions", {"loginctl", "list-sessions", "--no-legend"});
    r.block(T("Démarrage depuis"), QString(isDir("/run/live") ? T("clé USB (session live)") : T("système installé")) + '\n' +
                                    (isDir("/sys/firmware/efi") ? "UEFI" : "BIOS") + '\n');
    r.run(T("Système de fichiers"), {"findmnt", "-no", "SOURCE,FSTYPE,OPTIONS", "/"});
    r.run(T("Mode de performance"), {"nebula-perf", "status"});
    r.run(T("Instantanés"), {QCoreApplication::applicationFilePath(), "snapshots", "status"});

    r.section(T("Matériel"));
    static const QRegularExpression cpuRe(R"(Model name|^CPU\(s\)|Thread|MHz)");
    r.block(T("Processeur"), grep(r.cmd({"lscpu"}), cpuRe));
    r.run(T("Mémoire"), {"free", "-h"});
    const QString pci = r.cmd({"lspci", "-nnk"});
    static const QRegularExpression gpuRe("VGA|3D|Display"), netRe("Network|Ethernet|Wireless");
    r.block(T("Carte(s) graphique(s) et pilotes"), grep(pci, gpuRe, 3));
    r.block(T("Réseau (cartes)"), grep(pci, netRe, 3));
    r.run("USB", {"lsusb"});
    r.run(T("Disques"), {"lsblk", "-o", "NAME,SIZE,TYPE,FSTYPE,MOUNTPOINTS,MODEL"});
    r.run(T("Espace disque"), {"df", "-h", "-x", "tmpfs", "-x", "devtmpfs", "-x", "squashfs", "-x", "overlay"});
    QString bat;
    for (const QString& b : entries("/sys/class/power_supply", {"BAT*"})) {
        const QString dir = "/sys/class/power_supply/" + b;
        for (const char* pattern : {"status", "capacity", "energy_full*", "charge_full*"})
            for (const QString& f : entries(dir, {QLatin1StringView(pattern).toString()}))
                for (const QString& l : splitLines(QString::fromUtf8(readFile(dir + '/' + f))))
                    if (!l.isEmpty()) bat += dir + '/' + f + ':' + l + '\n';
    }
    r.block(T("Batterie"), bat);
    r.block(T("Températures"), has("sensors") ? r.cmd({"sensors"}) : T("(sensors non installé)\n"));

    r.section(T("Pilotes et firmwares"));
    static const QRegularExpression modRe("^(amdgpu|radeon|nvidia|nouveau|i915|xe) ");
    r.block(T("Modules graphiques chargés"), grep(r.cmd({"lsmod"}), modRe));
    static const QRegularExpression fwRe("firmware.*(fail|missing|not found)", QRegularExpression::CaseInsensitiveOption);
    r.block(T("Firmwares manquants"), tail(grep(r.cmd({"journalctl", "-k", "-b", "--no-pager"}), fwRe), 30));

    r.section(T("Erreurs récentes"));
    r.run(T("Erreurs de ce démarrage (système)"), {"journalctl", "-b", "-p", "err", "--no-pager", "-n", "120"});
    r.run(T("Erreurs du démarrage précédent"), {"journalctl", "-b", "-1", "-p", "err", "--no-pager", "-n", "60"});
    r.run(T("Services en échec"), {"systemctl", "--failed", "--no-legend"});
    r.block(T("Noyau (avertissements)"), tail(r.cmd({"journalctl", "-k", "-b", "-p", "warning", "--no-pager"}), 60));
    const QString crashes = tail(r.cmd({"coredumpctl", "list", "--no-pager"}, Ch::Quiet), 15);
    r.block(T("Plantages d'applications"), crashes.trimmed().isEmpty() ? T("(aucun)\n") : crashes);

    r.section(T("Mises à jour et paquets"));
    if (distro::isArch()) {
        static const QRegularExpression secRe("^\\[[A-Za-z0-9_-]+\\]");
        r.block(T("Distribution"), distro::info().pretty + '\n');
        r.block(T("Dépôts"), grep(QString::fromUtf8(readFile("/etc/pacman.conf")), secRe));
        r.block(T("Paquets cassés"), tail(r.cmd({"pacman", "-Dk"}, Ch::Quiet), 10));
        static const QRegularExpression pacRe("\\[ALPM\\] (installed|upgraded|removed) ");
        r.block(T("Dernières installations"), tail(grep(QString::fromUtf8(readFile("/var/log/pacman.log")), pacRe), 25));
    } else {
    QStringList sources{"/etc/apt/sources.list"};
    QDirIterator it("/etc/apt/sources.list.d", QDir::Files, QDirIterator::Subdirectories);
    QStringList more;
    while (it.hasNext()) more << it.next();
    more.sort();
    sources += more;
    QString repos;
    static const QRegularExpression repoRe("^(URIs|Suites|deb )");
    for (const QString& f : sources) repos += grep(QString::fromUtf8(readFile(f)), repoRe);
    r.block(T("Dépôts"), repos);
    r.block(T("Paquets cassés"), r.cmd({"dpkg", "--audit"}) + tail(r.cmd({"apt-get", "check"}), 5));
    static const QRegularExpression dpkgRe(" install | upgrade ");
    r.block(T("Dernières installations"), tail(grep(QString::fromUtf8(readFile("/var/log/dpkg.log")), dpkgRe), 25));
    }
    r.block("Flatpak", head(r.cmd({"flatpak", "list", "--app", "--columns=application,version"}, Ch::Quiet), 80));

    const QByteArray data = anonymize(r.text).toUtf8();

    // Création sûre (root dans le dossier d'un utilisateur) : jamais d'écrasement ni de lien suivi
    const QString base = dest + "/rapport-nebula-" + QDateTime::currentDateTime().toString("yyyyMMdd-HHmm");
    QString out;
    int fd = -1;
    for (int i = 1; i <= 9 && fd < 0; ++i) {
        out = base + (i > 1 ? "-" + QString::number(i) : QString()) + ".txt";
        fd = ::open(QFile::encodeName(out).constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
        if (fd < 0 && errno != EEXIST) break;
    }
    bool written = fd >= 0;
    for (qsizetype done = 0; written && done < data.size();) {
        const ssize_t n = ::write(fd, data.constData() + done, size_t(data.size() - done));
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) written = false;
        else done += n;
    }
    if (fd >= 0) {
        written = written && ::fchown(fd, uid, gid_t(-1)) == 0 && ::fchmod(fd, 0600) == 0;
        ::close(fd);
    }
    if (!written) {
        if (fd >= 0) QFile::remove(out);
        std::fputs(T("✗ Impossible d'écrire le rapport\n"), stderr);
        return 1;
    }
    QString shown = out;
    if (shown.startsWith(home + '/')) shown = "~" + shown.mid(home.size());
    print(T("\n▸ Rapport enregistré : ") + shown + "\n");
    print("  " + QString::number(data.count('\n')) +
          T(" lignes. Relisez-le, puis joignez-le à votre message (forum, GitHub, ami qui vous aide).\n"
          "  Rien n'a été envoyé : vous décidez avec qui le partager.\n"));
    return 0;
}

// ───────────────────────────────────────────────────────────── autotune
// Optimisation automatique selon le matériel (à chaque démarrage, en root). Analyse le PC
// (processeur, mémoire, cartes graphiques, portable ou fixe, machine virtuelle) et adapte les
// réglages. Les choix modifiables par l'utilisateur (profil d'énergie) ne sont appliqués qu'une
// fois par configuration matérielle : un changement manuel est respecté tant que le matériel
// ne change pas. Rapport lisible par Nébula Store : /var/lib/nebula/autotune.json

int autotune(const QStringList&) {
    const QString R = qEnvironmentVariable("NEBULA_ROOT");
    const bool dry = qEnvironmentVariable("DRY_RUN") == QLatin1String("1");
    const QString state = R + "/var/lib/nebula";
    QStringList applied, notes;  // ce qui a été fait (affiché dans le store) ; conseils
    auto log = [](const QString& s) { print("[autotune] " + s + "\n"); };
    auto did = [&](const QString& s) { applied << s; log(s); };
    auto note = [&](const QString& s) { notes << s; log("conseil : " + s); };
    auto act = [&](const QStringList& a) {
        if (dry) log("(simulation) " + a.join(' '));
        else exec(a, Ch::Show, Ch::Quiet);
    };

    // ── détection
    qint64 ramMb = 0;
    for (const QString& l : splitLines(QString::fromUtf8(readFile(R + "/proc/meminfo"))))
        if (l.startsWith("MemTotal:")) {
            ramMb = l.section(':', 1).simplified().section(' ', 0, 0).toLongLong() / 1024;
            break;
        }
    QString cpuVendor, cpuModel;
    int threads = 1;
    if (QFile ci(R + "/proc/cpuinfo"); ci.open(QIODevice::ReadOnly)) {
        threads = 0;
        for (const QString& l : splitLines(QString::fromUtf8(ci.readAll()))) {
            if (l.startsWith("processor")) ++threads;
            else if (cpuVendor.isEmpty() && l.startsWith("vendor_id")) cpuVendor = l.section(": ", 1, 1);
            else if (cpuModel.isEmpty() && l.startsWith("model name")) cpuModel = l.section(": ", 1, 1);
        }
    }

    bool laptop = false;
    const QString psDir = R + "/sys/class/power_supply";
    for (const QString& ps : entries(psDir)) {
        const QString p = psDir + '/' + ps;
        if (!QFileInfo::exists(p + "/type")) continue;
        // « scope=Device » : batterie d'une souris ou d'une manette, pas du PC
        if (readText(p + "/type") == QLatin1String("Battery") && readText(p + "/scope") != QLatin1String("Device")) laptop = true;
    }

    QString virt = "none";
    if (R.isEmpty() && has("systemd-detect-virt")) {
        virt = capture({"systemd-detect-virt"});
        static const QRegularExpression ok(QStringLiteral("^[a-z0-9-]{1,32}$"));
        if (!ok.match(virt).hasMatch()) virt = "none";
    } else {
        const QString v = readText(R + "/sys/class/dmi/id/sys_vendor");
        if (v.contains("QEMU")) virt = "qemu";
        else if (v.contains("innotek") || v.contains("VirtualBox")) virt = "oracle";
        else if (v.contains("VMware")) virt = "vmware";
        else if (v.contains("Microsoft") && readText(R + "/sys/class/dmi/id/product_name") == QLatin1String("Virtual Machine"))
            virt = "microsoft";
    }

    // Cartes graphiques : lecture directe de /sys (pas besoin de lspci)
    QStringList gpus;  // "fournisseur:pilote:carte"
    bool hasAmd = false, hasNvidia = false, hasIntel = false, hwGpu = false;
    QString amdCard;
    qint64 amdVram = 0;
    const QString pciDir = R + "/sys/bus/pci/devices";
    for (const QString& e : entries(pciDir)) {
        const QString dev = pciDir + '/' + e;
        if (!QFileInfo::exists(dev + "/class")) continue;
        const QString cls = readText(dev + "/class");
        if (!cls.startsWith("0x0300") && !cls.startsWith("0x0302") && !cls.startsWith("0x0380")) continue;
        const QString vendor = readText(dev + "/vendor");
        const QString link = QFileInfo(dev + "/driver").symLinkTarget();
        const QString driver = link.isEmpty() ? QString() : QFileInfo(link).fileName();
        const QString card = entries(dev + "/drm", {"card*"}).value(0);
        QString name = "virtuel";
        if (vendor == QLatin1String("0x1002")) {
            name = "amd";
            hasAmd = hwGpu = true;
            const qint64 vram = readText(dev + "/mem_info_vram_total").toLongLong();
            if (!card.isEmpty() && vram >= amdVram) {
                amdVram = vram;
                amdCard = card.mid(4);
            }
        } else if (vendor == QLatin1String("0x10de")) {
            name = "nvidia";
            hasNvidia = hwGpu = true;
        } else if (vendor == QLatin1String("0x8086")) {
            name = "intel";
            hasIntel = hwGpu = true;
        }
        gpus << name + ':' + (driver.isEmpty() ? "aucun" : driver) + ':' + (card.isEmpty() ? "?" : card);
    }

    // même empreinte que l'ancien script : une mise à jour ne réapplique pas le profil d'énergie
    const QString fpInput = cpuModel + '|' + QString::number(ramMb) + '|' + (laptop ? "1" : "0") + '|' + virt + '|' + gpus.join(' ');
    const QString fp = QString::fromLatin1(QCryptographicHash::hash(fpInput.toUtf8(), QCryptographicHash::Md5).toHex().left(16));
    const bool newHw = fp != readText(state + "/autotune.hw");
    log(T("matériel : ") + (cpuModel.isEmpty() ? "?" : cpuModel) + " · " + QString::number(threads) + " threads · " +
        QString::number(ramMb) + " Mo · portable=" + (laptop ? "1" : "0") + " · virtuel=" + virt +
        " · GPU=" + (gpus.isEmpty() ? T("aucune") : gpus.join(' ')));

    // ── énergie : profil appliqué seulement quand le matériel change (choix de l'utilisateur respecté)
    if (virt == QLatin1String("none") && has("powerprofilesctl")) {
        if (newHw) act({"powerprofilesctl", "set", laptop ? "balanced" : "performance"});
        const QString cur = capture({"powerprofilesctl", "get"});
        if (cur == QLatin1String("performance")) did(T("Profil d'énergie : performances maximales"));
        else if (cur == QLatin1String("balanced")) did(T("Profil d'énergie : équilibré"));
        else if (cur == QLatin1String("power-saver")) did(T("Profil d'énergie : économie"));
    }
    const QString nmWifi = R + "/etc/NetworkManager/conf.d/90-nebula-wifi.conf";
    if (laptop) {
        if (!dry) QFile::remove(nmWifi);
        did(T("Portable : économies d'énergie du Wi-Fi conservées (autonomie)"));
    } else {
        writeIfChanged(nmWifi, "# Nébula autotune : PC fixe → Wi-Fi sans mise en veille (latence plus basse en jeu)\n"
                               "[connection]\n"
                               "wifi.powersave = 2");
        did(T("PC fixe : Wi-Fi sans mise en veille (moins de latence)"));
    }

    // ── mémoire : petite RAM → zram plus grand ; grosse RAM → zram plus petit, cache disque généreux
    if (ramMb > 0) {
        const QString ram = QString::number(ramMb);
        QString zr, msg;
        int swappiness;
        if (ramMb <= 6144) {
            zr = "ram";
            swappiness = 180;
            msg = T("Peu de mémoire (") + ram + T(" Mo) : mémoire compressée égale à la RAM");
        } else if (ramMb <= 16384) {
            zr = "min(ram / 2, 8192)";
            swappiness = 150;
            msg = T("Mémoire compressée : moitié de la RAM");
        } else {
            zr = "min(ram / 4, 8192)";
            swappiness = 100;
            msg = T("Beaucoup de mémoire (") + ram + T(" Mo) : mémoire compressée réduite");
        }
        writeIfChanged(R + "/etc/systemd/zram-generator.conf", "# Nébula autotune : adapté à " + ram + " Mo de RAM\n"
                                                                "[zram0]\n"
                                                                "zram-size = " + zr + "\n"
                                                                "compression-algorithm = zstd\n"
                                                                "swap-priority = 100");
        did(msg);
        if (writeIfChanged(R + "/etc/sysctl.d/85-nebula-autotune.conf",
                           "# Nébula autotune : adapté à " + ram + " Mo de RAM\nvm.swappiness = " + QString::number(swappiness)) &&
            R.isEmpty())
            act({"sysctl", "-q", "-p", "/etc/sysctl.d/85-nebula-autotune.conf"});
        did(T("Échange mémoire réglé pour ") + ram + T(" Mo (swappiness ") + QString::number(swappiness) + ")");
    }

    // ── GameMode : la section [gpu] ne vaut que pour une Radeon (la carte qui a le plus de VRAM) ;
    //    désactivée sur Intel / NVIDIA (sinon GameMode signale une erreur au lancement des jeux).
    const QString gm = R + "/etc/gamemode.ini";
    if (!QFileInfo::exists(gm) || readFile(gm).contains("nebula-autotune")) {
        QString gpuSection, gmsg;
        if (hasAmd && !amdCard.isEmpty()) {
            gpuSection = "[gpu]\n"
                         "; Radeon détectée (carte " + amdCard + ") : niveau de performance maximal pendant le jeu\n"
                         "apply_gpu_optimisations=accept-responsibility\n"
                         "gpu_device=" + amdCard + "\n"
                         "amd_performance_level=high";
            gmsg = T("GameMode : Radeon (carte ") + amdCard + T(") en performances maximales pendant les jeux");
        } else {
            gpuSection = "[gpu]\n"
                         "; Pas de Radeon : la gestion GPU de GameMode reste désactivée (le pilote s'en charge)\n"
                         "apply_gpu_optimisations=0";
            gmsg = T("GameMode : réglage processeur uniquement (pas de Radeon)");
        }
        writeIfChanged(gm, "; GameMode — profil Nébula OS, généré pour CE PC (nebula-autotune)\n"
                           "; Activé automatiquement par Steam/Lutris/Heroic, ou avec « gamemoderun %command% ».\n"
                           "; Pour le modifier à la main, supprimez la mention nebula-autotune de la 1re ligne.\n"
                           "\n"
                           "[general]\n"
                           "renice=10\n"
                           "softrealtime=auto\n"
                           "inhibit_screensaver=1\n"
                           "\n" + gpuSection + "\n"
                           "\n"
                           "[cpu]\n"
                           "; garde tous les cœurs actifs (" + QString::number(threads) + " threads)\n"
                           "park_cores=no\n"
                           "pin_cores=no\n"
                           "\n"
                           "[custom]\n"
                           "; bascule vers le mode de performance « jeu » (nebula-perf), puis retour au mode précédent\n"
                           "start=nebula-perf game-start\n"
                           "end=nebula-perf game-end");
        did(gmsg);
    }

    // ── processeur et pilotes
    if (cpuVendor == QLatin1String("AuthenticAMD")) did(T("Processeur AMD : pilote de fréquence amd-pstate actif"));
    else if (cpuVendor == QLatin1String("GenuineIntel")) did(T("Processeur Intel : pilote de fréquence intel_pstate actif"));
    const bool nvidiaDriver = QFileInfo::exists(R + "/proc/driver/nvidia/version");
    if (hasNvidia) {
        if (nvidiaDriver) did(T("Carte NVIDIA : pilote NVIDIA actif"));
        else note(T("Carte NVIDIA sans pilote NVIDIA : ouvrez Pilotes & matériel → NVIDIA pour de vraies performances"));
    }
    if (hasAmd) did(T("Carte Radeon : pilote libre amdgpu, Vulkan RADV"));
    if (hasIntel) did(T("Graphique Intel : accélération vidéo VA-API"));
    static const QMap<QString, QString> virtNames{
        {"oracle", "VirtualBox"}, {"vmware", "VMware"}, {"microsoft", "Hyper-V"}, {"kvm", "QEMU/KVM"}, {"qemu", "QEMU/KVM"}};
    if (virt != QLatin1String("none"))
        note(T("Machine virtuelle (") + virtNames.value(virt, virt) + T(") : rendu graphique logiciel, les effets du bureau sont allégés"));
    else if (!hwGpu)
        note(T("Aucune carte graphique reconnue : les effets du bureau sont allégés"));

    // ── rapport
    const QJsonObject o{
        {"fingerprint", fp},
        {"cpu", cpuModel},
        {"threads", threads},
        {"ram_mb", ramMb},
        {"laptop", laptop},
        {"virtual", virt},
        {"light_effects", virt != QLatin1String("none") || !hwGpu},
        {"nvidia_driver_missing", hasNvidia && !nvidiaDriver},
        {"applied", QJsonArray::fromStringList(applied)},
        {"notes", QJsonArray::fromStringList(notes)},
    };
    saveFile(state + "/autotune.json", QJsonDocument(o).toJson(QJsonDocument::Indented));
    saveFile(state + "/autotune.hw", fp.toLatin1() + '\n');
    return 0;
}

// ───────────────────────────────────────────────────────────── autotune-session
// Optimisation dans la session de l'utilisateur (à la connexion) :
//  1. écrans à leur fréquence maximale (144 Hz, 165 Hz…), une fois par écran ;
//  2. sans accélération graphique (machine virtuelle…) : effets allégés, une fois par matériel ;
//  3. carte NVIDIA sans son pilote : notification avec un bouton vers Pilotes & matériel ;
//  4. dossiers personnels (Documents, Images, Musique…) ; 5. raccourcis façon Windows.
// Chaque réglage n'est fait qu'une fois : si l'utilisateur le change ensuite, il n'est pas écrasé.

int autotuneSession(const QStringList&) {
    const QString R = qEnvironmentVariable("NEBULA_ROOT");
    const QString state = envOr("XDG_STATE_HOME", QDir::homePath() + "/.local/state") + "/nebula";
    QDir().mkpath(state);
    QString fp = readText(R + "/var/lib/nebula/autotune.hw");
    static const QRegularExpression hexRe(QStringLiteral("^[0-9a-f]{1,64}$"));
    if (!hexRe.match(fp).hasMatch()) fp = "inconnu";
    const QJsonObject report = QJsonDocument::fromJson(readFile(R + "/var/lib/nebula/autotune.json")).object();
    auto marker = [&](const QString& name) { return state + '/' + name; };
    auto notify = [](const QString& title, const QString& body) {
        if (has("notify-send")) quiet({"notify-send", "-a", "Nébula OS", "-i", "nebula-logo", title, body});
    };
    QStringList done;

    bool ok = false;
    const double secs = qEnvironmentVariable("NEBULA_SLEEP").toDouble(&ok);
    QThread::msleep(ulong(qBound(0.0, ok ? secs : 4.0, 60.0) * 1000));  // laisse KScreen et KWin démarrer

    // ── 1. écrans
    if (has("kscreen-doctor")) {
        static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_-]*[A-Za-z0-9][A-Za-z0-9_-]*$"));
        auto str = [](const QJsonValue& v) { return v.toVariant().toString(); };
        auto num = [](const QJsonValue& v) { return v.toVariant().toDouble(); };
        const QJsonObject data = QJsonDocument::fromJson(exec({"kscreen-doctor", "-j"}, Ch::Capture, Ch::Quiet, 15000).out).object();
        for (const QJsonValue& ov : data.value("outputs").toArray()) {
            const QJsonObject o = ov.toObject();
            const QJsonArray modes = o.value("modes").toArray();
            if (!o.value("enabled").toBool() || modes.isEmpty()) continue;
            QJsonObject cur;
            for (const QJsonValue& m : modes)
                if (str(m.toObject().value("id")) == str(o.value("currentModeId"))) cur = m.toObject();
            if (cur.isEmpty()) continue;
            QJsonObject best;
            double bestHz = -1;
            for (const QJsonValue& m : modes) {
                const QJsonObject mo = m.toObject();
                if (mo.value("size") != cur.value("size")) continue;
                if (const double hz = num(mo.value("refreshRate")); hz > bestHz) {
                    best = mo;
                    bestHz = hz;
                }
            }
            const double curHz = num(cur.value("refreshRate"));
            const QString name = str(o.value("name")), mode = str(best.value("id"));
            if (bestHz <= curHz + 0.5 || !safe.match(name).hasMatch() || !safe.match(mode).hasMatch()) continue;
            const QString m = marker("refresh-" + name + "-" + fp);
            if (QFileInfo::exists(m)) continue;
            if (quiet({"kscreen-doctor", "output." + name + ".mode." + mode})) {
                touch(m);
                notify(T("Écran ") + name + T(" à ") + QString::number(qRound(bestHz)) + " Hz",
                       T("Nébula a choisi la fréquence maximale de votre écran (au lieu de ") + QString::number(qRound(curHz)) + " Hz).");
            }
        }
        const QString suffix = "-" + fp;
        for (const QString& m : entries(state, {"refresh-*" + suffix}))
            done << T("Écran ") + m.mid(8).chopped(suffix.size()) + T(" réglé sur sa fréquence maximale");
    }

    // ── 2. effets selon le GPU
    if (report.value("light_effects").toBool()) {
        if (!QFileInfo::exists(marker("light-" + fp)) && has("kwriteconfig6")) {
            run({"kwriteconfig6", "--file", "kwinrc", "--group", "Plugins", "--key", "blurEnabled", "false"});
            run({"kwriteconfig6", "--file", "kwinrc", "--group", "Plugins", "--key", "contrastEnabled", "false"});
            run({"kwriteconfig6", "--file", "kwinrc", "--group", "Plugins", "--key", "wobblywindowsEnabled", "false"});
            run({"kwriteconfig6", "--file", "kdeglobals", "--group", "KDE", "--key", "AnimationDurationFactor", "0.5"});
            for (const char* fx : {"blur", "contrast", "wobblywindows"})
                quiet({"dbus-send", "--session", "--type=method_call", "--dest=org.kde.KWin", "/Effects",
                       "org.kde.kwin.Effects.unloadEffect", QStringLiteral("string:%1").arg(QLatin1String(fx))});
            quiet({"dbus-send", "--session", "--type=method_call", "--dest=org.kde.KWin", "/KWin", "org.kde.KWin.reconfigure"});
            touch(marker("light-" + fp));
            notify(T("Effets du bureau allégés"),
                   T("Pas d'accélération graphique détectée : flou et animations réduits pour rester fluide. Réactivables dans Personnaliser."));
        }
        if (QFileInfo::exists(marker("light-" + fp))) done << T("Pas d'accélération graphique : flou coupé et animations plus rapides");
    } else {
        done << T("Accélération graphique disponible : tous les effets restent actifs");
    }

    // ── 4. dossiers personnels (dans la langue du système), comme sous Windows
    if (has("xdg-user-dirs-update")) {
        quiet({"xdg-user-dirs-update"});
        done << T("Dossiers personnels prêts : Bureau, Documents, Images, Musique, Vidéos, Téléchargements");
    }

    // ── 5. raccourcis Nébula (une seule fois ; modifiables ensuite dans Personnaliser › Raccourcis clavier)
    // Ctrl+Maj+Échap → gestionnaire des tâches, Meta+Maj+S → capture d'une zone (comme sous Windows).
    if (!QFileInfo::exists(marker("shortcuts-v1")) && has("kwriteconfig6")) {
        run({"kwriteconfig6", "--file", "kglobalshortcutsrc", "--group", "services", "--group",
             "org.kde.plasma-systemmonitor.desktop", "--key", "_launch", "Ctrl+Shift+Esc\tCtrl+Esc"});
        run({"kwriteconfig6", "--file", "kglobalshortcutsrc", "--group", "services", "--group", "org.kde.spectacle.desktop",
             "--key", "RectangularRegionScreenShot", "Meta+Shift+S\tMeta+Shift+Print"});
        if (has("busctl")) {  // application immédiate (sinon : à la prochaine connexion)
            auto sc = [](const QStringList& a) {
                quiet(QStringList{"busctl", "--user", "call", "org.kde.kglobalaccel", "/kglobalaccel", "org.kde.KGlobalAccel",
                                  "setForeignShortcutKeys", "asa(ai)", "4"} + a);
            };
            // valeurs Qt : Ctrl 0x04000000, Maj 0x02000000, Meta 0x10000000, Échap 0x01000000, Impr 0x01000009
            sc({"org.kde.plasma-systemmonitor.desktop", "_launch", "System Monitor", "Launch",
                "2", "4", "117440512", "0", "0", "0", "4", "83886080", "0", "0", "0"});
            sc({"org.kde.spectacle.desktop", "RectangularRegionScreenShot", "Spectacle", "Capture Rectangular Region",
                "2", "4", "301989971", "0", "0", "0", "4", "318767113", "0", "0", "0"});
        }
        touch(marker("shortcuts-v1"));
    }
    if (QFileInfo::exists(marker("shortcuts-v1")))
        done << T("Raccourcis : Ctrl+Maj+Échap ouvre le gestionnaire des tâches, Meta+Maj+S fait une capture");

    saveFile(state + "/autotune-session.txt", joinLines(done).toUtf8());

    // ── 3. pilote NVIDIA manquant : en dernier, car la notification attend la réponse
    if (report.value("nvidia_driver_missing").toBool() && !QFileInfo::exists(marker("nvidia-" + fp)) && has("notify-send")) {
        touch(marker("nvidia-" + fp));
        const QString action = QString::fromUtf8(
            exec({"notify-send", "-a", "Nébula OS", "-i", "nebula-logo", "-w", "-A", T("open=Installer le pilote"),
                  T("Carte NVIDIA détectée"), T("Installez le pilote NVIDIA pour de vraies performances en jeu.")},
                 Ch::Capture, Ch::Quiet).out).trimmed();
        if (action == QLatin1String("open")) QProcess::startDetached("nebula-store", {"--drivers"});
    }
    return 0;
}

// ───────────────────────────────────────────────────────────── firstboot
// Réglages appliqués une seule fois, au premier démarrage du système installé.

// ───────────────────────────────────────────────────────────── déploiement (clé nebula-deploy)
// Cherche une clé USB (FAT/exFAT, amovible) contenant nebula-deploy/deploy.conf, la monte en lecture
// seule si besoin, et renvoie le contenu validé des fichiers (jamais de chemin venant de la clé).
struct DeployFiles {
    Deploy::Config config;
    QByteArray apps, theme;
};

bool findDeployStick(DeployFiles* out) {
    const Result r = exec({"lsblk", "-J", "-o", "PATH,FSTYPE,RM,HOTPLUG,MOUNTPOINTS"}, Ch::Capture, Ch::Quiet, 10000);
    static const QRegularExpression devOk("^/dev/[a-zA-Z0-9/_-]{1,64}$");
    QList<QJsonObject> parts;
    std::function<void(const QJsonArray&)> walk = [&](const QJsonArray& arr) {
        for (const QJsonValue& v : arr) {
            const QJsonObject o = v.toObject();
            const QString fs = o.value("fstype").toString();
            const bool removable = o.value("rm").toBool() || o.value("rm").toString() == "1" ||
                                   o.value("hotplug").toBool() || o.value("hotplug").toString() == "1";
            if ((fs == "vfat" || fs == "exfat") && removable && devOk.match(o.value("path").toString()).hasMatch())
                parts << o;
            walk(o.value("children").toArray());
        }
    };
    walk(QJsonDocument::fromJson(r.out).object().value("blockdevices").toArray());
    for (const QJsonObject& o : parts) {
        QString root;
        for (const QJsonValue& m : o.value("mountpoints").toArray())
            if (m.isString() && m.toString().startsWith('/')) root = m.toString();
        QTemporaryDir tmp;
        bool mounted = false;
        if (root.isEmpty()) {
            if (!tmp.isValid()) continue;
            if (exec({"mount", "-o", "ro,nosuid,nodev,noexec", o.value("path").toString(), tmp.path()}, Ch::Quiet, Ch::Quiet, 15000).code != 0)
                continue;
            root = tmp.path();
            mounted = true;
        }
        const QString dir = root + '/' + Deploy::kDir;
        const auto small = [](const QString& p) {
            const QFileInfo fi(p);
            return fi.isFile() && !fi.isSymLink() && fi.size() <= Deploy::kMaxFile ? readFile(p) : QByteArray();
        };
        QString err;
        const bool ok = Deploy::parseConf(small(dir + "/deploy.conf"), &out->config, &err);
        if (ok) {
            out->apps = small(dir + "/apps.nebula-apps");
            out->theme = small(dir + "/theme.nebula-theme");
        } else if (QFileInfo::exists(dir + "/deploy.conf")) {
            warn(T("Clé de déploiement ignorée : ") + err);
        }
        if (mounted) exec({"umount", root}, Ch::Quiet, Ch::Quiet, 15000);
        if (ok) return true;
    }
    return false;
}

// deploy-live : session live seulement — préremplit l'installateur (compte proposé, fuseau horaire)
int deployLive(const QStringList& args) {
    if (!args.isEmpty()) return 2;
    if (!readText("/proc/cmdline").contains("boot=live")) return fail(T("deploy-live : seulement dans la session live"));
    DeployFiles d;
    if (!findDeployStick(&d)) {
        print(T("Pas de clé de déploiement.\n"));
        return 0;
    }
    say(T("Clé de déploiement : compte « ") + d.config.login + T(" », fuseau ") + d.config.zone);
    const QString mod = "/etc/calamares/modules";
    QDir().mkpath(mod);
    const auto source = [&](const QString& name) {
        const QString own = mod + '/' + name;
        return QFileInfo::exists(own) ? readFile(own) : readFile("/usr/share/calamares/modules/" + name);
    };
    const QByteArray users = Deploy::withUserPresets(source("users.conf"), d.config);
    if (!users.isEmpty()) saveFile(mod + "/users.conf", users);
    saveFile(mod + "/locale.conf", Deploy::withZone(source("locale.conf"), d.config));
    // applications et thème : relus sur la clé au premier démarrage du système installé (firstboot)
    return 0;
}

// premier démarrage : applications et thème de la clé (si elle est encore branchée), pour Nébula Store
void deployFirstboot(const QString& st) {
    if (QFileInfo::exists(st + "/deploy-done") || readText("/proc/cmdline").contains("boot=live")) return;
    DeployFiles d;
    if (findDeployStick(&d)) {
        QDir().mkpath(st + "/deploy");
        if (!d.apps.isEmpty()) saveFile(st + "/deploy/apps.nebula-apps", d.apps);
        if (!d.theme.isEmpty()) saveFile(st + "/deploy/theme.nebula-theme", d.theme);
        print(T("Clé de déploiement : applications et thème prêts pour Nébula Store.\n"));
    }
    touch(st + "/deploy-done");
}

int firstboot(const QStringList&) {
    const QString st = "/var/lib/nebula";
    QDir().mkpath(st);
    // Pare-feu actif : tout ce qui entre est bloqué, sauf KDE Connect (téléphone) et LocalSend
    if (!QFileInfo::exists(st + "/firewall-done") && has("ufw")) {
        quiet({"ufw", "--force", "reset"});
        run({"ufw", "default", "deny", "incoming"});
        run({"ufw", "default", "allow", "outgoing"});
        run({"ufw", "allow", "1714:1764/udp", "comment", "KDE Connect"});
        run({"ufw", "allow", "1714:1764/tcp", "comment", "KDE Connect"});
        run({"ufw", "allow", "53317", "comment", "LocalSend"});
        run({"ufw", "logging", "off"});
        if (run({"ufw", "--force", "enable"}) == 0) touch(st + "/firewall-done");
    }
    deployFirstboot(st);
    // Profil d'énergie : performances maximales sur un PC fixe (équilibré sur portable, pour la batterie)
    if (!QFileInfo::exists(st + "/power-done") && has("powerprofilesctl")) {
        if (entries("/sys/class/power_supply", {"BAT*"}).isEmpty())
            exec({"powerprofilesctl", "set", "performance"}, Ch::Show, Ch::Quiet);
        touch(st + "/power-done");
    }
    return 0;
}

// ───────────────────────────────────────────────────────────── flatpak-firstboot
// Premier démarrage du système installé : données Flathub (icônes et fiches hors ligne pour
// Nébula Store) et applications préinstallées. En cas d'échec (pas de réseau), on réessaie au
// démarrage suivant.

int flatpakFirstboot(const QStringList&) {
    const QString st = "/var/lib/nebula";
    QDir().mkpath(st);
    if (run({"flatpak", "remote-add", "--system", "--if-not-exists", "flathub",
             "https://dl.flathub.org/repo/flathub.flatpakrepo"}) != 0)
        return 1;
    run({"flatpak", "update", "--appstream", "--system", "-y", "--noninteractive"});
    static const QRegularExpression id(QStringLiteral("^[A-Za-z][A-Za-z0-9_.-]+$"));
    QStringList apps;
    for (const QString& line : splitLines(QString::fromUtf8(readFile("/usr/share/nebula/flatpaks.list")))) {
        const QString t = line.trimmed();
        if (!t.startsWith('#') && id.match(t).hasMatch()) apps << t;
    }
    if (!apps.isEmpty() && run(QStringList{"flatpak", "install", "--system", "-y", "--noninteractive", "flathub"} + apps) != 0)
        return 1;
    touch(st + "/flatpaks-done");
    return 0;
}

// ───────────────────────────────────────────────────────────── install-osint
// Boîte à outils OSINT (renseignement en sources ouvertes) et sécurité. Chaîne
// d'approvisionnement : paquets Debian signés en priorité ; outils Python en versions FIGÉES,
// isolés chacun dans leur environnement (pipx) ; binaires GitHub en versions FIGÉES, vérifiés
// par somme SHA-256 avant installation.

struct GithubBin {
    const char* name;
    const char* url;
    const char* sums;
    const char* inner;
    const char* dest;
};

bool sha256Ok(const QString& file, const QString& sumsFile, const QString& fileName) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return false;
    QCryptographicHash h(QCryptographicHash::Sha256);
    if (!h.addData(&f)) return false;
    const QByteArray got = h.result().toHex();
    static const QRegularExpression line(QStringLiteral("^([0-9a-fA-F]{64})\\s+\\*?(\\S+)\\s*$"));
    bool found = false;
    for (const QString& l : splitLines(QString::fromUtf8(readFile(sumsFile)))) {
        const auto m = line.match(l);
        if (!m.hasMatch() || m.captured(2) != fileName) continue;
        if (m.captured(1).toLower().toLatin1() != got) return false;
        found = true;
    }
    return found;
}

bool fetchBin(const GithubBin& b) {
    const QString url = QString::fromLatin1(b.url), file = url.section('/', -1);
    const QString dest = "/usr/local/bin/" + QString::fromLatin1(b.dest ? b.dest : b.name);
    QTemporaryDir tmp;
    const QString arc = tmp.path() + '/' + file, sums = tmp.path() + "/sums", x = tmp.path() + "/x";
    bool ok = tmp.isValid() && run({"curl", "-fsSL", "--retry", "3", "-o", arc, url}) == 0 &&
              run({"curl", "-fsSL", "--retry", "3", "-o", sums, QString::fromLatin1(b.sums)}) == 0 && sha256Ok(arc, sums, file);
    if (ok) {
        QDir().mkpath(x);
        ok = file.endsWith(".zip") ? run({"unzip", "-q", "-o", arc, "-d", x}) == 0 : run({"tar", "-xf", arc, "-C", x}) == 0;
        const QString src = x + '/' + QString::fromLatin1(b.inner);
        const QFileInfo si(src);
        ok = ok && si.isFile() && !si.isSymLink() && QDir().mkpath("/usr/local/bin");
        // installation atomique : jamais de binaire à moitié copié
        const QString part = dest + ".nebula-new";
        QFile::remove(part);
        ok = ok && QFile::copy(src, part) && QFile::setPermissions(part, kMode755) &&
             ::rename(QFile::encodeName(part).constData(), QFile::encodeName(dest).constData()) == 0;
        if (!ok) QFile::remove(part);
    }
    if (ok) print("  ✓ " + QFileInfo(dest).fileName() + T(" (somme SHA-256 vérifiée)\n"));
    else warn(T("échec ou somme SHA-256 invalide : ") + QString::fromLatin1(b.name) + T(" (non installé)"));
    return ok;
}

// Arch : mêmes outils sous leurs noms Arch (dépôts officiels et, sur CachyOS, ceux de CachyOS).
// Ceux qui n'existent que dans l'AUR sont signalés et ignorés : rien n'est compilé en root.
QStringList archOsintPackages() {
    return QStringLiteral(
        "nmap whois bind dnsrecon dnsenum fierce sublist3r whatweb recon-ng sherlock "
        "perl-image-exiftool exifprobe mat2 steghide binwalk foremost sleuthkit testdisk yara "
        "tor torsocks proxychains-ng onionshare wireshark-cli httrack traceroute mtr "
        "openbsd-netcat socat curl jq httpie ripgrep git unzip xz python-pipx "
        "wafw00f testssl.sh sslscan massdns hashid libpcap arp-scan netdiscover p0f tcpdump nbtscan smbclient "
        "exiv2 mediainfo poppler qpdf ffmpeg imagemagick tesseract tesseract-data-fra tesseract-data-eng zbar "
        "outguess stegsnow bulk_extractor dc3dd libewf sqlite xmlstarlet python-csvkit gpsbabel hexyl radare2 gdb strace "
        "ltrace nyx obfs4proxy wireguard-tools openvpn chkrootkit rkhunter lynis clamav "
        "nikto sqlmap gobuster ffuf wfuzz dirb masscan hashcat john hydra medusa aircrack-ng").split(' ', Qt::SkipEmptyParts);
}

int installOsintArch(QStringList& failed) {
    say(QString::fromUtf8(T("Outils OSINT et sécurité depuis les dépôts de %1")).arg(distro::name()));
    QSet<QString> known;
    for (const QString& l : splitLines(QString::fromUtf8(exec({"pacman", "-Slq"}, Ch::Capture, Ch::Quiet).out))) known.insert(l.trimmed());
    QStringList avail, aur;
    for (const QString& p : archOsintPackages()) (known.contains(p) ? avail : aur) << p;
    if (!aur.isEmpty()) warn(T("absents des dépôts (AUR seulement), ignorés : ") + aur.join(' '));
    const QStringList pac{"pacman", "-S", "--needed", "--noconfirm", "--noprogressbar", "--"};
    if (!avail.isEmpty() && run(pac + avail) != 0)
        for (const QString& p : avail)
            if (run(pac + QStringList{p}) != 0) failed << p;
    return 0;
}

int installOsint(const QStringList&) {
    qputenv("DEBIAN_FRONTEND", "noninteractive");
    QStringList failed;
    if (distro::isArch()) {
        installOsintArch(failed);
    } else {

    // ── 1. Outils disponibles dans Debian (signés)
    const QStringList aptOsint = QStringLiteral(
        "nmap whois bind9-dnsutils dnsrecon dnsenum fierce sublist3r whatweb recon-ng sherlock "
        "libimage-exiftool-perl exifprobe mat2 steghide binwalk foremost sleuthkit testdisk yara "
        "tor torsocks proxychains4 onionshare tshark httrack geoip-bin traceroute mtr-tiny "
        "netcat-openbsd socat curl jq httpie ripgrep git unzip xz-utils pipx python3-venv "
        "wafw00f testssl.sh sslscan massdns hashid libpcap0.8t64 arp-scan netdiscover p0f tcpdump nbtscan smbclient ncat "
        "exiv2 mediainfo poppler-utils qpdf ffmpeg imagemagick tesseract-ocr tesseract-ocr-fra tesseract-ocr-eng zbar-tools "
        "outguess stegsnow bulk-extractor dc3dd ewf-tools sqlite3 xmlstarlet csvkit gpsbabel hexyl radare2 gdb strace ltrace "
        "nyx obfs4proxy wireguard-tools openvpn chkrootkit rkhunter lynis clamav").split(' ', Qt::SkipEmptyParts);
    // Audit de sécurité — À N'UTILISER QUE sur des systèmes que vous avez le droit de tester.
    const QStringList aptAudit = QStringLiteral(
        "nikto sqlmap gobuster ffuf wfuzz dirb masscan hashcat john hydra medusa aircrack-ng").split(' ', Qt::SkipEmptyParts);

    say(T("Outils OSINT et sécurité depuis les dépôts Debian"));
    const QStringList wanted = aptOsint + aptAudit;
    // un seul appel à apt-cache (au lieu d'un par paquet)
    QSet<QString> known;
    for (const QString& l : splitLines(QString::fromUtf8(
             exec(QStringList{"apt-cache", "show", "--no-all-versions"} + wanted, Ch::Capture, Ch::Quiet).out)))
        if (l.startsWith("Package: ")) known.insert(l.mid(9).trimmed());
    QStringList avail;
    for (const QString& p : wanted) {
        if (known.contains(p)) avail << p;
        else warn(T("absent de Debian : ") + p);
    }
    if (!avail.isEmpty() && run(QStringList{"apt-get", "install", "-y"} + avail) != 0)
        for (const QString& p : avail)
            if (run({"apt-get", "install", "-y", p}) != 0) failed << p;
    }

    // ── 2. Outils Python (versions figées, isolés avec pipx)
    qputenv("PIPX_HOME", "/opt/nebula-osint/pipx");
    qputenv("PIPX_BIN_DIR", "/usr/local/bin");
    qputenv("PIPX_MAN_DIR", "/usr/local/share/man");
    const QStringList pyTools = QStringLiteral(
        "maigret==0.6.7 holehe==1.61 h8mail==2.5.6 socialscan==2.0.1 ghunt==2.3.4 toutatis==1.31 "
        "ignorant==1.2 waybackpy==3.0.6 shodan==1.31.0 censys==2.3.0 dnstwist==20250130 instaloader==4.16.1 "
        "bbot==3.1.0 social-analyzer==0.45 crosslinked==0.3.0 knock-subdomains==9.0.0 arjun==2.2.7 waymore==8.9 "
        "telepathy==2.3.4 masto==2.0.6 gitfive==1.1.9 xeuledoc==2.1 checkdmarc==6.0.4 pywhat==5.1.0 "
        "name-that-hash==1.11.0 search-that-hash==0.2.8 volatility3==2.28.2 yt-dlp==2026.11.23 gallery-dl==1.32.22")
                                    .split(' ', Qt::SkipEmptyParts);
    if (has("pipx")) {
        say(T("Outils OSINT Python (versions figées)"));
        for (const QString& t : pyTools) {
            const QString name = t.section("==", 0, 0);
            if (quiet({"pipx", "install", "--force", t})) print("  ✓ " + name + "\n");
            else {
                warn(T("échec : ") + t);
                failed << name;
            }
        }
        // theHarvester : le paquet PyPI du même nom n'est PAS l'officiel → dépôt officiel, version figée
        if (quiet({"pipx", "install", "--force", "git+https://github.com/laramies/theHarvester.git@4.11.1"}))
            print("  ✓ theHarvester\n");
        else {
            warn(T("échec : theHarvester"));
            failed << "theHarvester";
        }
    } else {
        warn(T("pipx indisponible : outils Python ignorés"));
    }

    // ── 3. Binaires publiés sur GitHub (versions figées + SHA-256)
#define GH "https://github.com/"
    static const GithubBin recon[] = {
        {"amass", GH "owasp-amass/amass/releases/download/v5.1.3/amass_linux_amd64.tar.gz",
         GH "owasp-amass/amass/releases/download/v5.1.3/amass_checksums.txt", "amass_linux_amd64/amass", nullptr},
        {"subfinder", GH "projectdiscovery/subfinder/releases/download/v2.17.0/subfinder_2.17.0_linux_amd64.zip",
         GH "projectdiscovery/subfinder/releases/download/v2.17.0/subfinder_2.17.0_checksums.txt", "subfinder", nullptr},
        {"phoneinfoga", GH "sundowndev/phoneinfoga/releases/download/v2.11.0/phoneinfoga_Linux_x86_64.tar.gz",
         GH "sundowndev/phoneinfoga/releases/download/v2.11.0/phoneinfoga_checksums.txt", "phoneinfoga", nullptr},
    };
    static const GithubBin web[] = {
        // httpx de ProjectDiscovery installé sous le nom httpx-pd (« httpx » est déjà le client HTTP Python)
        {"httpx", GH "projectdiscovery/httpx/releases/download/v1.13.0/httpx_1.13.0_linux_amd64.zip",
         GH "projectdiscovery/httpx/releases/download/v1.13.0/httpx_1.13.0_checksums.txt", "httpx", "httpx-pd"},
        {"dnsx", GH "projectdiscovery/dnsx/releases/download/v1.3.1/dnsx_1.3.1_linux_amd64.zip",
         GH "projectdiscovery/dnsx/releases/download/v1.3.1/dnsx_1.3.1_checksums.txt", "dnsx", nullptr},
        {"katana", GH "projectdiscovery/katana/releases/download/v1.9.0/katana_1.9.0_linux_amd64.zip",
         GH "projectdiscovery/katana/releases/download/v1.9.0/katana-1.9.0-checksums.txt", "katana", nullptr},
        {"naabu", GH "projectdiscovery/naabu/releases/download/v2.8.0/naabu_2.8.0_linux_amd64.zip",
         GH "projectdiscovery/naabu/releases/download/v2.8.0/naabu-checksums.txt", "naabu", nullptr},
        {"uncover", GH "projectdiscovery/uncover/releases/download/v1.2.1/uncover_1.2.1_linux_amd64.zip",
         GH "projectdiscovery/uncover/releases/download/v1.2.1/uncover_1.2.1_checksums.txt", "uncover", nullptr},
        {"alterx", GH "projectdiscovery/alterx/releases/download/v0.1.0/alterx_0.1.0_linux_amd64.zip",
         GH "projectdiscovery/alterx/releases/download/v0.1.0/alterx_0.1.0_checksums.txt", "alterx", nullptr},
        {"nuclei", GH "projectdiscovery/nuclei/releases/download/v3.11.1/nuclei_3.11.1_linux_amd64.zip",
         GH "projectdiscovery/nuclei/releases/download/v3.11.1/nuclei_3.11.1_checksums.txt", "nuclei", nullptr},
        {"gitleaks", GH "gitleaks/gitleaks/releases/download/v8.30.1/gitleaks_8.30.1_linux_x64.tar.gz",
         GH "gitleaks/gitleaks/releases/download/v8.30.1/gitleaks_8.30.1_checksums.txt", "gitleaks", nullptr},
        {"trufflehog", GH "trufflesecurity/trufflehog/releases/download/v3.100.1/trufflehog_3.100.1_linux_amd64.tar.gz",
         GH "trufflesecurity/trufflehog/releases/download/v3.100.1/trufflehog_3.100.1_checksums.txt", "trufflehog", nullptr},
        {"gau", GH "lc/gau/releases/download/v2.2.4/gau_2.2.4_linux_amd64.tar.gz",
         GH "lc/gau/releases/download/v2.2.4/gau_2.2.4_checksums.txt", "gau", nullptr},
    };
#undef GH
    say(T("Outils de reconnaissance (binaires officiels vérifiés)"));
    for (const GithubBin& b : recon)
        if (!fetchBin(b)) failed << QString::fromLatin1(b.name);
    say(T("Reconnaissance web, secrets exposés et audit (binaires officiels vérifiés)"));
    for (const GithubBin& b : web)
        if (!fetchBin(b)) failed << QString::fromLatin1(b.name);

    quiet({"chmod", "-R", "a+rX", "/opt/nebula-osint"});
    if (!failed.isEmpty()) warn(T("Non installés : ") + failed.join(' '));
    say(T("Boîte à outils OSINT prête. Tapez « osint » dans un terminal pour la liste et des exemples."));
    return 0;
}

// ───────────────────────────────────────────────────────────── commandes

// ── console-session : session « Nébula Console » (gamescope + Steam Big Picture) ──
// Steam du système, sinon Steam Flatpak ; sans Steam, la fiche de Steam dans Nébula Store.
// Sans gamescope (outil retiré), on retombe sur le bureau Plasma pour ne jamais bloquer l'utilisateur.
int consoleSession(const QStringList& args) {
    if (!args.isEmpty()) return 2;
    const auto found = [](const char* exe) { return !QStandardPaths::findExecutable(QString::fromLatin1(exe)).isEmpty(); };
    QStringList argv;
    if (!found("gamescope")) {
        argv = {"startplasma-wayland"};
    } else {
        const QString flatpakSteam = "/var/lib/flatpak/app/com.valvesoftware.Steam";
        const QString userSteam = QDir::homePath() + "/.local/share/flatpak/app/com.valvesoftware.Steam";
        QStringList steam;
        if (found("steam")) steam = {"steam", "-gamepadui"};
        else if (QFileInfo::exists(flatpakSteam) || QFileInfo::exists(userSteam))
            steam = {"flatpak", "run", "com.valvesoftware.Steam", "-gamepadui"};
        else steam = {"nebula-store", "--details", "com.valvesoftware.Steam"};
        argv = QStringList{"gamescope", "-e", "-f", "--"} + steam;
    }
    std::vector<QByteArray> raw;
    for (const QString& a : argv) raw.push_back(a.toLocal8Bit());
    std::vector<char*> cargv;
    for (QByteArray& a : raw) cargv.push_back(a.data());
    cargv.push_back(nullptr);
    ::execvp(cargv[0], cargv.data());
    std::fprintf(stderr, T("console-session : impossible de lancer %s\n"), cargv[0]);
    return 1;
}

// ───────────────────────────────────────────────────────────── screen-colors
// Couleurs de l'écran (carte « Couleurs de l'écran » du store) : un profil ICC calculé par screencolors.cpp,
// posé sur chaque écran actif par kscreen-doctor. KWin le garde d'une session à l'autre.
//   screen-colors <vibrance %> <température K> <contraste %>     100 6500 100 = d'origine
//   screen-colors --profile <fichier> <vibrance> <température> <contraste>   écrit seulement le profil (tests)
// Retour à l'origine : seulement sur les écrans que Nébula a réglés (un profil choisi dans les
// paramètres de KDE n'est jamais retiré).
int screenColors(const QStringList& argv) {
    QStringList args = argv;
    QString profileOnly;
    if (args.size() >= 2 && args.first() == "--profile") {
        profileOnly = args.at(1);
        args = args.mid(2);
    }
    screencolors::Look look;
    bool ok = args.size() == 3;
    if (ok) {
        bool a = false, b = false, c = false;
        look = {args[0].toInt(&a), args[1].toInt(&b), args[2].toInt(&c)};
        ok = a && b && c && look.valid();
    }
    if (!ok) {
        std::fprintf(stderr, T("usage : screen-colors [--profile fichier] <vibrance %d-%d> <température %d-%d> <contraste %d-%d>\n"),
                     screencolors::kVibranceMin, screencolors::kVibranceMax, screencolors::kTempMin, screencolors::kTempMax,
                     screencolors::kContrastMin, screencolors::kContrastMax);
        return 2;
    }
    if (!profileOnly.isEmpty())
        return saveFile(profileOnly, screencolors::iccProfile(look)) ? 0 : fail(T("Écriture impossible : ") + profileOnly);

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/nebula/screen-colors";
    const QString state = dir + "/outputs";
    if (look.neutral() && !QFileInfo::exists(state)) {
        print(T("Couleurs de l'écran : déjà d'origine.\n"));
        return 0;
    }
    if (qEnvironmentVariable("XDG_SESSION_TYPE") == "x11")
        return fail(T("Les couleurs de l'écran se règlent dans la session Wayland (celle de Nébula par défaut)."));
    if (!has("kscreen-doctor")) return fail(T("kscreen-doctor est introuvable : les couleurs de l'écran ne peuvent pas être réglées."));

    QStringList outputs;
    if (look.neutral()) {  // les écrans réglés par Nébula, même éteints depuis
        outputs = readText(state).split('\n', Qt::SkipEmptyParts);
    } else {
        const QJsonObject data = QJsonDocument::fromJson(exec({"kscreen-doctor", "-j"}, Ch::Capture, Ch::Quiet, 15000).out).object();
        for (const QJsonValue& v : data.value("outputs").toArray())
            if (v.toObject().value("enabled").toBool()) outputs << v.toObject().value("name").toString();
    }
    static const QRegularExpression safe(QStringLiteral("^[A-Za-z0-9_-]{1,32}$"));
    outputs.removeIf([](const QString& o) { return !safe.match(o).hasMatch(); });
    outputs.removeDuplicates();
    if (outputs.isEmpty() && !look.neutral()) return fail(T("Aucun écran actif trouvé."));

    // un nom par réglage : KWin relit le profil quand son chemin change
    const QString path = QStringLiteral("%1/nebula-%2-%3-%4.icc").arg(dir).arg(look.vibrance).arg(look.temperature).arg(look.contrast);
    if (!look.neutral() && !saveFile(path, screencolors::iccProfile(look))) return fail(T("Écriture impossible : ") + path);
    int failures = 0;
    for (const QString& o : outputs) {
        const QString pre = "output." + o + ".";
        // Plasma 6.2 et plus : colorProfileSource ; avant : le chemin seul (vide = aucun profil)
        const QStringList modern = look.neutral() ? QStringList{pre + "colorProfileSource.sRGB", pre + "iccprofile."}
                                                  : QStringList{pre + "iccprofile." + path, pre + "colorProfileSource.ICC"};
        const QString older = pre + "iccprofile." + (look.neutral() ? QString() : path);
        if (!quiet(QStringList{"kscreen-doctor"} + modern) && !quiet({"kscreen-doctor", older})) {
            warn(T("Écran ") + o + T(" : réglage refusé par KWin."));
            ++failures;
        }
    }
    for (const QString& f : entries(dir, {"nebula-*.icc"}))
        if (dir + "/" + f != path) QFile::remove(dir + "/" + f);
    if (look.neutral()) {
        QFile::remove(state);
        print(T("Couleurs de l'écran d'origine rétablies.\n"));
    } else {
        saveFile(state, outputs.join('\n').toUtf8() + '\n');
        print(QString::fromUtf8(T("Couleurs de l'écran : vibrance %1 %, %2 K, contraste %3 % (%4).\n"))
                  .arg(look.vibrance).arg(look.temperature).arg(look.contrast).arg(outputs.join(", ")));
    }
    return failures ? 1 : 0;
}

struct Command {
    int (*fn)(const QStringList&);
    bool system;  // lancé en root par le système : PATH sûr et umask 022
};

// ── tool <nom> : petits outils de la boîte à outils de Nébula Store (sans root, sans shell).
// Remplacent les anciennes lignes « sh -c » du catalogue ; la sortie s'affiche dans le store.
int startDetached(const QStringList& argv) {
    if (argv.isEmpty()) return fail(T("Aucun programme adapté n'est installé pour cet outil."));
    if (QProcess::startDetached(argv.first(), argv.mid(1))) return 0;  // Qt : nouvelle session, comme setsid
    return fail(QString::fromUtf8(T("Impossible de lancer : ")) + argv.first());
}

int userTool(const QStringList& args) {
    if (args.size() != 1) return fail(T("Usage : nebula-system tool <nom>"));
    const QString k = args.first();
    if (k == "install") return has("install-debian") ? run({"install-debian"}) : run({"pkexec", "calamares"});
    if (k == "firmware") {  // BIOS, SSD, docks… (LVFS) ; « aucune mise à jour » n'est pas une erreur grave
        run({"fwupdmgr", "refresh", "--force"});
        run({"fwupdmgr", "get-updates"});
        return run({"fwupdmgr", "update", "-y", "--no-reboot-check"});
    }
    // Plasma ou Hyprland : programmes choisis par session.h (Konsole / foot / kitty, Dolphin / xdg-open…)
    if (k == "taskmgr") return startDetached(session::taskManager());
    if (k == "files") return startDetached(session::fileManager(QDir::homePath()));
    if (k == "terminal-images") return startDetached(session::terminal({"terminal-aide"}));
    if (k == "performance" || k == "battery") {
        if (const int c = run({"powerprofilesctl", "set", k == "performance" ? "performance" : "power-saver"}); c != 0) return c;
        return run({"powerprofilesctl", "get"});
    }
    if (k == "theme") {  // bascule entre le thème Nébula sombre et Breeze clair
        if (session::isHyprland()) {  // Hyprland : mode sombre / clair de Caelestia
            if (!session::hasCaelestia()) return fail(T("Sous Hyprland, cet outil demande Caelestia (paru -S caelestia-cli)."));
            const bool dark = exec({"caelestia", "scheme", "get", "-m"}, Ch::Capture, Ch::Quiet).out.trimmed() != "light";
            return run({"caelestia", "scheme", "set", "-m", dark ? "light" : "dark"});
        }
        const bool nebula = readFile(QDir::homePath() + "/.config/kdeglobals").contains("ColorScheme=Nebula");
        return run({"plasma-apply-colorscheme", nebula ? "BreezeLight" : "Nebula"});
    }
    if (k == "repair") {
        for (const QStringList& step : {QStringList{"flatpak", "remote-add", "--user", "--if-not-exists", "flathub",
                                                    "https://dl.flathub.org/repo/flathub.flatpakrepo"},
                                        QStringList{"flatpak", "repair", "--user"},
                                        QStringList{"flatpak", "update", "--appstream", "--user"}})
            if (const int c = run(step); c != 0) return c;
        return 0;
    }
    if (k == "info") {
        run({"fastfetch", "--pipe"});
        print("\n");
        exec({"inxi", "-Gxx"}, Ch::Show, Ch::Quiet);
        exec({"sensors"}, Ch::Show, Ch::Quiet);
        return 0;
    }
    if (k == "davinci") return startDetached({"xdg-open", "https://www.blackmagicdesign.com/products/davinciresolve"});
    return fail(QString::fromUtf8(T("Outil inconnu : ")) + k.left(40));
}

// ── updates-check [--download] : mises à jour d'une distribution Arch, vues SANS toucher à la base
// de pacman (une base de synchronisation à part, comme le script checkupdates, mais en C++).
// Sa base « local » est un lien vers celle du système : pacman compare les versions installées aux
// listes fraîches. Résultat dans /var/lib/nebula/updates.list (« nom ancienne -> nouvelle »), lu par
// Nébula Store sans droits root. --download : paquets mis dans le cache, installés quand vous le décidez.
const QString kUpdDb = "/var/lib/nebula/pacman";
const QString kUpdList = "/var/lib/nebula/updates.list";

int updatesCheck(const QStringList& args) {
    if (!distro::isArch()) return fail(T("Réservé aux distributions de la famille Arch (pacman)."));
    if (!QDir().mkpath(kUpdDb + "/sync")) return fail(T("Dossier /var/lib/nebula/pacman impossible à créer."));
    const QString local = kUpdDb + "/local";
    if (QFileInfo(local).symLinkTarget() != QLatin1String("/var/lib/pacman/local")) {
        QFile::remove(local);
        if (!QFile::link("/var/lib/pacman/local", local)) return fail(T("Lien vers la base des paquets impossible."));
    }
    const QStringList base{"--dbpath", kUpdDb, "--logfile", "/dev/null", "--noconfirm", "--noprogressbar", "--color", "never"};
    if (exec(QStringList{"pacman", "-Sy"} + base, Ch::Quiet, Ch::Show).code != 0)
        return fail(T("Dépôts injoignables (connexion Internet ?)"));
    // « pacman -Qu » renvoie 1 quand il n'y a rien : ce n'est pas une erreur
    const QString list = QString::fromUtf8(exec({"pacman", "-Qu", "--dbpath", kUpdDb, "--color", "never"}, Ch::Capture, Ch::Quiet).out).trimmed();
    const QStringList pkgs = splitLines(list);
    if (!saveFile(kUpdList, joinLines(pkgs).toUtf8())) return fail(T("Impossible d'écrire /var/lib/nebula/updates.list"));
    print(QString::fromUtf8(T("%1 mise(s) à jour disponible(s)\n")).arg(pkgs.size()));
    if (args.contains("--download") && !pkgs.isEmpty()) {
        say(T("Téléchargement des mises à jour (installées plus tard, quand vous le décidez)"));
        if (exec(QStringList{"pacman", "-Suw"} + base, Ch::Quiet, Ch::Show).code != 0) warn(T("Téléchargement incomplet : nouvel essai demain."));
    }
    return 0;
}

const QMap<QString, Command>& commands() {
    static const QMap<QString, Command> c{
        {"snapshots", {snapshots, true}},         {"system-setup", {systemSetup, true}},
        {"report", {report, true}},               {"autotune", {autotune, true}},
        {"autotune-session", {autotuneSession, false}}, {"console-session", {consoleSession, false}},
        {"deploy-live", {deployLive, true}}, {"firstboot", {firstboot, true}},
        {"flatpak-firstboot", {flatpakFirstboot, true}}, {"install-osint", {installOsint, true}},
        {"screen-colors", {screenColors, false}}, {"updates-check", {updatesCheck, true}},
        {"tool", {userTool, false}},
    };
    return c;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QString name = QFileInfo(QFile::decodeName(argv[0])).fileName();
    QStringList args;
    for (int i = 1; i < argc; ++i) args << QString::fromLocal8Bit(argv[i]);
    if (!commands().contains(name)) {  // appel direct : nebula-system <commande> [arguments]
        if (args.isEmpty() || !commands().contains(args.first())) {
            std::fputs(T("usage : nebula-system <commande> [arguments]\ncommandes :"), stderr);
            for (const QString& c : commands().keys()) std::fprintf(stderr, " %s", qPrintable(c));
            std::fputs("\n", stderr);
            return 2;
        }
        name = args.takeFirst();
    }
    const Command c = commands().value(name);
    if (c.system) {
        qputenv("PATH", "/usr/sbin:/usr/bin:/sbin:/bin");
        ::umask(022);
    }
    return c.fn(args);
}
