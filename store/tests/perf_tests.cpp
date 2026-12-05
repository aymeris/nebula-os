// Tests des modes de performance (sans root, sur un faux /sys) : ./perf-tests
//
// Vérifie : application des profils, persistance, refus des valeurs piégées, retour arrière
// si le processeur refuse, réglages facultatifs ignorés proprement, règles secteur / batterie / jeu.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <cstdio>
#include <memory>
#include <tuple>
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

static const QString MODES = QStringLiteral(NEBULA_DEV_DIR "/livebuild/config/includes.chroot_after_packages/usr/share/nebula/perf-modes.json");
static QString g_cli, g_helper;
static QStringList g_fails;
static int g_count = 0;

static void check(bool ok, const QString& what) {
    ++g_count;
    const QByteArray line = ((ok ? "OK    " : "ÉCHEC ") + what + '\n').toUtf8();
    std::fwrite(line.constData(), 1, size_t(line.size()), stdout);
    if (!ok) g_fails << what;
}

class FakeRoot {
public:
    explicit FakeRoot(int batteryPct = -1, bool discharging = false) {
        for (int i : {0, 1}) {
            const QString pol = QStringLiteral("/sys/devices/system/cpu/cpufreq/policy%1").arg(i);
            put(pol + "/scaling_available_governors", "performance powersave");
            put(pol + "/scaling_governor", "powersave");
            put(pol + "/energy_performance_preference", "balance_performance");
            put(pol + "/energy_performance_available_preferences", "default performance balance_performance balance_power power");
        }
        put("/sys/devices/system/cpu/intel_pstate/no_turbo", "0");
        put("/sys/module/pcie_aspm/parameters/policy", "[default] performance powersave powersupersave");
        put("/sys/class/drm/card0/device/power_dpm_force_performance_level", "auto");
        put("/sys/class/drm/card0/device/gpu_busy_percent", "7");
        put("/sys/class/scsi_host/host0/link_power_management_policy", "max_performance");
        put("/proc/sys/vm/dirty_writeback_centisecs", "500");
        put("/proc/stat", "cpu  100 0 100 800 0 0 0 0 0 0\n");
        put("/proc/meminfo", "MemTotal: 16000000 kB\nMemAvailable: 12000000 kB\n");
        put("/sys/bus/pci/devices/gpu0/class", "0x030000");
        put("/sys/bus/pci/devices/gpu0/vendor", "0x1002");
        put("/sys/class/dmi/id/sys_vendor", "Framework");
        if (batteryPct >= 0) {
            put("/sys/class/power_supply/BAT0/type", "Battery");
            put("/sys/class/power_supply/BAT0/capacity", QString::number(batteryPct));
            put("/sys/class/power_supply/BAT0/status", discharging ? "Discharging" : "Charging");
            put("/sys/class/power_supply/BAT0/power_now", "9500000");
            put("/sys/class/power_supply/BAT0/energy_now", "38000000");
            put("/sys/class/power_supply/AC/type", "Mains");
            put("/sys/class/power_supply/AC/online", discharging ? "0" : "1");
        }
        QDir().mkpath(path("/usr/share/nebula"));
        QFile::copy(MODES, path("/usr/share/nebula/perf-modes.json"));
        QDir().mkpath(path("/home/.config"));
        QDir().mkpath(path("/home/.cache"));
    }

    QString path(const QString& rel) const { return m_dir.path() + rel; }

    void put(const QString& rel, const QString& text) const {
        QDir().mkpath(QFileInfo(path(rel)).absolutePath());
        QFile f(path(rel));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(text.toUtf8());
    }

    QString get(const QString& rel) const {
        QFile f(path(rel));
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()).trimmed() : QString();
    }

    bool exists(const QString& rel) const { return QFileInfo::exists(path(rel)); }

    // remplace un fichier par un dossier : toute écriture y échoue (comme un sysfs qui refuse)
    void breakFile(const QString& rel) const {
        QFile::remove(path(rel));
        QDir().mkpath(path(rel));
    }

    void repairFile(const QString& rel, const QString& text) const {
        QDir().rmdir(path(rel));
        put(rel, text);
    }

    QPair<int, QJsonObject> run(const QString& program, QStringList args) const {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert("NEBULA_ROOT", m_dir.path());
        env.insert("NEBULA_PERF_DRYRUN", "1");
        env.insert("NEBULA_PERF_HELPER", g_helper);
        env.insert("XDG_CONFIG_HOME", path("/home/.config"));
        env.insert("XDG_CACHE_HOME", path("/home/.cache"));
        env.remove("NEBULA_SLEEP");
        QProcess p;
        p.setProcessEnvironment(env);
        if (program == g_cli) args << "--json";
        p.start(program, args);
        p.waitForFinished(60000);
        const QList<QByteArray> lines = p.readAllStandardOutput().trimmed().split('\n');
        const QJsonObject res = QJsonDocument::fromJson(lines.last()).object();
        if (res.isEmpty()) {
            std::fwrite(lines.join('\n').constData(), 1, size_t(lines.join('\n').size()), stdout);
            const QByteArray err = p.readAllStandardError();
            std::fwrite(err.constData(), 1, size_t(err.size()), stdout);
        }
        return {p.exitCode(), res};
    }

    QPair<int, QJsonObject> helper(const QStringList& args) const { return run(g_helper, args); }
    QPair<int, QJsonObject> perf(const QStringList& args) const { return run(g_cli, args); }

private:
    QTemporaryDir m_dir;
};

static QStringList commands(const QJsonObject& res) {
    QStringList out;
    for (const QJsonValue& c : res.value("commands").toArray()) {
        QStringList parts;
        for (const QJsonValue& p : c.toArray()) parts << p.toString();
        out << parts.join(' ');
    }
    return out;
}

static bool anyContains(const QStringList& list, const QString& needle) {
    for (const QString& s : list)
        if (s.contains(needle)) return true;
    return false;
}

static void profiles() {
    QFile f(MODES);
    f.open(QIODevice::ReadOnly);
    const QJsonObject db = QJsonDocument::fromJson(f.readAll()).object();
    QStringList ids, bad;
    const QJsonObject allowed = db.value("allowed").toObject();
    const QStringList ranges = {"writeback", "animation", "dim", "screen_off"};
    for (const QJsonValue& mv : db.value("modes").toArray()) {
        const QJsonObject m = mv.toObject();
        ids << m.value("id").toString();
        const QList<QPair<QString, QStringList>> parts = {
            {"system", {"cpu", "turbo", "aspm", "gpu", "disk", "writeback"}},
            {"session", {"effects", "animation", "refresh", "shadows", "indexing", "dim", "screen_off", "tearing"}}};
        for (const auto& [part, keys] : parts)
            for (const QString& k : keys) {
                const QJsonValue v = m.value(part).toObject().value(k);
                const QJsonArray rule = allowed.value(k).toArray();
                bool ok;
                if (ranges.contains(k) && v.isDouble())
                    ok = v.toDouble() >= rule.at(0).toDouble() && v.toDouble() <= rule.at(1).toDouble();
                else
                    ok = rule.contains(v) || (k == "animation" && v.toString() == "user");
                if (!ok) bad << m.value("id").toString() + "." + k;
            }
        const QJsonObject g = m.value("gauges").toObject();
        if (g.keys() != QStringList({"effects", "fluidity", "power"})) bad << m.value("id").toString() + ".gauges";
    }
    check(ids == QStringList({"ultra-eco", "eco", "balanced", "performance", "quality"}), "5 paliers, de l'économie à la qualité");
    check(bad.isEmpty(), "chaque mode règle toutes les valeurs, dans la liste blanche" + (bad.isEmpty() ? QString() : " : " + bad.join(", ")));
}

static void systemPart() {
    const FakeRoot r;
    const QString pol0 = "/sys/devices/system/cpu/cpufreq/policy0", pol1 = "/sys/devices/system/cpu/cpufreq/policy1";
    auto [code, res] = r.helper({"apply", "eco"});
    check(code == 0 && res.value("ok").toBool(), "Éco appliqué");
    check(r.get(pol0 + "/scaling_governor") == "powersave" && r.get(pol1 + "/energy_performance_preference") == "power",
          "Éco : processeur en économie (gouverneur + EPP)");
    check(r.get("/sys/devices/system/cpu/intel_pstate/no_turbo") == "1", "Éco : turbo coupé");
    check(r.get("/sys/module/pcie_aspm/parameters/policy") == "powersave", "Éco : économie PCIe");
    check(r.get("/sys/class/scsi_host/host0/link_power_management_policy") == "med_power_with_dipm", "Éco : disques en économie");
    check(r.get("/proc/sys/vm/dirty_writeback_centisecs") == "1500", "Éco : écriture différée 15 s");
    auto state = [&] { return QJsonDocument::fromJson(r.get("/var/lib/nebula/perfmode.json").toUtf8()).object(); };
    check(state().value("mode").toString() == "eco", "Éco : mode enregistré (persistance)");

    r.helper({"apply", "performance"});
    check(r.get(pol0 + "/scaling_governor") == "performance" && r.get("/sys/devices/system/cpu/intel_pstate/no_turbo") == "0" &&
              r.get("/sys/class/scsi_host/host0/link_power_management_policy") == "max_performance",
          "Performance : processeur à fond, turbo, disques rapides");
    r.helper({"apply", "ultra-eco"});
    check(r.get("/sys/class/drm/card0/device/power_dpm_force_performance_level") == "low", "Ultra Éco : carte Radeon en économie");
    r.helper({"apply", "balanced"});
    check(r.get("/sys/class/drm/card0/device/power_dpm_force_performance_level") == "auto" &&
              r.get("/sys/module/pcie_aspm/parameters/policy") == "default",
          "Équilibré : tout revient à l'automatique");

    const QString before = r.get("/var/lib/nebula/perfmode.json");
    const QList<QStringList> traps = {{"apply", "rm -rf /"},          {"apply", "eco", "extra"},
                                      {"apply", "custom", "turbo=peut-être"}, {"apply", "custom", "cpu=overclock"},
                                      {"apply", "custom", "writeback=99999999"}, {"apply", "custom", "../../etc=1"},
                                      {"frobnicate"}};
    for (const QStringList& args : traps) {
        const auto [c, rr] = r.helper(args);
        check(c == 1 && !rr.value("ok").toBool() && !rr.value("error").toString().isEmpty(), "refusé : " + args.join(' '));
    }
    check(r.get("/var/lib/nebula/perfmode.json") == before, "valeurs refusées : rien n'a changé");

    std::tie(code, res) = r.helper({"apply", "custom", "cpu=power-saver", "turbo=on", "aspm=powersupersave", "gpu=low",
                                    "disk=max_performance", "writeback=3000"});
    check(code == 0 && r.get("/proc/sys/vm/dirty_writeback_centisecs") == "3000" && state().value("mode").toString() == "custom",
          "profil Personnalisé appliqué");

    // retour arrière : le 2e cœur refuse → le 1er revient à sa valeur, rien n'est enregistré
    r.helper({"apply", "balanced"});
    r.breakFile(pol1 + "/scaling_governor");
    const QString saved = r.get("/var/lib/nebula/perfmode.json");
    std::tie(code, res) = r.helper({"apply", "performance"});
    check(code == 1 && res.value("error").toString().contains("rétabli"), "processeur refuse : erreur expliquée en français");
    check(r.get(pol0 + "/scaling_governor") == "powersave", "processeur refuse : retour arrière du 1er cœur");
    check(r.get("/var/lib/nebula/perfmode.json") == saved, "processeur refuse : ancien mode conservé");
    r.repairFile(pol1 + "/scaling_governor", "powersave");

    // réglage facultatif refusé : signalé, le reste s'applique
    r.breakFile("/sys/module/pcie_aspm/parameters/policy");
    std::tie(code, res) = r.helper({"apply", "eco"});
    bool pcieNote = false;
    for (const QJsonValue& n : res.value("notes").toArray()) pcieNote = pcieNote || n.toString().contains("PCIe");
    check(code == 0 && pcieNote && r.get("/sys/devices/system/cpu/intel_pstate/no_turbo") == "1",
          "PCIe refusé : ignoré, le reste appliqué");
    std::tie(code, res) = r.helper({"restore"});
    check(code == 0 && res.value("mode").toString() == "eco", "redémarrage : dernier mode réappliqué");

    std::tie(code, res) = r.helper({"capabilities"});
    const QJsonObject caps = res.value("capabilities").toObject();
    check(code == 0 && caps.value("cpufreq").toBool() && caps.value("turbo").toBool() && caps.value("gpu_amd").toBool(),
          "capacités du matériel détectées");
}

static void sessionPart() {
    const FakeRoot r(76, true);
    auto [code, res] = r.perf({"set", "eco"});
    QStringList cmds = commands(res);
    check(code == 0 && res.value("mode").toString() == "eco", "nebula-perf set eco");
    check(anyContains(cmds, "blurEnabled false") && anyContains(cmds, "AnimationDurationFactor 0.5"), "Éco : flou coupé, animations rapides");
    check(anyContains(cmds, "balooctl6 suspend"), "Éco : indexation en pause");
    check(anyContains(cmds, "DimDisplayIdleTimeoutSec 120"), "Éco : écran assombri plus tôt");
    const QJsonObject cfg = QJsonDocument::fromJson(r.get("/home/.config/nebula/perf.json").toUtf8()).object();
    check(cfg.value("auto").toObject().value("battery_mode").toString() == "eco", "choix sur batterie retenu pour la batterie");
    check(QJsonDocument::fromJson(r.get("/var/lib/nebula/perfmode.json").toUtf8()).object().value("mode").toString() == "eco",
          "partie système appliquée par l'outil root");

    auto [c2, st] = r.perf({"status"});
    const QJsonObject m = st.value("metrics").toObject();
    check(c2 == 0 && m.value("power_w").toDouble() == 9.5 && m.value("percent").toInt() == 76 && m.value("remaining_min").toInt() == 240,
          "mesures : 9,5 W, 76 %, 4 h d'autonomie");
    check(m.value("gpu").toInt() == 7 && m.value("ram").toDouble() == 25.0, "mesures : carte graphique et mémoire");
    check(st.value("capabilities").toObject().value("battery").toBool() && st.value("recommended").toString() == "balanced",
          "portable détecté, Équilibré recommandé");

    std::tie(code, res) = r.perf({"set", "quality"});
    cmds = commands(res);
    check(anyContains(cmds, "blurEnabled true") && anyContains(cmds, "BlurStrength 14") && anyContains(cmds, "ShadowVeryLarge"),
          "Qualité : flou fort et grandes ombres");

    std::tie(code, res) = r.perf({"custom", "effects=none", "cpu=performance", "animation=0"});
    check(code == 0 && res.value("mode").toString() == "custom", "profil Personnalisé enregistré et appliqué");
    std::tie(code, res) = r.perf({"custom", "effects=ultra"});
    check(code == 1 && res.value("error").toString().contains("refusée"), "Personnalisé : valeur inconnue refusée");
    std::tie(code, res) = r.perf({"set", "turbo-max"});
    check(code == 1 && res.value("error").toString().contains("inconnu"), "mode inconnu refusé avec la liste des modes");

    // batterie faible → Ultra Éco ; jeu → Performance
    r.put("/sys/class/power_supply/BAT0/capacity", "12");
    std::tie(code, res) = r.perf({"auto", "on"});
    check(res.value("mode").toString() == "ultra-eco" && res.value("reason").toString() == "batterie faible", "batterie faible → Ultra Éco");
    std::tie(code, res) = r.perf({"game-start"});
    check(res.value("mode").toString() == "performance" && res.value("reason").toString() == "jeu", "jeu lancé → Performance");
    std::tie(code, res) = r.perf({"game-end"});
    check(res.value("mode").toString() == "ultra-eco", "jeu terminé → mode précédent rétabli");
    r.put("/sys/class/power_supply/AC/online", "1");
    r.put("/sys/class/power_supply/BAT0/status", "Charging");
    std::tie(code, res) = r.perf({"auto", "on"});
    check(res.value("mode").toString() == "balanced" && res.value("reason").toString() == "secteur", "secteur branché → Équilibré");
    std::tie(code, res) = r.perf({"auto", "low=99"});
    check(code == 1, "seuil de batterie hors limites refusé");
    std::tie(code, res) = r.perf({"reset"});
    check(code == 0 && res.value("mode").toString() == "balanced" && !r.exists("/home/.config/nebula/perf.json"),
          "Rétablir les réglages par défaut");
}

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
#ifdef Q_OS_UNIX
    // En root, l'outil système ignore NEBULA_ROOT (sécurité) : il écrirait dans le vrai /sys.
    if (geteuid() == 0) {
        std::fputs("perf-tests : à lancer sans root, par exemple :\n"
                   "  setpriv --reuid=65534 --regid=65534 --clear-groups ./perf-tests\n", stderr);
        return 2;
    }
#endif
    const QString dir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    g_cli = dir + "/nebula-perf.exe";
    g_helper = dir + "/nebula-perfmode-helper.exe";
#else
    g_cli = dir + "/nebula-perf";
    g_helper = dir + "/nebula-perfmode-helper";
#endif
    profiles();
    systemPart();
    sessionPart();
    const QByteArray end = QStringLiteral("\n%1 vérification(s), %2 échec(s)\n").arg(g_count).arg(g_fails.size()).toUtf8();
    std::fwrite(end.constData(), 1, size_t(end.size()), stdout);
    return g_fails.isEmpty() ? 0 : 1;
}
