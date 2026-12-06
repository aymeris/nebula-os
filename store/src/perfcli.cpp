// nebula-perf — modes de performance de Nébula OS (côté utilisateur, sans root).
//
// La partie système (processeur, turbo, PCIe, carte graphique, disques) passe par
// /usr/libexec/nebula-perfmode-helper via pkexec ; la partie visuelle (flou, animations,
// ombres, fréquence d'écran, indexation, mise en veille de l'écran) est faite ici.
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLockFile>
#include <QProcess>
#include <QThread>
#include <cstdio>

#include "clitr.h"  // messages en anglais : T("…"), dictionnaire /usr/share/nebula/i18n/cli-en.json
#include "perfcore.h"

using namespace perf;

static QString TQ(const char* fr) { return QString::fromUtf8(T(fr)); }
// Texte venu de perfcore (partagé avec le store, donc en français) : traduit à l'affichage s'il est connu.
static QString TD(const QString& fr) {
    const QByteArray u = fr.toUtf8();
    return QString::fromUtf8(T(u.constData()));
}

static const char* const USAGE =
    T("nebula-perf                         état actuel, en clair\n"
    "nebula-perf set <mode>              ultra-eco | eco | balanced | performance | quality | custom\n"
    "nebula-perf custom clé=valeur…      règle et applique le profil Personnalisé\n"
    "nebula-perf auto on|off [battery=eco ac=balanced low=20 lowmode=ultra-eco game=performance games=on]\n"
    "nebula-perf reset                   Équilibré + bascules automatiques d'origine\n"
    "nebula-perf status --json           état, capacités du PC et mesures\n"
    "nebula-perf list --json             les modes\n"
    "nebula-perf daemon                  bascules automatiques (lancé à la connexion)\n"
    "nebula-perf game-start | game-end   appelés par GameMode au lancement / à la fin d'un jeu\n");

// Erreur expliquée à l'utilisateur, avec la marche à suivre.
struct Problem {
    QString text;
};

static void print(const QString& s, FILE* to = stdout) {
    const QByteArray data = s.toUtf8() + '\n';
    std::fwrite(data.constData(), 1, size_t(data.size()), to);
    std::fflush(to);
}

static QString compact(const QJsonObject& o) { return QString::fromUtf8(QJsonDocument(o).toJson(QJsonDocument::Compact)); }

class Perf {
public:
    Perf() : m_env(Env::current()), m_runner(m_env.dry) {}

    const Database& db() {
        if (!m_loaded) {
            QString err;
            if (!m_db.load(m_env.modesFile, &err)) throw Problem{TD(err)};
            m_loaded = true;
        }
        return m_db;
    }

    const QJsonObject& caps() {
        if (m_caps.isEmpty()) m_caps = capabilities(m_env.root);
        return m_caps;
    }

    QJsonObject profileOf(const UserConfig& cfg, const QString& id) {
        const QJsonObject p = db().profile(id, cfg.custom);
        if (p.isEmpty())
            throw Problem{TQ("Mode inconnu : « %1 ». Modes possibles : %2.").arg(id.left(40), db().ids().join(", "))};
        return p;
    }

    // Partie root, via pkexec. Rien n'est relancé si le système est déjà dans ce mode.
    QJsonObject applySystemPart(const QString& id, const QJsonObject& prof) {
        const QJsonObject sys = prof.value("system").toObject();
        const QJsonObject current = loadJson(m_env.systemState);
        if (current.value("system").toObject() == sys && current.value("mode").toString() == id) return {{"ok", true}};
        QStringList args = {"apply", id};
        if (id == "custom")
            args << "cpu=" + sys.value("cpu").toString() << QString("turbo=") + (sys.value("turbo").toBool() ? "on" : "off")
                 << "aspm=" + sys.value("aspm").toString() << "gpu=" + sys.value("gpu").toString()
                 << "disk=" + sys.value("disk").toString() << "writeback=" + QString::number(sys.value("writeback").toInt());
        const QString override = qEnvironmentVariable("NEBULA_PERF_HELPER");  // tests : outil lancé sans pkexec
        QString program;
        if (!override.isEmpty()) {
            program = override;
        } else if (!QFileInfo::exists(HELPER)) {
            return {{"ok", true}, {"notes", QJsonArray{T("Partie système absente : seuls les effets changent")}}};
        } else {
            program = "pkexec";
            args.prepend(HELPER);
            if (m_env.dry) {
                m_runner.run(QStringList{program} + args);
                return {{"ok", true}};
            }
        }
        QProcess p;
        p.start(program, args);
        if (!p.waitForStarted(5000) || !p.waitForFinished(60000)) {
            p.kill();
            throw Problem{T("Impossible de joindre l'outil système des modes de performance. Redémarrez la session, "
                          "puis réessayez.")};
        }
        const QByteArray out = p.readAllStandardOutput().trimmed();
        if ((p.exitCode() == 126 || p.exitCode() == 127) && out.isEmpty())
            throw Problem{T("Autorisation refusée par le système. Ouvrez une session locale (pas à distance) "
                          "puis réessayez.")};
        const QJsonObject res = QJsonDocument::fromJson(out.split('\n').last()).object();
        if (res.isEmpty()) throw Problem{T("L'outil système a répondu de façon inattendue ; rien n'a été modifié.")};
        if (!res.value("ok").toBool())
            throw Problem{TD(res.value("error").toString(TQ("Le système a refusé ce mode ; rien n'a été modifié.")))};
        return res;
    }

    QJsonObject applyMode(const QString& id, const QString& reason, const UserConfig& cfg, bool notify = false) {
        const QJsonObject prof = profileOf(cfg, id);
        QDir().mkpath(cacheDir());
        QJsonObject sysres;
        QStringList done, notes;
        {
            QLockFile lock(cacheDir() + "/perf.lock");
            lock.setStaleLockTime(120000);
            lock.tryLock(90000);  // un autre nebula-perf applique un mode : on attend son tour
            sysres = applySystemPart(id, prof);
            done = applySession(prof.value("session").toObject(), caps(), m_env.storeSettings, m_runner, &notes);
            QJsonObject state = loadJson(m_env.state);
            state.insert("active", id);
            state.insert("reason", reason);
            state.insert("time", QDateTime::currentSecsSinceEpoch());
            saveJson(m_env.state, state);
        }
        if (notify && !m_env.dry)
            m_runner.run({"notify-send", "-a", "Nébula OS", "-i", "nebula-logo", "-t", "4000",
                          T("Mode ") + TD(prof.value("name").toString()), TQ("Activé automatiquement (%1).").arg(TD(reason))});
        QJsonArray applied = sysres.value("applied").toArray(), allNotes = sysres.value("notes").toArray();
        for (const QString& d : done) applied << d;
        for (const QString& n : notes) allNotes << n;
        return {{"ok", true}, {"mode", id}, {"reason", reason}, {"applied", applied}, {"notes", allNotes}};
    }

    QJsonObject cmdSet(const QString& id) {
        UserConfig cfg = loadConfig(db(), m_env.config);
        profileOf(cfg, id);  // vérifie le nom
        const Power power = powerInfo(m_env.root);
        QJsonObject state = loadJson(m_env.state);
        cfg.mode = id;
        if (cfg.autoRules.value("enabled").toBool() && power.battery) {
            // le choix est retenu pour la source d'alimentation actuelle
            if (power.ac) {
                cfg.autoRules.insert("ac_mode", id);
            } else if (power.percent >= 0 && power.percent <= cfg.autoRules.value("low_threshold").toInt()) {
                state.insert("low_dismissed", true);  // l'utilisateur a choisi : on ne l'écrase pas
                saveJson(m_env.state, state);
            } else {
                cfg.autoRules.insert("battery_mode", id);
            }
        }
        saveConfig(cfg, m_env.config);
        return applyMode(id, "manuel", cfg);
    }

    QJsonObject cmdCustom(const QStringList& pairs) {
        UserConfig cfg = loadConfig(db(), m_env.config);
        static const QStringList ranges = {"writeback", "animation", "dim", "screen_off"};
        for (const QString& pair : pairs) {
            const int eq = pair.indexOf('=');
            if (eq <= 0) throw Problem{T("Attendu clé=valeur, par exemple « effects=light ».")};
            const QString k = pair.left(eq), v = pair.mid(eq + 1);
            if (!SYSTEM_KEYS.contains(k) && !SESSION_KEYS.contains(k))
                throw Problem{TQ("Réglage inconnu : « %1 ».").arg(k.left(40))};
            QJsonValue val;
            if (v == "on" || v == "true" || v == "off" || v == "false") {
                val = v == "on" || v == "true";
            } else if (ranges.contains(k) && v != "user") {
                bool ok = false;
                const double d = k == "animation" ? v.toDouble(&ok) : double(v.toInt(&ok));
                if (!ok) throw Problem{TQ("« %1 » attend un nombre.").arg(k)};
                val = d;
            } else {
                val = v;
            }
            if (!db().valid(k, val)) throw Problem{TQ("Valeur refusée pour « %1 » : %2.").arg(k, v.left(40))};
            cfg.custom.insert(k, val);
        }
        cfg.mode = "custom";
        saveConfig(cfg, m_env.config);
        return cmdSet("custom");
    }

    QJsonObject cmdAuto(const QStringList& args) {
        UserConfig cfg = loadConfig(db(), m_env.config);
        const QStringList ids = db().ids();
        static const QHash<QString, QString> keys = {
            {"battery", "battery_mode"}, {"ac", "ac_mode"}, {"lowmode", "low_mode"}, {"game", "game_mode"}};
        for (const QString& a : args) {
            if (a == "on" || a == "off") {
                cfg.autoRules.insert("enabled", a == "on");
                continue;
            }
            const QString k = a.section('=', 0, 0), v = a.section('=', 1);
            bool num = false;
            const int n = v.toInt(&num);
            if (keys.contains(k)) {
                if (!ids.contains(v)) throw Problem{TQ("Mode inconnu : « %1 ».").arg(v.left(40))};
                cfg.autoRules.insert(keys.value(k), v);
            } else if (k == "low" && num && n >= 5 && n <= 50) {
                cfg.autoRules.insert("low_threshold", n);
            } else if (k == "games" && (v == "on" || v == "off")) {
                cfg.autoRules.insert("games", v == "on");
            } else {
                throw Problem{TQ("Réglage automatique invalide : « %1 ».").arg(a.left(40))};
            }
        }
        saveConfig(cfg, m_env.config);
        const auto [mode, reason] = targetMode(cfg, powerInfo(m_env.root), loadJson(m_env.state),
                                               gameRunning(m_env.root, m_env.gameFlag));
        return applyMode(mode, reason, cfg);
    }

    QJsonObject cmdReset() {
        const Database& d = db();
        QFile::remove(m_env.config);
        saveJson(m_env.state, {});
        return applyMode(d.defaultId(), "manuel", loadConfig(d, m_env.config));
    }

    QJsonObject cmdGame(bool start) {
        QDir().mkpath(cacheDir());
        if (start) {
            QFile f(m_env.gameFlag);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(QByteArray::number(QDateTime::currentSecsSinceEpoch()));
        } else {
            QFile::remove(m_env.gameFlag);
        }
        const UserConfig cfg = loadConfig(db(), m_env.config);
        const auto [mode, reason] = targetMode(cfg, powerInfo(m_env.root), loadJson(m_env.state),
                                               gameRunning(m_env.root, m_env.gameFlag));
        QJsonObject res = applyMode(mode, reason, cfg);
        if (!m_env.dry)
            m_runner.run({"notify-send", "-a", "GameMode", "-i", "applications-games", "-t", "3000",
                          start ? T("Mode jeu activé") : T("Mode jeu terminé"),
                          T("Mode de performance : ") + TD(profileOf(cfg, mode).value("name").toString())});
        return res;
    }

    int daemon() {
        QDir().mkpath(cacheDir());
        QLockFile guard(cacheDir() + "/perf-daemon.lock");
        guard.setStaleLockTime(0);  // verrou d'un démon mort : repris
        if (!guard.tryLock(0)) return 0;  // déjà lancé
        bool ok = false;
        const double wait = qEnvironmentVariable("NEBULA_SLEEP").toDouble(&ok);
        QThread::msleep(ulong((ok ? wait : 6.0) * 1000));  // laisse KWin et Plasma démarrer
        bool first = true;
        for (;;) {
            try {
                const UserConfig cfg = loadConfig(db(), m_env.config);
                QJsonObject state = loadJson(m_env.state);
                const Power power = powerInfo(m_env.root);
                if ((power.ac || power.percent > cfg.autoRules.value("low_threshold").toInt() + 5) &&
                    state.contains("low_dismissed")) {
                    state.remove("low_dismissed");
                    saveJson(m_env.state, state);
                }
                const auto [mode, reason] = targetMode(cfg, power, state, gameRunning(m_env.root, m_env.gameFlag));
                if (first || mode != state.value("active").toString())
                    applyMode(mode, reason, cfg, !first && reason != "manuel");
                first = false;
            } catch (const Problem& e) {
                print("nebula-perf : " + e.text, stderr);
            }
            m_caps = {};  // écran ou carte branchés entre-temps
            QThread::sleep(15);
        }
    }

    QString human(const QJsonObject& st) {
        const QJsonObject m = st.value("metrics").toObject(), a = st.value("auto").toObject();
        QStringList lines = {TQ("Mode actif : %1 (%2)").arg(TD(st.value("name").toString()), TD(st.value("reason").toString()))};
        if (a.value("enabled").toBool() && st.value("capabilities").toObject().value("battery").toBool())
            lines << TQ("Bascule automatique : batterie → %1, secteur → %2, sous %3 % → %4")
                         .arg(a.value("battery_mode").toString(), a.value("ac_mode").toString())
                         .arg(a.value("low_threshold").toInt())
                         .arg(a.value("low_mode").toString());
        QStringList vals;
        auto num = [&](const char* key) { return m.value(key).toVariant().toString(); };
        if (!m.value("cpu").isNull()) vals << T("processeur ") + num("cpu") + " %";
        if (!m.value("ram").isNull()) vals << T("mémoire ") + num("ram") + " %";
        if (!m.value("gpu").isNull()) vals << T("carte graphique ") + num("gpu") + " %";
        if (!m.value("power_w").isNull()) vals << num("power_w") + " W";
        if (!m.value("percent").isNull()) vals << T("batterie ") + num("percent") + " %";
        const int rem = m.value("remaining_min").toInt();
        if (rem > 0) vals << TQ("autonomie %1 h %2").arg(rem / 60).arg(rem % 60, 2, 10, QChar('0'));
        lines << T("Mesures : ") + (vals.isEmpty() ? TQ("indisponibles") : vals.join(", "));
        for (const QJsonValue& n : st.value("capabilities").toObject().value("notes").toArray()) lines << T("Note : ") + TD(n.toString());
        return lines.join('\n');
    }

    int main(QStringList argv) {
        const bool asJson = argv.removeAll("--json") > 0;
        const QString cmd = argv.value(0, "status");
        try {
            if (cmd == "-h" || cmd == "--help" || cmd == "aide") {
                print(QString::fromUtf8(USAGE).trimmed());
                return 0;
            }
            if (cmd == "status") {
                CpuMeter cpu;
                const QJsonObject st = status(db(), m_env, cpu, caps());
                print(asJson ? compact(st) : human(st));
                return 0;
            }
            if (cmd == "list") {
                QJsonArray modes;
                for (const QJsonObject& m : db().modes()) modes << m;
                const auto [rec, kind] = recommended(caps(), m_env.root);
                print(compact({{"modes", modes},
                               {"custom", db().profile("custom", loadConfig(db(), m_env.config).custom)},
                               {"recommended", rec},
                               {"machine", kind}}));
                return 0;
            }
            if (cmd == "daemon") return daemon();
            QJsonObject res;
            if (cmd == "set" && argv.size() == 2) res = cmdSet(argv[1]);
            else if (cmd == "custom" && argv.size() >= 2) res = cmdCustom(argv.mid(1));
            else if (cmd == "auto") res = cmdAuto(argv.mid(1));
            else if (cmd == "reset") res = cmdReset();
            else if (cmd == "game-start" || cmd == "game-end") res = cmdGame(cmd == "game-start");
            else {
                print(QString::fromUtf8(USAGE).trimmed(), stderr);
                return 2;
            }
            if (m_env.dry) {
                QJsonArray cmds;
                for (const QStringList& c : m_runner.log()) cmds << QJsonArray::fromStringList(c);
                res.insert("commands", cmds);
            }
            if (asJson) {
                print(compact(res));
            } else {
                QStringList lines = {T("✓ Mode ") + res.value("mode").toString() + T(" activé")};
                for (const char* key : {"applied", "notes"})
                    for (const QJsonValue& v : res.value(key).toArray()) lines << "  · " + TD(v.toString());
                print(lines.join('\n'));
            }
            return 0;
        } catch (const Problem& e) {
            if (asJson) print(compact({{"ok", false}, {"error", e.text}}));
            else print("nebula-perf : " + e.text, stderr);
            return 1;
        }
    }

private:
    Env m_env;
    Runner m_runner;
    Database m_db;
    bool m_loaded = false;
    QJsonObject m_caps;
};

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QStringList args = app.arguments();
    args.removeFirst();
    return Perf().main(args);
}
