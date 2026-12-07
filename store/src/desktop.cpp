#include "desktop.h"
#include "i18n.h"

#include <algorithm>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeySequence>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimeZone>

#include "data.h"
#include "daylight.h"
#include "screencolors.h"
#include "session.h"

static QString configPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/nebula/settings.json";
}

// ─────────────────────────────────────────────────────────────── fonds d'écran
static QStringList wallpaperDirs() {
    QStringList dirs = {QDir::homePath() + "/.local/share/wallpapers", "/usr/share/wallpapers"};
    // développement : fonds de l'arborescence live-build, à côté du code source
    QDir d(QCoreApplication::applicationDirPath());
    for (int i = 0; i < 5; ++i) {
        const QString cand = d.absoluteFilePath("livebuild/config/includes.chroot_after_packages/usr/share/wallpapers");
        if (QFileInfo(cand).isDir()) { dirs << cand; break; }
        if (!d.cdUp()) break;
    }
#ifdef NEBULA_DEV_DIR
    dirs << QStringLiteral(NEBULA_DEV_DIR "/livebuild/config/includes.chroot_after_packages/usr/share/wallpapers");
#endif
    QStringList out;
    for (const QString& p : dirs)
        if (QFileInfo(p).isDir()) out << p;
    return out;
}

static qint64 imageArea(const QFileInfo& f) {
    const QStringList wh = f.completeBaseName().split('x');
    return wh.size() == 2 ? wh[0].toLongLong() * wh[1].toLongLong() : 0;
}

QList<Wallpaper> listWallpapers() {
    static QList<Wallpaper> cache;
    if (!cache.isEmpty()) return cache;
    QStringList seen;
    for (const QString& base : wallpaperDirs()) {
        for (const QFileInfo& pkg : QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
            const QFileInfoList images = QDir(pkg.absoluteFilePath() + "/contents/images").entryInfoList(QDir::Files);
            if (seen.contains(pkg.fileName()) || images.isEmpty()) continue;
            seen << pkg.fileName();
            QFileInfo best = images.first(), smallest = images.first();
            for (const auto& f : images) {
                if (imageArea(f) > imageArea(best)) best = f;
                if (imageArea(f) < imageArea(smallest)) smallest = f;
            }
            QString name = pkg.fileName();
            QFile meta(pkg.absoluteFilePath() + "/metadata.json");
            if (meta.open(QIODevice::ReadOnly)) {
                const QString n = QJsonDocument::fromJson(meta.readAll()).object().value("KPlugin").toObject()
                                      .value("Name").toString();
                if (!n.isEmpty()) name = n;
            }
            const QString shot = pkg.absoluteFilePath() + "/contents/screenshot.png";
            cache.append({pkg.fileName(), name, best.absoluteFilePath(),
                          QFileInfo(shot).isFile() ? shot : smallest.absoluteFilePath()});
        }
    }
    static const QStringList order = {"LiquidGlass", "LiquidGlassDark", "Retro", "Lagon", "Sylve", "Dune", "Encre", "Nebula", "Aurora", "Sakura", "Emerald", "Solar", "Abyss", "Graphite",
                                      "NebulaLight", "NebulaCalm"};
    std::stable_sort(cache.begin(), cache.end(), [](const Wallpaper& a, const Wallpaper& b) {
        const int ia = order.contains(a.id) ? order.indexOf(a.id) : 99;
        const int ib = order.contains(b.id) ? order.indexOf(b.id) : 99;
        return ia != ib ? ia < ib : a.name < b.name;
    });
    return cache;
}

QString wallpaperPath(const QString& id) {
    if (!id.isEmpty() && QFileInfo(id).isFile()) return id;
    for (const auto& w : listWallpapers())
        if (w.id == id) return w.path;
    return {};
}

// ─────────────────────────────────────────────────────────────── Plasma (JavaScript)
static const char* JS_HELPERS =
    "function kick(p){var k=p.addWidget(\"org.kde.plasma.kickoff\");k.currentConfigGroup=[\"General\"];"
    "k.writeConfig(\"icon\",\"nebula-logo\");}"
    "function tasks(p){var t=p.addWidget(\"org.kde.plasma.icontasks\");t.currentConfigGroup=[\"General\"];"
    "t.writeConfig(\"launchers\",\"applications:org.kde.dolphin.desktop,applications:firefox-esr.desktop,"
    "applications:nebula-store.desktop,applications:org.kde.konsole.desktop,applications:nebula-customize.desktop\");}"
    "function tray(p){p.addWidget(\"org.kde.plasma.systemtray\");}"
    "function clock(p){var c=p.addWidget(\"org.kde.plasma.digitalclock\");c.currentConfigGroup=[\"Appearance\"];"
    "c.writeConfig(\"showDate\",\"true\");}"
    "function spacer(p){p.addWidget(\"org.kde.plasma.panelspacer\");}"
    "function sep(p){p.addWidget(\"org.kde.plasma.marginsseparator\");}";

static QString layoutJs(const QVariantMap& s) {
    const int h = s.value("panel_size").toInt();
    const QString fl = s.value("panel_floating").toBool() ? "true" : "false";
    const QString hide = s.value("panel_autohide").toBool() ? "autohide" : "none";
    const QString layout = s.value("layout").toString();
    QString body;
    if (layout == "macos")
        body = QStringLiteral("var t=new Panel;t.location=\"top\";t.height=30;t.floating=false;kick(t);"
                              "t.addWidget(\"org.kde.plasma.appmenu\");spacer(t);tray(t);clock(t);"
                              "var d=new Panel;d.location=\"bottom\";d.height=%1;d.floating=true;d.lengthMode=\"fit\";"
                              "d.alignment=\"center\";d.hiding=\"dodgewindows\";tasks(d);").arg(h);
    else if (layout == "windows")
        body = QStringLiteral("var p=new Panel;p.location=\"bottom\";p.height=%1;p.floating=%2;p.lengthMode=\"fill\";"
                              "p.hiding=\"%3\";kick(p);tasks(p);tray(p);clock(p);"
                              "p.addWidget(\"org.kde.plasma.showdesktop\");").arg(qMin(h, 48)).arg(fl, hide);
    else if (layout == "unity")
        body = QStringLiteral("var t=new Panel;t.location=\"top\";t.height=30;t.floating=false;spacer(t);tray(t);clock(t);"
                              "var l=new Panel;l.location=\"left\";l.height=%1;l.floating=%2;l.lengthMode=\"fill\";"
                              "kick(l);tasks(l);").arg(h).arg(fl);
    else if (layout == "gnome")
        body = QStringLiteral("var t=new Panel;t.location=\"top\";t.height=34;t.floating=%2;t.lengthMode=\"fill\";kick(t);"
                              "spacer(t);clock(t);spacer(t);tray(t);var d=new Panel;d.location=\"bottom\";d.height=%1;"
                              "d.floating=true;d.lengthMode=\"fit\";d.hiding=\"autohide\";tasks(d);").arg(h).arg(fl);
    else if (layout == "island")
        // barre d'état fine et transparente en haut (heure à gauche, état à droite), dock de verre en bas
        body = QStringLiteral("var t=new Panel;t.location=\"top\";t.height=28;t.floating=false;t.lengthMode=\"fill\";"
                              "clock(t);spacer(t);tray(t);var d=new Panel;d.location=\"bottom\";d.height=%1;"
                              "d.floating=true;d.lengthMode=\"fit\";d.alignment=\"center\";d.hiding=\"%2\";kick(d);"
                              "sep(d);tasks(d);").arg(h).arg(hide);
    else if (layout == "minimal")
        body = QStringLiteral("var p=new Panel;p.location=\"bottom\";p.height=%1;p.floating=true;p.lengthMode=\"fit\";"
                              "p.alignment=\"center\";p.hiding=\"autohide\";kick(p);sep(p);tasks(p);sep(p);tray(p);"
                              "clock(p);").arg(h);
    else  // dock
        body = QStringLiteral("var p=new Panel;p.location=\"bottom\";p.height=%1;p.floating=%2;p.lengthMode=\"fit\";"
                              "p.alignment=\"center\";p.hiding=\"%3\";kick(p);sep(p);tasks(p);sep(p);tray(p);clock(p);")
                   .arg(h).arg(fl, hide);
    return QString::fromUtf8(JS_HELPERS) + "panels().forEach(function(p){p.remove();});" + body;
}

static QString panelOptionsJs(const QVariantMap& s) {
    return QStringLiteral("panels().forEach(function(p){var w=p.widgets(),t=false;for(var i=0;i<w.length;i++)"
                          "{if(w[i].type.indexOf(\"tasks\")>=0)t=true;}if(!t)return;p.location=\"%1\";p.height=%2;"
                          "p.floating=%3;p.lengthMode=\"%4\";p.alignment=\"center\";p.hiding=\"%5\";});")
        .arg(s.value("panel_position").toString())
        .arg(s.value("panel_size").toInt())
        .arg(s.value("panel_floating").toBool() ? "true" : "false",
             s.value("panel_fill").toBool() ? "fill" : "fit",
             s.value("panel_autohide").toBool() ? "autohide" : "none");
}

// ─────────────────────────────────────────────────────────────── validation
// Sécurité : toute valeur (fichier de réglages, thème importé, interface) passe par une liste
// blanche avant d'être écrite dans KDE ou insérée dans le script envoyé à Plasma.
// Une valeur inconnue ou hors limites est remplacée par la valeur par défaut.
QString canonicalShortcut(const QString& text, bool* ok) {
    if (ok) *ok = false;
    const QString t = text.trimmed();
    if (t.isEmpty() || t.compare("none", Qt::CaseInsensitive) == 0) {
        if (ok) *ok = true;
        return {};
    }
    if (t.size() > 48 || t.contains(',') || t.contains('\t') || t.contains('\n')) return {};
    const QKeySequence ks = QKeySequence::fromString(t, QKeySequence::PortableText);
    if (ks.count() != 1) return {};
    const QKeyCombination kc = ks[0];
    const int key = kc.key();
    if (key == 0 || key == Qt::Key_unknown) return {};
    static const QList<int> modifierKeys = {Qt::Key_Shift, Qt::Key_Control, Qt::Key_Meta, Qt::Key_Alt,
                                            Qt::Key_AltGr, Qt::Key_Super_L, Qt::Key_Super_R};
    if (modifierKeys.contains(key)) return {};
    // une lettre, un chiffre ou une ponctuation sans Ctrl/Alt/Meta empêcherait d'écrire ce caractère
    const auto mods = kc.keyboardModifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier);
    if (!mods && key >= Qt::Key_Space && key <= Qt::Key_ydiaeresis) return {};
    const QString canon = ks.toString(QKeySequence::PortableText);
    if (canon.isEmpty() || QKeySequence::fromString(canon, QKeySequence::PortableText) != ks) return {};
    if (ok) *ok = true;
    return canon;
}

static bool inChoices(const QVector<Choice>& list, const QString& v) {
    for (const auto& c : list)
        if (c.value.toString() == v) return true;
    return false;
}

QVariant sanitizeSetting(const QString& key, const QVariant& value) {
    const QVariant def = defaultSettings().value(key);
    if (!def.isValid()) return {};  // clé inconnue : ignorée
    const QString s = value.toString();
    auto intIn = [&](int lo, int hi) -> QVariant {
        bool ok = false;
        const int n = value.toInt(&ok);
        return ok ? QVariant(qBound(lo, n, hi)) : def;
    };
    auto oneOf = [&](const QStringList& allowed) -> QVariant { return allowed.contains(s) ? QVariant(s) : def; };
    if (def.typeId() == QMetaType::Bool) return value.typeId() == QMetaType::Bool ? value : def;
    if (key == "accent") {
        static const QRegularExpression hex("^#[0-9a-fA-F]{6}$");
        return hex.match(s).hasMatch() ? QVariant(s.toLower()) : def;
    }
    if (key == "preset") {
        QStringList ids = {"custom"};
        for (const auto& p : presets()) ids << p.id;
        return oneOf(ids);
    }
    if (key == "pack") {
        QStringList ids = {"custom"};
        for (const auto& p : themePacks()) ids << p.id;
        return oneOf(ids);
    }
    if (key == "material") return inChoices(materials(), s) ? QVariant(s) : def;
    if (key == "mode") return oneOf({"dark", "light"});
    if (key == "layout") {
        QStringList ids;
        for (const auto& l : layouts()) ids << l.id;
        return oneOf(ids);
    }
    if (key == "panel_position") return oneOf({"bottom", "top", "left", "right"});
    if (key == "borders") return oneOf({"None", "Tiny", "Normal"});
    if (key == "open_effect") return inChoices(openEffects(), s) ? QVariant(s) : def;
    if (key == "minimize_effect") return inChoices(minimizeEffects(), s) ? QVariant(s) : def;
    if (key == "desktop_effect") return inChoices(desktopEffects(), s) ? QVariant(s) : def;
    if (key == "icons") return inChoices(iconThemes(), s) ? QVariant(s) : def;
    if (key == "cursor") return inChoices(cursors(), s) ? QVariant(s) : def;
    if (key == "font") return fonts().contains(s) ? QVariant(s) : def;
    if (key == "panel_size") return intIn(24, 96);
    if (key == "menu_opacity") return intIn(30, 100);
    if (key == "anim_speed") return intIn(0, int(speeds().size()) - 1);
    if (key == "blur") return intIn(1, 15);
    if (key == "wobbly_strength") return intIn(1, 100);  // Hyprland : force de l'ondulation
    if (key == "noise") return intIn(0, 14);
    if (key == "terminal_opacity") return intIn(30, 100);
    if (key == "font_size") return intIn(6, 24);
    if (key == "night_temp") return intIn(2500, 6500);
    if (key == "screen_vibrance") return intIn(screencolors::kVibranceMin, screencolors::kVibranceMax);
    if (key == "screen_temp") return intIn(screencolors::kTempMin, screencolors::kTempMax);
    if (key == "screen_contrast") return intIn(screencolors::kContrastMin, screencolors::kContrastMax);
    if (key == "switcher") return inChoices(switchers(), s) ? QVariant(s) : def;
    if (key == "files_view") return intIn(0, 2);
    if (key == "auto_dark") return oneOf({"off", "hours", "sun"});
    if (key == "dark_from" || key == "dark_to") return intIn(0, 23);
    if (key == "sound_theme") return oneOf({"nebula", "nebula-cristal", "nebula-zen", "ocean", "freedesktop", "none"});
    if (key == "potd_provider") return oneOf({"bing", "apod", "wcpotd", "natgeo"});
    if (key.startsWith("sc_")) {
        bool ok = false;
        const QString canon = canonicalShortcut(s, &ok);
        return ok ? QVariant(canon) : def;
    }
    if (key == "cursor_size") {
        const int n = value.toInt();
        return (n == 24 || n == 32 || n == 48) ? QVariant(n) : def;
    }
    if (key == "wallpaper") {
        // un fond Nébula connu, ou une vraie image locale (pas de chemin bizarre)
        for (const auto& w : listWallpapers())
            if (w.id == s) return s;
        const QFileInfo fi(s);
        static const QStringList exts = {"png", "jpg", "jpeg", "webp", "bmp"};
        if (fi.isAbsolute() && fi.isFile() && exts.contains(fi.suffix().toLower()) && !s.contains('\n'))
            return fi.canonicalFilePath();
        return def;
    }
    return def;
}

// ─────────────────────────────────────────────────────────────── moteur
Desktop::Desktop(bool demo, QObject* parent) : QObject(parent), m_settings(defaultSettings()) {
    m_kwrite = QStandardPaths::findExecutable("kwriteconfig6");
    m_plasmaTools = !m_kwrite.isEmpty();
    m_hypr = session::isHyprland() && session::has(QStringLiteral("hyprctl"));
    m_demo = demo || (!m_plasmaTools && !m_hypr);
    if (m_kwrite.isEmpty()) m_kwrite = "kwriteconfig6";
    reload();
}

void Desktop::reload() {
    QFile f(configPath());
    if (f.size() > 256 * 1024 || !f.open(QIODevice::ReadOnly)) return;
    const QVariantMap saved = QJsonDocument::fromJson(f.readAll()).object().toVariantMap();
    for (auto it = saved.cbegin(); it != saved.cend(); ++it) {
        const QVariant v = sanitizeSetting(it.key(), it.value());
        if (v.isValid()) m_settings.insert(it.key(), v);
    }
}

void Desktop::evaluateAuto(const QDateTime& now) {
    auto applyKey = [this](const char* key, const QString& value) {
        if (m_settings.value(key).toString() == value) return;
        m_settings.insert(key, value);  // ni le pack ni le thème ne passent en « personnalisé »
        save();
        emit changed(key, value);
        run(commands(key), QString());
    };
    const QString mode = m_settings.value("auto_dark").toString();
    if (mode != "off" && !m_settings.value("high_contrast").toBool()) {
        bool dark = false;
        const QTime t = now.time();
        if (mode == "hours") {
            const int h = t.hour(), from = m_settings.value("dark_from").toInt(), to = m_settings.value("dark_to").toInt();
            dark = from != to && (from < to ? (h >= from && h < to) : (h >= from || h < to));
        } else {
            static const Daylight::Place place = Daylight::placeForZone(QString::fromUtf8(QTimeZone::systemTimeZoneId()));
            QTime rise, set;
            Daylight::sunTimes(now.date(), place, &rise, &set);
            dark = t < rise || t >= set;
        }
        applyKey("mode", dark ? QStringLiteral("dark") : QStringLiteral("light"));
    }
    if (m_settings.value("wallpaper_cycle").toBool()) {
        const QString id = Daylight::wallpaperForHour(now.time().hour());
        if (!wallpaperPath(id).isEmpty()) applyKey("wallpaper", id);
    }
}

QVariant Desktop::get(const QString& key) const { return m_settings.value(key, defaultSettings().value(key)); }

void Desktop::save() const {
    QDir().mkpath(QFileInfo(configPath()).absolutePath());
    QFile f(configPath());
    if (f.open(QIODevice::WriteOnly))
        f.write(QJsonDocument(QJsonObject::fromVariantMap(m_settings)).toJson(QJsonDocument::Indented));
}

void Desktop::set(const QString& key, const QVariant& raw, bool apply) {
    const QVariant value = sanitizeSetting(key, raw);
    if (!value.isValid()) return;
    m_settings.insert(key, value);
    if (QStringList{"accent", "mode", "wallpaper", "icons"}.contains(key)) m_settings.insert("preset", "custom");
    if (key != "pack" && key != "preset") m_settings.insert("pack", "custom");
    save();
    emit changed(key, value);
    if (apply) run(commands(key), settingMessages().value(key, L("Réglage appliqué")));
    if (apply && key == "sound_theme") run({soundPreview()}, QString());
    if (QStringList{"auto_dark", "dark_from", "dark_to", "wallpaper_cycle"}.contains(key)) evaluateAuto(QDateTime::currentDateTime());
}

void Desktop::applyPreset(const Preset& p) {
    m_settings.insert("accent", p.accent);
    m_settings.insert("mode", p.mode);
    m_settings.insert("wallpaper", p.wallpaper);
    m_settings.insert("icons", p.icons);
    m_settings.insert("preset", p.id);
    save();
    QList<QStringList> cmds;
    for (const char* k : {"mode", "accent", "wallpaper", "icons"}) {
        cmds += commands(k);
        emit changed(k, m_settings.value(k));
    }
    emit changed("preset", p.id);
    run(cmds, L("Thème « %1 » appliqué").arg(p.name));
}

void Desktop::applyPack(const ThemePack& pack) {
    // chaque valeur du pack passe par la même liste blanche que l'interface
    for (auto it = pack.settings.cbegin(); it != pack.settings.cend(); ++it) {
        const QVariant v = sanitizeSetting(it.key(), it.value());
        if (v.isValid()) m_settings.insert(it.key(), v);
    }
    m_settings.insert("pack", pack.id);
    save();
    emit changed("pack", pack.id);
    applyAll(L("Pack « %1 » appliqué").arg(pack.name));
}

void Desktop::applyAll(const QString& message) {
    QList<QStringList> cmds;
    QStringList keys = {"material", "mode", "accent", "wallpaper", "layout", "buttons_left", "borders", "menu_opacity",
                        "anim_speed", "open_effect", "minimize_effect", "desktop_effect", "wobbly_strength"};
    keys += toggleEffects().keys();
    keys += {"blur", "terminal_opacity", "icons", "font", "cursor", "night_light", "single_click", "hot_corner",
             "screen_vibrance", "borderless_max", "switcher", "files_view", "screen_reader", "zoom", "sticky_keys", "high_contrast",
             "slow_keys", "bounce_keys", "mouse_keys", "visual_bell", "sound_theme", "lock_potd", "widget_monitor", "widget_perf"};
    for (const QString& k : keys) cmds += commands(k);
    for (auto it = m_settings.cbegin(); it != m_settings.cend(); ++it) emit changed(it.key(), it.value());
    run(cmds, message);
}

void Desktop::reset() {
    // l'apparence revient à l'origine ; les raccourcis clavier ont leur propre bouton
    QVariantMap keep;
    for (auto it = m_settings.cbegin(); it != m_settings.cend(); ++it)
        if (it.key().startsWith("sc_")) keep.insert(it.key(), it.value());
    m_settings = defaultSettings();
    m_settings.insert(keep);
    save();
    applyAll(L("Nébula a retrouvé son apparence d'origine"));
    // si le fond était un « photo du jour » : l'écran de verrouillage reprend le fond normal (dans applyAll)
}

void Desktop::resetShortcuts() {
    QList<QStringList> cmds;
    for (const ShortcutDef& sc : shortcutDefs()) {
        const QString key = "sc_" + sc.id;
        m_settings.insert(key, sanitizeSetting(key, sc.def));
        cmds += commands(key);
        emit changed(key, m_settings.value(key));
    }
    save();
    run(cmds, L("Raccourcis d'origine rétablis"));
}

bool Desktop::exportTo(const QString& path) const {
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(QJsonObject::fromVariantMap(m_settings)).toJson(QJsonDocument::Indented));
    return true;
}

bool Desktop::importFrom(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return false;
    if (f.size() > 64 * 1024) return false;  // un thème fait quelques centaines d'octets
    const QVariantMap data = doc.object().toVariantMap();
    for (auto it = data.cbegin(); it != data.cend(); ++it) {
        const QVariant v = sanitizeSetting(it.key(), it.value());
        if (v.isValid()) m_settings.insert(it.key(), v);
    }
    save();
    applyAll(L("Profil importé et appliqué"));
    return true;
}

void Desktop::openKcm(const QString& kcm) {
    for (const auto& k : kcms())
        if (k.second == kcm) run({{"systemsettings", kcm}}, QString());  // module connu uniquement
}

// ── traduction réglage → commandes ─────────────────────────────────
QStringList Desktop::kw(const QString& file, const QStringList& groups, const QString& key, const QString& value) const {
    QStringList c = {m_kwrite, "--file", file};
    for (const QString& g : groups) c << "--group" << g;
    c << "--key" << key << value;
    return c;
}

static QStringList kwinDbus(const QString& path, const QString& method, const QString& arg = {}) {
    QStringList c = {"dbus-send", "--session", "--type=method_call", "--dest=org.kde.KWin", path, method};
    if (!arg.isEmpty()) c << "string:" + arg;
    return c;
}
static const QStringList KWIN_RECONFIGURE = kwinDbus("/KWin", "org.kde.KWin.reconfigure");

static QStringList plasmaJs(const QString& js) {
    return {"dbus-send", "--session", "--type=method_call", "--dest=org.kde.plasmashell", "/PlasmaShell",
            "org.kde.PlasmaShell.evaluateScript", "string:" + js};
}

static QStringList notifyChange(int kind) {
    return {"dbus-send", "--session", "--type=signal", "/KGlobalSettings", "org.kde.KGlobalSettings.notifyChange",
            QStringLiteral("int32:%1").arg(kind), "int32:0"};
}

QList<QStringList> Desktop::effect(const QString& name, bool on) const {
    return {kw("kwinrc", {"Plugins"}, name + "Enabled", on ? "true" : "false"),
            kwinDbus("/Effects", on ? "org.kde.kwin.Effects.loadEffect" : "org.kde.kwin.Effects.unloadEffect", name)};
}

// Réglage → commandes : Hyprland (hyprctl) puis Plasma (kwriteconfig6, D-Bus) si ses outils sont là
QList<QStringList> Desktop::commands(const QString& key) const {
    QList<QStringList> c = m_hypr ? hyprCommands(key) : QList<QStringList>();
    if (!m_hypr || m_plasmaTools) c += plasmaCommands(key);
    return c;
}

// Réglages appliqués tout de suite sous Hyprland (hyprctl, gsettings).
QList<QStringList> Desktop::hyprCommands(const QString& key) const {
    // curseur : Hyprland tout de suite, et les applications GTK / Qt par gsettings
    if (key == "cursor" || key == "cursor_size")
        return {{"hyprctl", "setcursor", get("cursor").toString(), get("cursor_size").toString()},
                {"gsettings", "set", "org.gnome.desktop.interface", "cursor-theme", get("cursor").toString()},
                {"gsettings", "set", "org.gnome.desktop.interface", "cursor-size", get("cursor_size").toString()}};
    // sons : thème lu par les applications (libcanberra) sous Hyprland
    if (key == "sound_theme") {
        const QString t = get("sound_theme").toString();
        if (t == "none") return {{"gsettings", "set", "org.gnome.desktop.sound", "event-sounds", "false"}};
        return {{"gsettings", "set", "org.gnome.desktop.sound", "event-sounds", "true"},
                {"gsettings", "set", "org.gnome.desktop.sound", "theme-name", t}};
    }
    // Hyprland 0.57+ : ondulation intégrée (decoration:wobble).
    // Force : 1 à 100 dans le store → intensité 0,02 à 2 (10 = 0,2, la valeur d'origine de Hyprland).
    if (key == "wobbly")
        return {{"hyprctl", "keyword", "decoration:wobble:enabled", get("wobbly").toBool() ? "true" : "false"}};
    if (key == "wobbly_strength")
        return {{"hyprctl", "keyword", "decoration:wobble:intensity", QString::number(get("wobbly_strength").toInt() / 50.0, 'f', 2)}};
    return {};
}

void Desktop::applyHyprland() {
    // seulement si l'utilisateur les a activées : sinon, on ne touche pas à sa configuration Hyprland
    if (!m_hypr || m_demo) return;
    QList<QStringList> cmds;
    if (get("wobbly").toBool()) cmds += hyprCommands("wobbly") + hyprCommands("wobbly_strength");
    // curseur choisi dans le store (différent de celui d'origine) : remis à chaque session
    if (get("cursor") != defaultSettings().value("cursor") || get("cursor_size") != defaultSettings().value("cursor_size"))
        cmds += hyprCommands("cursor").mid(0, 1);
    run(cmds, QString());
}

// Aperçu d'un thème de sons : son « message » (ou « nouveau message »), joué par PipeWire ou PulseAudio
QStringList Desktop::soundPreview() const {
    const QString t = get("sound_theme").toString();
    if (t == "none") return {};
    QString file;
    for (const QString& dir : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "sounds/" + t + "/stereo",
                                                         QStandardPaths::LocateDirectory))
        for (const char* name : {"message.wav", "message.oga", "message-new-instant.wav", "message-new-instant.oga", "bell.oga"})
            if (file.isEmpty() && QFileInfo::exists(dir + "/" + name)) file = dir + "/" + name;
    if (file.isEmpty()) return {};
    for (const char* player : {"pw-play", "paplay"})
        if (session::has(QString::fromLatin1(player))) return {QString::fromLatin1(player), file};
    return {};
}

QList<QStringList> Desktop::plasmaCommands(const QString& key) const {
    const QVariantMap& s = m_settings;
    auto S = [&s](const char* k) { return s.value(k).toString(); };
    if (key == "accent") return {{"plasma-apply-colorscheme", "--accent-color", S("accent")}};
    if (key == "mode" || key == "material") {
        const bool dark = S("mode") == "dark";
        const QString material = S("material");
        const QString scheme = material == "liquidglass" ? (dark ? "LiquidGlassDark" : "LiquidGlass")
                               : material == "breeze"    ? (dark ? "BreezeDark" : "BreezeLight")
                                                         : (dark ? "Nebula" : "BreezeLight");
        QList<QStringList> cmds = {{"plasma-apply-colorscheme", scheme},
                                   {"plasma-apply-colorscheme", "--accent-color", S("accent")}};
        // Liquid Glass : style Kvantum translucide (fenêtres, menus et boutons en verre)
        const bool glass = material == "liquidglass";
        cmds << kw(QDir::homePath() + "/.config/Kvantum/kvantum.kvconfig", {"General"}, "theme",
                   dark ? "LiquidGlassDark" : "LiquidGlass")
             << kw("kdeglobals", {"KDE"}, "widgetStyle", glass ? "kvantum" : "Breeze") << notifyChange(2);
        return cmds;
    }
    if (key == "wallpaper") {
        const QString path = wallpaperPath(S("wallpaper"));
        if (path.isEmpty()) return {};
        return {{"plasma-apply-wallpaperimage", path},
                kw("kscreenlockerrc", {"Greeter", "Wallpaper", "org.kde.image", "General"}, "Image", "file://" + path)};
    }
    if (key == "layout") {
        // une nouvelle disposition recrée les barres : le widget du mode de performance y est remis
        QList<QStringList> cmds = {plasmaJs(layoutJs(s))};
        if (s.value("widget_perf").toBool()) cmds += commands("widget_perf");
        return cmds;
    }
    if (key == "sound_theme") {
        const QString t = S("sound_theme");
        if (t == "none") return {kw("kdeglobals", {"Sounds"}, "Enable", "false")};
        return {kw("kdeglobals", {"Sounds"}, "Enable", "true"), kw("kdeglobals", {"Sounds"}, "Theme", t)};
    }
    if (key == "lock_potd" || key == "potd_provider") {
        const bool on = s.value("lock_potd").toBool();
        return {kw("kscreenlockerrc", {"Greeter"}, "WallpaperPlugin", on ? "org.kde.potd" : "org.kde.image"),
                kw("kscreenlockerrc", {"Greeter", "Wallpaper", "org.kde.potd", "General"}, "Provider", S("potd_provider")),
                kw("kscreenlockerrc", {"Greeter", "Wallpaper", "org.kde.potd", "General"}, "UpdateOverMeteredConnection", "0")};
    }
    if (key == "widget_monitor") {
        static const char* add = "var f=false;desktops().forEach(function(d){if(d.widgets(\"org.nebula.monitor\").length)f=true;});"
                                 "if(!f&&desktops().length){desktops()[0].addWidget(\"org.nebula.monitor\",48,48,300,190);}";
        static const char* del = "desktops().forEach(function(d){d.widgets(\"org.nebula.monitor\").forEach(function(w){w.remove();});});";
        return {plasmaJs(QString::fromUtf8(s.value("widget_monitor").toBool() ? add : del))};
    }
    if (key == "widget_perf") {
        static const char* add = "var f=false;panels().forEach(function(p){if(p.widgets(\"org.nebula.perfmode\").length)f=true;});"
                                 "if(!f){var ps=panels();for(var i=0;i<ps.length;i++){var w=ps[i].widgets(),t=false;"
                                 "for(var j=0;j<w.length;j++){if(w[j].type.indexOf(\"tasks\")>=0)t=true;}"
                                 "if(t){ps[i].addWidget(\"org.nebula.perfmode\");break;}}}";
        static const char* del = "panels().forEach(function(p){p.widgets(\"org.nebula.perfmode\").forEach(function(w){w.remove();});});";
        return {plasmaJs(QString::fromUtf8(s.value("widget_perf").toBool() ? add : del))};
    }
    if (QStringList{"panel_position", "panel_size", "panel_floating", "panel_fill", "panel_autohide"}.contains(key))
        return {plasmaJs(panelOptionsJs(s))};
    if (key == "buttons_left") {
        const bool left = s.value("buttons_left").toBool();
        return {kw("kwinrc", {"org.kde.kdecoration2"}, "ButtonsOnLeft", left ? "XIA" : ""),
                kw("kwinrc", {"org.kde.kdecoration2"}, "ButtonsOnRight", left ? "" : "IAX"), KWIN_RECONFIGURE};
    }
    if (key == "borders")
        return {kw("kwinrc", {"org.kde.kdecoration2"}, "BorderSize", S("borders")),
                kw("kwinrc", {"org.kde.kdecoration2"}, "BorderSizeAuto", "false"), KWIN_RECONFIGURE};
    if (key == "menu_opacity") return {kw("breezerc", {"Style"}, "MenuOpacity", S("menu_opacity"))};
    if (key == "anim_speed") {
        const double factor = speeds().value(s.value("anim_speed").toInt()).factor;
        return {kw("kdeglobals", {"KDE"}, "AnimationDurationFactor", QString::number(factor)), notifyChange(2),
                KWIN_RECONFIGURE};
    }
    if (key == "open_effect" || key == "minimize_effect" || key == "desktop_effect") {
        const QVector<Choice>& group = key == "open_effect" ? openEffects()
                                       : key == "minimize_effect" ? minimizeEffects() : desktopEffects();
        QList<QStringList> cmds;
        for (const auto& c : group) {
            const QString id = c.value.toString();
            if (id != "none") cmds += effect(id, id == S(key.toUtf8().constData()));
        }
        cmds << KWIN_RECONFIGURE;
        return cmds;
    }
    if (toggleEffects().contains(key)) return effect(toggleEffects().value(key), s.value(key).toBool());
    if (key == "blur" || key == "noise")
        return {kw("kwinrc", {"Effect-blur"}, "BlurStrength", S("blur")),
                kw("kwinrc", {"Effect-blur"}, "NoiseStrength", S("noise")),
                kwinDbus("/Effects", "org.kde.kwin.Effects.reconfigureEffect", "blur")};
    if (key == "terminal_opacity")
        return {kw(QDir::homePath() + "/.local/share/konsole/Nebula.colorscheme", {"General"}, "Opacity",
                   QString::number(s.value("terminal_opacity").toInt() / 100.0, 'f', 2))};
    if (key == "icons") {
        for (const char* changer : {"/usr/lib/x86_64-linux-gnu/libexec/plasma-changeicons",
                                       "/usr/libexec/plasma-changeicons",
                                       "/usr/lib/plasma-changeicons"})  // Arch : libexec = /usr/lib
            if (QFileInfo::exists(changer)) return {{QString(changer), S("icons")}};
        return {kw("kdeglobals", {"Icons"}, "Theme", S("icons")), notifyChange(4)};
    }
    if (key == "font" || key == "font_size") {
        const int size = s.value("font_size").toInt();
        const QString f = QStringLiteral("%1,%2,-1,5,400,0,0,0,0,0,0,0,0,0,0,1").arg(S("font")).arg(size);
        const QString small = QStringLiteral("%1,%2,-1,5,400,0,0,0,0,0,0,0,0,0,0,1").arg(S("font")).arg(qMax(7, size - 2));
        return {kw("kdeglobals", {"General"}, "font", f), kw("kdeglobals", {"General"}, "menuFont", f),
                kw("kdeglobals", {"General"}, "toolBarFont", f),
                kw("kdeglobals", {"General"}, "smallestReadableFont", small),
                kw("kdeglobals", {"WM"}, "activeFont", f), notifyChange(1)};
    }
    if (key == "night_light" || key == "night_temp")
        return {kw("kwinrc", {"NightColor"}, "Active", s.value("night_light").toBool() ? "true" : "false"),
                kw("kwinrc", {"NightColor"}, "Mode", "Constant"),
                kw("kwinrc", {"NightColor"}, "NightTemperature", S("night_temp")), KWIN_RECONFIGURE};
    if (key == "screen_vibrance" || key == "screen_temp" || key == "screen_contrast")  // profil ICC posé par KWin
        return {{"/usr/lib/nebula/nebula-system", "screen-colors", S("screen_vibrance"), S("screen_temp"), S("screen_contrast")}};
    if (key == "single_click")
        return {kw("kdeglobals", {"KDE"}, "SingleClick", s.value("single_click").toBool() ? "true" : "false"),
                notifyChange(3)};
    // ── accessibilité ──
    if (key == "screen_reader") {  // Orca, le lecteur d'écran de KDE
        const bool on = s.value("screen_reader").toBool();
        return {kw("kaccessrc", {"ScreenReader"}, "Enabled", on ? "true" : "false"),
                on ? QStringList{"setsid", "-f", "orca", "--replace"} : QStringList{"pkill", "-x", "orca"}};
    }
    if (key == "high_contrast") {  // couleurs très contrastées, sans transparence
        if (s.value("high_contrast").toBool())
            return {{"plasma-apply-colorscheme", "NebulaHighContrast"},
                    kw("kdeglobals", {"KDE"}, "widgetStyle", "Breeze"), notifyChange(2)};
        return commands("mode");
    }
    if (key == "zoom")  // loupe de KWin : Meta + = pour zoomer, Meta + - pour dézoomer
        return effect("zoom", s.value("zoom").toBool());
    if (key == "sticky_keys")  // Ctrl, Maj, Alt restent appuyées : raccourcis à une main
        return {kw("kaccessrc", {"Keyboard"}, "StickyKeys", s.value("sticky_keys").toBool() ? "true" : "false"),
                kw("kaccessrc", {"Keyboard"}, "StickyKeysLatch", "true"),
                {"pkill", "-x", "kaccess"}, {"setsid", "-f", "kaccess"}};
    {
        // autres aides de kaccess (clavier, souris, alerte visuelle) ; relu au redémarrage de kaccess
        static const QHash<QString, QPair<QString, QString>> kaccess = {
            {"slow_keys", {"Keyboard", "SlowKeys"}},   // une touche compte après un court appui
            {"bounce_keys", {"Keyboard", "BounceKeys"}},  // appuis répétés trop rapides ignorés
            {"mouse_keys", {"Mouse", "MouseKeys"}},    // pointeur déplacé au pavé numérique
            {"visual_bell", {"Bell", "VisibleBell"}},  // l'écran clignote au lieu du bip
        };
        if (const auto it = kaccess.constFind(key); it != kaccess.cend())
            return {kw("kaccessrc", {it->first}, it->second, s.value(key).toBool() ? "true" : "false"),
                    {"pkill", "-x", "kaccess"}, {"setsid", "-f", "kaccess"}};
    }
    if (key == "hot_corner")  // coin haut-gauche → Vue d'ensemble (7 = haut-gauche, 9 = aucun)
        return {kw("kwinrc", {"Effect-overview"}, "BorderActivate", s.value("hot_corner").toBool() ? "7" : "9"),
                KWIN_RECONFIGURE};
    if (key == "borderless_max")
        return {kw("kwinrc", {"Windows"}, "BorderlessMaximizedWindows",
                   s.value("borderless_max").toBool() ? "true" : "false"), KWIN_RECONFIGURE};
    if (key == "switcher" || key == "switcher_highlight")  // style du sélecteur Alt+Tab
        return {kw("kwinrc", {"TabBox"}, "LayoutName", S("switcher")),
                kw("kwinrc", {"TabBox"}, "HighlightWindows", s.value("switcher_highlight").toBool() ? "true" : "false"),
                KWIN_RECONFIGURE};
    if (key.startsWith("files_")) {  // explorateur Dolphin (vue commune à tous les dossiers)
        auto b = [&s](const char* k) { return s.value(k).toBool() ? QStringLiteral("true") : QStringLiteral("false"); };
        const QString props = QDir::homePath() + "/.local/share/dolphin/view_properties/global/.directory";
        return {kw("dolphinrc", {"General"}, "GlobalViewProps", "true"),
                kw("dolphinrc", {"General"}, "ShowFullPath", b("files_fullpath")),
                kw("dolphinrc", {"General"}, "RememberOpenedTabs", b("files_tabs")),
                kw(props, {"Dolphin"}, "Version", "4"),
                kw(props, {"Dolphin"}, "ViewMode", S("files_view")),
                kw(props, {"Dolphin"}, "PreviewsShown", b("files_previews")),
                kw(props, {"Settings"}, "HiddenFilesShown", b("files_hidden"))};
    }
    if (key.startsWith("sc_")) {  // raccourci global : fichier + KGlobalAccel en direct (D-Bus)
        for (const ShortcutDef& d : shortcutDefs()) {
            if ("sc_" + d.id != key) continue;
            const QString cur = s.value(key).toString();
            const bool service = d.component.endsWith(".desktop");
            QList<QStringList> cmds;
            if (service)
                cmds << kw("kglobalshortcutsrc", {"services", d.component}, d.action, cur.isEmpty() ? "none" : cur);
            else
                cmds << kw("kglobalshortcutsrc", {d.component}, d.action,
                           (cur.isEmpty() ? QStringLiteral("none") : cur) + "," + d.def + "," + d.actionName);
            QStringList call = {"busctl", "--user", "call", "org.kde.kglobalaccel", "/kglobalaccel",
                                "org.kde.KGlobalAccel", "setForeignShortcutKeys", "asa(ai)",
                                "4", d.component, d.action, d.componentName, d.actionName};
            if (cur.isEmpty()) {
                call << "0";
            } else {
                const int combined = QKeySequence::fromString(cur, QKeySequence::PortableText)[0].toCombined();
                call << "1" << "4" << QString::number(combined) << "0" << "0" << "0";
            }
            cmds << call;
            return cmds;
        }
        return {};
    }
    if (key == "cursor" || key == "cursor_size")
        return {kw("kcminputrc", {"Mouse"}, "cursorSize", S("cursor_size")), {"plasma-apply-cursortheme", S("cursor")}};
    return {};
}

// ── exécution séquentielle ─────────────────────────────────────────
void Desktop::run(QList<QStringList> cmds, const QString& message) {
    cmds.erase(std::remove_if(cmds.begin(), cmds.end(), [](const QStringList& c) { return c.isEmpty() || c[0].isEmpty(); }),
               cmds.end());
    if (m_demo) {
        for (const auto& c : cmds) qInfo("[démo] %s", qPrintable(c.join(' ').left(220)));
        if (!message.isEmpty()) emit this->message(message, true);
        return;
    }
    for (const auto& c : cmds) m_queue.append({c, QString()});
    if (!message.isEmpty()) m_queue.append({QStringList(), message});
    if (!m_running) next();
}

void Desktop::next() {
    while (!m_queue.isEmpty() && m_queue.first().cmd.isEmpty()) emit message(m_queue.takeFirst().msg, true);
    if (m_queue.isEmpty()) {
        m_running = false;
        return;
    }
    m_running = true;
    const QStringList cmd = m_queue.takeFirst().cmd;
    auto* proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc] { proc->deleteLater(); next(); });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) { proc->deleteLater(); next(); }
    });
    proc->start(cmd.first(), cmd.mid(1));
}
