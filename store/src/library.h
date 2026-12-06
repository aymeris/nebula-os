// Ce que le store retient pour vous, dans ~/.local/share/nebula (tout est effaçable) :
// historique des installations, liste de souhaits, export / import de la liste d'apps,
// place prise par les données d'une app, et quelques préférences du store.
#pragma once
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <functional>

namespace Library {

QString dataDir();  // ~/.local/share/nebula (créé à la demande)

// ── Historique (installations, retraits, mises à jour) ──
struct Event {
    QDateTime when;
    QString kind;  // install | remove | update
    QString appId, name;
};
void logEvent(const QString& kind, const QString& appId, const QString& name);
QList<Event> history();  // du plus récent au plus ancien (500 au plus)
void clearHistory();

// ── Liste de souhaits ──
QMap<QString, QString> wishlist();  // app_id -> nom
bool wished(const QString& appId);
void setWished(const QString& appId, const QString& name, bool on);

// ── Export / import de la liste d'apps (.nebula-apps : JSON, identifiants Flathub vérifiés) ──
bool exportApps(const QString& path, const QMap<QString, QString>& apps, QString* error);
QMap<QString, QString> importApps(const QString& path, QString* error);

// ── Données d'une app Flatpak (~/.var/app/<id>) ──
QString appDataDir(const QString& appId);
// Taille calculée dans un fil à part (jamais l'interface) ; cb reçoit -1 si le dossier n'existe pas.
void dataSize(const QString& appId, QObject* ctx, std::function<void(qint64)> cb);
bool clearData(const QString& appId);
QString humanSize(qint64 bytes);

// ── Préférences du store ──
bool ratingsEnabled();  // notes publiques ODRS : rien n'est demandé tant que ce n'est pas activé
void setRatingsEnabled(bool on);
// Heure des mises à jour automatiques des applications : -1 = au démarrage puis chaque jour
int updateHour();
bool setUpdateHour(int hour);
// .deb et AppImage ouverts par Nébula Store (double-clic dans l'explorateur)
// Notification « redémarrage nécessaire » (noyau ou système mis à jour)
bool rebootNotify();
void setRebootNotify(bool on);
// Vrai si un redémarrage est nécessaire ; « why » reçoit la raison. root = faux système (tests).
bool rebootNeeded(QString* why = nullptr, const QString& root = {}, const QString& runningKernel = {});
// Rapport de plantage : notification opt-in (désactivée par défaut), rien n'est envoyé
bool crashNotify();
void setCrashNotify(bool on);
qint64 crashSince();  // secondes depuis 1970 : plantages plus récents seulement
void setCrashSince(qint64 secs);
// Programmes de l'utilisateur « uid » d'après « coredumpctl --json=short list » (noms, sans doublon)
QStringList parseCrashes(const QByteArray& json, uint uid);
uint currentUid();
bool fileAssociations();
bool setFileAssociations(bool on);

}  // namespace Library
