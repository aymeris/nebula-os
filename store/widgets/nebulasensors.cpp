#include "nebulasensors.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QVariantMap>

namespace {
QString g_root;  // faux /sys pour les tests

QByteArray readSmall(const QString& path, qint64 max = 64 * 1024) {
    QFile f(g_root + path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return f.read(max).trimmed();
}

QString configFile() {
    const QString x = qEnvironmentVariable("XDG_CONFIG_HOME");
    return (x.isEmpty() ? QDir::homePath() + "/.config" : x) + "/nebula/perf.json";
}

struct ModeInfo {
    QString id, name, icon;
};
const QList<ModeInfo>& modeList() {
    static const QList<ModeInfo> list = {
        {"ultra-eco", "Ultra Éco", "power-profile-power-saver-symbolic"},
        {"eco", "Éco", "power-profile-power-saver-symbolic"},
        {"balanced", "Équilibré", "power-profile-balanced-symbolic"},
        {"performance", "Performance", "power-profile-performance-symbolic"},
        {"quality", "Qualité", "starred-symbolic"},
        {"custom", "Personnalisé", "configure-symbolic"},
    };
    return list;
}

// Température (°C) du premier capteur hwmon dont le nom est dans la liste ; -1000 si aucun.
double hwmonTemp(const QStringList& names) {
    const QDir dir(g_root + "/sys/class/hwmon");
    for (const QString& h : dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System, QDir::Name)) {
        const QString base = "/sys/class/hwmon/" + h;
        if (!names.contains(QString::fromUtf8(readSmall(base + "/name", 64)))) continue;
        bool ok = false;
        const double milli = readSmall(base + "/temp1_input", 32).toDouble(&ok);
        if (ok && milli > -50000 && milli < 150000) return milli / 1000.0;
    }
    return -1000;
}
}  // namespace

void NebulaSensors::setRootForTests(const QString& root) { g_root = root; }

NebulaSensors::NebulaSensors(QObject* parent) : QObject(parent) {
    m_timer.setInterval(3000);
    m_timer.setTimerType(Qt::CoarseTimer);
    connect(&m_timer, &QTimer::timeout, this, &NebulaSensors::refresh);
    refresh();
    m_timer.start();
}

void NebulaSensors::setInterval(int ms) {
    ms = qBound(1000, ms, 60000);
    if (ms == m_timer.interval()) return;
    m_timer.setInterval(ms);
    emit intervalChanged();
}

void NebulaSensors::refresh() {
    m_cpuTemp = hwmonTemp({"k10temp", "zenpower", "coretemp", "cpu_thermal", "acpitz"});
    m_gpuTemp = hwmonTemp({"amdgpu", "nouveau", "radeon", "xe", "i915"});
    // charge du processeur : différence entre deux lectures de /proc/stat
    const QList<QByteArray> cpu = readSmall("/proc/stat", 4096).split('\n').value(0).simplified().split(' ');
    if (cpu.size() >= 8 && cpu.first() == "cpu") {
        quint64 total = 0;
        for (int i = 1; i < cpu.size(); ++i) total += cpu.at(i).toULongLong();
        const quint64 idle = cpu.at(4).toULongLong() + cpu.at(5).toULongLong();
        if (m_lastTotal && total > m_lastTotal)
            m_cpuLoad = int(100 - (idle - m_lastIdle) * 100 / (total - m_lastTotal));
        m_lastTotal = total;
        m_lastIdle = idle;
    }
    // carte graphique (AMD et Intel récents exposent leur charge)
    m_gpuLoad = -1;
    const QDir drm(g_root + "/sys/class/drm");
    for (const QString& c : drm.entryList({"card?", "card??"}, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::System)) {
        bool ok = false;
        const int v = readSmall("/sys/class/drm/" + c + "/device/gpu_busy_percent", 16).toInt(&ok);
        if (ok && v >= 0 && v <= 100) {
            m_gpuLoad = v;
            break;
        }
    }
    // mémoire
    qint64 total = 0, avail = 0;
    for (const QByteArray& l : readSmall("/proc/meminfo", 8192).split('\n')) {
        if (l.startsWith("MemTotal:")) total = l.simplified().split(' ').value(1).toLongLong();
        else if (l.startsWith("MemAvailable:")) avail = l.simplified().split(' ').value(1).toLongLong();
    }
    m_ramLoad = total > 0 ? int((total - avail) * 100 / total) : -1;
    // mode de performance choisi
    QFile f(configFile());
    QString mode;
    if (f.size() < 64 * 1024 && f.open(QIODevice::ReadOnly)) mode = QJsonDocument::fromJson(f.readAll()).object().value("mode").toString();
    m_mode = mode;
    emit updated();
}

static QString join(double temp, int load) {
    QStringList parts;
    if (temp > -100) parts << QStringLiteral("%1 °C").arg(qRound(temp));
    if (load >= 0) parts << QStringLiteral("%1 %").arg(load);
    return parts.isEmpty() ? QStringLiteral("—") : parts.join(QStringLiteral(" · "));
}

QString NebulaSensors::cpuText() const { return join(m_cpuTemp, m_cpuLoad); }
QString NebulaSensors::gpuText() const { return join(m_gpuTemp, m_gpuLoad); }
QString NebulaSensors::ramText() const { return m_ramLoad >= 0 ? QStringLiteral("%1 %").arg(m_ramLoad) : QStringLiteral("—"); }

QString NebulaSensors::perfModeName() const {
    for (const ModeInfo& m : modeList())
        if (m.id == m_mode) return m.name;
    return QStringLiteral("Équilibré");
}

QString NebulaSensors::perfModeIcon() const {
    for (const ModeInfo& m : modeList())
        if (m.id == m_mode) return m.icon;
    return QStringLiteral("power-profile-balanced-symbolic");
}

QVariantList NebulaSensors::modes() const {
    QVariantList out;
    for (const ModeInfo& m : modeList())
        if (m.id != QLatin1String("custom")) out << QVariantMap{{"id", m.id}, {"name", m.name}, {"icon", m.icon}};
    return out;
}

void NebulaSensors::setPerfMode(const QString& id) {
    for (const ModeInfo& m : modeList()) {
        if (m.id != id) continue;
        // liste d'arguments : aucun shell, l'identifiant vient de la liste ci-dessus
        QProcess::startDetached(QStringLiteral("nebula-perf"), {QStringLiteral("set"), m.id});
        QTimer::singleShot(1500, this, &NebulaSensors::refresh);
        return;
    }
}

void NebulaSensors::openStore() {
    QProcess::startDetached(QStringLiteral("nebula-store"), {QStringLiteral("--page"), QStringLiteral("perf")});
}
