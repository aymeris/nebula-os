// Déploiement sur plusieurs PC : une clé USB (FAT/exFAT) contient un dossier « nebula-deploy » avec
//   deploy.conf          — compte proposé et fuseau horaire (préremplis dans l'installateur Calamares)
//   apps.nebula-apps     — applications à installer au premier démarrage (facultatif)
//   theme.nebula-theme   — apparence à appliquer au premier démarrage (facultatif)
// Ce module (Qt Core seulement) est partagé par Nébula Store et nebula-system : une seule validation.
#pragma once
#include <QByteArray>
#include <QString>

namespace Deploy {

inline constexpr const char* kDir = "nebula-deploy";
inline constexpr qint64 kMaxFile = 1024 * 1024;  // 1 Mio par fichier, au-delà : refusé

struct Config {
    QString fullName;    // nom affiché du compte (ex. « Élève »)
    QString login;       // identifiant (ex. « eleve »)
    bool editable = true;  // l'installateur laisse-t-il modifier ces deux champs ?
    QString zone;        // fuseau horaire (ex. « Europe/Paris »)
};

bool validLogin(const QString& v);
bool validFullName(const QString& v);
// Fuseau de la forme Région/Ville, existant dans zoneinfoRoot (vide = pas de vérification du fichier)
bool validZone(const QString& v, const QString& zoneinfoRoot = QStringLiteral("/usr/share/zoneinfo"));

QByteArray toConf(const Config& c);
// Lecture stricte : clés connues seulement, chaque valeur validée. Faux + message si invalide.
bool parseConf(const QByteArray& data, Config* out, QString* error, const QString& zoneinfoRoot = QStringLiteral("/usr/share/zoneinfo"));

// users.conf de Calamares + bloc « presets » (vide si users.conf a déjà des presets)
QByteArray withUserPresets(const QByteArray& usersConf, const Config& c);
// locale.conf de Calamares avec region / zone remplacées (ou ajoutées)
QByteArray withZone(const QByteArray& localeConf, const Config& c);

}  // namespace Deploy
