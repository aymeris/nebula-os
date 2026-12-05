// Index des réglages pour la recherche globale : on cherche avec ses propres mots
// (« batterie », « lag », « lent », « flou », « ventilateur »…) et on arrive sur la bonne carte.
#pragma once
#include <QList>
#include <QString>

struct SettingEntry {
    QString title;     // titre affiché (et titre de la carte visée)
    QString hint;      // explication en langage courant
    QString page;      // page du store : perf, customize, tools, drivers
    QString anchor;    // titre de la carte (SettingsCard) ; vide = haut de la page
    QString icon;
    QString keywords;  // synonymes et mots du quotidien
};

const QList<SettingEntry>& settingsIndex();
// Sans accents, en minuscules, ponctuation remplacée par des espaces.
QString normalizeForSearch(const QString& text);
// Réglages correspondant à la recherche, les plus pertinents d'abord.
QList<SettingEntry> searchSettings(const QString& query, int max = 6);
