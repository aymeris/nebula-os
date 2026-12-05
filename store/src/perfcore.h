// Moteur des modes de performance de Nébula OS (C++ / Qt Core, sans interface graphique).
//
// Partagé par trois programmes :
//   * nebula-perfmode-helper (root, via pkexec + polkit) : partie système (processeur, turbo, PCIe,
//     carte graphique, disques) ; uniquement des valeurs de la liste blanche, aucune commande shell ;
//   * nebula-perf (utilisateur) : effets visuels, fréquence d'écran, bascules automatiques, mesures ;
//   * nebula-store : page « Performance & Batterie » et réglages rapides de la barre.
// Les profils sont décrits dans /usr/share/nebula/perf-modes.json (lisible et documenté).
#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>

namespace perf {

extern const QStringList SYSTEM_KEYS;   // cpu turbo aspm gpu disk writeback
extern const QStringList SESSION_KEYS;  // effects animation refresh shadows indexing dim screen_off tearing
extern const char* const HELPER;        // /usr/libexec/nebula-perfmode-helper

// Racine des faux /sys et /proc (tests). privileged=true : ignorée si le programme tourne en root.
QString rootPrefix(bool privileged);
QString readText(const QString& path);  // contenu sans espaces de fin ; QString() si illisible
QJsonObject loadJson(const QString& path);
bool saveJson(const QString& path, const QJsonObject& obj, bool worldReadable = false);
QString configDir();
QString cacheDir();

// Chemins utilisés côté utilisateur (NEBULA_ROOT et NEBULA_PERF_DRYRUN pour les tests).
struct Env {
    QString root, modesFile, systemState, config, storeSettings, state, gameFlag, cpuCache;
    bool dry = false;
    static Env current();
};

// ─────────────────────────────────────────────────────────────── profils
class Database {
public:
    bool load(const QString& file, QString* error = nullptr);
    QList<QJsonObject> modes() const { return m_modes; }
    QJsonObject mode(const QString& id) const;  // vide si inconnu (hors « custom »)
    QJsonObject customDef() const { return m_custom; }
    QJsonObject allowed() const { return m_allowed; }
    QJsonObject autoDefaults() const { return m_autoDefaults; }
    QString defaultId() const { return m_default; }
    QStringList ids() const;  // 5 paliers + custom
    bool valid(const QString& key, const QJsonValue& value) const;
    // Profil complet (system, session, gauges…) ; pour « custom », les valeurs perso sur la base.
    QJsonObject profile(const QString& id, const QJsonObject& custom) const;
    static QJsonObject gaugesFor(const QJsonObject& system, const QJsonObject& session);

private:
    QList<QJsonObject> m_modes;
    QJsonObject m_custom, m_allowed, m_autoDefaults;
    QString m_default = QStringLiteral("balanced");
};

// ─────────────────────────────────────────────────────────────── matériel et mesures
struct Power {
    bool battery = false, ac = true, charging = false;
    int percent = -1, remainingMin = -1;
    double watts = -1;
    QJsonObject toJson() const;
};
Power powerInfo(const QString& root);
QString virtualization(const QString& root);
QStringList gpus(const QString& root);
double ramPercent(const QString& root);     // -1 si inconnu
int gpuPercent(const QString& root);        // -1 si inconnu
int ramMegabytes(const QString& root);

// Charge du processeur entre deux mesures (mémorisée dans un fichier pour la ligne de commande).
class CpuMeter {
public:
    double percent(const QString& root, const QString& cacheFile = {});

private:
    qint64 m_total = -1, m_idle = -1;
};

QJsonObject capabilities(const QString& root);
QPair<QString, QString> recommended(const QJsonObject& caps, const QString& root);  // mode, type de PC

// ─────────────────────────────────────────────────────────────── choix de l'utilisateur
struct UserConfig {
    QString mode;
    QJsonObject autoRules, custom;
};
UserConfig loadConfig(const Database& db, const QString& path);
void saveConfig(const UserConfig& cfg, const QString& path);
bool gameRunning(const QString& root, const QString& flagFile);
// Mode à appliquer maintenant et sa raison (manuel, batterie, batterie faible, secteur, jeu).
QPair<QString, QString> targetMode(const UserConfig& cfg, const Power& power, const QJsonObject& state, bool game);

// État complet (mode, raison, bascules, capacités, mesures) : « nebula-perf status --json » et le store.
// cpuCache vide (Env) : la charge est mesurée en mémoire entre deux appels.
QJsonObject status(const Database& db, const Env& env, CpuMeter& cpu, const QJsonObject& caps);

// ─────────────────────────────────────────────────────────────── commandes de la session
class Runner {
public:
    explicit Runner(bool dry) : m_dry(dry) {}
    bool run(const QStringList& cmd, QString* out = nullptr, int timeoutMs = 20000);
    bool dry() const { return m_dry; }
    const QList<QStringList>& log() const { return m_log; }

private:
    bool m_dry;
    QList<QStringList> m_log;
};

// Effets visuels, animations, ombres, fréquence d'écran, indexation, veille de l'écran.
QStringList applySession(const QJsonObject& session, const QJsonObject& caps, const QString& storeSettings,
                         Runner& runner, QStringList* notes);

// ─────────────────────────────────────────────────────────────── partie système (root)
struct SystemResult {
    bool ok = true;
    QString error;
    QStringList applied, notes;
};
bool validateSystem(const QJsonObject& values, const QJsonObject& allowed, QJsonObject* out, QString* error);
bool parseCustomSystem(const QStringList& args, const QJsonObject& allowed, const QJsonObject& base,
                       QJsonObject* out, QString* error);
SystemResult applySystem(const QJsonObject& system, const QString& root);
QJsonObject systemCapabilities(const QString& root);

}  // namespace perf
