#include "perfcore.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <algorithm>
#include <cmath>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

namespace perf {

const QStringList SYSTEM_KEYS = {"cpu", "turbo", "aspm", "gpu", "disk", "writeback"};
const QStringList SESSION_KEYS = {"effects", "animation", "refresh", "shadows", "indexing", "dim", "screen_off", "tearing"};
const char* const HELPER = "/usr/libexec/nebula-perfmode-helper";
static const QStringList RANGES = {"writeback", "animation", "dim", "screen_off"};
static const double SPEEDS[] = {0.0, 0.35, 0.6, 0.8, 1.0, 1.4, 2.0};  // paliers de « Personnaliser › Animations »

// ─────────────────────────────────────────────────────────────── fichiers
QString rootPrefix(bool privileged) {
#ifdef Q_OS_UNIX
    if (privileged && geteuid() == 0) return {};  // pkexec et systemd ne la transmettent jamais
#else
    Q_UNUSED(privileged)
#endif
    return qEnvironmentVariable("NEBULA_ROOT");
}

QString readText(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QString s = QString::fromUtf8(f.read(1 << 20)).trimmed();
    return s.isNull() ? QStringLiteral("") : s;  // fichier vide : chaîne vide, pas « illisible »
}

QJsonObject loadJson(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QJsonDocument::fromJson(f.read(4 << 20)).object();
}

bool saveJson(const QString& path, const QJsonObject& obj, bool worldReadable) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
    if (!f.commit()) return false;
    if (worldReadable)
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    return true;
}

QString configDir() {
    const QString x = qEnvironmentVariable("XDG_CONFIG_HOME");
    return (x.isEmpty() ? QDir::homePath() + "/.config" : x) + "/nebula";
}

QString cacheDir() {
    const QString x = qEnvironmentVariable("XDG_CACHE_HOME");
    return (x.isEmpty() ? QDir::homePath() + "/.cache" : x) + "/nebula";
}

Env Env::current() {
    Env e;
    e.root = rootPrefix(false);
    e.dry = qEnvironmentVariable("NEBULA_PERF_DRYRUN") == "1";
    e.modesFile = e.root + "/usr/share/nebula/perf-modes.json";
    e.systemState = e.root + "/var/lib/nebula/perfmode.json";
    e.config = configDir() + "/perf.json";
    e.storeSettings = configDir() + "/settings.json";
    e.state = cacheDir() + "/perf-state.json";
    e.gameFlag = cacheDir() + "/perf-game";
    e.cpuCache = cacheDir() + "/perf-cpu.json";
    return e;
}

// ─────────────────────────────────────────────────────────────── profils
bool Database::load(const QString& file, QString* error) {
    const QJsonObject db = loadJson(file);
    m_modes.clear();
    for (const QJsonValue& v : db.value("modes").toArray())
        if (v.isObject() && !v.toObject().value("id").toString().isEmpty()) m_modes << v.toObject();
    m_custom = db.value("custom").toObject();
    m_allowed = db.value("allowed").toObject();
    m_autoDefaults = db.value("auto_defaults").toObject();
    m_default = db.value("default").toString("balanced");
    const bool ok = !m_modes.isEmpty() && !m_allowed.isEmpty() && !mode(m_default).isEmpty();
    if (!ok && error)
        *error = QStringLiteral("Le fichier des modes (/usr/share/nebula/perf-modes.json) est absent ou abîmé. "
                                "Lancez « Tout mettre à jour » dans la boîte à outils.");
    return ok;
}

QJsonObject Database::mode(const QString& id) const {
    for (const QJsonObject& m : m_modes)
        if (m.value("id").toString() == id) return m;
    return {};
}

QStringList Database::ids() const {
    QStringList out;
    for (const QJsonObject& m : m_modes) out << m.value("id").toString();
    out << "custom";
    return out;
}

bool Database::valid(const QString& key, const QJsonValue& value) const {
    const QJsonArray rule = m_allowed.value(key).toArray();
    if (rule.isEmpty()) return false;
    if (RANGES.contains(key)) {
        if (key == "animation" && value.toString() == "user") return true;
        return value.isDouble() && value.toDouble() >= rule.at(0).toDouble() && value.toDouble() <= rule.at(1).toDouble() &&
               (key == "animation" || value.toDouble() == std::floor(value.toDouble()));
    }
    if (rule.at(0).isBool()) return value.isBool();
    return value.isString() && rule.contains(value);
}

QJsonObject Database::gaugesFor(const QJsonObject& system, const QJsonObject& session) {
    const QString cpu = system.value("cpu").toString();
    const int base = cpu == "power-saver" ? 1 : cpu == "performance" ? 5 : 3;
    const QString fx = session.value("effects").toString();
    const int effects = fx == "none" ? 0 : fx == "light" ? 1 : fx == "max" ? 5 : 3;
    const int power = base + (system.value("turbo").toBool() ? 0 : -1) + (effects >= 5 ? 1 : 0);
    const int fluid = base + (session.value("refresh").toString() == "max" ? 1 : -1);
    auto clamp = [](int v) { return std::clamp(v, 0, 5); };
    return {{"power", clamp(power)}, {"fluidity", clamp(fluid)}, {"effects", effects}};
}

QJsonObject Database::profile(const QString& id, const QJsonObject& custom) const {
    if (id != "custom") return mode(id);
    const QJsonObject base = mode(m_custom.value("base").toString("balanced"));
    QJsonObject system = base.value("system").toObject(), session = base.value("session").toObject();
    for (auto it = custom.begin(); it != custom.end(); ++it) {
        if (SYSTEM_KEYS.contains(it.key())) system.insert(it.key(), it.value());
        if (SESSION_KEYS.contains(it.key())) session.insert(it.key(), it.value());
    }
    QJsonObject out = m_custom;
    out.insert("system", system);
    out.insert("session", session);
    out.insert("gauges", gaugesFor(system, session));
    return out;
}

// ─────────────────────────────────────────────────────────────── matériel et mesures
static QStringList entries(const QString& dir, const QString& filter = {}) {
    QStringList out;
    const QDir d(dir);
    for (const QString& e : d.entryList(filter.isEmpty() ? QStringList() : QStringList{filter},
                                        QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot | QDir::System, QDir::Name))
        out << d.filePath(e);
    return out;
}

static bool isInt(const QString& s) {
    bool ok = false;
    s.toLongLong(&ok);
    return ok;
}

QJsonObject Power::toJson() const {
    auto n = [](double v) { return v < 0 ? QJsonValue() : QJsonValue(v); };
    return {{"battery", battery},     {"ac", ac},
            {"charging", battery ? QJsonValue(charging) : QJsonValue()},
            {"percent", percent < 0 ? QJsonValue() : QJsonValue(percent)},
            {"power_w", n(watts)},    {"remaining_min", remainingMin < 0 ? QJsonValue() : QJsonValue(remainingMin)}};
}

Power powerInfo(const QString& root) {
    Power p;
    int onAc = -1;
    for (const QString& ps : entries(root + "/sys/class/power_supply")) {
        const QString type = readText(ps + "/type");
        if (type == "Mains") {
            onAc = (readText(ps + "/online") == "1" || onAc == 1) ? 1 : 0;
        } else if (type == "Battery" && readText(ps + "/scope") != "Device") {
            p.battery = true;
            const QString cap = readText(ps + "/capacity");
            if (isInt(cap)) p.percent = cap.toInt();
            const QString status = readText(ps + "/status");
            p.charging = status == "Charging" || status == "Full";
            const QString pw = readText(ps + "/power_now"), cur = readText(ps + "/current_now"),
                          volt = readText(ps + "/voltage_now");
            double watts = -1;
            if (isInt(pw) && pw.toLongLong() != 0) watts = std::abs(pw.toLongLong()) / 1e6;
            else if (isInt(cur) && isInt(volt) && cur.toLongLong() != 0)
                watts = std::abs(cur.toLongLong()) * double(volt.toLongLong()) / 1e12;
            if (watts > 0) p.watts = std::round(watts * 10) / 10.0;
            const QString energy = readText(ps + "/energy_now"), charge = readText(ps + "/charge_now");
            if (status == "Discharging") {
                if (watts > 0 && isInt(energy)) p.remainingMin = int(energy.toLongLong() / 1e6 / watts * 60);
                else if (isInt(charge) && isInt(cur) && cur.toLongLong() != 0)
                    p.remainingMin = int(double(charge.toLongLong()) / std::abs(cur.toLongLong()) * 60);
            }
        }
    }
    if (p.battery) p.ac = onAc >= 0 ? onAc == 1 : p.charging;
    return p;
}

QString virtualization(const QString& root) {
    if (!root.isEmpty()) {
        const QString vendor = readText(root + "/sys/class/dmi/id/sys_vendor");
        return vendor.contains("QEMU") ? "qemu" : vendor.contains("innotek") ? "oracle" : "none";
    }
    if (QStandardPaths::findExecutable("systemd-detect-virt").isEmpty()) return "none";
    QProcess p;
    p.start("systemd-detect-virt", {});
    p.waitForFinished(3000);
    const QString v = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    return v.isEmpty() ? "none" : v;
}

QStringList gpus(const QString& root) {
    QStringList found;
    for (const QString& dev : entries(root + "/sys/bus/pci/devices")) {
        const QString cls = readText(dev + "/class").left(6);
        if (cls != "0x0300" && cls != "0x0302" && cls != "0x0380") continue;
        const QString v = readText(dev + "/vendor");
        const QString name = v == "0x1002" ? "amd" : v == "0x10de" ? "nvidia" : v == "0x8086" ? "intel" : "autre";
        if (!found.contains(name)) found << name;
    }
    found.sort();
    return found;
}

static QHash<QString, qint64> meminfo(const QString& root) {
    QHash<QString, qint64> mem;
    for (const QString& line : readText(root + "/proc/meminfo").split('\n')) {
        const QStringList parts = line.simplified().split(' ');
        if (parts.size() >= 2 && isInt(parts[1])) mem.insert(parts[0].chopped(parts[0].endsWith(':') ? 1 : 0), parts[1].toLongLong());
    }
    return mem;
}

double ramPercent(const QString& root) {
    const auto mem = meminfo(root);
    if (mem.value("MemTotal") <= 0 || !mem.contains("MemAvailable")) return -1;
    return std::round(1000.0 * (mem["MemTotal"] - mem["MemAvailable"]) / mem["MemTotal"]) / 10.0;
}

int ramMegabytes(const QString& root) { return int(meminfo(root).value("MemTotal") / 1024); }

int gpuPercent(const QString& root) {
    for (const QString& card : entries(root + "/sys/class/drm", "card*")) {
        if (QFileInfo(card).fileName().contains('-')) continue;  // connecteurs (card0-HDMI-A-1…)
        const QString v = readText(card + "/device/gpu_busy_percent");
        if (isInt(v)) return v.toInt();
    }
    if (root.isEmpty() && !QStandardPaths::findExecutable("nvidia-smi").isEmpty()) {
        QProcess p;
        p.start("nvidia-smi", {"--query-gpu=utilization.gpu", "--format=csv,noheader,nounits"});
        if (p.waitForFinished(3000)) {
            const QString first = QString::fromUtf8(p.readAllStandardOutput()).trimmed().section('\n', 0, 0).trimmed();
            if (isInt(first)) return first.toInt();
        }
    }
    return -1;
}

static QPair<qint64, qint64> cpuSample(const QString& root) {
    const QStringList parts = readText(root + "/proc/stat").section('\n', 0, 0).simplified().split(' ');
    qint64 total = 0, idle = 0;
    for (int i = 1; i < parts.size(); ++i) {
        total += parts[i].toLongLong();
        if (i == 4 || i == 5) idle += parts[i].toLongLong();  // idle + iowait
    }
    return {total, idle};
}

double CpuMeter::percent(const QString& root, const QString& cacheFile) {
    if (!cacheFile.isEmpty() && m_total < 0) {
        const QJsonObject c = loadJson(cacheFile);
        if (QDateTime::currentSecsSinceEpoch() - c.value("t").toInteger() < 30) {
            m_total = c.value("total").toInteger(-1);
            m_idle = c.value("idle").toInteger(-1);
        }
    }
    QPair<qint64, qint64> now = cpuSample(root);
    if (m_total < 0) {  // première mesure : petit intervalle
        m_total = now.first;
        m_idle = now.second;
        QThread::msleep(250);
        now = cpuSample(root);
    }
    const qint64 dt = now.first - m_total, di = now.second - m_idle;
    m_total = now.first;
    m_idle = now.second;
    if (!cacheFile.isEmpty())
        saveJson(cacheFile, {{"t", QDateTime::currentSecsSinceEpoch()}, {"total", m_total}, {"idle", m_idle}});
    return dt > 0 ? std::round(1000.0 * (dt - di) / dt) / 10.0 : -1;
}

QJsonObject capabilities(const QString& root) {
    const QString virt = virtualization(root);
    const QString session = qEnvironmentVariable("XDG_SESSION_TYPE", "inconnu");
    const QStringList g = gpus(root);
    QJsonObject caps{{"battery", powerInfo(root).battery},
                     {"virtual", virt},
                     {"session", session},
                     {"gpus", QJsonArray::fromStringList(g)},
                     {"ppd", root.isEmpty() && !QStandardPaths::findExecutable("powerprofilesctl").isEmpty()},
                     {"refresh", !QStandardPaths::findExecutable("kscreen-doctor").isEmpty() && virt == "none"},
                     {"kwin", !QStandardPaths::findExecutable("kwriteconfig6").isEmpty()},
                     {"helper", QFileInfo::exists(root + HELPER)}};
    QJsonArray notes;
    if (!caps["battery"].toBool())
        notes << "PC fixe (pas de batterie) : les bascules secteur / batterie ne servent pas ici.";
    if (virt != "none")
        notes << "Machine virtuelle : processeur et fréquence d'écran sont gérés par l'hôte ; seuls les effets "
                 "visuels changent.";
    if (g.isEmpty() && virt == "none") notes << "Aucune carte graphique reconnue : le mode Qualité peut être saccadé.";
    if (g.contains("nvidia")) notes << "Carte NVIDIA : sa consommation est gérée par le pilote NVIDIA (PowerMizer).";
    if (session == "x11") notes << "Session X11 : la fréquence d'écran et le tearing sont mieux gérés sous Wayland.";
    caps.insert("notes", notes);
    return caps;
}

QPair<QString, QString> recommended(const QJsonObject& caps, const QString& root) {
    const int ram = ramMegabytes(root);
    if (caps.value("virtual").toString() != "none" || (ram > 0 && ram <= 4096) || caps.value("gpus").toArray().isEmpty())
        return {"eco", "modest"};
    return {"balanced", caps.value("battery").toBool() ? "laptop" : "desktop"};
}

// ─────────────────────────────────────────────────────────────── choix de l'utilisateur
UserConfig loadConfig(const Database& db, const QString& path) {
    const QJsonObject saved = loadJson(path);
    UserConfig cfg;
    cfg.autoRules = db.autoDefaults();
    const QJsonObject a = saved.value("auto").toObject();
    for (auto it = a.begin(); it != a.end(); ++it)
        if (cfg.autoRules.contains(it.key()) && it.value().type() == cfg.autoRules.value(it.key()).type())
            cfg.autoRules.insert(it.key(), it.value());
    const QStringList ids = db.ids();
    for (const char* key : {"battery_mode", "ac_mode", "low_mode", "game_mode"})
        if (!ids.contains(cfg.autoRules.value(key).toString())) cfg.autoRules.insert(key, db.autoDefaults().value(key));
    const int low = cfg.autoRules.value("low_threshold").toInt();
    if (low < 5 || low > 50) cfg.autoRules.insert("low_threshold", db.autoDefaults().value("low_threshold"));
    const QJsonObject custom = saved.value("custom").toObject();
    for (auto it = custom.begin(); it != custom.end(); ++it)
        if ((SYSTEM_KEYS.contains(it.key()) || SESSION_KEYS.contains(it.key())) && db.valid(it.key(), it.value()))
            cfg.custom.insert(it.key(), it.value());
    cfg.mode = ids.contains(saved.value("mode").toString()) ? saved.value("mode").toString() : db.defaultId();
    return cfg;
}

void saveConfig(const UserConfig& cfg, const QString& path) {
    saveJson(path, {{"mode", cfg.mode}, {"auto", cfg.autoRules}, {"custom", cfg.custom}});
}

bool gameRunning(const QString& root, const QString& flagFile) {
    const QFileInfo flag(flagFile);
    if (flag.exists()) {
        if (flag.lastModified().secsTo(QDateTime::currentDateTime()) < 12 * 3600) return true;
        QFile::remove(flagFile);  // drapeau oublié après un plantage : ignoré
    }
    // jeux Steam : « reaper SteamLaunch AppId=… »
    const QDir proc(root + "/proc");
    for (const QString& pid : proc.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (!isInt(pid)) continue;
        QFile f(proc.filePath(pid + "/cmdline"));
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray data = f.read(4096);
        if (data.contains("SteamLaunch") && data.contains("AppId=") && !data.contains(QByteArray("AppId=0\0", 8)))
            return true;
    }
    return false;
}

QPair<QString, QString> targetMode(const UserConfig& cfg, const Power& power, const QJsonObject& state, bool game) {
    const QJsonObject& a = cfg.autoRules;
    const bool autoOn = a.value("enabled").toBool() && power.battery;
    if (a.value("games").toBool() && game) {
        if ((cfg.mode == "performance" || cfg.mode == "quality") && !autoOn) return {cfg.mode, "manuel"};
        return {a.value("game_mode").toString(), "jeu"};
    }
    if (autoOn) {
        if (!power.ac) {
            if (power.percent >= 0 && power.percent <= a.value("low_threshold").toInt() &&
                !state.value("low_dismissed").toBool())
                return {a.value("low_mode").toString(), "batterie faible"};
            return {a.value("battery_mode").toString(), "batterie"};
        }
        return {a.value("ac_mode").toString(), "secteur"};
    }
    return {cfg.mode, "manuel"};
}

QJsonObject status(const Database& db, const Env& env, CpuMeter& cpu, const QJsonObject& caps) {
    const UserConfig cfg = loadConfig(db, env.config);
    const QJsonObject state = loadJson(env.state);
    const Power power = powerInfo(env.root);
    QString active = state.value("active").toString();
    if (!db.ids().contains(active)) active = cfg.mode;
    const QJsonObject prof = db.profile(active, cfg.custom);
    const auto [rec, kind] = recommended(caps, env.root);
    QJsonObject metrics = power.toJson();
    const double c = cpu.percent(env.root, env.cpuCache), r = ramPercent(env.root);
    const int g = gpuPercent(env.root);
    metrics.insert("cpu", c < 0 ? QJsonValue() : QJsonValue(c));
    metrics.insert("ram", r < 0 ? QJsonValue() : QJsonValue(r));
    metrics.insert("gpu", g < 0 ? QJsonValue() : QJsonValue(g));
    return {{"mode", cfg.mode},
            {"active", active},
            {"reason", state.value("reason").toString("manuel")},
            {"name", prof.value("name").toString(active)},
            {"effects", prof.value("session").toObject().value("effects")},
            {"auto", cfg.autoRules},
            {"custom", db.profile("custom", cfg.custom)},
            {"capabilities", caps},
            {"recommended", rec},
            {"machine", kind},
            {"game", gameRunning(env.root, env.gameFlag)},
            {"system", loadJson(env.systemState)},
            {"metrics", metrics}};
}

// ─────────────────────────────────────────────────────────────── commandes de la session
bool Runner::run(const QStringList& cmd, QString* out, int timeoutMs) {
    if (m_dry) {
        m_log << cmd;
        return true;
    }
    if (cmd.isEmpty() || QStandardPaths::findExecutable(cmd.first()).isEmpty()) return false;
    QProcess p;
    p.start(cmd.first(), cmd.mid(1));
    if (!p.waitForFinished(timeoutMs)) {
        p.kill();
        p.waitForFinished(1000);
        return false;
    }
    if (out) *out = QString::fromUtf8(p.readAllStandardOutput());
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

static void kw(Runner& r, const QString& file, const QStringList& groups, const QString& key, const QVariant& value) {
    QStringList cmd = {"kwriteconfig6", "--file", file};
    for (const QString& g : groups) cmd << "--group" << g;
    cmd << "--key" << key;
    if (value.isNull()) cmd << "--delete";
    else cmd << value.toString();
    r.run(cmd);
}

static void dbus(Runner& r, const QString& dest, const QString& path, const QString& method,
                 const QStringList& args = {}, bool signal = false) {
    QStringList cmd = {"dbus-send", "--session", signal ? "--type=signal" : "--type=method_call"};
    if (!dest.isEmpty()) cmd << "--dest=" + dest;
    r.run(cmd + QStringList{path, method} + args);
}

static void effect(Runner& r, const QString& name, bool on) {
    kw(r, "kwinrc", {"Plugins"}, name + "Enabled", on ? "true" : "false");
    dbus(r, "org.kde.KWin", "/Effects", on ? "org.kde.kwin.Effects.loadEffect" : "org.kde.kwin.Effects.unloadEffect",
         {"string:" + name});
}

static QString setRefresh(Runner& r, const QString& target) {
    QString out;
    if (r.dry() || !r.run({"kscreen-doctor", "-j"}, &out)) return {};
    QStringList result;
    for (const QJsonValue& ov : QJsonDocument::fromJson(out.toUtf8()).object().value("outputs").toArray()) {
        const QJsonObject o = ov.toObject();
        const QJsonArray modes = o.value("modes").toArray();
        if (!o.value("enabled").toBool() || modes.isEmpty()) continue;
        const QString name = o.value("name").toString();
        if (name.isEmpty() || !QString(name).remove('-').remove('_').contains(QRegularExpression("^[A-Za-z0-9]+$")))
            continue;
        const QString curId = o.value("currentModeId").toVariant().toString();
        QJsonObject cur;
        for (const QJsonValue& m : modes)
            if (m.toObject().value("id").toVariant().toString() == curId) cur = m.toObject();
        if (cur.isEmpty()) continue;
        QJsonObject best;
        for (const QJsonValue& mv : modes) {
            const QJsonObject m = mv.toObject();
            if (m.value("size") != cur.value("size")) continue;
            const double hz = m.value("refreshRate").toDouble(), bhz = best.value("refreshRate").toDouble();
            const bool better = best.isEmpty() ||
                                (target == "60" ? (std::abs(hz - 60) < std::abs(bhz - 60) ||
                                                   (std::abs(hz - 60) == std::abs(bhz - 60) && hz > bhz))
                                                : hz > bhz);
            if (better) best = m;
        }
        const QString bestId = best.value("id").toVariant().toString();
        if (bestId != curId) r.run({"kscreen-doctor", QStringLiteral("output.%1.mode.%2").arg(name, bestId)});
        result << QStringLiteral("%1 Hz").arg(qRound(best.value("refreshRate").toDouble()));
    }
    return result.join(", ");
}

QStringList applySession(const QJsonObject& s, const QJsonObject& caps, const QString& storeSettings, Runner& r,
                         QStringList* notes) {
    QStringList done;
    const QJsonObject user = loadJson(storeSettings);
    const int blurUser = user.value("blur").isDouble() ? user.value("blur").toInt() : 12;
    const int speed = std::clamp(user.value("anim_speed").isDouble() ? user.value("anim_speed").toInt() : 3, 0, 6);
    const QString fx = s.value("effects").toString();
    const bool blur = fx == "user" || fx == "max";
    effect(r, "blur", blur);
    effect(r, "contrast", fx != "none");
    effect(r, "translucency", fx == "max" || (fx == "user" && user.value("translucent_move").toBool(true)));
    if (fx == "none" || fx == "light") effect(r, "wobblywindows", false);
    else if (user.value("wobbly").toBool()) effect(r, "wobblywindows", true);
    if (blur) {
        kw(r, "kwinrc", {"Effect-blur"}, "BlurStrength", fx == "max" ? std::max(blurUser, 14) : blurUser);
        dbus(r, "org.kde.KWin", "/Effects", "org.kde.kwin.Effects.reconfigureEffect", {"string:blur"});
    }
    done << (fx == "none" ? "Aucun effet visuel" : fx == "light" ? "Effets légers (sans flou)"
             : fx == "max" ? "Tous les effets au maximum" : "Vos effets visuels habituels");

    const QJsonValue anim = s.value("animation");
    const double factor = anim.toString() == "user" ? SPEEDS[speed] : anim.toDouble();
    kw(r, "kdeglobals", {"KDE"}, "AnimationDurationFactor", QString::number(factor, 'g', 3));
    dbus(r, {}, "/KGlobalSettings", "org.kde.KGlobalSettings.notifyChange", {"int32:2", "int32:0"}, true);
    done << (factor == 0 ? QStringLiteral("Animations : instantanées") : QStringLiteral("Animations : ×%1").arg(factor));

    const QString sh = s.value("shadows").toString();
    kw(r, "breezerc", {"Common"}, "ShadowSize",
       sh == "none" ? QVariant("ShadowNone") : sh == "small" ? QVariant("ShadowSmall")
       : sh == "large" ? QVariant("ShadowVeryLarge") : QVariant());
    kw(r, "kwinrc", {"Compositing"}, "AllowTearing", s.value("tearing").toBool() ? "true" : "false");
    dbus(r, "org.kde.KWin", "/KWin", "org.kde.KWin.reconfigure");

    if (caps.value("refresh").toBool()) {
        const QString hz = setRefresh(r, s.value("refresh").toString());
        if (!hz.isEmpty()) done << "Écran : " + hz;
    } else if (s.value("refresh").toString() == "60" && notes) {
        *notes << "Fréquence d'écran non modifiable ici";
    }

    const QString baloo = r.dry() || !QStandardPaths::findExecutable("balooctl6").isEmpty() ? "balooctl6" : "balooctl";
    const bool indexing = s.value("indexing").toBool(true);
    if (r.run({baloo, indexing ? "resume" : "suspend"}))
        done << (indexing ? "Indexation des fichiers active" : "Indexation des fichiers en pause");

    const int dim = s.value("dim").toInt(300), off = s.value("screen_off").toInt(600);
    for (const char* src : {"AC", "Battery", "LowBattery"}) {
        kw(r, "powerdevilrc", {src, "Display"}, "DimDisplayWhenIdle", "true");
        kw(r, "powerdevilrc", {src, "Display"}, "DimDisplayIdleTimeoutSec", dim);
        kw(r, "powerdevilrc", {src, "Display"}, "TurnOffDisplayWhenIdle", "true");
        kw(r, "powerdevilrc", {src, "Display"}, "TurnOffDisplayIdleTimeoutSec", off);
    }
    dbus(r, "org.kde.Solid.PowerManagement", "/org/kde/Solid/PowerManagement", "org.kde.Solid.PowerManagement.refreshStatus");
    done << QStringLiteral("Écran assombri après %1 s, éteint après %2 s").arg(dim).arg(off);
    return done;
}

// ─────────────────────────────────────────────────────────────── partie système (root)
bool validateSystem(const QJsonObject& values, const QJsonObject& allowed, QJsonObject* out, QString* error) {
    QJsonObject clean;
    for (const QString& key : SYSTEM_KEYS) {
        if (!values.contains(key)) {
            *error = QStringLiteral("Réglage système manquant : %1.").arg(key);
            return false;
        }
        const QJsonValue v = values.value(key);
        const QJsonArray rule = allowed.value(key).toArray();
        bool ok;
        if (key == "writeback")
            ok = v.isDouble() && v.toDouble() == std::floor(v.toDouble()) && v.toDouble() >= rule.at(0).toDouble() &&
                 v.toDouble() <= rule.at(1).toDouble();
        else if (!rule.isEmpty() && rule.at(0).isBool())
            ok = v.isBool();
        else
            ok = v.isString() && rule.contains(v);
        if (!ok) {
            *error = QStringLiteral("Valeur refusée pour %1 : %2.")
                         .arg(key, QString::fromUtf8(QJsonDocument(QJsonArray{v}).toJson(QJsonDocument::Compact)));
            return false;
        }
        clean.insert(key, key == "writeback" ? QJsonValue(v.toInt()) : v);
    }
    *out = clean;
    return true;
}

bool parseCustomSystem(const QStringList& args, const QJsonObject& allowed, const QJsonObject& base, QJsonObject* out,
                       QString* error) {
    QJsonObject values = base;
    for (const QString& arg : args) {
        const int eq = arg.indexOf('=');
        if (eq <= 0) {
            *error = QStringLiteral("Argument invalide : « %1 » (attendu clé=valeur).").arg(arg.left(40));
            return false;
        }
        const QString k = arg.left(eq), v = arg.mid(eq + 1);
        if (!SYSTEM_KEYS.contains(k)) {
            *error = QStringLiteral("Réglage inconnu : « %1 ».").arg(k.left(40));
            return false;
        }
        if (k == "turbo") {
            if (v != "on" && v != "off") {
                *error = QStringLiteral("turbo doit valoir on ou off.");
                return false;
            }
            values.insert(k, v == "on");
        } else if (k == "writeback") {
            bool ok = false;
            const int n = v.toInt(&ok);
            if (!ok || v.size() > 5) {
                *error = QStringLiteral("writeback doit être un nombre.");
                return false;
            }
            values.insert(k, n);
        } else {
            values.insert(k, v);
        }
    }
    return validateSystem(values, allowed, out, error);
}

namespace {
struct Tx {
    QList<QPair<QString, QString>> done;  // chemin, ancienne valeur

    bool write(const QString& path, const QString& value) {
        QString old = readText(path);
        if (old.isNull() || QFileInfo(path).isDir()) return false;
        // sysfs affiche parfois « [actuel] autre » : on garde la valeur entre crochets
        const int a = old.indexOf('['), b = old.indexOf(']');
        if (a >= 0 && b > a) old = old.mid(a + 1, b - a - 1);
        if (old == value) return true;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Unbuffered)) return false;
        const QByteArray data = value.toUtf8();
        const bool ok = f.write(data) == data.size();
        f.close();
        if (!ok) return false;
        done.append({path, old});
        return true;
    }

    void rollback() {
        for (int i = done.size() - 1; i >= 0; --i) {
            QFile f(done[i].first);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Unbuffered)) f.write(done[i].second.toUtf8());
        }
        done.clear();
    }
};

bool ppd(const QStringList& args, QString* out = nullptr) {
    QProcess p;
    p.start("powerprofilesctl", args);
    if (!p.waitForFinished(10000)) return false;
    if (out) *out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    return p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0;
}

bool ppdAvailable(const QString& root) {
    return root.isEmpty() && !QStandardPaths::findExecutable("powerprofilesctl").isEmpty() && ppd({"get"});
}

QStringList policies(const QString& root) { return entries(root + "/sys/devices/system/cpu/cpufreq", "policy*"); }
}  // namespace

SystemResult applySystem(const QJsonObject& sys, const QString& root) {
    SystemResult res;
    Tx tx;
    QString ppdBefore;
    const QString cpu = sys.value("cpu").toString();
    const bool turbo = sys.value("turbo").toBool();

    // ── processeur + turbo : tout ou rien ──
    bool coreOk = true;
    if (ppdAvailable(root)) {
        ppd({"get"}, &ppdBefore);
        QString target = cpu;
        bool ok = ppd({"set", target});
        if (!ok && target == "performance") {  // profil absent sur certains PC
            target = "balanced";
            ok = ppd({"set", target});
            res.notes << "Profil « performance » indisponible sur ce PC : profil équilibré utilisé";
        }
        coreOk = ok;
        if (ok) res.applied << "Profil d'énergie : " + target;
    } else if (!policies(root).isEmpty()) {
        static const QHash<QString, QString> gov = {
            {"power-saver", "powersave"}, {"balanced", "schedutil"}, {"performance", "performance"}};
        static const QHash<QString, QString> epp = {
            {"power-saver", "power"}, {"balanced", "balance_performance"}, {"performance", "performance"}};
        for (const QString& pol : policies(root)) {
            const QStringList avail = readText(pol + "/scaling_available_governors").split(' ', Qt::SkipEmptyParts);
            QString g = gov.value(cpu);
            if (!avail.contains(g))
                g = (cpu != "performance" && avail.contains("powersave")) ? "powersave"
                    : (cpu == "performance" && avail.contains("performance")) ? "performance" : QString();
            if (!g.isEmpty() && !tx.write(pol + "/scaling_governor", g)) {
                coreOk = false;
                break;
            }
            const QString eppFile = pol + "/energy_performance_preference";
            if (QFileInfo::exists(eppFile) && readText(pol + "/scaling_governor") != "performance" &&
                readText(pol + "/energy_performance_available_preferences").split(' ').contains(epp.value(cpu)) &&
                !tx.write(eppFile, epp.value(cpu))) {
                coreOk = false;
                break;
            }
        }
        if (coreOk)
            res.applied << "Processeur : " + QString(cpu == "power-saver" ? "économie" : cpu == "performance" ? "performance" : "équilibré");
    } else {
        res.notes << "Fréquence du processeur non pilotable ici (machine virtuelle ?)";
    }
    if (coreOk) {
        const QString intel = root + "/sys/devices/system/cpu/intel_pstate/no_turbo";
        const QString boost = root + "/sys/devices/system/cpu/cpufreq/boost";
        QStringList perPolicy;
        for (const QString& pol : policies(root))
            if (QFileInfo::exists(pol + "/boost")) perPolicy << pol + "/boost";
        if (QFileInfo::exists(intel)) coreOk = tx.write(intel, turbo ? "0" : "1");
        else if (QFileInfo::exists(boost)) coreOk = tx.write(boost, turbo ? "1" : "0");
        else if (!perPolicy.isEmpty()) {
            for (const QString& f : perPolicy)
                if (!(coreOk = tx.write(f, turbo ? "1" : "0"))) break;
        } else {
            res.notes << "Turbo non pilotable sur ce processeur";
        }
        if (coreOk && (QFileInfo::exists(intel) || QFileInfo::exists(boost) || !perPolicy.isEmpty()))
            res.applied << (turbo ? "Turbo actif" : "Turbo coupé");
    }
    if (!coreOk) {
        tx.rollback();
        if (!ppdBefore.isEmpty()) ppd({"set", ppdBefore});
        res.ok = false;
        res.error = QStringLiteral("Le processeur n'a pas accepté ce mode ; l'ancien réglage a été rétabli. "
                                   "Réessayez, ou choisissez « Équilibré ».");
        return res;
    }

    // ── réglages facultatifs : chacun est restauré seul s'il échoue ──
    auto bestEffort = [&res](const QString& label, const QList<QPair<QString, QString>>& writes) {
        if (writes.isEmpty()) return;
        Tx t;
        for (const auto& [path, value] : writes)
            if (!t.write(path, value)) {
                t.rollback();
                res.notes << label + " : refusé par le matériel ou le micrologiciel (ignoré)";
                return;
            }
        res.applied << label;
    };
    const QString aspm = root + "/sys/module/pcie_aspm/parameters/policy";
    if (QFileInfo::exists(aspm)) bestEffort("Économie PCIe : " + sys.value("aspm").toString(), {{aspm, sys.value("aspm").toString()}});

    const QString level = sys.value("gpu").toString();
    QList<QPair<QString, QString>> gpuWrites;
    for (const QString& card : entries(root + "/sys/class/drm", "card*")) {
        if (QFileInfo(card).fileName().contains('-')) continue;
        const QString amd = card + "/device/power_dpm_force_performance_level";
        if (QFileInfo::exists(amd)) gpuWrites.append({amd, level});
        if (QFileInfo::exists(card + "/gt_max_freq_mhz") && QFileInfo::exists(card + "/gt_RP0_freq_mhz")) {
            const QString rp0 = readText(card + "/gt_RP0_freq_mhz"), rp1 = readText(card + "/gt_RP1_freq_mhz"),
                          rpn = readText(card + "/gt_RPn_freq_mhz");
            const QString target = level == "low" ? (rp1.isEmpty() ? rpn : rp1) : rp0;
            if (!target.isEmpty()) gpuWrites.append({card + "/gt_max_freq_mhz", target});
        }
    }
    bestEffort("Carte graphique : " + QString(level == "low" ? "économie" : level == "high" ? "maximum" : "automatique"), gpuWrites);

    QList<QPair<QString, QString>> diskWrites;
    for (const QString& host : entries(root + "/sys/class/scsi_host", "host*"))
        if (QFileInfo::exists(host + "/link_power_management_policy"))
            diskWrites.append({host + "/link_power_management_policy", sys.value("disk").toString()});
    bestEffort(sys.value("disk").toString().startsWith("med") ? "Disques : économie" : "Disques : performance", diskWrites);

    const QString wb = root + "/proc/sys/vm/dirty_writeback_centisecs";
    if (QFileInfo::exists(wb))
        bestEffort(QStringLiteral("Écriture différée : %1 s").arg(sys.value("writeback").toInt() / 100.0),
                   {{wb, QString::number(sys.value("writeback").toInt())}});
    return res;
}

QJsonObject systemCapabilities(const QString& root) {
    bool turbo = QFileInfo::exists(root + "/sys/devices/system/cpu/intel_pstate/no_turbo") ||
                 QFileInfo::exists(root + "/sys/devices/system/cpu/cpufreq/boost");
    for (const QString& pol : policies(root)) turbo = turbo || QFileInfo::exists(pol + "/boost");
    bool amd = false, intel = false;
    for (const QString& card : entries(root + "/sys/class/drm", "card*")) {
        amd = amd || QFileInfo::exists(card + "/device/power_dpm_force_performance_level");
        intel = intel || QFileInfo::exists(card + "/gt_max_freq_mhz");
    }
    return {{"ppd", ppdAvailable(root)}, {"cpufreq", !policies(root).isEmpty()}, {"turbo", turbo},
            {"aspm", QFileInfo::exists(root + "/sys/module/pcie_aspm/parameters/policy")},
            {"gpu_amd", amd}, {"gpu_intel", intel},
            {"disk_lpm", !entries(root + "/sys/class/scsi_host", "host*").isEmpty()}};
}

}  // namespace perf
