// Nébula Store — applications, pilotes, personnalisation et boîte à outils de Nébula OS.
// Usage : nebula-store [--tools|--drivers|--customize|--page NOM] [--search TEXTE] [--details ID]
//         nebula-store --tray (réglages rapides dans la barre des tâches)
#include <QApplication>
#include <QCommandLineParser>
#include <QFont>
#include <QImageReader>
#include <QKeySequence>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QLockFile>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTimer>
#include <QWheelEvent>
#include <functional>
#include <memory>

#include "backend.h"
#include "desktop.h"
#include "data.h"
#include "hud.h"
#include "library.h"
#include "migration.h"
#include "deploy.h"
#include "i18n.h"
#include "daylight.h"
#include "mainwindow.h"
#include "pages.h"
#include "session.h"
#include "profile.h"
#include "quicksettings.h"
#include "screencolors.h"
#include "settingsindex.h"
#include "welcome.h"
#include "theme.h"

// ─────────────────────────────────────────────────────────────── auto-test de sécurité
// nebula-store --selftest rapport.txt : attaque le store avec des entrées piégées.
// Code de sortie = nombre d'échecs (0 = tout est bloqué correctement).
static int runSelfTest(const QString& reportPath) {
    QStandardPaths::setTestModeEnabled(true);  // n'écrit jamais dans les vrais réglages
    QStringList report;
    int failures = 0;
    auto check = [&](bool ok, const QString& what) {
        report << QStringLiteral("%1  %2").arg(ok ? "OK   " : "ÉCHEC", what);
        if (!ok) ++failures;
    };

    // 1. Identifiants d'applications (injection de commandes, chemins, options)
    for (const char* good : {"org.vinegarhq.Sober", "com.github.IsmaelMartinez.teams_for_linux", "io.github.flattool.Warehouse"})
        check(isValidAppId(good), QStringLiteral("identifiant valide accepté : %1").arg(good));
    for (const char* bad : {"x; rm -rf ~", "org.a.b; reboot", "../../etc/passwd", "org.a.b/../../x", "-foo.bar.baz",
                            "org.a", "org.a b.c", "org..x.y", "org.x.y$(id)", "org.x.y`id`", ""})
        check(!isValidAppId(bad), QStringLiteral("identifiant piégé refusé : « %1 »").arg(bad));

    // 2. Description HTML venue d'Internet
    const QString evil = QStringLiteral(
        "<p onclick=\"x()\">Salut <img src=\"file:///etc/passwd\"> <a href=\"http://evil\">lien</a>"
        "<script>alert(1)</script><style>*{}</style></p>\x01img src=y\x02<b>ok</b><img src=z");
    const QString out = sanitizeDescription(evil);
    for (const char* forbidden : {"<img", "<a ", "href", "onclick", "<script", "<style"})
        check(!out.contains(QString::fromUtf8(forbidden), Qt::CaseInsensitive),
              QStringLiteral("description : « %1 » supprimé").arg(forbidden));
    static const QRegularExpression otherTag(
        QStringLiteral("<(?!/?(p|ul|ol|li|em|strong|b|i|code)>)"), QRegularExpression::CaseInsensitiveOption);
    check(!otherTag.match(out).hasMatch(), "description : aucune balise hors liste blanche, aucun attribut");
    check(out.contains("&lt;img"), "description : balise non fermée neutralisée en simple texte");
    check(out.contains("<p>") && out.contains("<b>ok</b>"), "description : mise en forme autorisée conservée");

    // 3. Réglages / thème importé (injection dans le script Plasma, valeurs hors limites)
    Desktop d(true);
    d.set("panel_position", QStringLiteral("bottom\";panels()[0].remove();\""), false);
    check(d.str("panel_position") == "bottom", "position de barre piégée refusée");
    d.set("layout", QStringLiteral("dock\";evil();//"), false);
    check(d.str("layout") == "dock", "disposition piégée refusée");
    d.set("panel_size", 999999, false);
    check(d.get("panel_size").toInt() == 96, "taille de barre bornée (96 max)");
    d.set("accent", QStringLiteral("#8b5cf6\" onload=x"), false);
    check(d.str("accent") == "#8b5cf6", "couleur piégée refusée");
    d.set("wallpaper", QStringLiteral("/etc/passwd"), false);
    check(d.str("wallpaper") != "/etc/passwd", "fond d'écran non-image refusé");
    d.set("font", QStringLiteral("Inter,99,-1;rm"), false);
    check(fonts().contains(d.str("font")), "police inconnue refusée");
    d.set("inconnu", QStringLiteral("x"), false);
    check(!d.settings().contains("inconnu"), "réglage inconnu ignoré");
    d.set("material", QStringLiteral("liquidglass;reboot"), false);
    check(d.str("material") == "nebula", "matière piégée refusée");
    d.set("night_temp", 100000, false);
    check(d.get("night_temp").toInt() == 6500, "température de lumière nocturne bornée (6500 K max)");
    d.set("hot_corner", QStringLiteral("7;reboot"), false);
    check(d.get("hot_corner").toBool(), "coin actif : valeur non booléenne refusée");
    d.set("hot_corner", false, false);
    check(d.commands("hot_corner").value(0).contains("9"), "coin actif désactivé → BorderActivate=9");

    // Alt+Tab, explorateur, raccourcis
    d.set("switcher", QStringLiteral("../../etc/evil"), false);
    check(d.str("switcher") == "thumbnail_grid", "style Alt+Tab inconnu refusé");
    d.set("switcher", QStringLiteral("coverswitch"), false);
    check(d.commands("switcher").value(0).join(' ').contains("LayoutName coverswitch"), "Alt+Tab Cover Flow → kwinrc [TabBox]");
    d.set("files_view", 7, false);
    check(d.get("files_view").toInt() == 2, "affichage de l'explorateur borné (0 à 2)");
    d.set("files_hidden", true, false);
    check(d.commands("files_hidden").last().join(' ').contains("HiddenFilesShown true"),
          "explorateur : fichiers cachés écrits dans la vue globale");
    {
        bool ok = false;
        check(canonicalShortcut("Meta+E", &ok) == "Meta+E" && ok, "raccourci Meta+E accepté");
        canonicalShortcut("E", &ok);
        check(!ok, "raccourci lettre seule refusé (bloquerait la saisie)");
        canonicalShortcut("Ctrl+A, Ctrl+B", &ok);
        check(!ok, "raccourci à plusieurs touches refusé");
        canonicalShortcut("Ctrl+Shift", &ok);
        check(!ok, "raccourci sans vraie touche refusé");
        canonicalShortcut("Ctrl+Alt+T\nreboot", &ok);
        check(!ok, "raccourci piégé refusé");
        canonicalShortcut("", &ok);
        check(ok, "raccourci vide accepté (aucun)");
        QStringList bad, seen;
        for (const ShortcutDef& sc : shortcutDefs()) {
            const QString canon = canonicalShortcut(sc.def, &ok);
            if (!ok || canon != sc.def || seen.contains(canon)) bad << sc.id;
            seen << canon;
        }
        check(bad.isEmpty(), QStringLiteral("raccourcis par défaut valides, canoniques et sans conflit%1")
                                 .arg(bad.isEmpty() ? QString() : " : " + bad.join(", ")));
    }
    d.set("sc_files", QStringLiteral("Meta+F"), false);
    {
        const QList<QStringList> sc = d.commands("sc_files");
        const QString call = sc.value(1).join(' ');
        check(d.str("sc_files") == "Meta+F" && call.contains("setForeignShortcutKeys asa(ai) 4 org.kde.dolphin.desktop _launch") &&
                  call.endsWith(QString::number(QKeySequence("Meta+F").operator[](0).toCombined()) + " 0 0 0"),
              "raccourci explorateur → KGlobalAccel (D-Bus)");
    }
    d.set("sc_files", QString(), false);
    check(d.commands("sc_files").value(1).last() == "0", "raccourci « aucun » → liste de touches vide");
    d.set("sc_files", QStringLiteral("rm -rf"), false);
    check(d.str("sc_files") == "Meta+E", "raccourci piégé refusé (retour au raccourci par défaut)");

    // 4. Catalogue : identifiants valides et uniques, catégories existantes, packs cohérents
    {
        QStringList seen, bad;
        for (const App& a : apps()) {
            if (seen.contains(a.id) || !isValidAppId(a.id) || !findCategory(a.category)) bad << a.id;
            seen << a.id;
        }
        check(bad.isEmpty(), QStringLiteral("catalogue : %1 applications, sans doublon ni catégorie inconnue%2")
                                 .arg(seen.size()).arg(bad.isEmpty() ? QString() : " — " + bad.join(", ")));
        QStringList missing;
        for (const Pack& p : packs())
            for (const QString& id : p.apps)
                if (!findApp(id)) missing << p.id + ":" + id;
        for (const Tool& t : tools())
            if (t.action.isEmpty() == t.shell.isEmpty()) missing << "outil " + t.id;
        check(missing.isEmpty(), QStringLiteral("packs d'applications et outils cohérents%1")
                                     .arg(missing.isEmpty() ? QString() : " — " + missing.join(", ")));
    }

    // 5. Packs de personnalisation : chaque valeur doit passer la liste blanche telle quelle
    //    (sinon le pack appliquerait autre chose que ce qu'il annonce)
    for (const ThemePack& pk : themePacks()) {
        QStringList bad;
        for (auto it = pk.settings.cbegin(); it != pk.settings.cend(); ++it) {
            const QVariant v = sanitizeSetting(it.key(), it.value());
            if (!v.isValid() || v.toString() != it.value().toString()) bad << it.key();
        }
        check(bad.isEmpty(), QStringLiteral("pack « %1 » : réglages valides%2")
                                 .arg(pk.id, bad.isEmpty() ? QString() : " — refusés : " + bad.join(", ")));
    }
    Desktop dp(true);
    dp.applyPack(*findThemePack("liquid-glass"));
    check(dp.str("pack") == "liquid-glass" && dp.str("material") == "liquidglass" && dp.str("layout") == "island",
          "pack Liquid Glass appliqué (matière, disposition)");
    const QString cmds = [&] {
        QStringList all;
        for (const QStringList& c : dp.commands("material")) all << c.join(' ');
        return all.join('\n');
    }();
    check(cmds.contains("LiquidGlass") && cmds.contains("widgetStyle kvantum"),
          "Liquid Glass : palette et style Kvantum demandés à KDE");
    dp.set("accent", QStringLiteral("#ff0000"), false);
    check(dp.str("pack") == "custom", "retouche manuelle : le pack passe en « personnalisé »");
    dp.set("sc_files", QStringLiteral("Meta+F"), false);
    dp.set("files_hidden", true, false);
    dp.applyPack(*findThemePack("cinema"));
    check(dp.str("sc_files") == "Meta+F" && dp.get("files_hidden").toBool() && dp.str("switcher") == "coverswitch",
          "un pack garde vos raccourcis et votre explorateur, et change l'Alt+Tab");
    dp.applyPack(*findThemePack("familier"));
    check(dp.get("files_view").toInt() == 1 && dp.str("layout") == "windows",
          "pack Bureau familier : explorateur en détails et barre classique");

    // ── recherche des réglages : avec ses propres mots ──
    auto firstHit = [](const QString& q) {
        const QList<SettingEntry> hits = searchSettings(q);
        return hits.isEmpty() ? QString() : hits.first().page + ":" + hits.first().anchor;
    };
    check(normalizeForSearch("  Économie d'ÉNERGIE ! ") == "economie d energie", "recherche : accents et majuscules ignorés");
    check(firstHit("lag") == "perf:" && firstHit("ventilateur") == "perf:" && firstHit("batterie").startsWith("perf:"),
          "recherche : « lag », « ventilateur », « batterie » mènent aux modes de performance");
    check(firstHit("flou") == "customize:Flou et transparence", "recherche : « flou » mène au flou et à la transparence");
    check(firstHit("raccourci clavier") == "customize:Raccourcis clavier", "recherche : plusieurs mots");
    check(firstHit("lumière bleue") == "customize:Confort", "recherche : « lumière bleue » mène au mode nuit");
    check(firstHit("fail2ban") == "tools:Réseau : tester et se défendre" &&
              firstHit("test de charge") == "tools:Réseau : tester et se défendre",
          "recherche : « fail2ban », « test de charge » mènent à la défense réseau");
    check(firstHit("sourd") == "customize:Accessibilité" && firstHit("tremblements") == "customize:Accessibilité",
          "recherche : « sourd », « tremblements » mènent à l'accessibilité");
    {
        Desktop a(true);
        a.set("slow_keys", true, false);
        a.set("visual_bell", QStringLiteral("true;reboot"), false);
        const QString slow = a.commands("slow_keys").value(0).join(' ');
        const QString bell = a.commands("visual_bell").value(0).join(' ');
        check(slow.contains("kaccessrc") && slow.contains("--group Keyboard --key SlowKeys true") &&
                  bell.contains("--group Bell --key VisibleBell false"),
              "accessibilité : touches lentes → kaccessrc, valeur piégée refusée");
        a.set("invert", true, false);
        const QStringList inv = [&] {
            QStringList all;
            for (const QStringList& c : a.commands("invert")) all << c.join(' ');
            return all;
        }();
        a.set("locate_pointer", true, false);
        check(inv.value(0).endsWith("--key invertEnabled true") && inv.value(1).endsWith("loadEffect string:invert") &&
                  a.commands("locate_pointer").value(0).join(' ').endsWith("--key trackmouseEnabled true"),
              "accessibilité : inversion des couleurs et repérage du pointeur → effets KWin");
        a.reset();
        check(!a.get("slow_keys").toBool() && !a.get("invert").toBool(), "accessibilité : « Réinitialiser » remet tout à l'arrêt");
    }
    {
        QStringList net;
        for (const Tool& t : tools())
            if (t.group == "network" && !t.action.isEmpty() && t.shell.isEmpty()) net << t.id;
        check(net == QStringList{"loadtest", "netdefense", "ids"},
              "réseau : test de charge, défense et détection d'intrusion passent par nebula-helper (retirables)");
    }
    check(searchSettings("zzqx").isEmpty() && searchSettings("   ").isEmpty() &&
              searchSettings(QString(5000, QChar('a'))).isEmpty(),
          "recherche : rien d'inventé, entrée vide ou énorme sans effet");

    // ── Lot C : liste d'apps importée, historique, souhaits (fichiers piégés) ──
    {
        const QString dir = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + "/nebula-selftest-lib";
        QDir().mkpath(dir);
        auto writeFile = [](const QString& path, const QByteArray& data) {
            QFile f(path);
            if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(data);
        };
        writeFile(dir + "/a.nebula-apps",
                  R"({"format":"nebula-apps","apps":[{"id":"org.gimp.GIMP","name":"<b>GIMP</b>"},{"id":"../../etc/passwd"},)"
                  R"({"id":"org.a;rm -rf ~"},{"id":"--user"},{"id":"org.kde.krita","name":"Krita"}]})");
        QString err;
        const QMap<QString, QString> got = Library::importApps(dir + "/a.nebula-apps", &err);
        check(got.size() == 2 && got.contains("org.gimp.GIMP") && got.contains("org.kde.krita") && !got.value("org.gimp.GIMP").contains('<') &&
                  err.contains('3'),
              "import : identifiants piégés refusés, noms nettoyés");
        writeFile(dir + "/b.nebula-apps", R"({"format":"autre","apps":[{"id":"org.gimp.GIMP"}]})");
        check(Library::importApps(dir + "/b.nebula-apps", &err).isEmpty() && !err.isEmpty(), "import : mauvais format refusé");
        writeFile(dir + "/c.nebula-apps", QByteArray(2 * 1024 * 1024, '{'));
        check(Library::importApps(dir + "/c.nebula-apps", &err).isEmpty(), "import : fichier énorme ignoré");
        check(Library::exportApps(dir + "/d.nebula-apps", {{"org.gimp.GIMP", "GIMP"}, {"bad id", "x"}}, &err) &&
                  Library::importApps(dir + "/d.nebula-apps", &err).keys() == QStringList{"org.gimp.GIMP"},
              "export puis import : seuls les identifiants valides");
        Library::clearHistory();
        Library::logEvent("install", "org.gimp.GIMP", "GIMP");
        Library::logEvent("install", "../evil", "x");
        Library::logEvent("hack", "org.gimp.GIMP", "x");
        const auto hist = Library::history();
        check(hist.size() == 1 && hist.first().name == "GIMP", "historique : entrées invalides ignorées");
        Library::clearHistory();
        check(Library::history().isEmpty(), "historique : effaçable");
        Library::setWished("org.kde.krita", "Krita", true);
        Library::setWished("../x", "x", true);
        check(Library::wishlist().keys() == QStringList{"org.kde.krita"}, "souhaits : identifiants invalides refusés");
        Library::setWished("org.kde.krita", {}, false);
        check(Library::wishlist().isEmpty(), "souhaits : retrait");
        check(Library::appDataDir("../../etc").isEmpty() && Library::appDataDir("org.gimp.GIMP").endsWith("/.var/app/org.gimp.GIMP"),
              "données d'app : chemin protégé");
        QDir(dir).removeRecursively();
    }

    // ── Lot D : jour et nuit (calcul hors ligne), réglages hors limites ──
    {
        const Daylight::Place paris = Daylight::parseIso6709("+4852+00220");
        check(paris.known && qAbs(paris.lat - 48.867) < 0.01 && qAbs(paris.lon - 2.333) < 0.01, "soleil : coordonnées lues");
        check(!Daylight::parseIso6709("abc").known && !Daylight::parseIso6709("+9952+00220").known &&
                  !Daylight::parseIso6709("+4852+00220; rm").known,
              "soleil : coordonnées piégées refusées");
        auto dayLength = [&paris](const QDate& d) {
            QTime r, s;
            Daylight::sunTimes(d, paris, &r, &s);
            return r.secsTo(s) / 60;
        };
        const int june = dayLength(QDate(2026, 6, 21)), december = dayLength(QDate(2026, 12, 21));
        check(qAbs(june - 976) < 20 && qAbs(december - 494) < 20,
              QStringLiteral("soleil : durée du jour à Paris (%1 et %2 min)").arg(june).arg(december));
        QTime r, s;
        Daylight::sunTimes(QDate(2026, 12, 21), Daylight::parseIso6709("+6940+01858"), &r, &s);
        check(r == s, "soleil : nuit polaire gérée");
        Daylight::sunTimes(QDate(2026, 12, 21), Daylight::Place{}, &r, &s);
        check(r == QTime(7, 0) && s == QTime(19, 0), "soleil : sans position, 7 h et 19 h");
        check(Daylight::wallpaperForHour(8) == "Aurora" && Daylight::wallpaperForHour(23) == "Abyss",
              "fond au fil de la journée");
        check(sanitizeSetting("auto_dark", "rm -rf").toString() == "off" && sanitizeSetting("dark_from", 99).toInt() == 23 &&
                  sanitizeSetting("sound_theme", "../../x").toString() == "ocean" &&
                  sanitizeSetting("potd_provider", "evil.example").toString() == "bing" &&
                  sanitizeSetting("widget_perf", "true").toBool() == false,
              "réglages du lot D : valeurs piégées remplacées");
    }
    {
        // assistant « Venir de Windows » sur une fausse partition Windows
        QTemporaryDir win, home;
        const QString w = win.path(), h = home.path();
        const auto put = [](const QString& path, const QByteArray& data) {
            QDir().mkpath(QFileInfo(path).absolutePath());
            QFile f(path);
            if (f.open(QIODevice::WriteOnly)) f.write(data);
        };
        put(w + "/Users/Marie/NTUSER.DAT", "x");
        put(w + "/Users/Marie/Documents/lettre.txt", "bonjour");
        put(w + "/Users/Marie/Documents/sous/dossier/note.txt", "note");
        put(w + "/Users/Marie/Documents/desktop.ini", "[.ShellClassInfo]");
        put(w + "/Users/Marie/AppData/Local/Google/Chrome/User Data/Default/Bookmarks",
            R"J({"roots":{"bookmark_bar":{"type":"folder","name":"Barre","children":[
               {"type":"url","name":"Wiki <b>","url":"https://fr.wikipedia.org/"},
               {"type":"url","name":"piège","url":"javascript:alert(1)"}]}}})J");
        put(w + "/Users/Public/Documents/x.txt", "x");
        put(w + "/Users/Default/NTUSER.DAT", "x");
        check(Migration::windowsUsers(w) == QStringList{"Marie"}, "migration : comptes Windows (Public, Default ignorés)");
        const QList<Migration::Item> its = Migration::items(w + "/Users/Marie", h);
        QStringList ids;
        for (const Migration::Item& it : its) ids << it.id;
        check(ids == QStringList{"documents", "chrome"}, "migration : seulement ce qui existe");
        const QByteArray html = Migration::chromiumBookmarksToHtml(
            [&] { QFile f(its.at(1).source); f.open(QIODevice::ReadOnly); return f.readAll(); }());
        check(html.contains("https://fr.wikipedia.org/") && html.contains("Wiki &lt;b&gt;") && !html.contains("javascript"),
              "migration : favoris convertis, échappés, sans javascript:");
        check(Migration::chromiumBookmarksToHtml("pas du json").isEmpty(), "migration : favoris illisibles refusés");
        std::atomic_bool stop{false};
        qint64 bytes = 0;
        QStringList errors;
        put(h + "/Documents/lettre.txt", "autre contenu, plus long");
        const int n = Migration::copyTree(its.at(0).source, h + "/Documents", stop, [&](qint64 b) { bytes += b; }, &errors);
        check(n == 2 && QFileInfo::exists(h + "/Documents/lettre (Windows).txt") &&
                  QFileInfo::exists(h + "/Documents/sous/dossier/note.txt") && !QFileInfo::exists(h + "/Documents/desktop.ini") &&
                  errors.isEmpty(),
              "migration : copie sans écraser (doublon renommé), desktop.ini ignoré");
        check(Migration::copyTree(its.at(0).source, h + "/Documents", stop, [](qint64) {}, &errors) == 0,
              "migration : relancer ne recopie pas");
        check(Migration::treeSize(its.at(0).source, stop) == 7 + 4 + 17, "migration : taille d'un dossier");
        const QByteArray lsblk = R"({"blockdevices":[{"path":"/dev/nvme0n1","fstype":null,"children":[
            {"path":"/dev/nvme0n1p1","fstype":"vfat","label":"EFI","size":104857600,"mountpoints":["/boot/efi"]},
            {"path":"/dev/nvme0n1p3","fstype":"ntfs","label":"Windows","size":500000000000,"mountpoints":[null]},
            {"path":"/dev/nvme0n1p4","fstype":"ntfs","label":"Recovery","size":700000000,"mountpoints":[null]},
            {"path":"/dev/sda1;reboot","fstype":"ntfs","label":"x","size":500000000000,"mountpoints":[null]}]}]})";
        const QList<Migration::Volume> vols = Migration::parseVolumes(lsblk);
        check(vols.size() == 1 && vols.first().device == "/dev/nvme0n1p3" && vols.first().mountPoint.isEmpty(),
              "migration : partitions NTFS (récupération et noms piégés ignorés)");
    }
    {
        // déploiement sur plusieurs PC : validation stricte (fichier venant d'une clé USB)
        check(Deploy::validLogin("eleve") && Deploy::validLogin("salle-2_b") && !Deploy::validLogin("root") &&
                  !Deploy::validLogin("Eleve") && !Deploy::validLogin("2eleve") && !Deploy::validLogin("a;b") &&
                  !Deploy::validLogin(QString(33, 'a')),
              "déploiement : identifiants");
        check(Deploy::validFullName("Élève Dupont") && !Deploy::validFullName("x\"y") && !Deploy::validFullName("a\nb") &&
                  !Deploy::validFullName(" a") && !Deploy::validFullName(""),
              "déploiement : nom affiché");
        check(Deploy::validZone("Europe/Paris", "") && Deploy::validZone("America/Argentina/Salta", "") &&
                  !Deploy::validZone("../etc/passwd", "") && !Deploy::validZone("Europe/../x", "") && !Deploy::validZone("UTC", ""),
              "déploiement : fuseaux");
        Deploy::Config c{"Élève", "eleve", false, "Europe/Paris"}, back;
        QString err;
        check(Deploy::parseConf(Deploy::toConf(c), &back, &err, "") && back.fullName == c.fullName &&
                  back.login == c.login && !back.editable && back.zone == c.zone,
              "déploiement : aller-retour du fichier");
        check(!Deploy::parseConf("full_name=A\nlogin=a\nzone=Europe/Paris\nexec=rm\n", &back, &err, "") &&
                  !Deploy::parseConf("full_name=A\nlogin=root\nzone=Europe/Paris\n", &back, &err, "") &&
                  !Deploy::parseConf("login=a\nzone=Europe/Paris\n", &back, &err, "") &&
                  !Deploy::parseConf(QByteArray(5000, 'a'), &back, &err, ""),
              "déploiement : fichiers piégés ou incomplets refusés");
        const QByteArray users = Deploy::withUserPresets("doAutologin: false\n", c);
        check(users.startsWith("doAutologin: false\n") && users.contains("presets:\n    fullName:\n        value: \"Élève\"") &&
                  users.contains("loginName:\n        value: \"eleve\"\n        editable: false") &&
                  Deploy::withUserPresets(users, c).isEmpty(),
              "déploiement : compte prérempli dans l'installateur");
        check(Deploy::withZone("region: \"America\"\nzone: \"New_York\"\n", c) == "region: \"Europe\"\nzone: \"Paris\"\n" &&
                  Deploy::withZone("", c) == "region: \"Europe\"\nzone: \"Paris\"\n",
              "déploiement : fuseau prérempli");
    }
    {
        // version anglaise : dictionnaire valide, mêmes %1 %2… que le français, menu et titres sans accent
        QFile f(":/i18n/en.json");
        check(f.open(QIODevice::ReadOnly) && I18n::load(f.readAll()) && I18n::dict().size() > 100,
              "anglais : dictionnaire intégré lisible");
        static const QRegularExpression ph("%\\d");
        QStringList bad;
        for (auto it = I18n::dict().cbegin(); it != I18n::dict().cend(); ++it) {
            QStringList a, b;
            for (const auto& m : ph.globalMatch(it.key())) a << m.captured();
            for (const auto& m : ph.globalMatch(it.value())) b << m.captured();
            a.sort();
            b.sort();
            if (a != b) bad << it.key().left(40);
        }
        check(bad.isEmpty(), qPrintable("anglais : mêmes paramètres %1 %2 qu'en français " + bad.join(" | ")));
        static const QRegularExpression accent("[À-ÿŒœ«»]");
        QStringList french;
        const auto en = [&](const QString& s) {
            if (QString(L(s)).remove(QStringLiteral("Nébula"), Qt::CaseInsensitive).contains(accent)) french << s;  // nom propre
        };
        for (const PageEntry& p : storePages()) {
            en(p.title);
            en(p.section);
        }
        for (const Category& c : categories()) en(c.name);
        for (const Tool& t : tools()) en(t.name);
        for (const SettingEntry& e : settingsIndex()) en(e.title);
        for (const char* s : {"Comment le store se comporte", "Nébula Store", "Pilotes & matériel", "Boîte à outils"}) en(s);
        check(french.isEmpty(), qPrintable("anglais : menu, catégories, outils et réglages traduits " + french.join(" | ")));
        I18n::init();  // langue réelle de nouveau
    }
    {
        QStringList missing;
        for (const Tool& t : tools())
            if (!iconPaths().contains(t.icon)) missing << t.id + ":" + t.icon;
        for (const SettingEntry& e : settingsIndex())
            if (!iconPaths().contains(e.icon)) missing << e.title + ":" + e.icon;
        check(missing.isEmpty(), qPrintable("icônes : toutes dessinables " + missing.join(' ')));
    }
    {
        const QByteArray dumps = R"J([{"time":1,"pid":10,"uid":1000,"sig":11,"exe":"/usr/bin/kate"},
            {"time":2,"pid":11,"uid":1000,"sig":6,"exe":"/usr/bin/kate"},
            {"time":3,"pid":12,"uid":0,"sig":11,"exe":"/usr/sbin/cupsd"},
            {"time":4,"pid":13,"uid":1000,"sig":11,"exe":"/tmp/a b;rm"}])J";
        check(Library::parseCrashes(dumps, 1000) == QStringList{"kate"} && Library::parseCrashes("x", 1000).isEmpty(),
              "plantages : seulement ceux de l'utilisateur, noms vérifiés, sans doublon");
    }
    {
        // « redémarrage nécessaire » sur un faux système
        QTemporaryDir root;
        const QString r = root.path();
        QDir().mkpath(r + "/boot");
        QDir().mkpath(r + "/run");
        QFile k(r + "/boot/vmlinuz-6.12.9-amd64");
        k.open(QIODevice::WriteOnly);
        k.close();
        QString why;
        check(!Library::rebootNeeded(&why, r, "6.12.9-amd64"), "redémarrage : noyau à jour, rien à signaler");
        check(Library::rebootNeeded(&why, r, "6.12.8-amd64") && why.contains("6.12.9-amd64"),
              "redémarrage : nouveau noyau détecté");
        QFile flag(r + "/run/reboot-required");
        flag.open(QIODevice::WriteOnly);
        flag.close();
        check(Library::rebootNeeded(&why, r, "6.12.9-amd64"), "redémarrage : /run/reboot-required détecté");
        check(!Library::rebootNeeded(nullptr, r + "/absent", "6.12.9-amd64"), "redémarrage : système sans /boot");
    }

    // ── applications de départ (assistant d'accueil) : seulement des identifiants valides du catalogue ──
    {
        QTemporaryDir tmp;
        const QString list = tmp.path() + "/starter-apps.list";
        QFile f(list);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("org.libreoffice.LibreOffice\n  org.videolan.VLC  \norg.libreoffice.LibreOffice\n"
                    "x; rm -rf ~\n../../etc/passwd\norg.inconnu.Absent\n\n");
            f.close();
        }
        const QStringList got = WelcomeWizard::readStarterApps(list);
        check(got == QStringList{"org.libreoffice.LibreOffice", "org.videolan.VLC"},
              "applications de départ : identifiants piégés, inconnus et doublons ignorés");
        check(WelcomeWizard::readStarterApps(tmp.path() + "/absent").isEmpty(), "applications de départ : fichier absent → rien");
        WelcomeWizard wiz(true);
        check(wiz.starterApps() == QStringList{"org.libreoffice.LibreOffice"},
              "assistant d'accueil : la bureautique est cochée par défaut");
        check(WelcomeWizard::starterFile().endsWith("/nebula/starter-apps.list"), "applications de départ : fichier d'état de Nébula");
    }

    // Couleurs de l'écran : profil ICC accepté par KWin, aperçu fidèle, valeurs bornées
    {
        using namespace screencolors;
        const QByteArray icc = iccProfile({130, 8000, 110});
        auto be32 = [&icc](int at) {
            return at + 4 <= icc.size() ? (quint32(uchar(icc[at])) << 24) | (quint32(uchar(icc[at + 1])) << 16) |
                                              (quint32(uchar(icc[at + 2])) << 8) | quint32(uchar(icc[at + 3]))
                                        : 0u;
        };
        bool tagsOk = be32(0) == quint32(icc.size()) && icc.mid(36, 4) == "acsp" && icc.mid(12, 4) == "mntr";
        QStringList tags;
        for (quint32 i = 0, n = be32(128); i < n && tagsOk; ++i) {
            const int e = 132 + int(i) * 12;
            tags << QString::fromLatin1(icc.mid(e, 4));
            const quint32 off = be32(e + 4), len = be32(e + 8);
            tagsOk = off % 4 == 0 && off >= 132 && quint64(off) + len <= quint64(icc.size()) && icc.mid(int(off), 4).size() == 4;
        }
        check(tagsOk, "couleurs de l'écran : profil ICC bien formé (taille, signature, balises dans le fichier)");
        for (const char* t : {"desc", "wtpt", "chad", "rXYZ", "gXYZ", "bXYZ", "rTRC", "gTRC", "bTRC", "vcgt"})
            check(tags.contains(t), QStringLiteral("couleurs de l'écran : balise %1 présente").arg(t));
        check(iccProfile({130, 8000, 110}) == icc, "couleurs de l'écran : même réglage → même profil (octet pour octet)");
        bool gamutOk = true;
        for (int v : {kVibranceMin, 100, kVibranceMax})
            for (int t : {kTempMin, 6500, kTempMax}) {
                const Gamut g = declaredGamut({v, t, 100});
                gamutOk = gamutOk && g.area >= 0.02 && g.whiteInside;
            }
        check(gamutOk, "couleurs de l'écran : gamut accepté par KWin (aire ≥ 0,02, blanc dedans) à toutes les bornes");
        const Gamut base = declaredGamut({100, 6500, 100}), vivid = declaredGamut({150, 6500, 100});
        check(std::abs(base.r[0] - 0.64) < 0.002 && std::abs(base.r[1] - 0.33) < 0.002 && std::abs(base.white[0] - 0.3127) < 0.002,
              "couleurs de l'écran : réglage d'origine = primaires sRGB et blanc D65");
        check(vivid.area < base.area, "couleurs de l'écran : plus de vibrance = primaires annoncées plus proches du blanc");
        const auto g6500 = whiteGains(6500), warm = whiteGains(4500), cold = whiteGains(9000);
        check(std::abs(g6500[0] - 1) < 1e-9 && std::abs(g6500[1] - 1) < 1e-9 && std::abs(g6500[2] - 1) < 1e-9,
              "couleurs de l'écran : 6500 K = blanc inchangé");
        check(warm[0] == 1.0 && warm[2] < 0.8 && cold[2] == 1.0 && cold[0] < 0.9, "couleurs de l'écran : chaud = moins de bleu, froid = moins de rouge");
        bool monotonic = contrastCurve(0, 120) == 0 && contrastCurve(1, 80) == 1;
        for (int c : {kContrastMin, kContrastMax})
            for (int i = 1; i <= 255; ++i) monotonic = monotonic && contrastCurve(i / 255.0, c) > contrastCurve((i - 1) / 255.0, c);
        check(monotonic, "couleurs de l'écran : courbe de contraste croissante, noir et blanc fixes");
        const Simulator same({100, 6500, 100}), vivid2({150, 6500, 100});
        bool identity = true;
        for (QRgb c : {qRgb(0, 0, 0), qRgb(255, 255, 255), qRgb(200, 30, 60), qRgb(12, 140, 230), qRgb(128, 128, 128)})
            identity = identity && std::abs(qRed(same.map(c)) - qRed(c)) <= 1 && std::abs(qGreen(same.map(c)) - qGreen(c)) <= 1 &&
                       std::abs(qBlue(same.map(c)) - qBlue(c)) <= 1;
        check(identity, "couleurs de l'écran : aperçu d'origine identique à l'image");
        const QRgb gray = vivid2.map(qRgb(128, 128, 128)), red = vivid2.map(qRgb(200, 60, 60));
        check(qRed(gray) == qGreen(gray) && qGreen(gray) == qBlue(gray) && qRed(red) - qBlue(red) > 140,
              "couleurs de l'écran : la vibrance avive les couleurs sans teinter les gris");
        Desktop d(true);
        d.set("screen_vibrance", 999, false);
        d.set("screen_temp", -5, false);
        d.set("screen_contrast", QStringLiteral("100; rm -rf ~"), false);
        check(d.get("screen_vibrance").toInt() == kVibranceMax && d.get("screen_temp").toInt() == kTempMin &&
                  d.get("screen_contrast").toInt() == 100,
              "couleurs de l'écran : valeurs hors limites bornées, texte piégé refusé");
        const QList<QStringList> cmds = d.commands("screen_temp");
        check(cmds.size() == 1 && cmds.first() == QStringList{"/usr/lib/nebula/nebula-system", "screen-colors",
                                                              QString::number(kVibranceMax), QString::number(kTempMin), "100"},
              "couleurs de l'écran : une seule commande, arguments séparés (sans shell)");
    }

    report << QString() << QStringLiteral("%1 échec(s)").arg(failures);
    QFile f(reportPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) f.write(report.join('\n').toUtf8() + '\n');
    return failures;
}

int main(int argc, char* argv[]) {
    Profile::clock();  // chronomètre démarré dès l'entrée dans main (mesures --bench)
    Profile::mark("main");
    // Sécurité : une image piégée ne peut pas réclamer plus de 64 Mo de mémoire au décodage.
    QImageReader::setAllocationLimit(64);
    QApplication app(argc, argv);
    Profile::mark("QApplication");
    I18n::init();  // langue choisie dans la carte « Nébula Store » (par défaut : celle du système)
    I18n::installFilter();
    Profile::mark("traductions");
    QApplication::setApplicationName(L("Nébula Store"));
    QApplication::setApplicationVersion("2.0");
    QApplication::setDesktopFileName("nebula-store");
    QApplication::setStyle("Fusion");
    QFont font;
    font.setFamilies({"Inter", L("Segoe UI"), L("Noto Sans"), "Cantarell"});
    font.setPointSizeF(10);
    QApplication::setFont(font);

    QCommandLineParser cli;
    cli.setApplicationDescription(L("Applications, pilotes et personnalisation de Nébula OS"));
    cli.addHelpOption();
    cli.addVersionOption();
    QCommandLineOption tools("tools", L("Ouvrir la boîte à outils"));
    QCommandLineOption drivers("drivers", L("Ouvrir la page Pilotes & matériel"));
    QCommandLineOption customize("customize", L("Ouvrir le centre de personnalisation"));
    QCommandLineOption page("page", L("Ouvrir une page"), "nom");
    QCommandLineOption search("search", L("Lancer une recherche"), "texte");
    QCommandLineOption details("details", L("Ouvrir la fiche d'une application"), "id");
    QCommandLineOption screenshot("screenshot", L("Capture d'écran puis quitter (tests)"), "fichier");
    QCommandLineOption delay("delay", L("Délai avant capture (ms)"), "ms", "2500");
    QCommandLineOption selftest("selftest", L("Auto-test de sécurité (rapport dans un fichier)"), "fichier");
    QCommandLineOption tour("tour", L("Visite automatique de toutes les pages avec captures (tests)"), "dossier");
    QCommandLineOption scroll("scroll", L("Défilement de la page avant la capture, en pixels (tests)"), "pixels", "0");
    QCommandLineOption tray("tray", L("Réglages rapides dans la barre des tâches (lancé à la connexion)"));
    QCommandLineOption welcome("welcome", L("Assistant d'accueil (type de PC, mode, bascules automatiques, applications de départ)"));
    QCommandLineOption firstRun("first-run", L("Avec --welcome : seulement si l'assistant n'a jamais été terminé"));
    QCommandLineOption step("step", L("Avec --welcome : étape affichée (tests)"), "n", "0");
    QCommandLineOption palette("palette", L("Afficher la palette de recherche pour ce texte (tests)"), "texte");
    QCommandLineOption setting("setting", L("Ouvrir un réglage précis, par ex. « customize:Raccourcis clavier »"), "page:carte");
    QCommandLineOption openFile("open-file", L("Installer un .deb ou lancer une AppImage (après confirmation)"), "fichier");
    QCommandLineOption bench("bench", L("Mesures de performance (démarrage, mémoire) dans un fichier, puis quitter"),
                             "fichier");
    cli.addOptions({tools, drivers, customize, page, search, details, screenshot, delay, tour, selftest, scroll, tray,
                    welcome, firstRun, step, setting, palette, bench, openFile});
    cli.process(app);
    Profile::mark("ligne de commande");
    if (cli.isSet(selftest)) return runSelfTest(cli.value(selftest));

    if (cli.isSet(welcome)) {
        if (cli.isSet(firstRun) && !WelcomeWizard::shouldRun()) return 0;
        const bool demo = QStandardPaths::findExecutable("flatpak").isEmpty() || qEnvironmentVariable("NEBULA_DEMO") == "1";
        const Desktop desk(demo);
        app.setStyleSheet(makeStyle(desk.str("accent")));
        WelcomeWizard wizard(demo);
        wizard.setStep(cli.value(step).toInt());
        if (cli.isSet(screenshot))
            QTimer::singleShot(cli.value(delay).toInt(), &wizard, [&] {
                wizard.grab().save(cli.value(screenshot));
                wizard.reject();
            });
        wizard.exec();
        return 0;
    }

    if (cli.isSet(tray)) {
        // une seule icône par session
        QString runtime = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
        if (runtime.isEmpty()) runtime = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
        QLockFile lock(runtime + "/nebula-tray.lock");
        lock.setStaleLockTime(0);
        if (!cli.isSet(screenshot) && !lock.tryLock(0)) return 0;
        QApplication::setQuitOnLastWindowClosed(false);
        Desktop desktop(QStandardPaths::findExecutable("flatpak").isEmpty() || qEnvironmentVariable("NEBULA_DEMO") == "1");
        app.setStyleSheet(makeStyle(desktop.str("accent")));
        QuickSettings quick(&desktop, desktop.demo());
        // Hyprland : sans agent polkit, les actions root ne pourraient pas demander le mot de passe
        if (!cli.isSet(screenshot) && qEnvironmentVariable("NEBULA_DEMO") != "1") QTimer::singleShot(3000, &quick, [] { session::ensurePolkitAgent(); });
        if (!cli.isSet(screenshot)) QTimer::singleShot(3000, &desktop, [&desktop] { desktop.applyHyprland(); });
        // mode sombre automatique et fond au fil de la journée : vérifiés chaque minute (quelques microsecondes)
        QTimer autoTheme;
        autoTheme.setTimerType(Qt::VeryCoarseTimer);
        QObject::connect(&autoTheme, &QTimer::timeout, &desktop, [&desktop] {
            desktop.reload();
            desktop.evaluateAuto(QDateTime::currentDateTime());
        });
        if (!cli.isSet(screenshot)) {
            autoTheme.start(60 * 1000);
            QTimer::singleShot(5000, &desktop, [&desktop] { desktop.evaluateAuto(QDateTime::currentDateTime()); });
        }
        if (cli.isSet(screenshot)) {
            quick.panel()->popupAt(QGuiApplication::primaryScreen()->availableGeometry().center());
            QTimer::singleShot(cli.value(delay).toInt(), &quick, [&] {
                quick.panel()->grab().save(cli.value(screenshot));
                QApplication::quit();
            });
        }
        return QApplication::exec();
    }

    Backend backend;
    Profile::mark("backend");
    Desktop desktop(backend.demo());
    // Hyprland : agent polkit lancé s'il manque (après l'affichage, pour ne pas retarder la première image)
    if (!backend.demo()) QTimer::singleShot(1500, &backend, [] { session::ensurePolkitAgent(); });
    QTimer::singleShot(1500, &desktop, [&desktop] { desktop.applyHyprland(); });  // fenêtres gélatineuses
    Profile::mark("backend + réglages");
    app.setStyleSheet(makeStyle(desktop.str("accent")));
    Profile::mark("feuille de style");
    Flathub flathub;
    MainWindow win(&backend, &flathub, &desktop);
    Profile::mark("fenêtre construite");

    const QString start = cli.isSet(tools) ? "tools" : cli.isSet(drivers) ? "drivers"
                          : cli.isSet(customize) ? "customize" : cli.value(page);
    if (!start.isEmpty()) win.go(start, false);
    if (cli.isSet(search)) {
        win.searchBox()->setText(cli.value(search));
        win.doSearch();
    }
    if (cli.isSet(details)) win.showDetails(cli.value(details));
    if (cli.isSet(openFile))
        QTimer::singleShot(400, &win, [&win, f = cli.value(openFile)] { win.openPackageFile(f); });
    if (cli.isSet(palette))
        QTimer::singleShot(300, &win, [&win, q = cli.value(palette)] {
            win.searchBox()->setText(q);
            QTimer::singleShot(250, &win, [&win] { win.searchPopup()->refresh(true); });
        });
    if (cli.isSet(setting)) {
        const QString target = cli.value(setting);
        win.goToSetting(target.section(':', 0, 0), target.section(':', 1));
    }

    // Applications de départ choisies dans l'assistant d'accueil : installées une seule fois par la file
    // normale (liste lue puis effacée), une fois la liste des applications déjà installées connue.
    if (!cli.isSet(screenshot) && !cli.isSet(bench) && !cli.isSet(tour)) {
        const QStringList starters = WelcomeWizard::readStarterApps(WelcomeWizard::starterFile());
        QFile::remove(WelcomeWizard::starterFile());
        if (!starters.isEmpty()) {
            auto conn = std::make_shared<QMetaObject::Connection>();
            *conn = QObject::connect(&backend, &Backend::installedChanged, &win, [&backend, conn, starters] {
                QObject::disconnect(*conn);
                for (const QString& id : starters) backend.install(id, findApp(id)->name);
            });
            backend.refreshInstalled();
        }
    }

    // apparition en fondu de la fenêtre
    win.setWindowOpacity(0.0);
    win.show();
    Profile::mark("show()");
    QTimer::singleShot(0, &win, [] { Profile::mark("premier affichage (boucle d'événements)"); });
    // --bench : temps jusqu'à la première image, puis mémoire une fois la page d'accueil chargée
    if (cli.isSet(bench)) {
        QTimer::singleShot(0, &win, [&win, file = cli.value(bench)] {
            const double firstFrame = Profile::clock().nsecsElapsed() / 1e6;
            QTimer::singleShot(3000, &win, [file, firstFrame] {
                QFile f(file);
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
                    QTextStream(&f) << "first_frame_ms " << QString::number(firstFrame, 'f', 1) << "\n"
                                    << "rss_kib " << Profile::residentKiB() << "\n";
                QApplication::quit();
            });
        });
    }
    auto* fade = new QPropertyAnimation(&win, "windowOpacity", &win);
    fade->setDuration(450);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    fade->start(QAbstractAnimation::DeleteWhenStopped);

    // Visite automatique (tests) : parcourt toutes les pages, simule un glissement
    // à deux doigts, ouvre une fiche, revient, et enregistre des captures.
    if (cli.isSet(tour)) {
        const QString dir = cli.value(tour);
        auto t = std::make_shared<int>(800);
        auto at = [&win, t](int dt, std::function<void()> fn) {
            *t += dt;
            QTimer::singleShot(*t, &win, std::move(fn));
        };
        auto shot = [&win, dir](const QString& name) { win.grab().save(dir + "/" + name + ".png"); };
        for (const char* page : {"explore", "installed", "updates", "customize", "tools", "drivers", "discover"}) {
            at(700, [&win, page] { win.go(page); qInfo("page %s", page); });
            if (QString(page) == "customize") at(150, [shot] { shot("transition"); });
            at(1100, [shot, page] { shot(page); });
        }
        at(600, [&win] {
            QWheelEvent ev(QPointF(600, 400), QPointF(600, 400), QPoint(0, 0), QPoint(-400, 0), Qt::NoButton,
                           Qt::NoModifier, Qt::NoScrollPhase, false);
            QApplication::sendEvent(&win, &ev);
            qInfo("glissement à deux doigts envoyé");
        });
        at(1200, [shot] { shot("after-swipe"); });
        at(300, [&win] { win.showDetails("org.vinegarhq.Sober"); });
        at(4000, [shot] { shot("details"); });
        at(300, [&win] { win.back(); });
        at(1200, [shot] { shot("after-back"); QApplication::quit(); });
    }

    if (cli.isSet(screenshot)) {
        QTimer::singleShot(cli.value(delay).toInt(), &win, [&] {
            if (const int px = cli.value(scroll).toInt(); px > 0)
                for (QScrollArea* sa : win.findChildren<QScrollArea*>())
                    if (sa->isVisible()) sa->verticalScrollBar()->setValue(px);
            QCoreApplication::processEvents();
            win.grab().save(cli.value(screenshot));
            QApplication::quit();
        });
    }
    return QApplication::exec();
}
