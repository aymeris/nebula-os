// Personnalisation du bureau KDE Plasma : réglages, presets et application en direct.
// Tout passe par les outils officiels de Plasma (kwriteconfig6, plasma-apply-*, D-Bus),
// sans droits administrateur. En mode démo, les commandes sont seulement affichées.
#pragma once
#include <QDateTime>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

struct Preset;
struct ThemePack;

struct Wallpaper {
    QString id, name, path, thumb;
};
QList<Wallpaper> listWallpapers();
QString wallpaperPath(const QString& id);
// Valide une valeur de réglage (liste blanche) ; QVariant invalide si la clé est inconnue.
QVariant sanitizeSetting(const QString& key, const QVariant& value);
// Raccourci clavier : forme canonique (« Meta+E »), "" pour aucun ; ok=false si refusé
// (touche inconnue, plusieurs touches, lettre seule qui bloquerait la saisie…).
QString canonicalShortcut(const QString& text, bool* ok = nullptr);

class Desktop : public QObject {
    Q_OBJECT
public:
    explicit Desktop(bool demo, QObject* parent = nullptr);
    bool demo() const { return m_demo; }
    QVariant get(const QString& key) const;
    QString str(const QString& key) const { return get(key).toString(); }
    const QVariantMap& settings() const { return m_settings; }

    void set(const QString& key, const QVariant& value, bool apply = true);
    void applyPreset(const Preset& preset);
    void applyPack(const ThemePack& pack);
    void applyAll(const QString& message = QStringLiteral("Tous les réglages ont été appliqués"));
    void reset();
    void resetShortcuts();
    // Mode sombre automatique et fond au fil de la journée : appliqués si l'heure le demande
    // (appelé chaque minute par l'icône des réglages rapides, et à chaque changement de réglage)
    void evaluateAuto(const QDateTime& now);
    void reload();  // relit les réglages (modifiés par une autre fenêtre du store)
    bool exportTo(const QString& path) const;
    bool importFrom(const QString& path);
    void openKcm(const QString& kcm);
    QList<QStringList> commands(const QString& key) const;
    // Hyprland : hyprctl ne garde un réglage que jusqu'à la fin de la session ; le store et l'icône des
    // réglages rapides réappliquent donc les fenêtres gélatineuses à leur démarrage (si elles sont activées)
    void applyHyprland();
    bool hyprland() const { return m_hypr; }

signals:
    void changed(const QString& key, const QVariant& value);
    void message(const QString& text, bool ok);

private:
    void save() const;
    void run(QList<QStringList> cmds, const QString& message);
    void next();
    QStringList kw(const QString& file, const QStringList& groups, const QString& key, const QString& value) const;
    QList<QStringList> effect(const QString& name, bool on) const;
    QList<QStringList> plasmaCommands(const QString& key) const;
    QList<QStringList> hyprCommands(const QString& key) const;
    QStringList soundPreview() const;

    bool m_demo;
    bool m_hypr = false;         // session Hyprland avec hyprctl
    bool m_plasmaTools = false;  // kwriteconfig6 installé (réglages de Plasma)
    QVariantMap m_settings;
    QString m_kwrite;
    struct Item { QStringList cmd; QString msg; };
    QList<Item> m_queue;
    bool m_running = false;
};
