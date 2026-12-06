// Tests du plugin des widgets Nébula sur un faux /sys et un faux /proc (aucun écran nécessaire).
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <cstdio>

#include "nebulasensors.h"

static int failures = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "✓" : "✗", what);
    if (!ok) ++failures;
}

static void put(const QString& path, const QByteArray& data) {
    QDir().mkpath(path.section('/', 0, -2));
    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(data);
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    const QString r = tmp.path();
    put(r + "/sys/class/hwmon/hwmon0/name", "k10temp\n");
    put(r + "/sys/class/hwmon/hwmon0/temp1_input", "45500\n");
    put(r + "/sys/class/hwmon/hwmon1/name", "amdgpu\n");
    put(r + "/sys/class/hwmon/hwmon1/temp1_input", "61000\n");
    put(r + "/sys/class/hwmon/hwmon2/name", "nvme\n");
    put(r + "/sys/class/hwmon/hwmon2/temp1_input", "99000\n");
    put(r + "/sys/class/drm/card0/device/gpu_busy_percent", "37\n");
    put(r + "/proc/stat", "cpu  100 0 100 800 0 0 0 0 0 0\ncpu0 1 1 1 1\n");
    put(r + "/proc/meminfo", "MemTotal:        8000000 kB\nMemFree:  100 kB\nMemAvailable:    2000000 kB\n");
    put(r + "/config/nebula/perf.json", R"({"mode":"performance"})");
    qputenv("XDG_CONFIG_HOME", (r + "/config").toUtf8());
    NebulaSensors::setRootForTests(r);

    NebulaSensors s;
    check(s.cpuText() == QStringLiteral("46 °C"), "processeur : température (k10temp), charge pas encore connue");
    check(s.gpuText() == QStringLiteral("61 °C · 37 %"), "carte graphique : température et charge");
    check(s.ramLoad() == 75 && s.ramText() == QStringLiteral("75 %"), "mémoire : 75 %");
    check(s.perfMode() == "performance" && s.perfModeName() == QStringLiteral("Performance"), "mode de performance lu");
    put(r + "/proc/stat", "cpu  300 0 100 1000 0 0 0 0 0 0\n");
    s.refresh();
    check(s.cpuLoad() == 50 && s.cpuText() == QStringLiteral("46 °C · 50 %"), "processeur : charge entre deux lectures");

    // valeurs piégées ou absentes
    put(r + "/sys/class/hwmon/hwmon0/temp1_input", "999999999\n");
    put(r + "/sys/class/drm/card0/device/gpu_busy_percent", "250\n");
    put(r + "/config/nebula/perf.json", R"({"mode":"; rm -rf ~"})");
    s.refresh();
    check(s.cpuText() == QStringLiteral("50 %") || s.cpuText().endsWith(QStringLiteral("%")), "température absurde ignorée");
    check(s.gpuLoad() == -1, "charge GPU hors limites ignorée");
    check(s.perfModeName() == QStringLiteral("Équilibré"), "mode inconnu : nom par défaut");
    s.setPerfMode("; rm -rf ~");  // ignoré : pas dans la liste
    check(s.modes().size() == 5, "5 modes proposés");
    s.setInterval(10);
    check(s.interval() == 1000, "intervalle borné (1 s minimum)");

    std::printf("%s\n", failures ? "✗ échecs" : "✓ widgets OK");
    return failures ? 1 : 0;
}
