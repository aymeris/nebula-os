// Nébula OS — actions d'administration de la boîte à outils (exécutées en root).
//
// Lancé par Nébula Store via « pkexec /usr/libexec/nebula-helper <action> » (règle polkit
// org.nebula.tools). Remplace l'ancien script shell nebula-tools, avec le même comportement.
//
//   nebula-helper <action>            installe / applique (liste : nebula-helper --list)
//   nebula-helper remove <action>     retire ce que l'action a installé (bouton « Retirer » du store)
//   nebula-helper --dry-run …         simulation sans root : affiche les commandes sans les lancer
//   nebula-helper --list              actions connues ; « R » = retirable
//
// Sécurité : seules les actions de la table sont acceptées, sans autre argument. Aucune commande
// shell : chaque programme est lancé avec une liste d'arguments et un environnement fixé.
// On n'ajoute JAMAIS l'utilisateur à des groupes privilégiés (docker, libvirt…) : les outils
// demandent le mot de passe via polkit, ou fonctionnent sans privilèges (Podman).
//
// « Retirer » : chaque action retirable note dans /var/lib/nebula/tools/<action>.list les paquets
// qu'elle a réellement ajoutés (pas ceux déjà présents) et les fichiers qu'elle a écrits. Le retrait
// marque ces paquets « automatiques » puis lance autoremove : un paquet utilisé par autre chose
// reste installé. Les fichiers notés sont supprimés.
//
// Deux familles de distributions (distro.h) : Debian (apt, l'ISO Nébula OS) et Arch (pacman :
// CachyOS, EndeavourOS, Arch…). Sur Arch, le retrait marque les paquets « dépendances » puis retire
// ceux devenus orphelins : même garantie qu'apt (un paquet utilisé par autre chose reste installé).
// Arch interdit les mises à jour partielles : la première installation d'une action fait « pacman -Syu ».
#include <algorithm>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QStorageInfo>
#include <QStandardPaths>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <functional>
#include <sys/stat.h>
#include <unistd.h>

#include "clitr.h"  // messages en anglais : T("…"), dictionnaire /usr/share/nebula/i18n/cli-en.json
#include "distro.h"

namespace {

QString TQ(const char* fr) { return QString::fromUtf8(T(fr)); }

const QString kRecordDir = QStringLiteral("/var/lib/nebula/tools");
const QStringList kSysPath = {"/usr/sbin", "/usr/bin", "/sbin", "/bin"};
const QStringList kApt = {"apt-get", "-y", "-o", "Dpkg::Progress-Fancy=0", "-o", "APT::Color=0",
                          "-o", "Dpkg::Options::=--force-confold"};
const QStringList kPacman = {"pacman", "--noconfirm", "--noprogressbar", "--color", "never"};

bool arch() { return distro::isArch(); }
// Liste de paquets selon la distribution : pk({Debian…}, {Arch…})
QStringList pk(const QStringList& debian, const QStringList& archLinux) { return arch() ? archLinux : debian; }

bool g_dry = false;        // --dry-run : rien n'est modifié
bool g_refreshed = false;  // apt-get update déjà fait
QString g_action;          // action en cours (pour le journal de retrait)
QStringList g_recPkgs, g_recFiles;

// ── sortie (lue ligne par ligne par le store) ─────────────────────────
void print(const QString& s) {
    const QByteArray b = s.toUtf8() + '\n';
    std::fwrite(b.constData(), 1, size_t(b.size()), stdout);
    std::fflush(stdout);
}
void say(const QString& s) { print(QStringLiteral("\n▸ ") + s); }
void warn(const QString& s) { print(QStringLiteral("⚠ ") + s); }
void saveRecord();
[[noreturn]] void die(const QString& s) {
    print(QStringLiteral("✗ ") + s);
    saveRecord();  // ce qui a déjà été installé reste retirable
    std::exit(1);
}
// Texte de T() ou littéral : converti ici, une seule fois, et non à chacun des ~200 appels (binaire plus petit)
__attribute__((noinline)) void print(const char* s) { print(QString::fromUtf8(s)); }
__attribute__((noinline)) void say(const char* s) { say(QString::fromUtf8(s)); }
__attribute__((noinline)) void warn(const char* s) { warn(QString::fromUtf8(s)); }
[[noreturn]] __attribute__((noinline)) void die(const char* s) { die(QString::fromUtf8(s)); }

// ── lancement de programmes ──────────────────────────────────────────
QProcessEnvironment cleanEnv() {
    QProcessEnvironment e;
    e.insert("PATH", kSysPath.join(':'));
    e.insert("DEBIAN_FRONTEND", "noninteractive");
    e.insert("HOME", "/root");
    e.insert("LANG", "C.UTF-8");
    // « Signaler un problème » enregistre le rapport chez l'utilisateur qui l'a demandé
    if (const QByteArray uid = qgetenv("PKEXEC_UID"); !uid.isEmpty() && uid.toUInt() > 0) e.insert("PKEXEC_UID", uid);
    return e;
}

// Lance argv ; show = sortie recopiée en direct. Renvoie le code de sortie (127 : introuvable).
int exec(const QStringList& argv, bool show, const QByteArray& input = {}, QByteArray* captured = nullptr) {
    QProcess p;
    p.setProcessEnvironment(cleanEnv());
    p.setProcessChannelMode(captured ? QProcess::SeparateChannels : QProcess::MergedChannels);
    if (captured) p.setStandardErrorFile(QProcess::nullDevice());  // lecture seule : erreurs ignorées
    p.start(argv.first(), argv.mid(1));
    if (!p.waitForStarted(-1)) {
        if (show) warn(TQ("Programme introuvable : %1").arg(argv.first()));
        return 127;
    }
    if (!input.isEmpty()) p.write(input);
    p.closeWriteChannel();
    auto drain = [&] {
        const QByteArray b = p.readAllStandardOutput();
        if (captured) captured->append(b);
        else if (show && !b.isEmpty()) {
            std::fwrite(b.constData(), 1, size_t(b.size()), stdout);
            std::fflush(stdout);
        }
    };
    while (p.state() != QProcess::NotRunning) {
        p.waitForReadyRead(250);
        drain();
    }
    p.waitForFinished(-1);
    drain();
    return p.exitStatus() == QProcess::NormalExit ? p.exitCode() : 128;
}

// Commande qui modifie le système : simulée en --dry-run.
int run(const QStringList& argv, const QByteArray& input = {}) {
    if (g_dry) {
        print(QStringLiteral("  [simulation] ") + argv.join(' '));
        return 0;
    }
    return exec(argv, true, input);
}
// Commande qui modifie le système, sortie masquée (équivalent de « >/dev/null 2>&1 »).
int runQuiet(const QStringList& argv) {
    if (g_dry) {
        print(QStringLiteral("  [simulation] ") + argv.join(' '));
        return 0;
    }
    return exec(argv, false);
}
// Lecture seule (lspci, dpkg-query…) : exécutée même en simulation.
QString capture(const QStringList& argv, int* code = nullptr) {
    QByteArray out;
    const int c = exec(argv, false, {}, &out);
    if (code) *code = c;
    return c == 127 ? QString() : QString::fromUtf8(out);
}
bool has(const QString& program) { return !QStandardPaths::findExecutable(program, kSysPath).isEmpty(); }

int apt(const QStringList& args) { return run(kApt + args); }
int pacman(const QStringList& args) { return run(kPacman + args); }

// ── fichiers ─────────────────────────────────────────────────────────
// Fichiers que les actions écrivent : les seuls que « Retirer » a le droit de supprimer.
const QSet<QString>& removableFiles() {
    static const QSet<QString> s = {
        "/etc/modprobe.d/nebula-nvidia.conf",        "/etc/default/grub.d/91-nebula-amdgpu.cfg",
        "/etc/environment.d/90-nebula-rusticl.conf", "/etc/sysctl.d/80-nebula-gaming.conf",
        "/etc/systemd/zram-generator.conf",          "/etc/apt/sources.list.d/waydroid.sources",
        "/usr/share/keyrings/waydroid.gpg",          "/etc/apt/sources.list.d/mullvad.sources",
        "/usr/share/wayland-sessions/nebula-console.desktop", "/etc/fail2ban/jail.d/nebula.local",
        "/etc/modprobe.d/nebula-amdgpu.conf"};
    return s;
}

bool writeFile(const QString& path, const QByteArray& content, bool record = true) {
    if (record && removableFiles().contains(path) && !g_recFiles.contains(path)) g_recFiles << path;
    if (g_dry) {
        print(TQ("  [simulation] écriture de %1").arg(path));
        return true;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther);
    return f.write(content) == content.size();
}

// ── paquets ──────────────────────────────────────────────────────────
bool installed(const QString& pkg) {
    int code = 0;
    if (arch()) {
        capture({"pacman", "-Q", "--", pkg}, &code);
        return code == 0;
    }
    const QString st = capture({"dpkg-query", "-W", "--showformat=${db:Status-Abbrev}", pkg}, &code);
    return code == 0 && st.startsWith(QLatin1String("ii"));
}

// Arch : noms de tous les paquets des dépôts activés (un seul appel à pacman, relu après -Sy)
QSet<QString> g_repoNames;
bool g_repoLoaded = false;
const QSet<QString>& repoNames() {
    if (!g_repoLoaded) {
        g_repoLoaded = true;
        for (const QString& n : capture({"pacman", "-Slq"}).split('\n', Qt::SkipEmptyParts)) g_repoNames.insert(n.trimmed());
    }
    return g_repoNames;
}

bool available(const QString& pkg) {
    int code = 0;
    if (arch()) {
        if (repoNames().contains(pkg)) return true;
        // nom virtuel (« provides ») ou groupe : pacman sait le résoudre
        capture({"pacman", "-Sp", "--print-format", "%n", "--", pkg}, &code);
        return code == 0;
    }
    capture({"apt-cache", "show", "--no-all-versions", pkg}, &code);
    return code == 0;
}

int pkgInstall(const QStringList& pkgs) {
    return arch() ? pacman(QStringList{"-S", "--needed", "--"} + pkgs) : apt(QStringList{"install"} + pkgs);
}

void aptRefresh() {
    if (g_refreshed) return;
    if (arch()) {
        // Arch : jamais « pacman -Sy » seul (mise à jour partielle) : liste ET système à jour ensemble
        say(T("Mise à jour du système avant l'installation (règle d'Arch : jamais de mise à jour partielle)"));
        if (pacman({"-Syu"}) != 0) die(T("Impossible de mettre à jour le système (connexion Internet ? conflit de paquets ?)"));
        g_repoLoaded = false;
        g_repoNames.clear();
    } else {
        say(T("Actualisation de la liste des paquets"));
        if (apt({"update"}) != 0) die(T("Impossible de contacter les dépôts (connexion Internet ?)"));
    }
    g_refreshed = true;
}

// Paquets ajoutés par l'action : notés pour pouvoir les retirer ensuite.
// Arch : seuls les vrais noms de paquets sont notés (un nom virtuel ne peut pas être retiré tel quel).
void recordNew(const QStringList& pkgs) {
    for (const QString& p : pkgs) {
        if (arch() && !repoNames().contains(p)) continue;
        if (!g_recPkgs.contains(p) && !installed(p)) g_recPkgs << p;
    }
}

// Installe les paquets disponibles et signale ceux qui n'existent pas, au lieu d'échouer.
void installOpt(const QStringList& pkgs) {
    QStringList ok, missing;
    for (const QString& p : pkgs) (available(p) ? ok : missing) << p;
    if (!missing.isEmpty()) warn(TQ("Indisponible(s), ignoré(s) : %1").arg(missing.join(' ')));
    if (ok.isEmpty()) return;
    recordNew(ok);
    if (pkgInstall(ok) != 0) die(T("L'installation a échoué"));
}

// Paquet indispensable à l'action : absent des dépôts de cette distribution → arrêt clair.
void requirePkg(const QString& pkg, const QString& hint = {}) {
    if (g_dry || installed(pkg)) return;
    die(TQ("%1 n'est pas disponible dans les dépôts de %2.").arg(pkg, distro::name()) + (hint.isEmpty() ? QString() : QStringLiteral(" ") + hint));
}

// ── Arch : dépôt multilib (32 bits), noyaux installés ────────────────
bool multilibOn() {
    QFile f("/etc/pacman.conf");
    if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    static const QRegularExpression re("^\\s*\\[multilib\\]\\s*$", QRegularExpression::MultilineOption);
    return re.match(QString::fromUtf8(f.readAll())).hasMatch();
}

void enableMultilib() {
    if (multilibOn()) return;
    say(T("Activation du dépôt multilib (jeux et programmes Windows 32 bits)"));
    QStringList lines;
    QFile f("/etc/pacman.conf");
    if (f.size() < 256 * 1024 && f.open(QIODevice::ReadOnly | QIODevice::Text)) lines = QString::fromUtf8(f.readAll()).split('\n');
    f.close();
    bool done = false;
    for (qsizetype i = 0; i < lines.size(); ++i)
        if (lines[i].trimmed() == QLatin1String("#[multilib]")) {
            lines[i] = "[multilib]";
            if (i + 1 < lines.size() && lines[i + 1].trimmed().startsWith(QLatin1String("#Include")))
                lines[i + 1] = lines[i + 1].trimmed().mid(1);
            done = true;
            break;
        }
    if (!done) lines << "" << "[multilib]" << "Include = /etc/pacman.d/mirrorlist" << "";
    writeFile("/etc/pacman.conf", lines.join('\n').toUtf8(), false);
    g_refreshed = false;
}

// Noyaux installés (pkgbase : linux, linux-cachyos, linux-zen…), lus dans /usr/lib/modules/*/pkgbase
QStringList archKernels() {
    QStringList out;
    static const QRegularExpression ok("^[a-z0-9][a-z0-9._+-]{0,63}$");
    for (const QString& d : QDir("/usr/lib/modules").entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        QFile f("/usr/lib/modules/" + d + "/pkgbase");
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QString k = QString::fromUtf8(f.read(128)).trimmed();
        if (ok.match(k).hasMatch() && !out.contains(k)) out << k;
    }
    if (out.isEmpty()) out << (distro::isCachyOS() ? "linux-cachyos" : "linux");
    return out;
}

// Arch : rootless Podman demande des plages d'identifiants (/etc/subuid, /etc/subgid) pour chaque
// compte ; Debian les crée à l'ajout du compte, Arch non. Plages de 65 536, sans chevauchement.
void archSubIds() {
    for (const QString& file : {QStringLiteral("/etc/subuid"), QStringLiteral("/etc/subgid")}) {
        QFile f(file);
        QStringList have;
        qint64 next = 100000;
        if (f.size() < 1024 * 1024 && f.open(QIODevice::ReadOnly | QIODevice::Text))
            for (const QString& l : QString::fromUtf8(f.readAll()).split('\n', Qt::SkipEmptyParts)) {
                const QStringList p = l.split(':');
                if (p.size() != 3) continue;
                have << p[0];
                next = std::max(next, p[1].toLongLong() + p[2].toLongLong());
            }
        f.close();
        for (const QString& l : capture({"getent", "passwd"}).split('\n', Qt::SkipEmptyParts)) {
            const QStringList pw = l.split(':');
            const uint uid = pw.value(2).toUInt();
            if (pw.size() < 7 || uid < 1000 || uid >= 60000 || have.contains(pw[0]) || pw[0] == QLatin1String("invite")) continue;
            const QString range = QStringLiteral("%1-%2").arg(next).arg(next + 65535);
            say(TQ("Plage d'identifiants des conteneurs pour %1").arg(pw[0]));
            run({"usermod", file.endsWith("subuid") ? "--add-subuids" : "--add-subgids", range, pw[0]});
            have << pw[0];
            next += 65536;
        }
    }
}

// Installation depuis une version précise (ex. trixie-backports) ; renvoie le code d'apt.
int aptInstallFrom(const QString& release, const QStringList& pkgs) {
    recordNew(pkgs);
    return apt(QStringList{"-t", release, "install"} + pkgs);
}

// ── dépôts ───────────────────────────────────────────────────────────
// Ajoute contrib, non-free et non-free-firmware à chaque source Debian.
void enableNonfree() {
    if (arch()) return;  // Arch : pilotes et firmwares sont dans les dépôts officiels
    say(T("Activation des dépôts contrib / non-free"));
    static const QSet<QString> extra = {"contrib", "non-free", "non-free-firmware"};
    auto fix = [](const QString& path, bool deb822) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return;
        QStringList lines = QString::fromUtf8(f.readAll()).split('\n');
        f.close();
        bool changed = false;
        for (QString& l : lines) {
            if (deb822 ? !l.startsWith(QLatin1String("Components:"))
                       : !(l.startsWith(QLatin1String("deb ")) || l.startsWith(QLatin1String("deb-src "))))
                continue;
            QStringList words = l.split(' ', Qt::SkipEmptyParts);
            QStringList kept;
            for (const QString& w : words)
                if (!extra.contains(w)) kept << w;
            if (deb822) {
                kept << "contrib" << "non-free" << "non-free-firmware";
            } else {
                const qsizetype m = kept.indexOf("main");
                if (m < 0) continue;
                kept.insert(m + 1, "non-free-firmware");
                kept.insert(m + 1, "non-free");
                kept.insert(m + 1, "contrib");
            }
            const QString n = kept.join(' ');
            if (n != l) {
                l = n;
                changed = true;
            }
        }
        if (changed) writeFile(path, lines.join('\n').toUtf8(), false);
    };
    for (const QFileInfo& fi : QDir("/etc/apt/sources.list.d").entryInfoList({"*.sources"}, QDir::Files))
        fix(fi.absoluteFilePath(), true);
    if (QFileInfo::exists("/etc/apt/sources.list")) fix("/etc/apt/sources.list", false);
    g_refreshed = false;
}

void enableI386() {
    if (arch()) return enableMultilib();
    if (capture({"dpkg", "--print-foreign-architectures"}).split('\n').contains("i386")) return;
    say(T("Activation de l'architecture 32 bits (jeux et programmes Windows)"));
    run({"dpkg", "--add-architecture", "i386"});
    g_refreshed = false;
}
bool hasI386() { return arch() ? multilibOn() : capture({"dpkg", "--print-foreign-architectures"}).split('\n').contains("i386"); }

void enableBackports() {
    if (arch()) return;  // Arch est « rolling » : noyau, Mesa et firmwares sont déjà les plus récents
    const QString src = "/etc/apt/sources.list.d/nebula-backports.sources";
    if (!QFileInfo::exists(src)) {
        say(T("Ajout du dépôt officiel Debian « backports » (noyau, Mesa et firmwares récents)"));
        writeFile(src, "Types: deb\nURIs: http://deb.debian.org/debian\nSuites: trixie-backports\n"
                       "Components: main contrib non-free non-free-firmware\n", false);
        g_refreshed = false;
    }
    const QString pref = "/etc/apt/preferences.d/90-nebula-backports";
    if (!QFileInfo::exists(pref))
        writeFile(pref,
                  "Package: /^(linux-(image|headers|kbuild|compiler-gcc)-.*|linux-base|firmware-.*|amd64-microcode|"
                  ".*mesa.*|libgbm1|libdrm.*|libglapi.*|libllvm.*|libclc.*|.*spirv.*|libwayland.*|libdisplay-info.*|"
                  "libvulkan.*|libva.*)$/\nPin: release n=trixie-backports\nPin-Priority: 990\n", false);
}

// ── matériel ─────────────────────────────────────────────────────────
QStringList pciLines() { return capture({"lspci", "-nn"}).split('\n', Qt::SkipEmptyParts); }
QStringList gpuLines() {
    static const QRegularExpression re("VGA|3D controller|Display controller", QRegularExpression::CaseInsensitiveOption);
    QStringList out;
    for (const QString& l : pciLines())
        if (re.match(l).hasMatch()) out << l;
    return out;
}
bool hasGpu(const QString& vendor) {
    for (const QString& l : gpuLines())
        if (l.contains('[' + vendor + ':', Qt::CaseInsensitive)) return true;
    return false;
}

void kernelHeaders() {
    if (arch()) {  // en-têtes de chaque noyau installé (modules DKMS)
        QStringList pkgs;
        for (const QString& k : archKernels()) pkgs << k + "-headers";
        installOpt(pkgs);
        return;
    }
    const QString rel = capture({"uname", "-r"}).trimmed();
    static const QRegularExpression ok("^[A-Za-z0-9._+-]+$");
    QStringList pkgs;
    if (ok.match(rel).hasMatch()) pkgs << "linux-headers-" + rel;
    pkgs << "linux-headers-amd64";
    installOpt(pkgs);
}

void secureBootNotice() {
    if (has("mokutil") && capture({"mokutil", "--sb-state"}).contains("enabled", Qt::CaseInsensitive))
        warn(T("Secure Boot est actif : au redémarrage, choisissez « Enroll MOK » et saisissez le mot de passe demandé."));
}

// Menu de démarrage GRUB ? (CachyOS installe souvent Limine ou systemd-boot)
bool hasGrub() {
    if (arch()) return has("grub-mkconfig") && QFileInfo::exists("/boot/grub/grub.cfg");
    return has("update-grub");
}

void updateGrub() {
    if (arch()) {
        if (hasGrub()) run({"grub-mkconfig", "-o", "/boot/grub/grub.cfg"});
        return;  // Limine / systemd-boot : rien à régénérer ici
    }
    if (has("update-grub")) run({"update-grub"});
}

// Image de démarrage (initramfs) régénérée : modules et réglages de /etc/modprobe.d pris en compte
void rebuildInitramfs() {
    if (!arch()) {
        run({"update-initramfs", "-u"});
        return;
    }
    if (has("mkinitcpio")) run({"mkinitcpio", "-P"});
    else if (has("dracut-rebuild")) run({"dracut-rebuild"});
    else if (has("dracut")) run({"dracut", "--regenerate-all", "--force"});
    else if (g_dry) print(QStringLiteral("  [simulation] mkinitcpio -P"));
}

// ── pilotes graphiques ───────────────────────────────────────────────
// Arch : pilote NVIDIA à modules noyau ouverts (GTX 16, RTX 20 → RTX 50). Modules précompilés pour
// les noyaux qui en ont (linux-cachyos-nvidia-open…), sinon DKMS avec les en-têtes du noyau.
void nvidiaArch() {
    if (!hasGpu("10de")) warn(T("Aucune carte NVIDIA détectée : installation quand même."));
    aptRefresh();
    say(T("Pilote NVIDIA avec modules noyau ouverts (RTX 20, 30, 40 et 50)"));
    QStringList mods;
    for (const QString& k : archKernels())
        if (available(k + "-nvidia-open")) mods << k + "-nvidia-open";
    if (mods.isEmpty()) {
        kernelHeaders();
        mods << "nvidia-open-dkms";
    }
    installOpt(mods + QStringList{"nvidia-utils", "nvidia-settings", "libva-nvidia-driver", "egl-wayland", "nvtop"});
    if (hasI386()) installOpt({"lib32-nvidia-utils"});
    say(T("Activation du mode noyau (indispensable pour Wayland)"));
    writeFile("/etc/modprobe.d/nebula-nvidia.conf", "options nvidia-drm modeset=1 fbdev=1\n");
    rebuildInitramfs();
    secureBootNotice();
    warn(T("Cartes GTX 10xx et plus anciennes : ce pilote ne les prend plus en charge (pilote « nvidia-580xx » de l'AUR)."));
    say(T("Redémarrez l'ordinateur pour activer le pilote NVIDIA."));
}

// Arch : pilotes Vulkan 64 et 32 bits adaptés aux cartes présentes
QStringList archVulkan() {
    QStringList v{"vulkan-icd-loader", "vulkan-tools", "mesa"};
    const bool multi = hasI386();
    if (multi) v << "lib32-vulkan-icd-loader" << "lib32-mesa";
    const bool amd = hasGpu("1002"), intel = hasGpu("8086"), nv = hasGpu("10de");
    if (amd || (!intel && !nv)) v << "vulkan-radeon" << (multi ? "lib32-vulkan-radeon" : "");
    if (intel) v << "vulkan-intel" << (multi ? "lib32-vulkan-intel" : "");
    if (nv && installed("nvidia-utils") && multi) v << "lib32-nvidia-utils";
    if (!amd && !intel && !nv) v << "vulkan-swrast";  // machine virtuelle : Vulkan logiciel
    v.removeAll(QString());
    return v;
}

void doNvidia() {
    if (arch()) return nvidiaArch();
    if (!hasGpu("10de")) warn(T("Aucune carte NVIDIA détectée : installation quand même."));
    enableNonfree();
    aptRefresh();
    installOpt({"nvidia-detect"});
    QString pkg;
    if (has("nvidia-detect")) {
        const QString out = capture({"nvidia-detect"});
        print(out.trimmed());
        const QStringList lines = out.split('\n');
        for (qsizetype i = 0; i + 1 < lines.size(); ++i)
            if (lines[i].contains("recommended to install")) {
                pkg = lines[i + 1].simplified().remove(' ');
                break;
            }
    }
    // on n'accepte qu'un nom de paquet NVIDIA bien formé
    static const QRegularExpression good("^nvidia-[a-z0-9.-]+$");
    if (!good.match(pkg).hasMatch()) pkg = "nvidia-driver";
    say(TQ("Installation du pilote NVIDIA : %1").arg(pkg));
    kernelHeaders();
    installOpt({pkg, "firmware-misc-nonfree", "firmware-nvidia-graphics", "nvidia-settings", "nvidia-vaapi-driver",
                "nvidia-suspend-common", "libnvidia-egl-wayland1", "nvtop"});
    say(T("Activation du mode noyau (indispensable pour Wayland)"));
    writeFile("/etc/modprobe.d/nebula-nvidia.conf", "options nvidia-drm modeset=1 fbdev=1\n");
    rebuildInitramfs();
    secureBootNotice();
    say(T("Redémarrez l'ordinateur pour activer le pilote NVIDIA."));
    say(T("Après le redémarrage, lancez « Tout mettre à jour » pour que les applications Flatpak utilisent aussi le pilote."));
}

void doAmd() {
    enableNonfree();
    enableBackports();
    aptRefresh();
    static const QRegularExpression rdna4("Navi 4[0-9]|RX 90[0-9]0", QRegularExpression::CaseInsensitiveOption);
    if (rdna4.match(gpuLines().join('\n')).hasMatch())
        say(T("Carte Radeon RDNA 4 détectée (RX 9060 / 9070) : noyau, firmware et Mesa les plus récents"));
    if (arch()) {
        say(T("Pilotes AMD Radeon (Mesa / RADV) et outils"));
        installOpt({"mesa", "vulkan-radeon", "libva-utils", "vulkan-tools", "mesa-utils", "radeontop", "nvtop", "corectrl",
                    "lm_sensors", "amd-ucode", "linux-firmware"});
        if (hasI386()) installOpt({"lib32-mesa", "lib32-vulkan-radeon"});
        // Arch : réglage passé au module amdgpu (/etc/modprobe.d), valable avec tous les menus de démarrage
        bool masked = false;
        if (QFile c("/proc/cmdline"); c.open(QIODevice::ReadOnly) && c.read(8192).contains("amdgpu.ppfeaturemask")) masked = true;
        for (const QFileInfo& fi : QDir("/etc/modprobe.d").entryInfoList({"*.conf"}, QDir::Files))
            if (QFile m(fi.absoluteFilePath()); m.size() < 64 * 1024 && m.open(QIODevice::ReadOnly) && m.readAll().contains("ppfeaturemask"))
                masked = true;
        if (!masked) {
            say(T("Déblocage du contrôle fréquence / tension / ventilateurs (CoreCtrl)"));
            writeFile("/etc/modprobe.d/nebula-amdgpu.conf", "options amdgpu ppfeaturemask=0xffffffff\n");
            rebuildInitramfs();
        }
        say(T("Redémarrez pour appliquer les réglages de la carte graphique."));
        return;
    }
    say(T("Noyau Linux et firmware AMD récents (backports)"));
    if (aptInstallFrom("trixie-backports", {"linux-image-amd64", "linux-headers-amd64", "firmware-amd-graphics"}) != 0)
        warn(T("Backports indisponibles, on garde le noyau actuel."));
    say(T("Pilotes AMD Radeon (Mesa / RADV) et outils"));
    apt({"full-upgrade"});
    installOpt({"mesa-vulkan-drivers", "mesa-va-drivers", "mesa-vdpau-drivers", "libvulkan1", "vulkan-tools",
                "mesa-utils", "radeontop", "nvtop", "corectrl", "lm-sensors", "amd64-microcode"});
    if (hasI386()) installOpt({"mesa-vulkan-drivers:i386", "libgl1-mesa-dri:i386"});
    bool masked = false;
    for (const QString& f : QStringList{"/etc/default/grub"} +
                                QDir("/etc/default/grub.d").entryList({"*.cfg"}, QDir::Files).replaceInStrings(
                                    QRegularExpression("^"), "/etc/default/grub.d/")) {
        QFile g(f);
        if (g.open(QIODevice::ReadOnly) && g.readAll().contains("amdgpu.ppfeaturemask")) masked = true;
    }
    if (!masked) {
        say(T("Déblocage du contrôle fréquence / tension / ventilateurs (CoreCtrl)"));
        writeFile("/etc/default/grub.d/91-nebula-amdgpu.cfg",
                  "GRUB_CMDLINE_LINUX_DEFAULT=\"$GRUB_CMDLINE_LINUX_DEFAULT amdgpu.ppfeaturemask=0xffffffff\"\n");
    }
    updateGrub();
    say(T("Redémarrez pour profiter du nouveau noyau."));
}

void doIntel() {
    enableNonfree();
    aptRefresh();
    say(T("Pilotes Intel (accélération vidéo et Vulkan)"));
    installOpt(pk({"firmware-intel-graphics", "firmware-misc-nonfree", "intel-media-va-driver-non-free",
                   "i965-va-driver-shaders", "mesa-vulkan-drivers", "mesa-va-drivers", "libvulkan1", "vulkan-tools",
                   "mesa-utils", "intel-gpu-tools", "vainfo"},
                  {"linux-firmware", "mesa", "vulkan-intel", "intel-media-driver", "libva-intel-driver", "vulkan-tools",
                   "mesa-utils", "intel-gpu-tools", "libva-utils"}));
    if (arch() && hasI386()) installOpt({"lib32-mesa", "lib32-vulkan-intel"});
}

void doBroadcom() {
    enableNonfree();
    aptRefresh();
    kernelHeaders();
    say(T("Pilote Wi-Fi Broadcom (wl)"));
    installOpt(pk({"broadcom-sta-dkms", "firmware-brcm80211"}, {"broadcom-wl-dkms", "linux-firmware"}));
    runQuiet({"modprobe", "-r", "b44", "b43", "b43legacy", "ssb", "brcmsmac", "bcma"});
    if (runQuiet({"modprobe", "wl"}) != 0) warn(T("Le module sera chargé au prochain redémarrage."));
}

// NVIDIA RTX 20 → RTX 50 : modules noyau ouverts (obligatoires pour Blackwell / RTX 50).
void doNvidiaOpen() {
    if (arch()) return nvidiaArch();
    if (!hasGpu("10de")) warn(T("Aucune carte NVIDIA détectée : installation quand même."));
    enableNonfree();
    enableBackports();
    aptRefresh();
    kernelHeaders();
    say(T("Pilote NVIDIA avec modules noyau ouverts (RTX 20, 30, 40 et 50)"));
    if (aptInstallFrom("trixie-backports", {"nvidia-open-kernel-dkms", "nvidia-driver", "firmware-nvidia-gsp"}) != 0)
        installOpt({"nvidia-open-kernel-dkms", "nvidia-driver", "firmware-nvidia-gsp"});
    installOpt({"firmware-misc-nonfree", "nvidia-settings", "nvidia-vaapi-driver", "nvidia-suspend-common",
                "libnvidia-egl-wayland1", "nvtop"});
    if (hasI386()) installOpt({"nvidia-driver-libs:i386"});
    writeFile("/etc/modprobe.d/nebula-nvidia.conf", "options nvidia-drm modeset=1 fbdev=1\n");
    rebuildInitramfs();
    secureBootNotice();
    say(T("Redémarrez pour activer le pilote. Les cartes GTX 10xx et plus anciennes utilisent « Pilote NVIDIA »."));
}

void doNvidiaCuda() {
    enableNonfree();
    aptRefresh();
    say(T("CUDA et OpenCL NVIDIA (Blender, IA locale, montage)"));
    installOpt(pk({"nvidia-cuda-toolkit", "nvidia-opencl-icd", "libcuda1", "libnvidia-encode1", "clinfo"},
                  {"cuda", "opencl-nvidia", "clinfo"}));
    say(T("Vérifiez avec « nvidia-smi » et « clinfo » après le redémarrage."));
}

void doAmdCompute() {
    enableNonfree();
    aptRefresh();
    say(T("Calcul GPU AMD : OpenCL (rusticl), ROCm et outils"));
    installOpt(pk({"mesa-opencl-icd", "clinfo", "rocminfo", "rocm-smi", "libamdhip64-6", "hipcc", "radeontop"},
                  {"opencl-mesa", "clinfo", "rocminfo", "rocm-smi-lib", "hip-runtime-amd", "radeontop"}));
    writeFile("/etc/environment.d/90-nebula-rusticl.conf", "RUSTICL_ENABLE=radeonsi\n");
    say(T("OpenCL Radeon activé (rusticl). Reconnectez-vous pour l'appliquer."));
}

void doIntelCompute() {
    enableNonfree();
    aptRefresh();
    say(T("Intel Arc / Xe / iGPU : OpenCL, Level Zero et encodage vidéo"));
    installOpt(pk({"firmware-intel-graphics", "intel-opencl-icd", "libze1", "libze-intel-gpu1",
                   "intel-media-va-driver-non-free", "libvpl2", "libmfx-gen1.2", "intel-gpu-tools", "clinfo", "vainfo"},
                  {"linux-firmware", "intel-compute-runtime", "level-zero-loader", "intel-media-driver", "vpl-gpu-rt",
                   "intel-gpu-tools", "clinfo", "libva-utils"}));
}

void doVulkan() {
    enableNonfree();
    enableI386();
    aptRefresh();
    say(T("Vulkan 64 et 32 bits pour toutes les cartes (Proton, Wine, jeux natifs)"));
    if (arch()) return installOpt(archVulkan());
    installOpt({"libvulkan1", "libvulkan1:i386", "mesa-vulkan-drivers", "mesa-vulkan-drivers:i386", "vulkan-tools",
                "libgl1-mesa-dri:i386", "libglx-mesa0:i386"});
    if (hasGpu("10de") && installed("nvidia-driver"))
        installOpt({"nvidia-driver-libs:i386", "nvidia-vulkan-icd", "nvidia-vulkan-icd:i386"});
}

const QStringList kFirmwareArch = {"linux-firmware", "sof-firmware", "amd-ucode", "intel-ucode"};
const QStringList kFirmwareBase = {"firmware-linux",  "firmware-linux-nonfree", "firmware-misc-nonfree",
                                   "firmware-realtek", "firmware-iwlwifi",       "firmware-atheros",
                                   "firmware-mediatek"};

void doFirmwareAll() {
    enableNonfree();
    aptRefresh();
    say(T("Tous les firmwares : Wi-Fi, Bluetooth, son, cartes graphiques, microcode"));
    installOpt(pk(kFirmwareBase + QStringList{"firmware-brcm80211", "firmware-libertas", "firmware-sof-signed",
                                              "firmware-amd-graphics", "firmware-intel-graphics",
                                              "firmware-nvidia-graphics", "firmware-intel-sound", "bluez-firmware",
                                              "amd64-microcode", "intel-microcode"},
                  kFirmwareArch + QStringList{"alsa-firmware", "linux-firmware-marvell"}));
    rebuildInitramfs();
    say(T("Redémarrez pour charger les nouveaux firmwares."));
}

void doDriversAuto() {
    say(T("Détection du matériel"));
    const QStringList gpus = gpuLines();
    if (!gpus.isEmpty()) print(gpus.join('\n'));
    bool done = false;
    if (hasGpu("10de")) { doNvidia(); done = true; }
    if (hasGpu("1002")) { doAmd(); done = true; }
    if (hasGpu("8086")) { doIntel(); done = true; }
    for (const QString& l : pciLines())
        if (l.contains("network controller", Qt::CaseInsensitive) && l.contains("[14e4:", Qt::CaseInsensitive)) {
            doBroadcom();
            done = true;
            break;
        }
    enableNonfree();
    aptRefresh();
    say(T("Firmwares génériques"));
    installOpt(pk(kFirmwareBase + QStringList{"firmware-sof-signed", "bluez-firmware", "amd64-microcode", "intel-microcode"},
                  kFirmwareArch));
    if (!done) say(T("Carte graphique virtuelle ou inconnue : les pilotes libres intégrés suffisent."));
}

// ── autres actions ───────────────────────────────────────────────────
void doUpdateAll() {
    if (arch()) {
        say(T("Mise à jour du système"));
        if (pacman({"-Syu"}) != 0) die(T("La mise à jour a échoué"));
        g_refreshed = true;
    } else {
        aptRefresh();
        say(T("Mise à jour du système"));
        if (apt({"full-upgrade"}) != 0) die(T("La mise à jour a échoué"));
    }
    if (has("flatpak")) {
        say(T("Mise à jour des applications Flatpak (système)"));
        run({"flatpak", "update", "-y", "--noninteractive", "--system"});
    }
}

// Arch : paquets orphelins (installés comme dépendances, plus utilisés par rien)
QStringList archOrphans() {
    static const QRegularExpression ok("^[a-z0-9@_+][a-z0-9@._+-]*$");
    QStringList out;
    for (const QString& l : capture({"pacman", "-Qdtq"}).split('\n', Qt::SkipEmptyParts))
        if (ok.match(l.trimmed()).hasMatch()) out << l.trimmed();
    return out;
}

void doClean() {
    say(T("Suppression des paquets inutiles"));
    if (arch()) {
        if (const QStringList orphans = archOrphans(); !orphans.isEmpty()) pacman(QStringList{"-Rns", "--"} + orphans);
        say(T("Vidage du cache des paquets (les 2 dernières versions sont gardées)"));
        if (has("paccache")) {
            run({"paccache", "-rk2"});
            run({"paccache", "-ruk0"});
        } else {
            pacman({"-Sc"});
        }
    } else {
        apt({"autoremove", "--purge"});
        say(T("Vidage du cache APT"));
        run({"apt-get", "clean"});
    }
    say(T("Suppression des runtimes Flatpak inutilisés"));
    run({"flatpak", "uninstall", "-y", "--noninteractive", "--unused", "--system"});
    say(T("Réduction des journaux système (7 jours)"));
    run({"journalctl", "--vacuum-time=7d"});
}

// ── Lot B : outils installables et retirables ───────────────────────
void doInputRemapper() {
    aptRefresh();
    say(T("Installation d'Input Remapper (boutons de souris, touches et manettes)"));
    installOpt({"input-remapper"});
    requirePkg("input-remapper");
    run({"systemctl", "enable", "--now", "input-remapper.service"});
    print(T("Ouvrez « Input Remapper » dans le menu pour réattribuer vos boutons."));
}

// ── Lot E : système ──────────────────────────────────────────────────
// KDE Connect et Plasma Vault sont préinstallés ; le journal de retrait est créé dans l'ISO
// (/var/lib/nebula/tools/kdeconnect.list, vault.list) : « Retirer » fonctionne dès le premier jour.
void doKdeConnect() {
    aptRefresh();
    say(T("KDE Connect : téléphone et PC ensemble (notifications, fichiers, presse-papiers, télécommande)"));
    installOpt({"kdeconnect"});
    if (has("ufw")) {
        runQuiet({"ufw", "allow", "1714:1764/udp", "comment", "KDEConnect"});
        runQuiet({"ufw", "allow", "1714:1764/tcp", "comment", "KDEConnect"});
    }
    print(T("Installez « KDE Connect » sur votre téléphone (Play Store, F-Droid ou App Store), puis associez-le."));
}

void doVault() {
    aptRefresh();
    say(T("Coffres-forts Plasma Vault : dossiers chiffrés, ouverts par mot de passe"));
    installOpt({"plasma-vault", "gocryptfs"});
    print(T("Icône cadenas de la barre des tâches › « Créer un nouveau coffre »."));
}

void doOpenSnitch() {
    aptRefresh();
    say(T("OpenSnitch : pare-feu applicatif (demande l'autorisation avant qu'un programme se connecte)"));
    installOpt(pk({"opensnitch", "python3-opensnitch-ui"}, {"opensnitch"}));
    if (arch()) {  // Arch n'active pas les services à l'installation
        requirePkg("opensnitch");
        run({"systemctl", "enable", "--now", "opensnitchd.service"});
    }
    print(T("Ouvrez « OpenSnitch » dans le menu. Pour le mettre en pause : « Retirer » ou désactivez-le dans sa fenêtre."));
}

// ── réseau : tester SES serveurs et se défendre (rien d'offensif) ────
void doLoadTest() {
    aptRefresh();
    say(T("Test de charge : mesurez la tenue de VOS serveurs et de votre réseau"));
    installOpt(pk({"iperf3", "apache2-utils", "siege", "wrk"}, {"iperf3", "apache", "siege", "wrk"}));
    print(T("Débit entre deux de vos PC : « iperf3 -s » sur l'un, « iperf3 -c <adresse> » sur l'autre."));
    print(T("Site web : « ab -n 1000 -c 20 http://votre-serveur/ », « siege -c 20 -t 30S URL » ou « wrk -d 30s URL »."));
    warn(T("Testez uniquement vos propres serveurs, ou ceux pour lesquels vous avez une autorisation écrite : "
         "surcharger le serveur de quelqu'un d'autre est illégal."));
}

void doNetDefense() {
    aptRefresh();
    say(T("Défense réseau : blocage des essais de mots de passe (fail2ban) et suivi du trafic"));
    installOpt(pk({"fail2ban", "python3-systemd", "iftop", "nload", "bmon", "nethogs", "vnstat"},
                  {"fail2ban", "python-systemd", "iftop", "nload", "bmon", "nethogs", "vnstat"}));
    requirePkg("fail2ban");
    // fail2ban lit le journal systemd (Debian n'a plus de /var/log/auth.log par défaut)
    writeFile("/etc/fail2ban/jail.d/nebula.local",
              "# Nébula OS : protection contre les essais de mots de passe (Nébula Store › Boîte à outils)\n"
              "[DEFAULT]\nbackend = systemd\nbantime = 1h\nfindtime = 10m\nmaxretry = 5\n\n[sshd]\nenabled = true\n");
    run({"systemctl", "enable", "--now", "fail2ban.service"});
    run({"systemctl", "restart", "fail2ban.service"});
    runQuiet({"systemctl", "enable", "--now", "vnstat.service"});
    print(T("Adresses bloquées : « sudo fail2ban-client status sshd ». Trafic en direct : « sudo iftop », « nload », "
          "« bmon », « sudo nethogs » (par programme). Historique : « vnstat »."));
}

void doIds() {
    aptRefresh();
    say(T("Détection d'intrusion (Suricata) : analyse le trafic de ce PC et note les attaques connues"));
    installOpt(pk({"suricata", "suricata-update"}, {"suricata"}));
    requirePkg("suricata", TQ("Elle est dans l'AUR : « paru -S suricata »."));
    // interface surveillée = celle de la route par défaut (eth0 dans la configuration d'origine)
    static const QRegularExpression dev(QStringLiteral("\\bdev ([A-Za-z0-9._-]{1,15})\\b"));
    const QString iface = dev.match(capture({"ip", "-o", "route", "show", "default"})).captured(1);
    const QString conf = "/etc/suricata/suricata.yaml";
    QFile f(conf);
    if (!iface.isEmpty() && f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QString yaml = QString::fromUtf8(f.readAll());
        f.close();
        static const QRegularExpression eth0(QStringLiteral("(-\\s+interface:\\s*)eth0\\b"));
        if (yaml.contains(eth0)) {
            say(TQ("Interface surveillée : %1").arg(iface));
            writeFile(conf, yaml.replace(eth0, "\\1" + iface).toUtf8(), false);
        }
    } else if (iface.isEmpty()) {
        warn(T("Aucune connexion réseau active : l'interface surveillée reste celle de la configuration d'origine."));
    }
    if (has("suricata-update") || g_dry) {
        say(T("Téléchargement des règles libres (Emerging Threats Open)"));
        if (run({"suricata-update"}) != 0) warn(T("Règles non mises à jour (connexion Internet ?) : nouvel essai au prochain lancement."));
    }
    run({"systemctl", "enable", "--now", "suricata.service"});
    run({"systemctl", "restart", "suricata.service"});
    print(T("Alertes : /var/log/suricata/fast.log (« sudo tail -f /var/log/suricata/fast.log »). "
          "Suricata utilise un peu de processeur et de mémoire : « Retirer » l'enlève complètement."));
}

// Mullvad VPN : dépôt officiel, signé par la clé de Mullvad embarquée dans Nébula OS
// (empreinte A119 8702 FC3E 0A09 A9AE 5B75 D5A1 D4F2 66DE 8DDF, vérifiée à l'ajout dans le projet).
void doMullvad() {
    if (arch()) {  // Arch : paquet des dépôts s'il existe (CachyOS…), sinon l'AUR
        aptRefresh();
        say(T("Installation de Mullvad VPN"));
        const QString pkg = available("mullvad-vpn") ? "mullvad-vpn" : "mullvad-vpn-bin";
        installOpt({pkg});
        requirePkg(pkg, TQ("Elle est dans l'AUR : « paru -S mullvad-vpn-bin »."));
        run({"systemctl", "enable", "--now", "mullvad-daemon.service"});
        print(T("Ouvrez « Mullvad VPN » dans le menu et entrez votre numéro de compte Mullvad."));
        return;
    }
    const QString key = "/usr/share/nebula/mullvad-keyring.asc";
    if (!g_dry && !QFileInfo::exists(key)) die(T("Clé du dépôt Mullvad absente : réinstallez le paquet nebula-os-core."));
    say(T("Ajout du dépôt officiel de Mullvad VPN (signé)"));
    writeFile("/etc/apt/sources.list.d/mullvad.sources",
              "Types: deb\nURIs: https://repository.mullvad.net/deb/stable\nSuites: stable\nComponents: main\n"
              "Architectures: amd64\nSigned-By: /usr/share/nebula/mullvad-keyring.asc\n");
    g_refreshed = false;
    aptRefresh();
    say(T("Installation de Mullvad VPN"));
    recordNew({"mullvad-vpn"});
    if (apt({"install", "mullvad-vpn"}) != 0) die(T("L'installation de Mullvad VPN a échoué"));
    print(T("Ouvrez « Mullvad VPN » dans le menu et entrez votre numéro de compte Mullvad."));
}

void setLineValue(const QString& path, const QString& key, const QString& line);

// LACT : réglages de la carte graphique appliqués dès le démarrage (service lactd).
// Paquet officiel du projet, publié dans le dépôt Nébula (packaging/third-party.sh, SHA-256 épinglé).
void doLact() {
    aptRefresh();
    say(T("LACT : réglages de la carte graphique (fréquences, ventilateurs, limite de puissance)"));
    if (!g_dry && !arch() && !available("lact"))
        die(T("LACT vient du dépôt Nébula : activez « Mises à jour de Nébula OS » dans Automatismes, puis réessayez."));
    installOpt({"lact"});
    requirePkg("lact");
    run({"systemctl", "enable", "--now", "lactd.service"});
    print(T("Ouvrez « LACT » dans le menu : vos réglages seront réappliqués à chaque démarrage."));
}

// Mode console : session « Nébula Console » (gamescope + Steam en mode Big Picture) à l'écran de connexion.
const QString kConsoleSession = "/usr/share/wayland-sessions/nebula-console.desktop";
const QString kSessionConf = "/etc/sddm.conf.d/zz-nebula-session.conf";
void doConsole() {
    enableBackports();
    aptRefresh();
    say(T("Mode console : Steam en plein écran, comme une console de salon"));
    // gamescope n'existe que dans trixie-backports
    if (arch()) installOpt({"gamescope"});
    else if (!installed("gamescope") && aptInstallFrom("trixie-backports", {"gamescope"}) != 0) installOpt({"gamescope"});
    if (!g_dry && !has("gamescope")) die(T("gamescope n'a pas pu être installé."));
    writeFile(kConsoleSession,
              "[Desktop Entry]\nType=Application\nName=Nébula Console\n"
              "Comment=Steam en plein écran (manette), comme une console de salon\n"
              "Exec=/usr/lib/nebula/nebula-system console-session\nDesktopNames=gamescope\n");
    print(T("À l'écran de connexion, choisissez « Nébula Console » (en bas à gauche)."));
    print(T("Retour au bureau : quittez Steam (Menu › Éteindre › Quitter Steam), puis choisissez « Plasma »."));
}

// Session proposée à l'écran de connexion : desktop | console
int doDefaultSession(const QString& v) {
    const bool console = v == "console";
    if (console && !g_dry && !QFileInfo::exists(kConsoleSession))
        die(T("Installez d'abord le mode console (Boîte à outils › Mode console)."));
    const QString session = console ? kConsoleSession : "/usr/share/wayland-sessions/plasma.desktop";
    say(console ? T("Au démarrage : Nébula Console") : T("Au démarrage : bureau Plasma"));
    // connexion automatique éventuelle (réglée par l'installateur) : même session
    if (console)
        writeFile(kSessionConf, "# Nébula OS : session au démarrage (Nébula Store › Mode console)\n"
                                "[Autologin]\nSession=nebula-console.desktop\n", false);
    else if (!g_dry)
        QFile::remove(kSessionConf);
    // écran de connexion : session présélectionnée
    const QString state = "/var/lib/sddm/state.conf";
    if (QFileInfo::exists(state)) {
        setLineValue(state, "Session=", "Session=" + session);
    } else {
        writeFile(state, "[Last]\nSession=" + session.toUtf8() + '\n', false);
        if (!g_dry) runQuiet({"chown", "sddm:sddm", state});
    }
    return 0;
}

// Horaires autorisés (contrôle parental) : pam_time, dans un bloc géré de /etc/security/time.conf.
// Refusé pour un compte administrateur (on ne peut pas s'enfermer dehors).
const QString kTimeConf = "/etc/security/time.conf";
const QByteArray kTimeBegin = "# >>> Nébula OS : contrôle parental (géré par Nébula Store)";
const QByteArray kTimeEnd = "# <<< Nébula OS";

QStringList parentalRules() {
    QStringList rules;
    QFile f(kTimeConf);
    if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly)) return rules;
    bool in = false;
    for (const QByteArray& l : f.readAll().split('\n')) {
        if (l == kTimeBegin) in = true;
        else if (l == kTimeEnd) in = false;
        else if (in && !l.trimmed().isEmpty()) rules << QString::fromUtf8(l.trimmed());
    }
    return rules;
}

// Arch : pas de pam-auth-update ; une ligne pam_time gérée (précédée d'un repère) dans system-login
const QString kPamLogin = "/etc/pam.d/system-login";
const QString kPamMark = "# Nébula OS : contrôle parental (géré par Nébula Store)";
void archPamTime(bool on) {
    QFile f(kPamLogin);
    if (f.size() > 64 * 1024 || !f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (!g_dry) die(TQ("Fichier PAM introuvable : %1").arg(kPamLogin));
        print(TQ("  [simulation] pam_time %1 dans %2").arg(on ? QStringLiteral("on") : QStringLiteral("off"), kPamLogin));
        return;
    }
    QStringList lines = QString::fromUtf8(f.readAll()).split('\n');
    f.close();
    const qsizetype mark = lines.indexOf(kPamMark);
    if (on == (mark >= 0)) return;
    if (on) {
        qsizetype at = 0;
        for (; at < lines.size(); ++at)
            if (lines[at].trimmed().startsWith(QLatin1String("account"))) break;
        lines.insert(at, QStringLiteral("account    required   pam_time.so"));
        lines.insert(at, kPamMark);
    } else {
        lines.removeAt(mark);
        if (mark < lines.size() && lines[mark].contains(QLatin1String("pam_time.so"))) lines.removeAt(mark);
    }
    writeFile(kPamLogin, lines.join('\n').toUtf8(), false);
}

int doParentalHours(const QString& user, const QString& hours) {
    static const QRegularExpression userRe("^[a-z_][a-z0-9_-]{0,31}$");
    static const QRegularExpression hoursRe("^([01][0-9]|2[0-4])-([01][0-9]|2[0-4])$");
    if (!userRe.match(user).hasMatch()) die(T("Nom de compte invalide."));
    const QStringList pw = capture({"getent", "passwd", user}).trimmed().split(':');
    const uint uid = pw.value(2).toUInt();
    if (pw.size() < 7 || uid < 1000 || uid >= 60000) die(T("Ce compte n'est pas un compte utilisateur ordinaire."));
    const QStringList groups = capture({"id", "-nG", user}).split(' ', Qt::SkipEmptyParts);
    for (const char* g : {"sudo", "adm", "wheel", "root"})
        if (groups.contains(QLatin1StringView(g))) die(T("Ce compte est administrateur : les horaires ne s'appliquent qu'aux comptes enfants."));
    QString rule;
    if (hours != "off") {
        const auto m = hoursRe.match(hours);
        const int from = m.captured(1).toInt(), to = m.captured(2).toInt();
        if (!m.hasMatch() || from >= to) die(T("Horaires invalides (exemple : 08-21)."));
        rule = QStringLiteral("*;*;%1;Al%2-%3").arg(user).arg(from * 100, 4, 10, QChar('0')).arg(to == 24 ? 2359 : to * 100, 4, 10, QChar('0'));
    }
    QStringList rules = parentalRules();
    rules.erase(std::remove_if(rules.begin(), rules.end(), [&user](const QString& r) { return r.section(';', 2, 2) == user; }), rules.end());
    if (!rule.isEmpty()) rules << rule;
    // réécrit time.conf : tout ce qui est hors du bloc Nébula est conservé tel quel
    QByteArray out;
    QFile f(kTimeConf);
    if (f.size() < 256 * 1024 && f.open(QIODevice::ReadOnly)) {
        bool in = false;
        for (const QByteArray& l : f.readAll().split('\n')) {
            if (l == kTimeBegin) in = true;
            else if (l == kTimeEnd) in = false;
            else if (!in) out += l + '\n';
        }
        f.close();
    }
    while (out.endsWith("\n\n")) out.chop(1);
    if (!rules.isEmpty()) out += kTimeBegin + '\n' + rules.join('\n').toUtf8() + '\n' + kTimeEnd + '\n';
    writeFile(kTimeConf, out, false);
    if (arch()) archPamTime(!rules.isEmpty());
    else run({"pam-auth-update", "--package", rules.isEmpty() ? "--disable" : "--enable", "nebula-time"});
    say(rule.isEmpty() ? TQ("%1 : plus de limite d'horaires").arg(user)
                       : TQ("%1 : connexion autorisée de %2 h à %3 h (vérifiée à chaque connexion)")
                             .arg(user, hours.section('-', 0, 0), hours.section('-', 1, 1)));
    return 0;
}

// Session invité : compte « invite » sans mot de passe, dossier en mémoire (tmpfs) remis à zéro
// à chaque déconnexion. Créé et supprimé uniquement par cet interrupteur.
const QString kGuestMount = "/etc/systemd/system/home-invite.mount";

void guestSession(bool on) {
    const QStringList pw = capture({"getent", "passwd", "invite"}).trimmed().split(':');
    const bool exists = pw.size() >= 7;
    if (exists && !pw.at(4).contains("Nébula")) die(T("Un compte « invite » existe déjà sur ce PC : il n'a pas été créé par Nébula OS."));
    if (!on) {
        say(T("Session invité désactivée"));
        run({"systemctl", "disable", "--now", "home-invite.mount"});
        if (exists) {
            run({"userdel", "invite"});
            if (!g_dry) {
                QFile::remove(QStringLiteral("/etc/systemd/system/user@%1.service.d/nebula-guest.conf").arg(pw.at(2)));
                QDir().rmdir(QStringLiteral("/etc/systemd/system/user@%1.service.d").arg(pw.at(2)));
            }
        }
        if (!g_dry) {
            QFile::remove(kGuestMount);
            QFile::remove("/etc/systemd/logind.conf.d/90-nebula-guest.conf");
            QDir().rmdir("/home/invite");
        }
        run({"systemctl", "daemon-reload"});
        return;
    }
    say(T("Session invité : un compte « Invité » sans mot de passe, effacé à chaque déconnexion"));
    if (!exists) run({"useradd", "--create-home", "--comment", "Invité (Nébula)", "--shell", "/bin/bash", "invite"});
    run({"passwd", "--delete", "invite"});
    const QStringList now = capture({"getent", "passwd", "invite"}).trimmed().split(':');
    const QString uid = now.value(2, g_dry ? "1999" : QString()), gid = now.value(3, g_dry ? "1999" : QString());
    if (uid.toUInt() < 1000) die(T("Création du compte invité impossible."));
    writeFile(kGuestMount, QStringLiteral("[Unit]\nDescription=Nébula OS — dossier de la session invité (effacé à chaque déconnexion)\n\n"
                                          "[Mount]\nWhat=tmpfs\nWhere=/home/invite\nType=tmpfs\n"
                                          "Options=mode=0700,uid=%1,gid=%2,size=25%%,nosuid,nodev\n\n"
                                          "[Install]\nWantedBy=multi-user.target\n").arg(uid, gid).toUtf8(), false);
    writeFile("/etc/systemd/logind.conf.d/90-nebula-guest.conf",
              "# Nébula OS : les programmes de l'invité s'arrêtent à sa déconnexion\n[Login]\nKillUserProcesses=yes\nKillOnlyUsers=invite\n",
              false);
    // à l'ouverture : copie du dossier modèle ; à la fermeture : dossier en mémoire recréé à vide
    writeFile(QStringLiteral("/etc/systemd/system/user@%1.service.d/nebula-guest.conf").arg(uid),
              "[Service]\nExecStartPre=+/usr/bin/cp -rT /etc/skel /home/invite\n"
              "ExecStartPre=+/usr/bin/chown -R invite:invite /home/invite\n"
              "ExecStopPost=+/usr/bin/systemctl --no-block restart home-invite.mount\n", false);
    run({"systemctl", "daemon-reload"});
    run({"systemctl", "enable", "--now", "home-invite.mount"});
    print(T("« Invité » apparaît sur l'écran de connexion (sans mot de passe). Tout est effacé à la déconnexion."));
}

void doCoreCtrl() {
    aptRefresh();
    say(T("Installation de CoreCtrl (profils carte graphique et processeur par jeu)"));
    installOpt({"corectrl"});
}

void doAndroidMirror() {
    aptRefresh();
    say(T("Installation de scrcpy et adb (écran du téléphone Android sur le PC)"));
    installOpt(pk({"scrcpy", "adb"}, {"scrcpy", "android-tools"}));
    print(T("Sur le téléphone : Paramètres → À propos → touchez 7 fois « Numéro de build »,"));
    print(T("puis Options pour les développeurs → activez « Débogage USB »."));
    print(T("Branchez le câble, acceptez la demande sur le téléphone, puis tapez « scrcpy » dans un terminal."));
}

void doPhotorec() {
    aptRefresh();
    say(T("Installation de PhotoRec et TestDisk (récupération de fichiers effacés)"));
    installOpt({"testdisk"});
    print(T("Lancez « sudo photorec » dans un terminal. Enregistrez toujours les fichiers retrouvés"));
    print(T("sur un AUTRE disque que celui que vous récupérez."));
}

void doIphone() {
    aptRefresh();
    say(T("Installation de la prise en charge des iPhone et iPad"));
    installOpt(pk({"libimobiledevice-utils", "ifuse", "usbmuxd"}, {"libimobiledevice", "ifuse", "usbmuxd"}));
    print(T("Branchez l'appareil, déverrouillez-le et touchez « Se fier à cet ordinateur » :"));
    print(T("ses photos apparaissent dans l'explorateur de fichiers."));
}

// « Nébula Docteur » : diagnostic en lecture seule ; chaque réparation est proposée, jamais forcée.
void doDoctor() {
    int issues = 0;
    auto problem = [&](const QString& what, const QString& fix) {
        warn(what);
        print(QStringLiteral("    → %1").arg(fix));
        ++issues;
    };
    say(T("Espace disque"));
    for (const QString& path : {QStringLiteral("/"), QStringLiteral("/home")}) {
        const QStorageInfo si(path);
        if (!si.isValid() || si.bytesTotal() <= 0 || (path == "/home" && si.rootPath() == "/")) continue;
        const double freeGb = si.bytesAvailable() / 1e9, pct = 100.0 * si.bytesAvailable() / si.bytesTotal();
        print(TQ("  %1 : %2 Go libres (%3 %)").arg(path).arg(freeGb, 0, 'f', 1).arg(pct, 0, 'f', 0));
        if (pct < 10 || freeGb < 5)
            problem(TQ("Peu d'espace libre sur %1").arg(path), T("Boîte à outils → « Nettoyer le système »"));
    }
    say(T("Paquets du système"));
    const int beforePkgs = issues;
    int code = 0;
    if (arch()) {
        if (QFileInfo::exists("/var/lib/pacman/db.lck") && capture({"pgrep", "-x", "pacman"}).trimmed().isEmpty())
            problem(T("La base des paquets est restée verrouillée (mise à jour interrompue)"),
                    T("Si aucune mise à jour n'est en cours : sudo rm /var/lib/pacman/db.lck"));
        capture({"pacman", "-Dk"}, &code);
        if (code != 0) problem(T("Des dépendances sont cassées"), T("Dans un terminal : sudo pacman -Dk, puis sudo pacman -Syu"));
    } else {
        if (!capture({"dpkg", "--audit"}).trimmed().isEmpty())
            problem(T("Des paquets sont à moitié installés"), T("Dans un terminal : sudo dpkg --configure -a"));
        capture({"apt-get", "check"}, &code);
        if (code != 0) problem(T("Des dépendances sont cassées"), T("Dans un terminal : sudo apt --fix-broken install"));
    }
    if (issues == beforePkgs) print(T("  ✓ Paquets en bon état"));
    say(T("Applications Flatpak"));
    if (!has("flatpak")) {
        print(T("  Flatpak n'est pas installé."));
    } else if (!capture({"flatpak", "remotes", "--system", "--columns=name"}).split('\n').contains("flathub")) {
        problem(T("La source Flathub est absente"), T("Boîte à outils → « Réparer Flatpak »"));
    } else {
        print(T("  ✓ Flathub configuré"));
    }
    say("Services");
    const QStringList failed = capture({"systemctl", "--failed", "--no-legend", "--plain"}).split('\n', Qt::SkipEmptyParts);
    for (const QString& l : failed) problem(TQ("Service en échec : %1").arg(l.section(' ', 0, 0)),
                                            T("Boîte à outils → « Signaler un problème » pour obtenir de l'aide"));
    if (failed.isEmpty()) print(T("  ✓ Aucun service en échec"));
    say(issues ? TQ("%1 point(s) à vérifier — rien n'a été modifié : les réparations sont proposées, jamais forcées").arg(issues)
               : TQ("Aucun problème trouvé ✓"));
}

// Santé de la batterie (capacité actuelle / d'origine) et des disques (SMART)
void doHealth() {
    say(T("Batterie"));
    bool battery = false;
    const QString ps = "/sys/class/power_supply";
    for (const QString& b : QDir(ps).entryList({"BAT*"}, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System)) {
        auto num = [&](const QString& f) {
            QFile file(ps + '/' + b + '/' + f);
            return file.open(QIODevice::ReadOnly) ? file.readAll().trimmed().toDouble() : 0.0;
        };
        double full = num("energy_full"), design = num("energy_full_design");
        if (design <= 0) full = num("charge_full"), design = num("charge_full_design");
        const int cycles = int(num("cycle_count"));
        battery = true;
        if (design > 0)
            print(TQ("  %1 : santé %2 % (capacité actuelle par rapport à l'origine)%3")
                      .arg(b).arg(qRound(100 * full / design))
                      .arg(cycles > 0 ? TQ(", %1 cycles de charge").arg(cycles) : QString()));
        else
            print(TQ("  %1 : la batterie n'indique pas sa capacité d'origine").arg(b));
    }
    if (!battery) print(T("  Pas de batterie (PC fixe)."));
    say(T("Disques"));
    if (!has("smartctl")) {
        print(T("  smartmontools n'est pas installé : impossible de lire l'état SMART des disques."));
        return;
    }
    static const QRegularExpression dev("^[a-z0-9]+$");
    for (const QString& l : capture({"lsblk", "-dno", "NAME,TYPE"}).split('\n', Qt::SkipEmptyParts)) {
        const QStringList f = l.simplified().split(' ');
        if (f.size() != 2 || f[1] != "disk" || !dev.match(f[0]).hasMatch() || f[0].startsWith("zram")) continue;
        const QString out = capture({"smartctl", "-H", "/dev/" + f[0]});
        if (out.contains("PASSED") || out.contains(": OK")) print(TQ("  ✓ /dev/%1 : en bonne santé").arg(f[0]));
        else if (out.contains("FAILED")) warn(TQ("/dev/%1 : le disque signale une panne prochaine — sauvegardez vos fichiers").arg(f[0]));
        else print(TQ("  /dev/%1 : état SMART non disponible").arg(f[0]));
    }
}

// ── Paquets .deb (Debian) ou .pkg.tar.zst (Arch) ouverts depuis l'explorateur (double-clic →
// Nébula Store → confirmation). Le fichier est d'abord recopié dans un dossier réservé à root : il ne
// peut plus être échangé entre la vérification et l'installation. Les paquets installés ainsi restent
// retirables. Le nom « debs » est gardé pour les deux familles (même liste, même interface).
const QString kDebList = "/var/lib/nebula/debs.list";
// noms Debian (a-z0-9+.-) et Arch (en plus @ et _), sans tiret initial
const QRegularExpression kPkgName("^[a-z0-9@_+][a-z0-9@_+.-]{1,99}$");
// Fichier de paquet attendu selon la distribution
bool packageFileName(const QString& path) {
    if (!arch()) return path.endsWith(QLatin1String(".deb"));
    return path.endsWith(QLatin1String(".pkg.tar.zst")) || path.endsWith(QLatin1String(".pkg.tar.xz"));
}

QStringList installedDebs() {
    QStringList out;
    QFile f(kDebList);
    if (f.size() < 64 * 1024 && f.open(QIODevice::ReadOnly | QIODevice::Text))
        for (const QByteArray& l : f.readAll().split('\n'))
            if (const QString p = QString::fromUtf8(l).trimmed(); kPkgName.match(p).hasMatch()) out << p;
    return out;
}

void saveDebs(const QStringList& pkgs) {
    if (g_dry) {
        print(TQ("  [simulation] liste des paquets .deb : %1").arg(pkgs.join(' ')));
        return;
    }
    QDir().mkpath(QFileInfo(kDebList).absolutePath());
    QFile f(kDebList);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        f.write(pkgs.isEmpty() ? QByteArray() : pkgs.join('\n').toUtf8() + '\n');
}

int doInstallDeb(const QString& path) {
    say(arch() ? TQ("Installation d'un paquet Arch (source inconnue : vérifié, puis installé)")
               : TQ("Installation d'un paquet .deb (source inconnue : vérifiée, puis installée)"));
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) die(T("Fichier introuvable ou lien symbolique refusé."));
    struct stat st {};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size < 64 || st.st_size > (2LL << 30)) {
        ::close(fd);
        die(arch() ? T("Ce n'est pas un paquet Arch valide (fichier ordinaire de 2 Go au plus).")
                   : T("Ce n'est pas un paquet .deb valide (fichier ordinaire de 2 Go au plus)."));
    }
    const QString dir = g_dry ? QDir::tempPath() + "/nebula-deb-" + QString::number(::getpid()) : "/var/cache/nebula/deb";
    QDir().mkpath(dir);
    ::chmod(QFile::encodeName(dir).constData(), 0700);
    const QString copy = dir + (!arch() ? "/paquet.deb" : path.endsWith(".xz") ? "/paquet.pkg.tar.xz" : "/paquet.pkg.tar.zst");
    QFile::remove(copy);
    QFile in, out(copy);
    if (!in.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle) || !out.open(QIODevice::WriteOnly)) die(T("Copie impossible."));
    while (!in.atEnd()) {
        const QByteArray chunk = in.read(1 << 20);
        if (chunk.isEmpty() || out.write(chunk) != chunk.size()) die(T("Copie interrompue."));
    }
    out.close();
    in.close();
    QFile head(copy);
    const QByteArray magic = head.open(QIODevice::ReadOnly) ? head.read(21) : QByteArray();
    head.close();
    // Arch : archive zstd (28 B5 2F FD) ou xz (FD 37 7A 58 5A 00)
    const bool goodMagic = arch() ? (magic.startsWith("\x28\xb5\x2f\xfd") || magic.startsWith("\xfd" "7zXZ"))
                                  : magic.startsWith("!<arch>\ndebian-binary");
    if (!goodMagic) {
        QFile::remove(copy);
        die(arch() ? T("Ce fichier n'est pas un paquet Arch.") : T("Ce fichier n'est pas un paquet Debian."));
    }
    int code = 0;
    QString pkg, cpu;
    if (arch()) {  // « pacman -Qip » lit les métadonnées sans rien installer (LANG=C.UTF-8 : champs en anglais)
        for (const QString& l : capture({"pacman", "-Qip", "--", copy}, &code).split('\n')) {
            if (l.startsWith(QLatin1String("Name "))) pkg = l.section(':', 1).trimmed();
            if (l.startsWith(QLatin1String("Architecture "))) cpu = l.section(':', 1).trimmed();
        }
    } else {
        pkg = capture({"dpkg-deb", "-f", copy, "Package"}, &code).trimmed();
        cpu = capture({"dpkg-deb", "-f", copy, "Architecture"}).trimmed();
    }
    if (code != 0 || !kPkgName.match(pkg).hasMatch()) {
        QFile::remove(copy);
        die(T("Paquet illisible."));
    }
    if (arch() ? (cpu != "x86_64" && cpu != "any") : (cpu != "amd64" && cpu != "all")) {
        QFile::remove(copy);
        die(TQ("Ce paquet est prévu pour un autre type de processeur (%1).").arg(cpu.left(20)));
    }
    if (pkg.startsWith("nebula-os")) {
        QFile::remove(copy);
        die(T("Les paquets de Nébula OS arrivent par les mises à jour, pas par un fichier."));
    }
    if (arch() && pkg == "nebula-store") {
        QFile::remove(copy);
        die(T("Nébula Store se met à jour dans un terminal : sudo pacman -U <fichier>"));
    }
    print(QStringLiteral("  Paquet : %1 (%2)").arg(pkg, cpu));
    aptRefresh();
    const int rc = arch() ? pacman({"-U", "--", copy}) : apt({"install", copy});
    QFile::remove(copy);
    if (g_dry) QDir(dir).removeRecursively();
    if (rc != 0) die(T("L'installation a échoué (dépendances manquantes ?)."));
    QStringList debs = installedDebs();
    if (!debs.contains(pkg)) debs << pkg;
    saveDebs(debs);
    print(TQ("  ✓ %1 installé — retirable depuis Nébula Store (Installées)").arg(pkg));
    return 0;
}

int doRemoveDeb(const QString& pkg) {
    QStringList debs = installedDebs();
    if (!debs.contains(pkg)) die(T("Ce paquet n'a pas été installé par Nébula Store."));
    say(TQ("Retrait de %1").arg(pkg));
    if ((arch() ? pacman({"-Rns", "--", pkg}) : apt({"remove", pkg})) != 0) die(T("Le retrait a échoué."));
    debs.removeAll(pkg);
    saveDebs(debs);
    return 0;
}

// Limite de charge de la batterie : 60 à 100 %, réappliquée à chaque démarrage
// (nebula-battery-limit.service lance « nebula-helper battery-limit apply »).
const QString kBatteryConf = "/etc/nebula/battery-limit";
QStringList batteryThresholds() {
    QStringList out;
    const QString ps = "/sys/class/power_supply";
    for (const QString& b : QDir(ps).entryList({"BAT*"}, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System))
        if (QFileInfo::exists(ps + '/' + b + "/charge_control_end_threshold")) out << ps + '/' + b + "/charge_control_end_threshold";
    return out;
}
void writeThresholds(int pct) {
    for (const QString& f : batteryThresholds()) {
        if (g_dry) {
            print(QStringLiteral("  [simulation] %1 ← %2").arg(f).arg(pct));
            continue;
        }
        QFile file(f);
        if (!file.open(QIODevice::WriteOnly) || file.write(QByteArray::number(pct)) < 0)
            warn(TQ("La batterie a refusé la limite de %1 %").arg(pct));
    }
}
int doBatteryLimit(const QString& v) {
    if (v == "apply") {  // au démarrage : silencieux si rien à faire
        QFile f(kBatteryConf);
        const int pct = f.open(QIODevice::ReadOnly) ? f.readAll().trimmed().toInt() : 0;
        if (pct >= 60 && pct <= 100) writeThresholds(pct);
        return 0;
    }
    if (batteryThresholds().isEmpty()) die(T("Cette batterie ne permet pas de limiter la charge."));
    if (v == "off") {
        say(T("Limite de charge désactivée : la batterie se charge à 100 %"));
        if (!g_dry) QFile::remove(kBatteryConf);
        writeThresholds(100);
        run({"systemctl", "disable", "nebula-battery-limit.service"});
        return 0;
    }
    const int pct = v.toInt();
    say(TQ("La batterie s'arrêtera de charger à %1 % (elle s'use moins vite)").arg(pct));
    writeFile(kBatteryConf, QByteArray::number(pct) + '\n', false);
    writeThresholds(pct);
    run({"systemctl", "enable", "nebula-battery-limit.service"});
    return 0;
}

// Fréquence du nettoyage automatique (nebula-clean.timer, interrupteur « auto-clean »)
int doCleanFrequency(const QString& v) {
    say(v == "daily" ? T("Nettoyage automatique : chaque jour")
                     : v == "weekly" ? T("Nettoyage automatique : chaque semaine") : T("Nettoyage automatique : chaque mois"));
    writeFile("/etc/systemd/system/nebula-clean.timer.d/nebula.conf",
              "# Nébula Store : fréquence du nettoyage automatique\n[Timer]\nOnCalendar=\nOnCalendar=" + v.toUtf8() + '\n', false);
    run({"systemctl", "daemon-reload"});
    return 0;
}

void doCodecs() {
    enableNonfree();
    aptRefresh();
    say(T("Installation des codecs audio / vidéo"));
    installOpt(pk({"ffmpeg", "gstreamer1.0-plugins-good", "gstreamer1.0-plugins-bad", "gstreamer1.0-plugins-ugly",
                   "gstreamer1.0-libav", "gstreamer1.0-vaapi", "libavcodec-extra", "unrar", "7zip"},
                  {"ffmpeg", "gst-plugins-good", "gst-plugins-bad", "gst-plugins-ugly", "gst-libav", "gst-plugin-va",
                   "unrar", "7zip"}));
}

void reloadUdev() {
    if (run({"udevadm", "control", "--reload-rules"}) == 0) run({"udevadm", "trigger"});
}

void doControllers() {
    enableNonfree();
    aptRefresh();
    say(T("Manettes : Xbox, PlayStation, Switch, Steam Controller"));
    installOpt(pk({"steam-devices", "game-devices-udev", "joystick", "jstest-gtk"},
                  {"game-devices-udev", "linuxconsoletools", "jstest-gtk"}));
    reloadUdev();
    say(T("Les manettes Bluetooth s'associent depuis l'icône Bluetooth de la barre des tâches."));
}

void doGaming() {
    enableNonfree();
    enableI386();
    aptRefresh();
    say(T("GameMode, MangoHud, Vulkan 32 bits et manettes"));
    if (arch())
        installOpt(QStringList{"gamemode", "lib32-gamemode", "mangohud", "lib32-mangohud", "game-devices-udev"} + archVulkan());
    else
        installOpt({"gamemode", "mangohud", "steam-devices", "game-devices-udev", "libvulkan1", "libvulkan1:i386",
                    "mesa-vulkan-drivers", "mesa-vulkan-drivers:i386", "libgl1-mesa-dri:i386", "vulkan-tools"});
    say(T("Réglage du noyau pour les jeux récents (vm.max_map_count)"));
    writeFile("/etc/sysctl.d/80-nebula-gaming.conf", "vm.max_map_count = 2147483642\n");
    runQuiet({"sysctl", "--system"});
}

void doWine() {
    enableNonfree();
    enableI386();
    aptRefresh();
    say(T("Installation de Wine (programmes Windows)"));
    installOpt(pk({"wine", "wine32:i386", "wine64", "winetricks", "fonts-wine"}, {"wine", "winetricks", "wine-mono", "wine-gecko"}));
}

void doMsFonts() {
    enableNonfree();
    aptRefresh();
    say(T("Installation des polices Microsoft (Arial, Times New Roman…)"));
    if (arch()) {  // les polices Microsoft elles-mêmes sont dans l'AUR (ttf-ms-fonts) : équivalents libres sinon
        installOpt({"ttf-ms-fonts", "ttf-carlito", "ttf-caladea", "ttf-liberation"});
        return;
    }
    run({"debconf-set-selections"}, "ttf-mscorefonts-installer msttcorefonts/accepted-mscorefonts-eula select true\n");
    installOpt({"ttf-mscorefonts-installer", "fonts-crosextra-carlito", "fonts-crosextra-caladea"});
}

void doJava() {
    aptRefresh();
    say(T("Installation de Java"));
    installOpt(pk({"default-jre"}, {"jre-openjdk"}));
}

void doDev() {
    aptRefresh();
    say(T("Installation des outils de développement"));
    installOpt(pk({"git", "build-essential", "cmake", "pkg-config", "python3-pip", "python3-venv", "pipx", "nodejs", "npm",
                   "default-jdk", "curl", "wget", "jq"},
                  {"git", "base-devel", "cmake", "pkgconf", "python-pip", "python-pipx", "nodejs", "npm", "jdk-openjdk", "curl",
                   "wget", "jq"}));
}

void doDocker() {
    aptRefresh();
    // Podman : conteneurs SANS démon root ni groupe « docker » (qui donnerait un accès root).
    say(T("Installation de Podman (conteneurs sans privilèges, compatibles Docker)"));
    installOpt(pk({"podman", "podman-docker", "podman-compose", "uidmap", "slirp4netns", "passt"},
                  {"podman", "podman-docker", "podman-compose", "slirp4netns", "passt"}));
    if (arch()) archSubIds();
    say(T("Utilisez « docker » ou « podman » sans sudo : les conteneurs tournent avec vos propres droits."));
}

void doOsint() {
    aptRefresh();
    if (run({"/usr/lib/nebula/install-osint"}) != 0) die(T("L'installation des outils OSINT a échoué"));
}

void doVirtualization() {
    aptRefresh();
    say(T("Installation de la virtualisation (KVM / virt-manager)"));
    installOpt(pk({"qemu-system-x86", "libvirt-daemon-system", "virt-manager", "ovmf", "swtpm"},
                  {"qemu-desktop", "libvirt", "virt-manager", "edk2-ovmf", "swtpm", "dnsmasq"}));
    if (arch()) run({"systemctl", "enable", "--now", "libvirtd.socket"});
    say(T("virt-manager demandera votre mot de passe pour gérer les machines (aucun groupe spécial ajouté)."));
}

void doFirewall() {
    aptRefresh();
    say(T("Installation et activation du pare-feu"));
    installOpt({"ufw"});
    run({"ufw", "default", "deny", "incoming"});
    run({"ufw", "default", "allow", "outgoing"});
    runQuiet({"ufw", "allow", "1714:1764/udp", "comment", "KDEConnect"});
    runQuiet({"ufw", "allow", "1714:1764/tcp", "comment", "KDEConnect"});
    runQuiet({"ufw", "allow", "53317", "comment", "LocalSend"});
    run({"ufw", "--force", "enable"});
    if (arch()) run({"systemctl", "enable", "--now", "ufw.service"});  // Arch : actif aussi après redémarrage
    run({"ufw", "status", "verbose"});
}

void doPrinters() {
    enableNonfree();
    aptRefresh();
    say(T("Installation de la prise en charge des imprimantes"));
    installOpt(pk({"cups", "cups-browsed", "ipp-usb", "printer-driver-all", "printer-driver-escpr", "hplip",
                   "system-config-printer", "print-manager"},
                  {"cups", "cups-browsed", "cups-filters", "ipp-usb", "gutenprint", "foomatic-db-engine", "foomatic-db",
                   "epson-inkjet-printer-escpr", "hplip", "system-config-printer", "print-manager"}));
    run({"systemctl", "enable", "--now", "cups"});
    say(T("La gestion des imprimantes demandera votre mot de passe (aucun groupe spécial ajouté)."));
}

void doScanner() {
    aptRefresh();
    say(T("Installation de la prise en charge des scanners"));
    installOpt(pk({"sane-utils", "sane-airscan", "ipp-usb", "skanlite", "libsane-hpaio"},
                  {"sane", "sane-airscan", "ipp-usb", "skanlite", "hplip"}));
}

void doFingerprint() {
    aptRefresh();
    say(T("Installation du lecteur d'empreintes"));
    installOpt(pk({"fprintd", "libpam-fprintd"}, {"fprintd"}));
    // Arch : l'écran de verrouillage de Plasma utilise le lecteur tout seul (fichier PAM kde-fingerprint)
    if (!arch()) run({"pam-auth-update", "--enable", "fprintd"});
    say(T("Enregistrez votre doigt dans Configuration du système → Utilisateurs."));
}

void doBackup() {
    aptRefresh();
    say(T("Installation de Timeshift (sauvegardes du système)"));
    installOpt({"timeshift"});
}

void doZram() {
    say(T("Activation de la mémoire compressée (zram)"));
    installOpt(pk({"systemd-zram-generator"}, {"zram-generator"}));
    writeFile("/etc/systemd/zram-generator.conf",
              "[zram0]\nzram-size = min(ram / 2, 8192)\ncompression-algorithm = zstd\n");
    run({"systemctl", "daemon-reload"});
    runQuiet({"systemctl", "restart", "systemd-zram-setup@zram0.service"});
    run({"swapon", "--show"});
}

void doKernelBackports() {
    if (arch()) {
        aptRefresh();  // pacman -Syu : les noyaux installés passent déjà à leur dernière version
        const QString k = available("linux-cachyos") ? "linux-cachyos" : "linux";
        say(TQ("Installation du noyau Linux le plus récent (%1)").arg(k));
        installOpt({k, k + "-headers"});
        updateGrub();
        say(T("Redémarrez pour utiliser le nouveau noyau (l'ancien reste disponible dans le menu de démarrage)."));
        return;
    }
    enableBackports();
    aptRefresh();
    say(T("Installation du noyau Linux le plus récent"));
    if (aptInstallFrom("trixie-backports", {"linux-image-amd64", "linux-headers-amd64", "firmware-linux-nonfree"}) != 0)
        die(T("Échec de l'installation du noyau"));
    say(T("Redémarrez pour utiliser le nouveau noyau (l'ancien reste disponible dans le menu de démarrage)."));
}

void doDistrobox() {
    aptRefresh();
    say(T("Installation de Distrobox (logiciels d'autres distributions, dans des conteneurs)"));
    installOpt({"distrobox", "podman"});
    if (arch()) archSubIds();
    say(T("Exemple : « distrobox create -n arch -i archlinux » puis « distrobox enter arch »."));
    say(T("Interface graphique : BoxBuddy, dans Nébula Store."));
}

QString osCodename() {
    QFile f("/etc/os-release");
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        for (const QByteArray& l : f.readAll().split('\n'))
            if (l.startsWith("VERSION_CODENAME=")) {
                const QString v = QString::fromUtf8(l.mid(17)).remove('"').trimmed();
                static const QRegularExpression ok("^[a-z]+$");
                if (ok.match(v).hasMatch()) return v;
            }
    return "trixie";
}

void doWaydroid() {
    if (arch()) {
        aptRefresh();
        say(T("Installation de Waydroid"));
        installOpt({"waydroid"});
        requirePkg("waydroid", TQ("Il est dans l'AUR : « paru -S waydroid »."));
        run({"systemctl", "enable", "--now", "waydroid-container.service"});
        say(T("Ouvrez « Waydroid » dans le menu : au premier lancement, il télécharge Android (environ 1 Go)."));
        say(T("Waydroid demande un noyau avec « binder » : c'est le cas des noyaux CachyOS et linux-zen."));
        return;
    }
    // Waydroid n'est pas dans Debian : dépôt officiel du projet (repo.waydro.id), clé vérifiée par apt.
    say(T("Ajout du dépôt officiel de Waydroid"));
    installOpt({"curl", "ca-certificates"});
    const QString key = "/usr/share/keyrings/waydroid.gpg";
    if (!g_recFiles.contains(key)) g_recFiles << key;
    if (run({"curl", "-fsSL", "--proto", "=https", "--tlsv1.2", "https://repo.waydro.id/waydroid.gpg", "-o", key}) != 0)
        die(T("Impossible de télécharger la clé du dépôt Waydroid (connexion Internet ?)"));
    writeFile("/etc/apt/sources.list.d/waydroid.sources",
              QStringLiteral("Types: deb\nURIs: https://repo.waydro.id/\nSuites: %1\nComponents: main\n"
                             "Signed-By: /usr/share/keyrings/waydroid.gpg\n").arg(osCodename()).toUtf8());
    g_refreshed = false;
    aptRefresh();
    say(T("Installation de Waydroid"));
    recordNew({"waydroid"});
    if (apt({"install", "waydroid"}) != 0) die(T("L'installation de Waydroid a échoué"));
    run({"systemctl", "enable", "--now", "waydroid-container.service"});
    say(T("Ouvrez « Waydroid » dans le menu : au premier lancement, il télécharge Android (environ 1 Go)."));
    say(T("Waydroid fonctionne avec la session Wayland (celle par défaut de Nébula OS)."));
}

void script(const QStringList& argv) {
    if (run(argv) != 0) std::exit(1);
}

// ── table des actions ────────────────────────────────────────────────
struct Action {
    std::function<void()> fn;
    bool removable;
};
const QMap<QString, Action>& actions() {
    static const QMap<QString, Action> m = {
        {"update-all", {doUpdateAll, false}},
        {"clean", {doClean, false}},
        {"drivers-auto", {doDriversAuto, true}},
        {"nvidia", {doNvidia, true}},
        {"nvidia-open", {doNvidiaOpen, true}},
        {"nvidia-cuda", {doNvidiaCuda, true}},
        {"amd-compute", {doAmdCompute, true}},
        {"intel-compute", {doIntelCompute, true}},
        {"vulkan", {doVulkan, true}},
        {"firmware-all", {doFirmwareAll, true}},
        {"amd", {doAmd, true}},
        {"intel", {doIntel, true}},
        {"broadcom-wifi", {doBroadcom, true}},
        {"codecs", {doCodecs, true}},
        {"controllers", {doControllers, true}},
        {"gaming", {doGaming, true}},
        {"wine", {doWine, true}},
        {"ms-fonts", {doMsFonts, true}},
        {"java", {doJava, true}},
        {"dev", {doDev, true}},
        {"docker", {doDocker, true}},
        {"osint", {doOsint, false}},
        {"virtualization", {doVirtualization, true}},
        {"firewall", {doFirewall, false}},
        {"printers", {doPrinters, true}},
        {"scanner", {doScanner, true}},
        {"fingerprint", {doFingerprint, true}},
        {"backup", {doBackup, true}},
        {"zram", {doZram, true}},
        {"kernel-backports", {doKernelBackports, false}},
        {"distrobox", {doDistrobox, true}},
        {"waydroid", {doWaydroid, true}},
        {"input-remapper", {doInputRemapper, true}},
        {"corectrl", {doCoreCtrl, true}},
        {"android-mirror", {doAndroidMirror, true}},
        {"photorec", {doPhotorec, true}},
        {"iphone", {doIphone, true}},
        {"kdeconnect", {doKdeConnect, true}},
        {"lact", {doLact, true}},
        {"console", {doConsole, true}},
        {"vault", {doVault, true}},
        {"opensnitch", {doOpenSnitch, true}},
        {"mullvad", {doMullvad, true}},
        {"loadtest", {doLoadTest, true}},
        {"netdefense", {doNetDefense, true}},
        {"ids", {doIds, true}},
        {"doctor", {doDoctor, false}},
        {"health", {doHealth, false}},
        {"report", {[] { script({"/usr/lib/nebula/report"}); }, false}},
        // Arch : recherche des mises à jour sans toucher à la base de pacman (bouton « Vérifier » du store)
        {"check-updates", {[] { script({"/usr/lib/nebula/nebula-system", "updates-check"}); }, false}},
        // Instantanés Btrfs (voir /usr/lib/nebula/snapshots)
        {"snapshot-create", {[] { script({"/usr/lib/nebula/snapshots", "create", T("Point de restauration manuel")}); }, false}},
        {"snapshot-undo", {[] { script({"/usr/lib/nebula/snapshots", "undo"}); }, false}},
        {"snapshot-list", {[] { script({"/usr/lib/nebula/snapshots", "status"}); }, false}},
    };
    return m;
}

// ── automatismes (interrupteurs du store) ────────────────────────────
// nebula-helper auto <nom> on|off — l'état se lit sans root (voir store/src/automations.cpp).
void setLineValue(const QString& path, const QString& key, const QString& line) {
    QStringList lines;
    QFile f(path);
    if (f.open(QIODevice::ReadOnly | QIODevice::Text)) lines = QString::fromUtf8(f.readAll()).split('\n');
    f.close();
    bool found = false;
    for (QString& l : lines)
        if (l.trimmed().startsWith(key)) {
            l = line;
            found = true;
        }
    if (!found) {
        if (!lines.isEmpty() && lines.last().isEmpty()) lines.removeLast();
        lines << line << QString();
    }
    writeFile(path, lines.join('\n').toUtf8(), false);
}

// Arch : snap-pac prend les instantanés avant / après chaque transaction pacman ; on ne touche qu'à
// un /etc/snap-pac.ini créé par Nébula (jamais à celui de l'utilisateur).
const QString kSnapPacIni = "/etc/snap-pac.ini";
const QByteArray kSnapPacMark = "# Nébula OS : instantanés pacman (Nébula Store › Automatismes)";

int doAuto(const QString& name, bool on) {
    if (name == "security-updates" && arch()) {
        // Arch déconseille les mises à jour sans surveillance : les paquets sont seulement TÉLÉCHARGÉS
        // chaque jour (checkupdates -d, sans toucher à la base pacman), l'installation reste votre choix.
        say(on ? T("Mises à jour téléchargées chaque jour en arrière-plan (installées quand vous le décidez)")
               : T("Mises à jour : plus de téléchargement automatique"));
        if (on) installOpt({"pacman-contrib"});
        run({"systemctl", on ? "enable" : "disable", "--now", "nebula-updates-download.timer"});
    } else if (name == "security-updates") {
        say(on ? T("Correctifs de sécurité installés automatiquement") : T("Correctifs de sécurité : installation manuelle"));
        setLineValue("/etc/apt/apt.conf.d/20auto-upgrades", "APT::Periodic::Unattended-Upgrade",
                     QStringLiteral("APT::Periodic::Unattended-Upgrade \"%1\";").arg(on ? 1 : 0));
    } else if (name == "flatpak-updates") {
        say(on ? T("Applications mises à jour chaque jour") : T("Applications : mises à jour à la main"));
        run({"systemctl", "--global", on ? "enable" : "disable", "nebula-flatpak-update.timer"});
    } else if (name == "nebula-repo" && arch()) {
        die(T("Pas de dépôt Nébula pour Arch : Nébula Store se met à jour avec son paquet (PKGBUILD)."));
    } else if (name == "nebula-repo") {
        const QString src = "/etc/apt/sources.list.d/nebula.sources", flag = "/var/lib/nebula/repo-disabled";
        if (on) {
            if (!QFileInfo::exists("/usr/share/keyrings/nebula-archive-keyring.gpg"))
                die(T("La clé du dépôt Nébula est absente : réinstallez le paquet nebula-os-core."));
            say(T("Dépôt des mises à jour de Nébula OS activé"));
            QFile tpl("/usr/share/nebula/nebula.sources");
            if (!tpl.open(QIODevice::ReadOnly)) die(T("Modèle du dépôt introuvable (/usr/share/nebula/nebula.sources)"));
            writeFile(src, tpl.readAll(), false);
            if (!g_dry) QFile::remove(flag);
        } else {
            say(T("Dépôt des mises à jour de Nébula OS désactivé (vous ne recevrez plus les nouvelles versions)"));
            if (!g_dry) QFile::remove(src);
            writeFile(flag, "désactivé depuis Nébula Store\n", false);
        }
    } else if (name == "snapshots") {
        if (!QFileInfo::exists("/etc/snapper/configs/root"))
            die(T("Les instantanés demandent un système installé sur Btrfs."));
        say(on ? T("Point de restauration automatique avant chaque mise à jour")
               : T("Plus de point de restauration automatique avant les mises à jour"));
        if (arch()) {
            QFile ini(kSnapPacIni);
            const QByteArray cur = ini.size() < 64 * 1024 && ini.open(QIODevice::ReadOnly) ? ini.readAll() : QByteArray();
            if (!cur.isEmpty() && !cur.startsWith(kSnapPacMark))
                die(TQ("%1 a été modifié à la main : changez-y « snapshot » dans la section [root].").arg(kSnapPacIni));
            if (on) installOpt({"snap-pac"});
            writeFile(kSnapPacIni, kSnapPacMark + "\n[root]\nsnapshot = " + (on ? "yes" : "no") + "\n", false);
        } else {
            setLineValue("/etc/default/snapper", "DISABLE_APT_SNAPSHOT",
                         QStringLiteral("DISABLE_APT_SNAPSHOT=\"%1\"").arg(on ? "no" : "yes"));
        }
    } else if (name == "autotune") {
        say(on ? T("Optimisation automatique au démarrage activée") : T("Optimisation automatique au démarrage désactivée"));
        run({"systemctl", on ? "enable" : "disable", "nebula-autotune.service"});
    } else if (name == "parental-dns") {
        // DNS familial de Cloudflare (bloque les sites adultes et malveillants) pour tout le PC
        const QString conf = "/etc/NetworkManager/conf.d/90-nebula-parental.conf";
        if (on) {
            say(T("Filtre familial activé (DNS Cloudflare for Families : sites adultes et malveillants bloqués)"));
            writeFile(conf, "# Nébula OS : filtre familial (Nébula Store › Boîte à outils)\n[global-dns-domain-*]\n"
                            "servers=1.1.1.3,1.0.0.3,2606:4700:4700::1113,2606:4700:4700::1003\n", false);
        } else {
            say(T("Filtre familial désactivé"));
            if (!g_dry) QFile::remove(conf);
        }
        run({"systemctl", "reload", "NetworkManager"});
    } else if (name == "grub-snapshots") {
        // grub-btrfs (dépôt Nébula) : sous-menu « Instantanés Nébula OS » dans le menu de démarrage
        if (!QFileInfo::exists("/etc/snapper/configs/root"))
            die(T("La restauration au démarrage demande un système installé sur Btrfs."));
        const QString conf = "/etc/default/grub-btrfs/config";
        // Arch sans GRUB : Limine (CachyOS) a son propre outil, limine-snapper-sync
        if (arch() && !hasGrub()) {
            if (!g_dry && !QFileInfo::exists("/boot/limine.conf") && !QFileInfo::exists("/boot/EFI/limine/limine.conf") &&
                !has("limine"))
                die(T("Votre menu de démarrage n'est ni GRUB ni Limine : cette option n'est pas disponible."));
            if (on) {
                say(T("Instantanés dans le menu de démarrage : revenir en arrière même si le système ne démarre plus"));
                installOpt({"limine-snapper-sync"});
                requirePkg("limine-snapper-sync");
                run({"systemctl", "enable", "--now", "limine-snapper-sync.service"});
            } else {
                say(T("Menu de démarrage : plus d'instantanés"));
                runQuiet({"systemctl", "disable", "--now", "limine-snapper-sync.service"});
            }
            return 0;
        }
        if (on) {
            say(T("Instantanés dans le menu de démarrage : revenir en arrière même si le système ne démarre plus"));
            installOpt({"grub-btrfs", "inotify-tools"});
            if (!g_dry && !arch() && !QFileInfo::exists(conf))
                die(T("grub-btrfs vient du dépôt Nébula : activez « Mises à jour de Nébula OS », puis réessayez."));
            setLineValue(conf, "GRUB_BTRFS_DISABLE=", "GRUB_BTRFS_DISABLE=\"false\"");
            run({"systemctl", "enable", "--now", "grub-btrfsd.service"});
        } else {
            say(T("Menu de démarrage : plus d'instantanés"));
            if (QFileInfo::exists(conf) || g_dry) setLineValue(conf, "GRUB_BTRFS_DISABLE=", "GRUB_BTRFS_DISABLE=\"true\"");
            runQuiet({"systemctl", "disable", "--now", "grub-btrfsd.service"});
        }
        updateGrub();
    } else if (name == "guest-session") {
        guestSession(on);
    } else if (name == "rtc-local") {
        say(on ? T("Horloge à l'heure locale (comme Windows) : plus de décalage d'heure en double démarrage")
               : T("Horloge en temps universel (réglage normal de Linux)"));
        run({"timedatectl", "set-local-rtc", on ? "1" : "0", "--adjust-system-clock"});
    } else if (name == "os-prober" && arch()) {
        // Arch : pas de /etc/default/grub.d ; Limine et systemd-boot trouvent Windows tout seuls
        if (!g_dry && !hasGrub()) die(T("Votre menu de démarrage n'est pas GRUB : il affiche déjà Windows tout seul."));
        say(on ? T("Recherche des autres systèmes (Windows…) dans le menu de démarrage") : T("Menu de démarrage : seulement Nébula OS"));
        if (on) installOpt({"os-prober"});
        setLineValue("/etc/default/grub", "GRUB_DISABLE_OS_PROBER=", on ? "GRUB_DISABLE_OS_PROBER=false" : "GRUB_DISABLE_OS_PROBER=true");
        updateGrub();
    } else if (name == "os-prober") {
        const QString conf = "/etc/default/grub.d/90-nebula-os-prober.cfg";
        if (on) {
            say(T("Recherche des autres systèmes (Windows…) dans le menu de démarrage"));
            installOpt({"os-prober"});
            writeFile(conf, "# Nébula OS : Windows et les autres systèmes apparaissent dans le menu de démarrage\n"
                            "GRUB_DISABLE_OS_PROBER=false\n", false);
        } else {
            say(T("Menu de démarrage : seulement Nébula OS"));
            if (!g_dry) QFile::remove(conf);
        }
        run({"update-grub"});
    } else if (name == "auto-clean") {
        say(on ? T("Nettoyage automatique activé (paquets inutiles, caches, journaux)") : T("Nettoyage automatique désactivé"));
        run({"systemctl", on ? "enable" : "disable", "--now", "nebula-clean.timer"});
    } else if (name == "firewall") {
        if (on) {
            if (!has("ufw")) {
                doFirewall();
                return 0;
            }
            say(T("Pare-feu activé"));
            run({"ufw", "--force", "enable"});
            if (arch()) run({"systemctl", "enable", "--now", "ufw.service"});
        } else {
            say(T("Pare-feu désactivé : votre PC accepte de nouveau les connexions entrantes"));
            run({"ufw", "disable"});
            if (arch()) runQuiet({"systemctl", "disable", "ufw.service"});
        }
    } else {
        return 2;
    }
    return 0;
}

const QStringList kAutomations = {"security-updates", "flatpak-updates", "nebula-repo", "snapshots", "autotune",
                                  "firewall", "auto-clean", "parental-dns", "guest-session", "rtc-local", "os-prober",
                                  "grub-snapshots"};

// ── journal de retrait ───────────────────────────────────────────────
QString recordPath(const QString& action) { return kRecordDir + '/' + action + ".list"; }

QStringList readRecord(const QString& action, const QString& kind) {
    QStringList out;
    QFile f(recordPath(action));
    if (f.size() < 256 * 1024 && f.open(QIODevice::ReadOnly | QIODevice::Text))
        for (const QByteArray& l : f.readAll().split('\n'))
            if (l.startsWith(kind.toUtf8() + ':')) out << QString::fromUtf8(l.mid(kind.size() + 1)).trimmed();
    return out;
}

void saveRecord() {
    if (g_action.isEmpty() || !actions().value(g_action).removable) return;
    QStringList pkgs = readRecord(g_action, "pkg"), files = readRecord(g_action, "file");
    for (const QString& p : std::as_const(g_recPkgs))
        if (!pkgs.contains(p)) pkgs << p;
    for (const QString& f : std::as_const(g_recFiles))
        if (!files.contains(f)) files << f;
    QByteArray data = "# Nébula OS : ce que l'action « " + g_action.toUtf8() + " » a ajouté (pour « Retirer »)\n";
    for (const QString& p : std::as_const(pkgs)) data += "pkg:" + p.toUtf8() + '\n';
    for (const QString& f : std::as_const(files)) data += "file:" + f.toUtf8() + '\n';
    if (g_dry) {
        print(TQ("  [simulation] journal %1 : %2 paquet(s), %3 fichier(s)")
                  .arg(recordPath(g_action)).arg(pkgs.size()).arg(files.size()));
        return;
    }
    QDir().mkpath(kRecordDir);
    writeFile(recordPath(g_action), data, false);
}

int doRemove(const QString& action) {
    const QString rec = recordPath(action);
    if (!QFileInfo::exists(rec)) {
        say(T("Rien à retirer : cet outil n'a pas été installé par Nébula Store."));
        return 0;
    }
    static const QRegularExpression pkgOk("^[a-z0-9@_+][a-z0-9@_.+-]+(:i386)?$");
    QStringList pkgs;
    for (const QString& p : readRecord(action, "pkg"))
        if (pkgOk.match(p).hasMatch() && installed(p)) pkgs << p;
    const QStringList files = readRecord(action, "file");

    if (action == "fingerprint" && !arch()) run({"pam-auth-update", "--disable", "fprintd"});
    if (action == "opensnitch" && arch()) runQuiet({"systemctl", "disable", "--now", "opensnitchd.service"});
    if (action == "mullvad" && arch()) runQuiet({"systemctl", "disable", "--now", "mullvad-daemon.service"});
    if (action == "input-remapper") runQuiet({"systemctl", "disable", "--now", "input-remapper.service"});
    if (action == "waydroid") run({"systemctl", "disable", "--now", "waydroid-container.service"});
    if (action == "lact") runQuiet({"systemctl", "disable", "--now", "lactd.service"});
    if (action == "console") doDefaultSession("desktop");
    // services arrêtés seulement s'ils ont été ajoutés par l'outil
    if (action == "netdefense" && pkgs.contains("fail2ban")) runQuiet({"systemctl", "disable", "--now", "fail2ban.service"});
    if (action == "ids" && pkgs.contains("suricata")) runQuiet({"systemctl", "disable", "--now", "suricata.service"});
    if (!pkgs.isEmpty()) {
        say(TQ("Retrait de %1 paquet(s) ajouté(s) par cet outil").arg(pkgs.size()));
        print(pkgs.join(' '));
        if (arch()) {
            // « dépendance » + orphelins : un paquet dont autre chose a besoin reste installé
            if (pacman(QStringList{"-D", "--asdeps", "--"} + pkgs) != 0) die(T("Impossible de modifier l'état des paquets"));
            QStringList gone;
            const QStringList orphans = archOrphans();
            for (const QString& p : pkgs)
                if (orphans.contains(p) || g_dry) gone << p;
            if (!gone.isEmpty() && pacman(QStringList{"-Rns", "--"} + gone) != 0) die(T("Le retrait a échoué"));
        } else {
            // « automatique » + autoremove : un paquet dont autre chose a besoin reste installé
            if (run(QStringList{"apt-mark", "auto"} + pkgs) != 0) die(T("Impossible de modifier l'état des paquets"));
            if (apt({"autoremove", "--purge"}) != 0) die(T("Le retrait a échoué"));
        }
    } else {
        say(T("Aucun paquet à retirer : ils faisaient déjà partie du système."));
    }
    bool initramfs = false, grub = false, sysctl = false, systemd = false, sources = false;
    for (const QString& f : files) {
        if (!removableFiles().contains(f)) continue;  // jamais un autre fichier, même si le journal le dit
        if (!QFileInfo::exists(f) && !g_dry) continue;
        say(TQ("Suppression de %1").arg(f));
        if (!g_dry) QFile::remove(f);
        initramfs |= f.startsWith("/etc/modprobe.d/");
        grub |= f.startsWith("/etc/default/grub.d/");
        sysctl |= f.startsWith("/etc/sysctl.d/");
        systemd |= f.startsWith("/etc/systemd/");
        sources |= f.startsWith("/etc/apt/");
    }
    if (initramfs) rebuildInitramfs();
    if (grub) updateGrub();
    if (sysctl) runQuiet({"sysctl", "--system"});
    if (systemd) run({"systemctl", "daemon-reload"});
    if (sources && !arch()) apt({"update"});
    if (g_dry) print(TQ("  [simulation] suppression de %1").arg(rec));
    else QFile::remove(rec);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QStringList args = app.arguments().mid(1);
    if (!args.isEmpty() && args.first() == "--dry-run") {
        g_dry = true;
        args.removeFirst();
    }
    if (args == QStringList{"--list"}) {
        for (auto it = actions().cbegin(); it != actions().cend(); ++it)
            print(it.key() + (it->removable ? " R" : ""));
        return 0;
    }
    if (args == QStringList{"--list-auto"}) {
        for (const QString& a : kAutomations) print(a);
        return 0;
    }
    // Interrupteurs : auto <nom> on|off
    if (!args.isEmpty() && args.first() == "auto") {
        if (args.size() != 3 || !kAutomations.contains(args.at(1)) || (args.at(2) != "on" && args.at(2) != "off")) {
            std::fprintf(stderr, T("Usage : nebula-helper auto <%s> on|off\n"), qPrintable(kAutomations.join('|')));
            return 2;
        }
        if (!g_dry && ::geteuid() != 0) {
            std::fprintf(stderr, T("nebula-helper doit être lancé en administrateur (pkexec), ou avec --dry-run.\n"));
            return 3;
        }
        ::umask(022);
        doAuto(args.at(1), args.at(2) == "on");
        say(T("Terminé ✓"));
        return 0;
    }
    // Réglages à un argument, chacun validé : battery-limit 60..100|off|apply, clean-frequency daily|weekly|monthly
    if (!args.isEmpty() && (args.first() == "battery-limit" || args.first() == "clean-frequency")) {
        const QString v = args.value(1);
        bool valid = args.size() == 2;
        if (args.first() == "battery-limit") {
            bool num = false;
            const int pct = v.toInt(&num);
            valid = valid && (v == "off" || v == "apply" || (num && pct >= 60 && pct <= 100 && QString::number(pct) == v));
        } else {
            valid = valid && (v == "daily" || v == "weekly" || v == "monthly");
        }
        if (!valid) {
            std::fprintf(stderr, T("Usage : nebula-helper battery-limit <60-100|off|apply> | clean-frequency <daily|weekly|monthly>\n"));
            return 2;
        }
        if (!g_dry && ::geteuid() != 0) {
            std::fprintf(stderr, T("nebula-helper doit être lancé en administrateur (pkexec), ou avec --dry-run.\n"));
            return 3;
        }
        ::umask(022);
        const int code = args.first() == "battery-limit" ? doBatteryLimit(v) : doCleanFrequency(v);
        if (v != "apply") say(T("Terminé ✓"));
        return code;
    }
    // Session au démarrage : default-session desktop|console
    if (!args.isEmpty() && args.first() == "default-session") {
        if (args.size() != 2 || (args.at(1) != "desktop" && args.at(1) != "console")) {
            std::fprintf(stderr, T("Usage : nebula-helper default-session desktop|console\n"));
            return 2;
        }
        if (!g_dry && ::geteuid() != 0) {
            std::fprintf(stderr, T("nebula-helper doit être lancé en administrateur (pkexec), ou avec --dry-run.\n"));
            return 3;
        }
        ::umask(022);
        const int code = doDefaultSession(args.at(1));
        say(T("Terminé ✓"));
        return code;
    }
    // Contrôle parental : parental-hours <compte> <HH-HH|off> | --list-parental
    if (args == QStringList{"--list-parental"}) {
        for (const QString& r : parentalRules()) print(r);
        return 0;
    }
    if (!args.isEmpty() && args.first() == "parental-hours") {
        static const QRegularExpression hoursArg("^(off|([01][0-9]|2[0-4])-([01][0-9]|2[0-4]))$");
        if (args.size() != 3 || !hoursArg.match(args.at(2)).hasMatch()) {
            std::fprintf(stderr, T("Usage : nebula-helper parental-hours <compte> <HH-HH|off>\n"));
            return 2;
        }
        if (!g_dry && ::geteuid() != 0) {
            std::fprintf(stderr, T("nebula-helper doit être lancé en administrateur (pkexec), ou avec --dry-run.\n"));
            return 3;
        }
        ::umask(022);
        const int code = doParentalHours(args.at(1), args.at(2));
        say(T("Terminé ✓"));
        return code;
    }
    // Paquets .deb : install-deb <chemin absolu .deb> | remove-deb <paquet installé par le store> | --list-debs
    if (args == QStringList{"--list-debs"}) {
        for (const QString& p : installedDebs()) print(p);
        return 0;
    }
    if (!args.isEmpty() && (args.first() == "install-deb" || args.first() == "remove-deb")) {
        const QString v = args.value(1);
        const bool inst = args.first() == "install-deb";
        const bool valid = args.size() == 2 &&
                           (inst ? v.startsWith('/') && packageFileName(v) && v.size() < 4096 && !v.contains('\n') &&
                                       !v.contains("/../") && !v.contains("/./")
                                 : kPkgName.match(v).hasMatch());
        if (!valid) {
            std::fprintf(stderr, T("Usage : nebula-helper install-deb </chemin/absolu/paquet.deb> | remove-deb <paquet>\n"));
            return 2;
        }
        if (!g_dry && ::geteuid() != 0) {
            std::fprintf(stderr, T("nebula-helper doit être lancé en administrateur (pkexec), ou avec --dry-run.\n"));
            return 3;
        }
        ::umask(022);
        const int code = inst ? doInstallDeb(v) : doRemoveDeb(v);
        say(T("Terminé ✓"));
        return code;
    }
    // Sécurité : l'action doit être dans la table, sans autre argument.
    const bool remove = args.size() == 2 && args.first() == "remove";
    const QString name = remove ? args.at(1) : args.value(0);
    if (!(args.size() == 1 || remove) || !actions().contains(name)) {
        std::fprintf(stderr, T("Action inconnue : %s\n"), qPrintable(args.join(' ').left(80)));
        return 2;
    }
    if (remove && !actions().value(name).removable) {
        std::fprintf(stderr, T("Cette action ne peut pas être retirée : %s\n"), qPrintable(name));
        return 2;
    }
    if (!g_dry && ::geteuid() != 0) {
        std::fprintf(stderr, T("nebula-helper doit être lancé en administrateur (pkexec), ou avec --dry-run.\n"));
        return 3;
    }
    ::umask(022);

    if (remove) {
        g_action.clear();  // pas de journal pendant un retrait
        doRemove(name);
    } else {
        g_action = name;
        actions().value(name).fn();
        saveRecord();
    }
    say(T("Terminé ✓"));
    return 0;
}
