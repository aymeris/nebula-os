// Moteur de Nébula Store : file d'opérations Flatpak / outils système, API Flathub, matériel.
// Sans la commande `flatpak` (développement sous Windows/macOS), le backend passe en « mode démo ».
#pragma once
#include <QHash>
#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPixmap>
#include <QPointer>
#include <QSet>
#include <QStringList>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QProcess;
struct Tool;
struct Pack;

bool isLiveSession();
// Identifiant Flatpak valide (forme « org.exemple.Appli ») : protège des injections.
bool isValidAppId(const QString& id);

// ── Matériel ─────────────────────────────────────────────────────────
struct Device {
    QString kind, vendor, name, full, driver, deviceId;
    bool rdna4 = false;
};
struct CpuInfo {
    QString model, driver, profile;
    int threads = 0;
};
struct Hardware {
    QList<Device> devices;
    CpuInfo cpu;
    QString kernel, mesa;
};
QPair<int, int> versionTuple(const QString& text);

// ── Opérations ───────────────────────────────────────────────────────
class Operation : public QObject {
    Q_OBJECT
public:
    Operation(const QString& kind, const QString& title, const QStringList& argv, const QString& appId = {},
              const QString& icon = {}, QObject* parent = nullptr);
    void addOutput(const QString& text);

    QString kind;   // install | remove | update | tool
    QString title;
    QStringList argv;
    QString appId, icon;
    QString state = QStringLiteral("queued");  // queued | running | done | failed
    int percent = -1;
    QStringList log;

signals:
    void progress(int pct);
    void output(const QString& line);
    void finished(bool ok);
};

class Backend : public QObject {
    Q_OBJECT
public:
    explicit Backend(QObject* parent = nullptr);

    bool demo() const { return m_demo; }
    QString state(const QString& appId) const;
    int progressOf(const QString& appId) const;
    bool busy() const { return m_current || !m_queue.isEmpty(); }
    const QMap<QString, QString>& installed() const { return m_installed; }
    const QStringList& updates() const { return m_updates; }
    // Nouvelle version de Nébula OS dans le dépôt (vide si à jour) et version installée.
    const QString& systemUpdate() const { return m_systemUpdate; }
    const QString& systemVersion() const { return m_systemVersion; }
    int updateCount() const { return int(m_updates.size()) + (m_systemUpdate.isEmpty() ? 0 : 1); }
    int queued() const { return m_queue.size(); }
    Operation* current() const { return m_current; }

    void refresh();
    void refreshInstalled();
    void refreshUpdates();
    // « Vérifier » : relit les mises à jour ; sur Arch, demande aussi des listes fraîches à pacman (root)
    void checkSystemUpdates();
    void detectHardware(QObject* ctx, std::function<void(const Hardware&)> cb);

    void install(const QString& appId, const QString& name);
    void remove(const QString& appId, const QString& name);
    void launch(const QString& appId);
    void updateApps();
    void runTool(const Tool& tool);
    // Retire ce que l'outil a installé (journal /var/lib/nebula/tools/<action>.list)
    void removeTool(const Tool& tool);
    // Outil installé par le store et retirable (vrai aussi en mode démo pour quelques outils)
    bool toolInstalled(const Tool& tool) const;

    // Automatismes du système (interrupteurs de la boîte à outils) — état lu sans root
    struct Automation {
        QString id, title, summary;
    };
    static const QVector<Automation>& automations();
    bool automationAvailable(const QString& id) const;
    bool automationOn(const QString& id) const;
    void setAutomation(const QString& id, bool on);
    // Nettoyage automatique : fréquence (daily | weekly | monthly)
    QString cleanFrequency() const;
    void setCleanFrequency(const QString& f);
    // Limite de charge de la batterie (0 = désactivée) ; masquée si la batterie ne la permet pas
    bool batteryLimitSupported() const;
    int batteryLimit() const;
    void setBatteryLimit(int pct);
    // Point d'accès Wi-Fi (NetworkManager, sans root)
    bool hasWifi() const;
    void setHotspot(bool on, const QString& ssid = {}, const QString& password = {});
    // Contrôle parental : comptes non administrateurs et leurs horaires (« 08-21 », vide = sans limite)
    struct ChildAccount {
        QString user, name, hours;
    };
    QList<ChildAccount> childAccounts() const;
    // Mode console : session « Nébula Console » installée, et proposée au démarrage ?
    bool consoleInstalled() const;
    bool consoleDefault() const;
    void setConsoleDefault(bool console);
    void setChildHours(const QString& user, const QString& hours);
    // Paquets .deb ouverts depuis l'explorateur (installés par le helper, retirables)
    void installDeb(const QString& path);
    void removeDeb(const QString& pkg);
    QStringList debs() const;
    // Copie des applications installées sur une clé USB (installation hors ligne sur un autre PC)
    void copyAppsToUsb(const QString& mountPath, const QStringList& appIds);
    static QStringList usbVolumes();  // clés USB et disques amovibles montés
    bool hotspotOn() const { return m_hotspot; }
    void installPack(const Pack& pack, const QHash<QString, QString>& names);

signals:
    void appStateChanged(const QString& appId);
    void appProgress(const QString& appId, int pct);
    void installedChanged();
    void updatesChanged();
    void operationStarted(Operation* op);
    void operationFinished(Operation* op, bool ok);
    void queueChanged();

private:
    void capture(const QStringList& argv, std::function<void(const QString&)> done);
    void enqueue(Operation* op);
    void next();
    void runProcess(Operation* op);
    void runDemo(Operation* op);
    void finish(Operation* op, bool ok);

    QString m_flatpak;
    bool m_demo = false;
    bool m_remoteReady = false;
    QMap<QString, QString> m_installed;  // app_id -> nom
    QStringList m_updates;
    QSet<QString> m_demoTools{"codecs", "gaming", "wine"};  // mode démo : outils « installés »
    QSet<QString> m_demoAuto{"security-updates", "flatpak-updates", "nebula-repo", "snapshots", "autotune", "firewall"};
    QString m_demoClean = "weekly";
    int m_demoBattery = 0;
    bool m_hotspot = false;
    QStringList m_demoDebs;
    QHash<QString, QString> m_demoParental;
    bool m_demoConsole = false;
    QString m_systemUpdate, m_systemVersion;
    QList<Operation*> m_queue;
    Operation* m_current = nullptr;
};

// ── API Flathub + cache d'icônes ─────────────────────────────────────
struct SearchHit {
    QString id, name, summary, icon;
};

class Flathub : public QObject {
    Q_OBJECT
public:
    explicit Flathub(QObject* parent = nullptr);
    void icon(const QString& appId, QObject* ctx, std::function<void(const QPixmap&)> cb, const QString& url = {});
    void details(const QString& appId, QObject* ctx, std::function<void(const QJsonObject&)> cb);
    void search(const QString& query, QObject* ctx, std::function<void(const QList<SearchHit>&)> cb);
    // Notes publiques ODRS (service de GNOME) : étoiles 1 à 5 + total ; vide si indisponible
    void ratings(const QString& appId, QObject* ctx, std::function<void(const QList<int>&)> cb);
    void image(const QString& url, QObject* ctx, std::function<void(const QPixmap&)> cb);

private:
    void get(const QString& url, std::function<void(const QByteArray&, bool)> done);
    QPixmap localIcon(const QString& appId) const;
    void downloadIcon(const QString& appId, const QString& url);
    void deliverIcon(const QString& appId, const QPixmap& pm);

    QNetworkAccessManager* m_nam;
    QString m_cacheDir;
    QHash<QString, QPixmap> m_icons;
    QHash<QString, QList<QPair<QPointer<QObject>, std::function<void(const QPixmap&)>>>> m_waiters;
    QHash<QString, QJsonObject> m_details;
};
