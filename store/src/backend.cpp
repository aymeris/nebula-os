#include "backend.h"
#include "distro.h"
#include "i18n.h"
#include "library.h"

#include <memory>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QSet>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThread>
#include <QTimer>

#include "data.h"

static const QString FLATHUB_REPO = QStringLiteral("https://dl.flathub.org/repo/flathub.flatpakrepo");
static const QString FLATHUB_API = QStringLiteral("https://flathub.org/api/v2");
static const QString TOOLS_HELPER = QStringLiteral("/usr/libexec/nebula-helper");
static const QString NEBULA_SYSTEM = QStringLiteral("/usr/lib/nebula/nebula-system");

bool isLiveSession() { return QFileInfo(QStringLiteral("/run/live/medium")).isDir(); }

// ─────────────────────────────────────────────────────────────── matériel
static Hardware demoHardware() {
    Hardware hw;
    hw.devices.append({"gpu", "amd", L("Radeon RX 9060 XT"),
                       L("Advanced Micro Devices, Inc. [AMD/ATI] Navi 44 [Radeon RX 9060 XT]"), "amdgpu", "7590", true});
    hw.devices.append({"net", "realtek", L("RTL8111/8168/8211/8411 Gigabit Ethernet"),
                       L("Realtek Semiconductor Co., Ltd. RTL8111/8168/8211/8411 PCI Express Gigabit Ethernet Controller"),
                       "r8169", "8168", false});
    hw.cpu = {L("AMD Ryzen 5 4500 6-Core Processor"), "amd-pstate-epp", "balanced", 12};
    hw.kernel = QStringLiteral("7.3.4+bpo-amd64");
    hw.mesa = "26.1.6-1~bpo13+1";
    return hw;
}

static QList<Device> parseLspci(const QString& text) {
    static const QHash<QString, QString> vendors = {
        {"10de", "nvidia"}, {"1002", "amd"}, {"8086", "intel"}, {"14e4", "broadcom"}, {"10ec", "realtek"},
        {"168c", "atheros"}, {"17cb", "qualcomm"}, {"14c3", "mediatek"}};
    static const QSet<QString> rdna4 = {"7550", "7551", "7590", "7591"};
    static const QRegularExpression re(
        QStringLiteral(R"(^(\S+)\s+(.+?)\s+\[([0-9a-f]{4})\]:\s+(.+?)\s+\[([0-9a-f]{4}):([0-9a-f]{4})\])"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression brackets(QStringLiteral(R"(\[([^\]]+)\])"));
    QList<Device> devices;
    int cur = -1;
    for (const QString& line : text.split('\n')) {
        const auto m = re.match(line);
        if (m.hasMatch()) {
            const QString cls = m.captured(3);
            QString kind;
            if (cls == "0300" || cls == "0302" || cls == "0380") kind = "gpu";
            else if (cls == "0280") kind = "wifi";
            else if (cls == "0200") kind = "net";
            cur = -1;
            if (!kind.isEmpty()) {
                const QString full = m.captured(4);
                QString name = full;
                QStringList parts;
                for (auto it = brackets.globalMatch(full); it.hasNext();) parts << it.next().captured(1);
                if (!parts.isEmpty() && !parts.last().startsWith("AMD/ATI")) name = parts.last();
                const QString dev = m.captured(6).toLower();
                devices.append({kind, vendors.value(m.captured(5).toLower(), "other"), name, full, QString(), dev,
                                full.contains(L("Navi 4")) || rdna4.contains(dev)});
                cur = devices.size() - 1;
            }
        } else if (cur >= 0 && line.contains(L("Kernel driver in use:"))) {
            devices[cur].driver = line.section(':', 1).trimmed();
        }
    }
    return devices;
}

static QString readFile(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
}

static CpuInfo readCpu() {
    CpuInfo info;
    info.threads = QThread::idealThreadCount();
    for (const QString& line : readFile("/proc/cpuinfo").split('\n'))
        if (line.startsWith("model name")) { info.model = line.section(':', 1).trimmed(); break; }
    info.driver = readFile("/sys/devices/system/cpu/cpu0/cpufreq/scaling_driver");
    info.profile = readFile("/sys/firmware/acpi/platform_profile");
    return info;
}

QPair<int, int> versionTuple(const QString& text) {
    static const QRegularExpression num("\\d+");
    QList<int> n;
    for (auto it = num.globalMatch(text); it.hasNext() && n.size() < 2;) n << it.next().captured().toInt();
    return n.size() >= 2 ? qMakePair(n[0], n[1]) : qMakePair(0, 0);
}

// ─────────────────────────────────────────────────────────────── opérations
Operation::Operation(const QString& k, const QString& t, const QStringList& a, const QString& id, const QString& ic,
                     QObject* parent)
    : QObject(parent), kind(k), title(t), argv(a), appId(id), icon(ic) {}

void Operation::addOutput(const QString& text) {
    static const QRegularExpression split("[\\r\\n]+");
    static const QRegularExpression pct("(\\d{1,3})\\s?%");
    for (QString line : text.split(split, Qt::SkipEmptyParts)) {
        while (line.endsWith(' ')) line.chop(1);
        if (line.isEmpty()) continue;
        log << line;
        emit output(line);
        int last = -1;
        for (auto it = pct.globalMatch(line); it.hasNext();) last = it.next().captured(1).toInt();
        if (last >= 0) {
            last = qBound(0, last, 100);
            if (last != percent) {
                percent = last;
                emit progress(last);
            }
        }
    }
}

Backend::Backend(QObject* parent) : QObject(parent) {
    m_flatpak = QStandardPaths::findExecutable("flatpak");
    m_demo = m_flatpak.isEmpty() || qEnvironmentVariable("NEBULA_DEMO") == "1";
    if (m_demo) {
        m_installed = {{"org.mozilla.firefox", "Firefox"}, {"org.videolan.VLC", "VLC"},
                       {"com.discordapp.Discord", "Discord"}, {"org.libreoffice.LibreOffice", "LibreOffice"}};
        m_updates = {"com.discordapp.Discord", "org.mozilla.firefox"};
    }
}

QString Backend::state(const QString& appId) const {
    if (m_current && m_current->appId == appId) return m_current->kind == "remove" ? "removing" : "installing";
    for (auto* op : m_queue)
        if (op->appId == appId) return "queued";
    return m_installed.contains(appId) ? "installed" : "available";
}

int Backend::progressOf(const QString& appId) const {
    return (m_current && m_current->appId == appId) ? m_current->percent : -1;
}

void Backend::refresh() {
    refreshInstalled();
    refreshUpdates();
}

void Backend::capture(const QStringList& argv, std::function<void(const QString&)> done) {
    auto* proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [proc, done](int, QProcess::ExitStatus) {
        done(QString::fromUtf8(proc->readAllStandardOutput()));
        proc->deleteLater();
    });
    connect(proc, &QProcess::errorOccurred, this, [proc, done](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            done(QString());
            proc->deleteLater();
        }
    });
    proc->start(argv.first(), argv.mid(1));
}

void Backend::detectHardware(QObject* ctx, std::function<void(const Hardware&)> cb) {
    QPointer<QObject> guard(ctx);
    if (m_demo) {
        QTimer::singleShot(0, ctx, [cb] { cb(demoHardware()); });
        return;
    }
    // version de Mesa : paquet mesa-vulkan-drivers (Debian) ou mesa (Arch, « mesa 1:26.1.0-1 » → « 26.1.0-1 »)
    const QStringList mesaQuery = distro::isArch() ? QStringList{"pacman", "-Q", "mesa"}
                                                   : QStringList{"dpkg-query", "-W", "-f=${Version}", "mesa-vulkan-drivers"};
    capture({"lspci", "-nnk"}, [this, guard, cb, mesaQuery](const QString& pci) {
        if (!guard) return;
        capture(mesaQuery, [guard, cb, pci](const QString& out) {
            if (!guard) return;
            Hardware hw;
            hw.devices = parseLspci(pci);
            QString mesa = out.trimmed();
            if (distro::isArch()) mesa = mesa.section(' ', 1).section(':', -1);
            hw.mesa = mesa;
            hw.cpu = readCpu();
            hw.kernel = QSysInfo::kernelVersion();
            cb(hw);
        });
    });
}

void Backend::refreshInstalled() {
    if (m_demo) {
        emit installedChanged();
        return;
    }
    capture({m_flatpak, "list", "--app", "--columns=application,name"}, [this](const QString& out) {
        QMap<QString, QString> inst;
        for (const QString& line : out.split('\n')) {
            const QStringList parts = line.split('\t');
            const QString id = parts.value(0).trimmed();
            if (!id.isEmpty()) inst.insert(id, parts.size() > 1 ? parts[1].trimmed() : id);
        }
        QSet<QString> changed;
        for (auto it = inst.cbegin(); it != inst.cend(); ++it)
            if (!m_installed.contains(it.key())) changed << it.key();
        for (auto it = m_installed.cbegin(); it != m_installed.cend(); ++it)
            if (!inst.contains(it.key())) changed << it.key();
        m_installed = inst;
        for (const QString& id : changed) emit appStateChanged(id);
        emit installedChanged();
    });
}

void Backend::refreshUpdates() {
    if (m_demo) {
        m_systemVersion = QStringLiteral("1.0.21");
        m_systemUpdate = QStringLiteral("1.0.24");
        emit updatesChanged();
        return;
    }
    if (distro::isArch()) {
        // Arch : version du paquet nebula-store, et mises à jour du système trouvées par
        // « nebula-system updates-check » (service quotidien ou bouton « Vérifier »), sans root
        capture({"pacman", "-Q", "nebula-store"}, [this](const QString& out) {
            m_systemVersion = out.trimmed().section(' ', 1);
            QFile f(QStringLiteral("/var/lib/nebula/updates.list"));
            int n = 0;
            if (f.size() < 1024 * 1024 && f.open(QIODevice::ReadOnly))
                for (const QByteArray& l : f.readAll().split('\n'))
                    if (!l.trimmed().isEmpty()) ++n;
            m_systemUpdate = n > 0 ? QString::number(n) : QString();
            emit updatesChanged();
        });
    } else
    // Nébula OS : version installée et version proposée par le dépôt (listes apt du jour)
    capture({"env", "LC_ALL=C", "apt-cache", "policy", "nebula-os-core"}, [this](const QString& out) {
        QString installed, candidate;
        for (const QString& l : out.split('\n')) {
            const QString t = l.trimmed();
            if (t.startsWith(QLatin1String("Installed:"))) installed = t.section(':', 1).trimmed();
            if (t.startsWith(QLatin1String("Candidate:"))) candidate = t.section(':', 1).trimmed();
        }
        const bool known = !installed.isEmpty() && installed != QLatin1String("(none)");
        m_systemVersion = known ? installed : QString();
        m_systemUpdate = known && !candidate.isEmpty() && candidate != QLatin1String("(none)") && candidate != installed
                             ? candidate : QString();
        emit updatesChanged();
    });
    capture({m_flatpak, "remote-ls", "--updates", "--app", "--columns=application"}, [this](const QString& out) {
        QSet<QString> ids;
        for (const QString& l : out.split('\n'))
            if (!l.trimmed().isEmpty()) ids << l.trimmed();
        m_updates = QStringList(ids.begin(), ids.end());
        m_updates.sort();
        emit updatesChanged();
    });
}

// ─────────────────────────────────────────────────────────────── actions
// Sécurité : un identifiant d'application vient parfois d'Internet (recherche Flathub).
// On n'accepte que la forme officielle « org.exemple.Appli » : pas d'espace, pas de « / »,
// pas de « .. », pas de tiret initial (qui serait lu comme une option de commande).
bool isValidAppId(const QString& id) {
    static const QRegularExpression re("^[A-Za-z][A-Za-z0-9_\\-]*(\\.[A-Za-z0-9_\\-]+){2,}$");
    return id.size() <= 255 && re.match(id).hasMatch();
}

void Backend::install(const QString& appId, const QString& name) {
    if (!isValidAppId(appId) || state(appId) != "available") return;
    const QString flatpak = m_flatpak.isEmpty() ? QStringLiteral("flatpak") : m_flatpak;
    // Aucun shell : chaque argument est passé tel quel au programme (pas d'injection possible).
    if (!m_remoteReady) {
        m_remoteReady = true;
        enqueue(new Operation("setup", L("Préparation de Flathub"),
                              {flatpak, "remote-add", "--user", "--if-not-exists", "flathub", FLATHUB_REPO}));
    }
    QStringList argv{flatpak, "install", "--user", "-y", "--noninteractive"};
    for (const QString& v : usbVolumes())
        if (QFileInfo(v + "/.ostree/repo").isDir()) argv << "--sideload-repo=" + v + "/.ostree/repo";
    argv << "flathub" << appId;
    enqueue(new Operation("install", L("Installation de %1").arg(name), argv, appId));
}

void Backend::remove(const QString& appId, const QString& name) {
    if (!isValidAppId(appId) || state(appId) != "installed") return;
    enqueue(new Operation("remove", L("Désinstallation de %1").arg(name),
                          {m_flatpak.isEmpty() ? "flatpak" : m_flatpak, "uninstall", "-y", "--noninteractive", appId},
                          appId));
}

void Backend::launch(const QString& appId) {
    if (!isValidAppId(appId)) return;
    if (m_demo) {
        qInfo("[démo] flatpak run %s", qPrintable(appId));
        return;
    }
    QProcess::startDetached(m_flatpak, {"run", appId});
}

void Backend::checkSystemUpdates() {
    refreshUpdates();
    if (m_demo || !distro::isArch()) return;
    // Arch : listes fraîches demandées à pacman dans une base à part (root, mot de passe demandé)
    enqueue(new Operation("tool", L("Recherche des mises à jour du système"), {"pkexec", TOOLS_HELPER, "check-updates"},
                          QString(), "search"));
}

void Backend::updateApps() {
    enqueue(new Operation("update", L("Mise à jour des applications"),
                          {m_flatpak.isEmpty() ? "flatpak" : m_flatpak, "update", "-y", "--noninteractive"}));
}

void Backend::runTool(const Tool& tool) {
    // Aucun shell : action root de nebula-helper, ou petit outil C++ de nebula-system (« nebula:run:<nom> »)
    QStringList argv;
    if (!tool.action.isEmpty()) argv = {"pkexec", TOOLS_HELPER, tool.action};
    else if (tool.shell.startsWith(QLatin1String("nebula:run:"))) argv = {NEBULA_SYSTEM, "tool", tool.shell.mid(11)};
    else return;
    enqueue(new Operation("tool", tool.name, argv, QString(), tool.icon));
}

void Backend::removeTool(const Tool& tool) {
    if (tool.action.isEmpty()) return;
    enqueue(new Operation("tool-remove", L("Retirer : %1").arg(tool.name),
                          {"pkexec", TOOLS_HELPER, "remove", tool.action}, QString(), tool.icon));
}

bool Backend::toolInstalled(const Tool& tool) const {
    if (tool.action.isEmpty()) return false;
    if (m_demo) return m_demoTools.contains(tool.action);
    return QFileInfo::exists(QStringLiteral("/var/lib/nebula/tools/%1.list").arg(tool.action));
}

// ── automatismes ──
const QVector<Backend::Automation>& Backend::automations() {
    static const QVector<Automation> v = {
        distro::isArch()
            ? Automation{"security-updates", L("Téléchargement automatique des mises à jour"),
                         L("Télécharge chaque jour les mises à jour du système ; vous choisissez quand les installer "
                           "(sur Arch, une mise à jour sans surveillance est déconseillée)")}
            : Automation{"security-updates", L("Correctifs de sécurité automatiques"),
                         L("Installe chaque jour les correctifs de sécurité de Debian et les nouvelles versions de Nébula OS")},
        {"flatpak-updates", L("Mise à jour quotidienne des applications"),
         L("Met à jour vos applications Flatpak une fois par jour, en arrière-plan")},
        {"nebula-repo", L("Dépôt des mises à jour Nébula OS"),
         L("Reçoit les nouvelles versions du store, des outils et du thème (aymeris.github.io/nebula-os)")},
        {"snapshots", L("Point de restauration avant chaque mise à jour"),
         L("Btrfs : un instantané est pris avant chaque installation pour pouvoir revenir en arrière")},
        {"autotune", L("Optimisation automatique au démarrage"),
         L("Adapte le système à votre matériel à chaque démarrage (portable, carte graphique, SSD…)")},
        {"firewall", "Pare-feu", L("Bloque les connexions entrantes non sollicitées (KDE Connect et LocalSend autorisés)")},
        {"grub-snapshots", L("Restauration depuis le menu de démarrage"),
         L("Les points de restauration apparaissent au démarrage du PC : on revient en arrière même si le système ne démarre plus")},
        {"parental-dns", L("Filtre familial"),
         L("Bloque les sites pour adultes et malveillants sur tout le PC (DNS Cloudflare for Families)")},
        {"guest-session", L("Session invité"),
         L("Un compte « Invité » sans mot de passe sur l'écran de connexion, entièrement effacé à la déconnexion")},
        {"rtc-local", L("Horloge compatible Windows"),
         L("Double démarrage : évite que Windows et Nébula OS affichent une heure différente")},
        {"os-prober", L("Windows dans le menu de démarrage"),
         L("Double démarrage : les autres systèmes installés apparaissent au démarrage du PC")},
        {"auto-clean", L("Nettoyage automatique"),
         L("Supprime régulièrement les paquets inutiles, les caches et les vieux journaux (fréquence ci-dessous)")},
    };
    return v;
}

static QByteArray readSmall(const QString& path) {
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.read(64 * 1024) : QByteArray();
}

bool Backend::automationAvailable(const QString& id) const {
    if (m_demo) return true;
    if (isLiveSession()) return false;  // clé USB : les changements seraient perdus au redémarrage
    if (id == "snapshots") return QFileInfo::exists("/etc/snapper/configs/root");
    if (id == "nebula-repo") return !distro::isArch() && QFileInfo::exists("/usr/share/keyrings/nebula-archive-keyring.gpg");
    // Arch sans GRUB : Limine et systemd-boot affichent Windows tout seuls
    if (id == "os-prober" && distro::isArch() && !QFileInfo::exists("/boot/grub/grub.cfg")) return automationOn(id);
    // double démarrage : proposé seulement si Windows est présent (ou si le réglage est déjà actif)
    if (id == "grub-snapshots") return QFileInfo::exists("/etc/snapper/configs/root") || automationOn(id);
    if (id == "rtc-local" || id == "os-prober")
        return QFileInfo::exists("/boot/efi/EFI/Microsoft") || QFileInfo::exists("/boot/EFI/Microsoft") ||
               QFileInfo::exists("/efi/EFI/Microsoft") || automationOn(id);
    return true;
}

bool Backend::automationOn(const QString& id) const {
    if (m_demo) return m_demoAuto.contains(id);
    if (distro::isArch()) {
        if (id == "security-updates")
            return QFileInfo::exists("/etc/systemd/system/timers.target.wants/nebula-updates-download.timer");
        if (id == "snapshots")
            return QFileInfo::exists("/etc/snapper/configs/root") &&
                   QFileInfo::exists("/usr/share/libalpm/hooks/05-snap-pac-pre.hook") &&
                   !readSmall("/etc/snap-pac.ini").contains("snapshot = no");
        if (id == "grub-snapshots")
            return QFileInfo::exists("/etc/systemd/system/multi-user.target.wants/grub-btrfsd.service") ||
                   QFileInfo::exists("/etc/systemd/system/multi-user.target.wants/limine-snapper-sync.service") ||
                   QFileInfo::exists("/etc/systemd/system/default.target.wants/limine-snapper-sync.service");
        if (id == "os-prober") {
            static const QRegularExpression re(R"(^\s*GRUB_DISABLE_OS_PROBER\s*=\s*"?false)", QRegularExpression::MultilineOption);
            return re.match(QString::fromUtf8(readSmall("/etc/default/grub"))).hasMatch();
        }
        if (id == "nebula-repo") return false;
    }
    if (id == "security-updates") {
        static const QRegularExpression re(R"(^\s*APT::Periodic::Unattended-Upgrade\s+"1")", QRegularExpression::MultilineOption);
        return re.match(QString::fromUtf8(readSmall("/etc/apt/apt.conf.d/20auto-upgrades"))).hasMatch();
    }
    if (id == "flatpak-updates")
        return QFileInfo::exists("/etc/systemd/user/timers.target.wants/nebula-flatpak-update.timer");
    if (id == "nebula-repo") return QFileInfo::exists("/etc/apt/sources.list.d/nebula.sources");
    if (id == "snapshots")
        return QFileInfo::exists("/etc/snapper/configs/root") &&
               !readSmall("/etc/default/snapper").contains("DISABLE_APT_SNAPSHOT=\"yes\"");
    if (id == "autotune") return QFileInfo::exists("/etc/systemd/system/multi-user.target.wants/nebula-autotune.service");
    if (id == "auto-clean") return QFileInfo::exists("/etc/systemd/system/timers.target.wants/nebula-clean.timer");
    if (id == "grub-snapshots") return QFileInfo::exists("/etc/systemd/system/multi-user.target.wants/grub-btrfsd.service");
    if (id == "parental-dns") return QFileInfo::exists("/etc/NetworkManager/conf.d/90-nebula-parental.conf");
    if (id == "guest-session") return QFileInfo::exists("/etc/systemd/system/home-invite.mount");
    if (id == "rtc-local") return readSmall("/etc/adjtime").contains("LOCAL");
    if (id == "os-prober") return QFileInfo::exists("/etc/default/grub.d/90-nebula-os-prober.cfg");
    if (id == "firewall") {
        static const QRegularExpression re(R"(^\s*ENABLED\s*=\s*yes)", QRegularExpression::MultilineOption);
        return re.match(QString::fromUtf8(readSmall("/etc/ufw/ufw.conf"))).hasMatch();
    }
    return false;
}

void Backend::setAutomation(const QString& id, bool on) {
    for (const Automation& a : automations())
        if (a.id == id) {
            enqueue(new Operation("tool-auto", QStringLiteral("%1 : %2").arg(a.title, on ? "activé" : "désactivé"),
                                  {"pkexec", TOOLS_HELPER, "auto", id, on ? "on" : "off"}, QString(), "toolbox"));
            return;
        }
}

QString Backend::cleanFrequency() const {
    if (m_demo) return m_demoClean;
    const QByteArray c = readSmall("/etc/systemd/system/nebula-clean.timer.d/nebula.conf");
    if (c.contains("OnCalendar=daily")) return "daily";
    if (c.contains("OnCalendar=monthly")) return "monthly";
    return "weekly";
}

void Backend::setCleanFrequency(const QString& f) {
    if (f != "daily" && f != "weekly" && f != "monthly") return;
    enqueue(new Operation("tool-clean", L("Fréquence du nettoyage automatique"), {"pkexec", TOOLS_HELPER, "clean-frequency", f},
                          QString(), "eraser"));
}

bool Backend::batteryLimitSupported() const {
    if (m_demo) return true;
    if (isLiveSession()) return false;
    const QDir ps("/sys/class/power_supply");
    for (const QString& b : ps.entryList({"BAT*"}, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System))
        if (QFileInfo::exists(ps.filePath(b + "/charge_control_end_threshold"))) return true;
    return false;
}

int Backend::batteryLimit() const {
    if (m_demo) return m_demoBattery;
    const int pct = readSmall("/etc/nebula/battery-limit").trimmed().toInt();
    return pct >= 60 && pct <= 100 ? pct : 0;
}

void Backend::setBatteryLimit(int pct) {
    const QString v = pct == 0 ? QStringLiteral("off") : QString::number(qBound(60, pct / 5 * 5, 100));
    enqueue(new Operation("tool-battery", pct ? L("Limite de charge : %1 %").arg(v) : L("Limite de charge désactivée"),
                          {"pkexec", TOOLS_HELPER, "battery-limit", v}, QString(), "battery"));
}

void Backend::installDeb(const QString& path) {
    const QFileInfo fi(path);
    const bool kind = distro::isArch()
                          ? path.endsWith(QLatin1String(".pkg.tar.zst")) || path.endsWith(QLatin1String(".pkg.tar.xz"))
                          : path.endsWith(QLatin1String(".deb"));
    if (!fi.isAbsolute() || !fi.isFile() || fi.isSymLink() || !kind) return;
    enqueue(new Operation("tool-deb", L("Installation de %1").arg(fi.fileName()),
                          {"pkexec", TOOLS_HELPER, "install-deb", fi.absoluteFilePath()}, QString(), "download"));
}

void Backend::removeDeb(const QString& pkg) {
    if (!debs().contains(pkg)) return;
    enqueue(new Operation("tool-deb", L("Retrait de %1").arg(pkg), {"pkexec", TOOLS_HELPER, "remove-deb", pkg},
                          QString(), "trash"));
}

QStringList Backend::debs() const {
    if (m_demo) return m_demoDebs;
    QStringList out;
    static const QRegularExpression name("^[a-z0-9@_+][a-z0-9@_+.-]{1,99}$");  // noms Debian et Arch
    for (const QByteArray& l : readSmall("/var/lib/nebula/debs.list").split('\n'))
        if (const QString p = QString::fromUtf8(l).trimmed(); name.match(p).hasMatch()) out << p;
    return out;
}

QStringList Backend::usbVolumes() {
    QStringList out;
    for (const QStorageInfo& v : QStorageInfo::mountedVolumes()) {
        const QString root = v.rootPath();
        if (!v.isValid() || !v.isReady() || v.isReadOnly()) continue;
        if (root.startsWith(QLatin1String("/media/")) || root.startsWith(QLatin1String("/run/media/"))) out << root;
    }
    return out;
}

void Backend::copyAppsToUsb(const QString& mountPath, const QStringList& appIds) {
    if (!usbVolumes().contains(mountPath)) return;
    QStringList ids;
    for (const QString& id : appIds)
        if (isValidAppId(id)) ids << id;
    if (ids.isEmpty()) return;
    const QString flatpak = m_flatpak.isEmpty() ? QStringLiteral("flatpak") : m_flatpak;
    enqueue(new Operation("usb", L("Copie de %1 application(s) sur la clé").arg(ids.size()),
                          QStringList{flatpak, "create-usb", "--user", "--allow-partial", mountPath} + ids, QString(), "download"));
}

QList<Backend::ChildAccount> Backend::childAccounts() const {
    QList<ChildAccount> out;
    if (m_demo) {
        out.append({"lea", "Léa", m_demoParental.value("lea")});
        return out;
    }
    // administrateurs (sudo, adm, wheel) : jamais limités
    QSet<QString> admins;
    for (const QByteArray& l : readSmall("/etc/group").split('\n')) {
        const QList<QByteArray> f = l.split(':');
        if (f.size() >= 4 && (f[0] == "sudo" || f[0] == "adm" || f[0] == "wheel"))
            for (const QByteArray& u : f[3].split(',')) admins.insert(QString::fromUtf8(u.trimmed()));
    }
    QHash<QString, QString> rules;
    bool in = false;
    for (const QByteArray& l : readSmall("/etc/security/time.conf").split('\n')) {
        if (l.startsWith("# >>> Nébula OS")) in = true;
        else if (l.startsWith("# <<< Nébula OS")) in = false;
        else if (in) {
            const QList<QByteArray> f = l.trimmed().split(';');
            if (f.size() == 4 && f[3].startsWith("Al") && f[3].size() == 11)
                rules.insert(QString::fromUtf8(f[2]), QString::fromUtf8(f[3].mid(2, 2) + "-" + f[3].mid(7, 2)));
        }
    }
    for (const QByteArray& l : readSmall("/etc/passwd").split('\n')) {
        const QList<QByteArray> f = l.split(':');
        if (f.size() < 7) continue;
        const uint uid = f[2].toUInt();
        const QString user = QString::fromUtf8(f[0]);
        if (uid < 1000 || uid >= 60000 || f[6].endsWith("nologin") || f[6].endsWith("false") || admins.contains(user) ||
            user == QLatin1String("invite"))
            continue;
        const QString full = QString::fromUtf8(f[4]).section(',', 0, 0);
        QString hours = rules.value(user);
        if (hours.endsWith(QLatin1String("23"))) hours = hours.left(3) + "24";  // 23 h 59 affiché « 24 h »
        out.append({user, full.isEmpty() ? user : full, hours});
    }
    return out;
}

void Backend::setChildHours(const QString& user, const QString& hours) {
    static const QRegularExpression userRe("^[a-z_][a-z0-9_-]{0,31}$");
    static const QRegularExpression hoursRe("^(off|([01][0-9]|2[0-4])-([01][0-9]|2[0-4]))$");
    if (!userRe.match(user).hasMatch() || !hoursRe.match(hours).hasMatch()) return;
    enqueue(new Operation("tool-parental", L("Horaires de %1").arg(user),
                          {"pkexec", TOOLS_HELPER, "parental-hours", user, hours}, QString(), "clock"));
}

bool Backend::consoleInstalled() const {
    return m_demo || QFileInfo::exists("/usr/share/wayland-sessions/nebula-console.desktop");
}

bool Backend::consoleDefault() const {
    return m_demo ? m_demoConsole : QFileInfo::exists("/etc/sddm.conf.d/zz-nebula-session.conf");
}

void Backend::setConsoleDefault(bool console) {
    enqueue(new Operation("tool-session", console ? L("Démarrer sur la console") : L("Démarrer sur le bureau"),
                          {"pkexec", TOOLS_HELPER, "default-session", console ? "console" : "desktop"}, QString(), "gamepad"));
}

bool Backend::hasWifi() const {
    if (m_demo) return true;
    for (const QString& n : QDir("/sys/class/net").entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System))
        if (QFileInfo::exists("/sys/class/net/" + n + "/wireless")) return true;
    return false;
}

void Backend::setHotspot(bool on, const QString& ssid, const QString& password) {
    if (on)
        enqueue(new Operation("hotspot", L("Point d'accès Wi-Fi « %1 »").arg(ssid),
                              {"nmcli", "device", "wifi", "hotspot", "con-name", "Nebula-Hotspot", "ssid", ssid, "password", password},
                              QString(), "wifi"));
    else
        enqueue(new Operation("hotspot", L("Point d'accès Wi-Fi arrêté"), {"nmcli", "connection", "down", "Nebula-Hotspot"}, QString(), "wifi"));
}

void Backend::installPack(const Pack& pack, const QHash<QString, QString>& names) {
    if (!pack.tool.isEmpty())
        enqueue(new Operation("tool", L("%1 : composants système").arg(pack.name),
                              {"pkexec", TOOLS_HELPER, pack.tool}, QString(), pack.icon));
    for (const QString& id : pack.apps) install(id, names.value(id, id));
}

// ─────────────────────────────────────────────────────────────── file d'attente
void Backend::enqueue(Operation* op) {
    op->setParent(this);
    m_queue.append(op);
    if (!op->appId.isEmpty()) emit appStateChanged(op->appId);
    emit queueChanged();
    QTimer::singleShot(0, this, &Backend::next);
}

void Backend::next() {
    if (m_current || m_queue.isEmpty()) return;
    Operation* op = m_current = m_queue.takeFirst();
    op->state = "running";
    connect(op, &Operation::progress, this, [this, op](int pct) {
        if (!op->appId.isEmpty()) emit appProgress(op->appId, pct);
    });
    if (!op->appId.isEmpty()) emit appStateChanged(op->appId);
    emit operationStarted(op);
    emit queueChanged();
    if (m_demo) runDemo(op);
    else runProcess(op);
}

// Commande affichée dans le journal, sans secret (mot de passe du point d'accès Wi-Fi)
static QString shownCommand(const Operation* op) {
    QStringList a = op->argv;
    for (int i = 0; i + 1 < a.size(); ++i)
        if (a[i] == QLatin1String("password")) a[i + 1] = QStringLiteral("••••••••");
    return a.join(' ');
}

void Backend::runProcess(Operation* op) {
    auto* proc = new QProcess(this);
    proc->setProcessChannelMode(QProcess::MergedChannels);
    // Messages dans la langue du store : apt (LC_ALL) et outils de Nébula (LANGUAGE, lu par clitr.h ;
    // pkexec garde ces deux variables). C.UTF-8 existe toujours, contrairement à en_US.UTF-8.
    const bool en = I18n::active() == QLatin1String("en");
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("LC_ALL", en ? QStringLiteral("C.UTF-8") : QStringLiteral("fr_FR.UTF-8"));
    env.insert("LANGUAGE", en ? QStringLiteral("en") : QStringLiteral("fr"));
    proc->setProcessEnvironment(env);
    connect(proc, &QProcess::readyReadStandardOutput, op,
            [proc, op] { op->addOutput(QString::fromUtf8(proc->readAllStandardOutput())); });
    connect(proc, &QProcess::finished, this, [this, proc, op](int code, QProcess::ExitStatus st) {
        finish(op, code == 0 && st == QProcess::NormalExit);
        proc->deleteLater();
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc, op](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            op->addOutput(L("Impossible de lancer : %1").arg(op->argv.first()));
            finish(op, false);
            proc->deleteLater();
        }
    });
    op->addOutput("$ " + shownCommand(op));
    proc->start(op->argv.first(), op->argv.mid(1));
}

void Backend::runDemo(Operation* op) {
    op->addOutput(L("[mode démo] $ ") + shownCommand(op));
    static const QHash<QString, QStringList> steps = {
        {"install", {L("Recherche des dépendances…"), L("Téléchargement du runtime…"), L("Téléchargement de l'application…"),
                     "Installation…"}},
        {"remove", {L("Suppression des fichiers…")}},
        {"tool-auto", {L("Application du réglage…")}},
        {"tool-clean", {L("Application du réglage…")}},
        {"tool-battery", {L("Application du réglage…")}},
        {"hotspot", {L("Configuration du Wi-Fi…")}},
        {"tool-parental", {L("Application des horaires…")}},
        {"tool-session", {L("Réglage de l'écran de connexion…")}},
        {"tool-deb", {L("Vérification du paquet…"), L("Installation des dépendances…"), "Configuration…"}},
        {"usb", {L("Préparation de la clé…"), L("Copie des applications…"), L("Copie des runtimes…")}},
        {"tool-remove", {L("Lecture du journal de l'outil…"), L("Retrait des paquets ajoutés…"), L("Suppression des réglages…")}},
        {"update", {L("Recherche des mises à jour…"), "Téléchargement…", L("Application des mises à jour…")}},
        {"tool", {L("Actualisation de la liste des paquets…"), L("Lecture des dépendances…"), "Téléchargement…",
                  "Configuration…"}}};
    const QStringList st = steps.value(op->kind);
    auto* timer = new QTimer(this);
    auto pct = std::make_shared<int>(0);
    connect(timer, &QTimer::timeout, this, [this, op, timer, pct, st] {
        *pct += op->kind == "remove" ? 12 : 4;
        const int p = qMin(100, *pct);
        const int idx = qMin(int(st.size()) - 1, p * int(st.size()) / 101);
        op->addOutput(QStringLiteral("%1 %2%").arg(st.value(idx)).arg(p));
        if (p >= 100) {
            timer->stop();
            timer->deleteLater();
            finish(op, true);
        }
    });
    timer->start(90);
}

void Backend::finish(Operation* op, bool ok) {
    if (op->state == "done" || op->state == "failed") return;
    op->state = ok ? "done" : "failed";
    op->addOutput(ok ? L("✓ Terminé") : L("✗ Échec de l'opération"));
    if (m_demo && ok && !op->appId.isEmpty()) {
        if (op->kind == "install") {
            const App* a = findApp(op->appId);
            m_installed.insert(op->appId, a ? a->name : op->appId);
        } else if (op->kind == "remove") {
            m_installed.remove(op->appId);
        }
    }
    if (m_demo && ok && op->kind == "update") m_updates.clear();
    if (m_demo && ok && op->argv.size() >= 3 && op->argv.first() == "pkexec") {
        if (op->kind == "tool-remove") m_demoTools.remove(op->argv.last());
        else if (op->kind == "tool") m_demoTools.insert(op->argv.last());
        else if (op->kind == "tool-clean") m_demoClean = op->argv.last();
        else if (op->kind == "tool-session") m_demoConsole = op->argv.last() == "console";
        else if (op->kind == "tool-parental") m_demoParental.insert(op->argv.at(3), op->argv.last() == "off" ? QString() : op->argv.last());
        else if (op->kind == "tool-battery") m_demoBattery = op->argv.last() == "off" ? 0 : op->argv.last().toInt();
        else if (op->kind == "tool-deb" && op->argv.at(2) == "remove-deb") m_demoDebs.removeAll(op->argv.last());
        else if (op->kind == "tool-deb") m_demoDebs << QFileInfo(op->argv.last()).completeBaseName().section('_', 0, 0).toLower();
        else if (op->kind == "tool-auto" && op->argv.size() == 5) {
            if (op->argv.last() == "on") m_demoAuto.insert(op->argv.at(3));
            else m_demoAuto.remove(op->argv.at(3));
        }
    }
    if (ok && (op->kind == "install" || op->kind == "remove") && !op->appId.isEmpty())
        Library::logEvent(op->kind, op->appId, findApp(op->appId) ? findApp(op->appId)->name : m_installed.value(op->appId, op->appId));
    if (ok && op->kind == "update") Library::logEvent("update", QString(), L("Mise à jour des applications"));
    if (op->kind == "hotspot" && ok) m_hotspot = op->argv.size() > 3 && op->argv.at(2) == "wifi";
    m_current = nullptr;
    emit op->finished(ok);
    emit operationFinished(op, ok);
    if (!op->appId.isEmpty()) emit appStateChanged(op->appId);
    emit queueChanged();
    refresh();
    QTimer::singleShot(0, this, &Backend::next);
}

// ─────────────────────────────────────────────────────────────── Flathub
Flathub::Flathub(QObject* parent) : QObject(parent), m_nam(new QNetworkAccessManager(this)) {
    m_cacheDir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/nebula-store/icons";
    QDir().mkpath(m_cacheDir);
}

static bool isSafeUrl(const QUrl& u) {
    // Uniquement du HTTPS vers Flathub (API et images) : pas de http en clair, pas de fichiers locaux.
    return u.isValid() && u.scheme() == "https" &&
           (u.host() == "flathub.org" || u.host().endsWith(".flathub.org") || u.host() == "odrs.gnome.org");
}

void Flathub::get(const QString& url, std::function<void(const QByteArray&, bool)> done) {
    const QUrl qurl(url);
    if (!isSafeUrl(qurl)) {
        QTimer::singleShot(0, this, [done] { done(QByteArray(), false); });
        return;
    }
    QNetworkRequest req{qurl};
    req.setTransferTimeout(20000);
    req.setHeader(QNetworkRequest::UserAgentHeader, "NebulaStore/1.0");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply* reply = m_nam->get(req);
    // Une réponse anormalement grosse est interrompue (protection mémoire).
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if (received > 8 * 1024 * 1024) reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [reply, done] {
        const bool ok = reply->error() == QNetworkReply::NoError;
        done(ok ? reply->readAll() : QByteArray(), ok);
        reply->deleteLater();
    });
}

QPixmap Flathub::localIcon(const QString& id) const {
    const QString home = QDir::homePath();
    const QStringList candidates = {
        home + "/.local/share/flatpak/exports/share/icons/hicolor/128x128/apps/" + id + ".png",
        "/var/lib/flatpak/exports/share/icons/hicolor/128x128/apps/" + id + ".png",
        home + "/.local/share/flatpak/appstream/flathub/x86_64/active/icons/128x128/" + id + ".png",
        "/var/lib/flatpak/appstream/flathub/x86_64/active/icons/128x128/" + id + ".png",
        m_cacheDir + "/" + id + ".png"};
    for (const QString& path : candidates) {
        if (QFileInfo(path).isFile()) {
            QPixmap pm(path);
            if (!pm.isNull()) return pm;
        }
    }
    return {};
}

void Flathub::icon(const QString& appId, QObject* ctx, std::function<void(const QPixmap&)> cb, const QString& url) {
    if (!isValidAppId(appId)) return;  // l'identifiant sert aussi de nom de fichier en cache
    if (m_icons.contains(appId)) {
        cb(m_icons.value(appId));
        return;
    }
    const QPixmap local = localIcon(appId);
    if (!local.isNull()) {
        m_icons.insert(appId, local);
        cb(local);
        return;
    }
    const bool waiting = m_waiters.contains(appId);
    m_waiters[appId].append({QPointer<QObject>(ctx), cb});
    if (waiting) return;
    if (!url.isEmpty()) {
        downloadIcon(appId, url);
    } else {
        details(appId, this, [this, appId](const QJsonObject& d) { downloadIcon(appId, d.value("icon").toString()); });
    }
}

void Flathub::downloadIcon(const QString& appId, const QString& url) {
    if (url.isEmpty()) {
        deliverIcon(appId, QPixmap());
        return;
    }
    get(url, [this, appId](const QByteArray& data, bool ok) {
        QPixmap pm;
        if (ok && pm.loadFromData(data)) {
            pm.save(m_cacheDir + "/" + appId + ".png", "PNG");
            m_icons.insert(appId, pm);
        }
        deliverIcon(appId, pm);
    });
}

void Flathub::deliverIcon(const QString& appId, const QPixmap& pm) {
    const auto waiters = m_waiters.take(appId);
    if (pm.isNull()) return;
    for (const auto& w : waiters)
        if (w.first) w.second(pm);
}

void Flathub::details(const QString& appId, QObject* ctx, std::function<void(const QJsonObject&)> cb) {
    if (!isValidAppId(appId)) {
        QPointer<QObject> guard(ctx);
        QTimer::singleShot(0, this, [guard, cb] { if (guard) cb(QJsonObject()); });
        return;
    }
    if (m_details.contains(appId)) {
        cb(m_details.value(appId));
        return;
    }
    QPointer<QObject> guard(ctx);
    get(FLATHUB_API + "/appstream/" + appId, [this, appId, guard, cb](const QByteArray& data, bool ok) {
        QJsonObject obj;
        if (ok) obj = QJsonDocument::fromJson(data).object();
        if (!obj.isEmpty()) m_details.insert(appId, obj);
        if (guard) cb(obj);
    });
}

void Flathub::ratings(const QString& appId, QObject* ctx, std::function<void(const QList<int>&)> cb) {
    QPointer<QObject> guard(ctx);
    if (!isValidAppId(appId) || !Library::ratingsEnabled()) {
        QTimer::singleShot(0, this, [guard, cb] { if (guard) cb({}); });
        return;
    }
    // L'identifiant de l'app est la seule chose envoyée (aucun compte, aucun avis publié)
    get("https://odrs.gnome.org/1.0/reviews/api/ratings/" + appId, [guard, cb](const QByteArray& data, bool ok) {
        QList<int> stars;
        const QJsonObject o = ok ? QJsonDocument::fromJson(data).object() : QJsonObject();
        for (int i = 1; i <= 5; ++i) stars << qBound(0, o.value(QStringLiteral("star%1").arg(i)).toInt(), 100000000);
        int total = 0;
        for (int s : stars) total += s;
        if (guard) cb(total > 0 ? stars : QList<int>());
    });
}

void Flathub::search(const QString& query, QObject* ctx, std::function<void(const QList<SearchHit>&)> cb) {
    QNetworkRequest req{QUrl(FLATHUB_API + "/search")};
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setHeader(QNetworkRequest::UserAgentHeader, "NebulaStore/1.0");
    req.setTransferTimeout(20000);
    QNetworkReply* reply = m_nam->post(req, QJsonDocument(QJsonObject{{"query", query.left(100)}}).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 received, qint64) {
        if (received > 8 * 1024 * 1024) reply->abort();
    });
    QPointer<QObject> guard(ctx);
    connect(reply, &QNetworkReply::finished, this, [reply, guard, cb] {
        QList<SearchHit> hits;
        if (reply->error() == QNetworkReply::NoError) {
            const QJsonArray arr = QJsonDocument::fromJson(reply->readAll()).object().value("hits").toArray();
            for (const auto& v : arr) {
                const QJsonObject h = v.toObject();
                QString id = h.value("app_id").toString();
                if (id.isEmpty()) id = h.value("id").toString().replace('_', '.');
                if (isValidAppId(id) && h.value("type").toString("desktop-application") == "desktop-application")
                    hits.append({id, h.value("name").toString(id), h.value("summary").toString(),
                                 h.value("icon").toString()});
            }
        }
        reply->deleteLater();
        if (guard) cb(hits);
    });
}

void Flathub::image(const QString& url, QObject* ctx, std::function<void(const QPixmap&)> cb) {
    QPointer<QObject> guard(ctx);
    get(url, [guard, cb](const QByteArray& data, bool ok) {
        QPixmap pm;
        if (ok) pm.loadFromData(data);
        if (guard) cb(pm);
    });
}
