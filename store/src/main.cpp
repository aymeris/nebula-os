// Nébula Store — applications, pilotes, personnalisation et boîte à outils de Nébula OS.
// Usage : nebula-store [--tools|--drivers|--customize|--page NOM] [--search TEXTE] [--details ID]
#include <QApplication>
#include <QCommandLineParser>
#include <QFont>
#include <QImageReader>
#include <QFile>
#include <QLineEdit>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QPropertyAnimation>
#include <QTimer>
#include <QWheelEvent>
#include <functional>
#include <memory>

#include "backend.h"
#include "desktop.h"
#include "data.h"
#include "mainwindow.h"
#include "pages.h"
#include "profile.h"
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

    report << QString() << QStringLiteral("%1 échec(s)").arg(failures);
    QFile f(reportPath);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) f.write(report.join('\n').toUtf8() + '\n');
    return failures;
}

int main(int argc, char* argv[]) {
    Profile::mark("main");
    // Sécurité : une image piégée ne peut pas réclamer plus de 64 Mo de mémoire au décodage.
    QImageReader::setAllocationLimit(64);
    QApplication app(argc, argv);
    Profile::mark("QApplication");
    QApplication::setApplicationName("Nébula Store");
    QApplication::setApplicationVersion("2.0");
    QApplication::setDesktopFileName("nebula-store");
    QApplication::setStyle("Fusion");
    QFont font;
    font.setFamilies({"Inter", "Segoe UI", "Noto Sans", "Cantarell"});
    font.setPointSizeF(10);
    QApplication::setFont(font);

    QCommandLineParser cli;
    cli.setApplicationDescription("Applications, pilotes et personnalisation de Nébula OS");
    cli.addHelpOption();
    cli.addVersionOption();
    QCommandLineOption tools("tools", "Ouvrir la boîte à outils");
    QCommandLineOption drivers("drivers", "Ouvrir la page Pilotes & matériel");
    QCommandLineOption customize("customize", "Ouvrir le centre de personnalisation");
    QCommandLineOption page("page", "Ouvrir une page", "nom");
    QCommandLineOption search("search", "Lancer une recherche", "texte");
    QCommandLineOption details("details", "Ouvrir la fiche d'une application", "id");
    QCommandLineOption screenshot("screenshot", "Capture d'écran puis quitter (tests)", "fichier");
    QCommandLineOption delay("delay", "Délai avant capture (ms)", "ms", "2500");
    QCommandLineOption selftest("selftest", "Auto-test de sécurité (rapport dans un fichier)", "fichier");
    QCommandLineOption tour("tour", "Visite automatique de toutes les pages avec captures (tests)", "dossier");
    cli.addOptions({tools, drivers, customize, page, search, details, screenshot, delay, tour, selftest});
    cli.process(app);
    if (cli.isSet(selftest)) return runSelfTest(cli.value(selftest));

    Backend backend;
    Desktop desktop(backend.demo());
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

    // apparition en fondu de la fenêtre
    win.setWindowOpacity(0.0);
    win.show();
    Profile::mark("show()");
    QTimer::singleShot(0, &win, [] { Profile::mark("premier affichage (boucle d'événements)"); });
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
            win.grab().save(cli.value(screenshot));
            QApplication::quit();
        });
    }
    return QApplication::exec();
}
