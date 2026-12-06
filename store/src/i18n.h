// Langue de Nébula Store. Le texte source est le français ; l'anglais vient de i18n/en.json
// (objet JSON « phrase française » → « English sentence », intégré au programme).
//   L("Texte")          → traduction (ou le texte tel quel s'il n'est pas traduit, ou si la langue est le français)
//   L("%1 appli(s)").arg(n) : traduire le modèle AVANT .arg()
// En anglais, un filtre applique aussi la traduction aux étiquettes, boutons, cases, champs et titres
// de fenêtre créés directement (QLabel("…"), QCheckBox("…")…), à leur première apparition.
#pragma once
#include <QByteArray>
#include <QHash>
#include <QString>

namespace I18n {

QString setting();                    // choix enregistré : "system" (par défaut), "fr" ou "en"
void setSetting(const QString& lang);  // appliqué au prochain démarrage du store
QString active();                     // langue utilisée : "fr" ou "en"
QString systemLanguage();             // "fr" si le système est en français, sinon "en"
void init();                          // au démarrage (NEBULA_LANG=fr|en force la langue, pour les tests)
bool load(const QByteArray& json);    // dictionnaire (tests) ; faux si le JSON est invalide
const QHash<QString, QString>& dict();
void installFilter();                 // traduction automatique des widgets simples (anglais seulement)

}  // namespace I18n

QString L(const QString& fr);
inline QString L(const char* fr) { return L(QString::fromUtf8(fr)); }
