// Catalogue de Nébula Store : applications, packs, outils, icônes et réglages.
#pragma once
#include <QHash>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

struct Category {
    QString id, name, icon, color1, color2;
};

struct App {
    QString id, name, summary, category;
    bool featured = false;
};

struct Pack {
    QString id, name, summary, icon, color1, color2;
    QStringList apps;
    QString tool;  // action nebula-helper à lancer en plus (root)
};

struct Tool {
    QString id, name, summary, icon, color1, color2;
    QString group;   // system | drivers | gaming | software
    QString action;  // action pour /usr/libexec/nebula-helper (root)
    QString shell;   // commande utilisateur (sh -c …), sans root
    bool liveOnly = false;
};

struct Choice {
    QVariant value;
    QString label;
};

struct Speed {
    QString name;
    double factor;
};

struct LayoutInfo {
    QString id, name, description;
};

struct Preset {
    QString id, name, accent, mode, wallpaper, icons;
};

// Pack de personnalisation : une direction artistique complète (couleurs, matière, fond,
// disposition, animations, flou, police…) appliquée en un clic depuis « Personnaliser ».
struct ThemePack {
    QString id, name, tagline, badge, color1, color2;
    QStringList features;   // ce que le pack change, affiché sur la carte
    QVariantMap settings;   // réglages appliqués (validés comme tous les autres)
};

// Raccourci clavier global modifiable depuis « Personnaliser » (appliqué via KGlobalAccel / D-Bus).
struct ShortcutDef {
    QString id, label, component, action, componentName, actionName, def;
};
const QVector<ShortcutDef>& shortcutDefs();
const QVector<Choice>& switchers();

const QVector<ThemePack>& themePacks();
inline const ThemePack* findThemePack(const QString& id) {
    for (const auto& p : themePacks())
        if (p.id == id) return &p;
    return nullptr;
}
const QVector<Choice>& materials();

const QVector<Category>& categories();
const QVector<App>& apps();
const QVector<Pack>& packs();
const QVector<Tool>& tools();
const QHash<QString, QString>& iconPaths();

const QVector<Choice>& openEffects();
const QVector<Choice>& minimizeEffects();
const QVector<Choice>& desktopEffects();
const QVector<Choice>& iconThemes();
const QVector<Choice>& cursors();
const QVector<Speed>& speeds();
const QStringList& accents();
const QStringList& fonts();
const QVector<LayoutInfo>& layouts();
const QVector<Preset>& presets();
const QVector<QPair<QString, QString>>& kcms();
const QHash<QString, QString>& settingMessages();
const QHash<QString, QString>& toggleEffects();
QVariantMap defaultSettings();

// Aides de recherche
inline const App* findApp(const QString& id) {
    for (const auto& a : apps())
        if (a.id == id) return &a;
    return nullptr;
}
inline const Category* findCategory(const QString& id) {
    for (const auto& c : categories())
        if (c.id == id) return &c;
    return nullptr;
}
inline const Tool* findTool(const QString& id) {
    for (const auto& t : tools())
        if (t.id == id) return &t;
    return nullptr;
}
