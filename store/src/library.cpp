#include "library.h"

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QDateTime>
#include <QSysInfo>
#include <QThreadPool>

#include "backend.h"

namespace Library {

namespace {
constexpr qint64 kMaxFile = 1024 * 1024;  // fichiers du store : 1 Mio au plus (protège d'un fichier piégé)
constexpr int kMaxHistory = 500;
constexpr int kMaxImport = 2000;

QJsonDocument readJson(const QString& path) {
    QFile f(path);
    if (f.size() > kMaxFile || !f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.read(kMaxFile));
}

bool writeJson(const QString& path, const QJsonDocument& doc) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);  // écriture atomique : jamais de fichier à moitié écrit
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(doc.toJson(QJsonDocument::Indented));
    return f.commit();
}

QString cleanName(const QString& name, const QString& fallback) {
    QString n = name.simplified().left(100);
    n.remove(QChar('<'));
    n.remove(QChar('>'));
    return n.isEmpty() ? fallback : n;
}

QString historyPath() { return dataDir() + "/history.json"; }
QString wishlistPath() { return dataDir() + "/wishlist.json"; }
QSettings prefs() { return QSettings(QStringLiteral("Nebula"), QStringLiteral("store")); }

QString userDir(QStandardPaths::StandardLocation loc, const QString& fallback) {
    const QString p = QStandardPaths::writableLocation(loc);
    return p.isEmpty() ? QDir::homePath() + fallback : p;
}
}  // namespace

QString dataDir() {
    return userDir(QStandardPaths::GenericDataLocation, "/.local/share") + "/nebula";
}

// ── Historique ───────────────────────────────────────────────────────
void logEvent(const QString& kind, const QString& appId, const QString& name) {
    if (!isValidAppId(appId) && kind != QLatin1String("update")) return;
    QJsonArray arr = readJson(historyPath()).array();
    arr.prepend(QJsonObject{{"t", QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},
                            {"k", kind},
                            {"id", appId},
                            {"n", cleanName(name, appId)}});
    while (arr.size() > kMaxHistory) arr.removeLast();
    writeJson(historyPath(), QJsonDocument(arr));
}

QList<Event> history() {
    QList<Event> out;
    static const QStringList kinds{"install", "remove", "update"};
    for (const QJsonValue& v : readJson(historyPath()).array()) {
        const QJsonObject o = v.toObject();
        const QString k = o.value("k").toString(), id = o.value("id").toString();
        const QDateTime when = QDateTime::fromString(o.value("t").toString(), Qt::ISODate);
        if (!kinds.contains(k) || !when.isValid() || (!id.isEmpty() && !isValidAppId(id))) continue;
        out.append({when.toLocalTime(), k, id, cleanName(o.value("n").toString(), id)});
        if (out.size() >= kMaxHistory) break;
    }
    return out;
}

void clearHistory() { QFile::remove(historyPath()); }

// ── Liste de souhaits ────────────────────────────────────────────────
QMap<QString, QString> wishlist() {
    QMap<QString, QString> out;
    const QJsonObject o = readJson(wishlistPath()).object();
    for (auto it = o.begin(); it != o.end() && out.size() < kMaxImport; ++it)
        if (isValidAppId(it.key())) out.insert(it.key(), cleanName(it.value().toString(), it.key()));
    return out;
}

bool wished(const QString& appId) { return wishlist().contains(appId); }

void setWished(const QString& appId, const QString& name, bool on) {
    if (!isValidAppId(appId)) return;
    QMap<QString, QString> w = wishlist();
    if (on) w.insert(appId, cleanName(name, appId));
    else w.remove(appId);
    QJsonObject o;
    for (auto it = w.cbegin(); it != w.cend(); ++it) o.insert(it.key(), it.value());
    writeJson(wishlistPath(), QJsonDocument(o));
}

// ── Export / import ──────────────────────────────────────────────────
bool exportApps(const QString& path, const QMap<QString, QString>& apps, QString* error) {
    QJsonArray arr;
    for (auto it = apps.cbegin(); it != apps.cend(); ++it)
        if (isValidAppId(it.key())) arr.append(QJsonObject{{"id", it.key()}, {"name", cleanName(it.value(), it.key())}});
    const QJsonObject root{{"format", "nebula-apps"}, {"version", 1}, {"apps", arr}};
    if (writeJson(path, QJsonDocument(root))) return true;
    if (error) *error = QStringLiteral("Impossible d'écrire le fichier");
    return false;
}

QMap<QString, QString> importApps(const QString& path, QString* error) {
    QMap<QString, QString> out;
    const QJsonObject root = readJson(path).object();
    if (root.value("format").toString() != QLatin1String("nebula-apps")) {
        if (error) *error = QStringLiteral("Ce fichier n'est pas une liste d'applications Nébula (.nebula-apps)");
        return out;
    }
    int refused = 0;
    for (const QJsonValue& v : root.value("apps").toArray()) {
        if (out.size() >= kMaxImport) break;
        const QJsonObject o = v.toObject();
        const QString id = o.value("id").toString();
        if (!isValidAppId(id)) {
            ++refused;
            continue;
        }
        out.insert(id, cleanName(o.value("name").toString(), id));
    }
    if (error) *error = refused ? QStringLiteral("%1 entrée(s) invalide(s) ignorée(s)").arg(refused) : QString();
    return out;
}

// ── Données d'une app ────────────────────────────────────────────────
QString appDataDir(const QString& appId) {
    return isValidAppId(appId) ? QDir::homePath() + "/.var/app/" + appId : QString();
}

void dataSize(const QString& appId, QObject* ctx, std::function<void(qint64)> cb) {
    const QString dir = appDataDir(appId);
    QPointer<QObject> guard(ctx);
    QThreadPool::globalInstance()->start([dir, guard, cb = std::move(cb)] {
        qint64 total = -1;
        const QFileInfo root(dir);
        if (!dir.isEmpty() && root.isDir() && !root.isSymLink()) {
            total = 0;
            // les liens ne sont jamais suivis : seule la place réellement prise par l'app compte
            QDirIterator it(dir, QDir::Files | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot,
                            QDirIterator::Subdirectories);
            while (it.hasNext()) {
                it.next();
                const QFileInfo fi = it.fileInfo();
                if (!fi.isSymLink()) total += fi.size();
            }
        }
        if (!guard) return;
        QMetaObject::invokeMethod(guard, [guard, cb, total] {
            if (guard) cb(total);
        }, Qt::QueuedConnection);
    });
}

bool clearData(const QString& appId) {
    const QString dir = appDataDir(appId);
    const QFileInfo fi(dir);
    if (dir.isEmpty() || !fi.exists()) return true;
    if (fi.isSymLink()) return QFile::remove(dir);  // un lien : on retire le lien, jamais sa cible
    return QDir(dir).removeRecursively();
}

QString humanSize(qint64 bytes) {
    if (bytes < 0) return QStringLiteral("—");
    const double b = double(bytes);
    if (b < 1024.0 * 1024) return QStringLiteral("%1 Ko").arg(qMax(1.0, b / 1024), 0, 'f', 0);
    if (b < 1024.0 * 1024 * 1024) return QStringLiteral("%1 Mo").arg(b / (1024.0 * 1024), 0, 'f', 1);
    return QStringLiteral("%1 Go").arg(b / (1024.0 * 1024 * 1024), 0, 'f', 2);
}

// ── Préférences ──────────────────────────────────────────────────────
bool ratingsEnabled() { return prefs().value("ratings", false).toBool(); }
void setRatingsEnabled(bool on) { prefs().setValue("ratings", on); }

static QString timerDropIn() {
    return userDir(QStandardPaths::GenericConfigLocation, "/.config") +
           "/systemd/user/nebula-flatpak-update.timer.d/nebula.conf";
}

int updateHour() {
    QFile f(timerDropIn());
    if (f.size() > 4096 || !f.open(QIODevice::ReadOnly)) return -1;
    const QByteArray c = f.readAll();
    const int i = c.indexOf("OnCalendar=*-*-* ");
    if (i < 0) return -1;
    bool ok = false;
    const int h = c.mid(i + 17, 2).toInt(&ok);
    return ok && h >= 0 && h <= 23 ? h : -1;
}

bool setUpdateHour(int hour) {
    const QString path = timerDropIn();
    bool ok = true;
    if (hour < 0 || hour > 23) {
        ok = !QFileInfo::exists(path) || QFile::remove(path);
    } else {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QSaveFile f(path);
        ok = f.open(QIODevice::WriteOnly);
        if (ok) {
            f.write(QStringLiteral("# Écrit par Nébula Store (Mises à jour > heure) — supprimez ce fichier pour revenir au réglage d'origine\n"
                                   "[Timer]\nOnBootSec=\nOnUnitActiveSec=\nOnCalendar=*-*-* %1:00:00\nRandomizedDelaySec=10min\n")
                        .arg(hour, 2, 10, QChar('0'))
                        .toUtf8());
            ok = f.commit();
        }
    }
    QProcess::startDetached(QStringLiteral("systemctl"), {"--user", "daemon-reload"});
    return ok;
}

bool rebootNotify() { return prefs().value("rebootNotify", true).toBool(); }
void setRebootNotify(bool on) { prefs().setValue("rebootNotify", on); }

bool rebootNeeded(QString* why, const QString& root, const QString& runningKernel) {
    if (QFileInfo::exists(root + "/run/reboot-required")) {
        if (why) *why = QStringLiteral("Des mises à jour demandent un redémarrage.");
        return true;
    }
    // noyau le plus récent installé (date du fichier) différent du noyau en cours
    const QString running = runningKernel.isEmpty() ? QSysInfo::kernelVersion() : runningKernel;
    QFileInfo newest;
    for (const QFileInfo& fi : QDir(root + "/boot").entryInfoList({"vmlinuz-*"}, QDir::Files))
        if (!newest.exists() || fi.lastModified() > newest.lastModified()) newest = fi;
    if (!newest.exists() || running.isEmpty()) return false;
    const QString version = newest.fileName().mid(8);
    if (version == running) return false;
    if (why) *why = QStringLiteral("Le noyau %1 est installé : redémarrez pour l'utiliser.").arg(version);
    return true;
}

bool crashNotify() { return prefs().value("crashNotify", false).toBool(); }
void setCrashNotify(bool on) {
    prefs().setValue("crashNotify", on);
    if (on) setCrashSince(QDateTime::currentSecsSinceEpoch());  // seulement les plantages à venir
}
qint64 crashSince() { return prefs().value("crashSince", QDateTime::currentSecsSinceEpoch()).toLongLong(); }
void setCrashSince(qint64 secs) { prefs().setValue("crashSince", secs); }

QStringList parseCrashes(const QByteArray& json, uint uid) {
    QStringList out;
    static const QRegularExpression nameOk("^[A-Za-z0-9._+-]{1,64}$");
    const QJsonArray arr = QJsonDocument::fromJson(json.left(4 * 1024 * 1024)).array();
    for (const QJsonValue& v : arr) {
        const QJsonObject o = v.toObject();
        if (o.value("uid").toInteger(-1) != qint64(uid)) continue;
        const QString name = o.value("exe").toString().section('/', -1);
        if (nameOk.match(name).hasMatch() && !out.contains(name)) out << name;
        if (out.size() >= 5) break;
    }
    return out;
}

uint currentUid() {
#ifdef Q_OS_UNIX
    return ::getuid();
#else
    return 0;
#endif
}

static QString associationOverride() {
    return userDir(QStandardPaths::GenericDataLocation, "/.local/share") + "/applications/nebula-store-open.desktop";
}

bool fileAssociations() { return !QFileInfo::exists(associationOverride()); }

bool setFileAssociations(bool on) {
    const QString path = associationOverride();
    if (on) return !QFileInfo::exists(path) || QFile::remove(path);
    // un fichier « Hidden » dans le dossier de l'utilisateur masque l'association du système
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write("[Desktop Entry]\nType=Application\nName=Nébula Store (paquets)\nHidden=true\n");
    return f.commit();
}

}  // namespace Library
