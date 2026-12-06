#include "pages.h"

#include <algorithm>
#include <QHBoxLayout>
#include <QDir>
#include <QFile>
#include <QClipboard>
#include <QFileDialog>
#include <QGuiApplication>
#include <QInputDialog>
#include <QJsonArray>
#include <QLineEdit>
#include <QSlider>
#include <QSysInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QPointer>
#include <QProcess>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTimer>
#include <functional>
#include <memory>

#include "backend.h"
#include "data.h"
#include "customize.h"
#include "fx.h"
#include "icons.h"
#include "library.h"
#include "mainwindow.h"
#include "theme.h"
#include "settingsindex.h"

// ─────────────────────────────────────────────────────────────── bandeau Roblox
static QFrame* robloxSpotlight(MainWindow* win) {
    auto* f = new QFrame;
    f->setObjectName("spotlight");
    f->setStyleSheet("#spotlight { border-radius: 22px; border: 1px solid rgba(255,255,255,0.10);"
                     " background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #7f1d1d, stop:0.45 #4c1d95,"
                     " stop:1 #111827); }");
    f->setFixedHeight(132);
    auto* h = new QHBoxLayout(f);
    h->setContentsMargins(26, 18, 26, 18);
    h->setSpacing(20);
    h->addWidget(new AppIcon(win->flathub(), "org.vinegarhq.Sober", "Roblox", 84));
    auto* col = new QVBoxLayout;
    col->setSpacing(4);
    QLabel* k = makeLabel("À LA UNE · JEUX");
    k->setStyleSheet("color: rgba(255,255,255,0.7); font-size: 11px; font-weight: 700; letter-spacing: 2px;");
    QLabel* t = makeLabel("Roblox sur Nébula OS");
    t->setStyleSheet("color: white; font-size: 22px; font-weight: 800;");
    QLabel* s = makeLabel("Jouez à Roblox nativement grâce à Sober, et à Minecraft avec Prism Launcher.", {}, true);
    s->setStyleSheet("color: rgba(255,255,255,0.82); font-size: 13px;");
    col->addWidget(k);
    col->addWidget(t);
    col->addWidget(s);
    h->addLayout(col, 1);
    auto* actions = new AppActions(win->backend(), "org.vinegarhq.Sober", "Roblox (Sober)", false);
    actions->setFixedWidth(200);
    h->addWidget(actions);
    QPushButton* pack = makeButton("Pack Roblox & Minecraft", "heroGhost");
    QObject::connect(pack, &QPushButton::clicked, f, [win] { win->installPack(packs().first()); });
    h->addWidget(pack);
    return f;
}

static FlowWidget* packGrid(MainWindow* win) {
    auto* grid = new FlowWidget;
    for (const Pack& p : packs()) {
        auto* card = grid->add(new FeatureCard(p.name, p.summary, p.icon, p.color1, p.color2, "Installer le pack"));
        auto install = [win, p] { win->installPack(p); };
        QObject::connect(card->action, &QPushButton::clicked, card, install);
        QObject::connect(card, &ClickableFrame::clicked, card, install);
    }
    return grid;
}

static AppCard* appCard(MainWindow* win, const QString& id, const QString& name, const QString& summary,
                        const QString& iconUrl = {}) {
    auto* card = new AppCard(win->backend(), win->flathub(), id, name, summary, iconUrl);
    QObject::connect(card, &ClickableFrame::clicked, card, [win, id] { win->showDetails(id); });
    return card;
}

// ─────────────────────────────────────────────────────────────── Découvrir
DiscoverPage::DiscoverPage(MainWindow* win) {
    auto* hero = new HeroBanner;
    connect(hero->explore, &QPushButton::clicked, this, [win] { win->showExplore(QString()); });
    connect(hero->tools, &QPushButton::clicked, this, [win] { win->go("tools"); });
    lay->addWidget(hero);
    lay->addWidget(robloxSpotlight(win));

    section("Catégories");
    auto* cats = new FlowWidget(14);
    for (const Category& c : categories()) {
        auto* tile = cats->add(new CategoryTile(c));
        connect(tile, &ClickableFrame::clicked, this, [win, id = c.id] { win->showExplore(id); });
    }
    lay->addWidget(cats);

    section("Packs en un clic", "Tout ce qu'il faut pour un usage, installé d'un coup");
    lay->addWidget(packGrid(win));

    section("Incontournables", "Les applications préférées des utilisateurs de Nébula");
    auto* featured = new FlowWidget;
    QList<App> list;
    for (const App& a : apps())
        if (a.featured) list << a;
    fillInBatches(this, featured, list, win);
    lay->addWidget(featured);
    lay->addStretch(1);
}

// ─────────────────────────────────────────────────────────────── Explorer
ExplorePage::ExplorePage(MainWindow* win) : m_win(win), m_group(new QButtonGroup(this)) {
    header("Explorer", "Parcourez la sélection Nébula, ou cherchez parmi tout Flathub avec la barre de recherche.");
    auto* chips = new FlowWidget(8);
    QList<QPair<QString, QString>> list = {{QString(), "Tout"}};
    for (const Category& c : categories()) list.append({c.id, c.name});
    for (const auto& [cid, name] : list) {
        auto* b = new QPushButton(name);
        b->setObjectName("filterChip");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setProperty("cid", cid);
        m_group->addButton(b);
        chips->add(b);
        connect(b, &QPushButton::clicked, this, [this, cid = cid] { setCategory(cid); });
    }
    lay->addWidget(chips);
    m_grid = new FlowWidget;
    lay->addWidget(m_grid);
    lay->addStretch(1);
    setCategory(QString());
}

void ExplorePage::setCategory(const QString& cid) {
    for (QAbstractButton* b : m_group->buttons()) b->setChecked(b->property("cid").toString() == cid);
    m_grid->clear();
    QList<App> list;
    for (const App& a : apps())
        if (cid.isEmpty() || a.category == cid) list << a;
    const int gen = ++m_generation;
    fillInBatches(this, m_grid, list, m_win, [this, gen] { return gen == m_generation; });
    verticalScrollBar()->setValue(0);
}

void fillInBatches(QObject*, FlowWidget* grid, QList<App> items, MainWindow* win, std::function<bool()> stillValid) {
    // Un minuteur rattaché à la grille : détruit avec elle, aucune fuite si la page change.
    auto* timer = new QTimer(grid);
    auto pending = std::make_shared<QList<App>>(std::move(items));
    auto step = [grid, timer, pending, win, stillValid] {
        if (stillValid && !stillValid()) {
            timer->deleteLater();
            return;
        }
        for (int n = 0; n < 24 && !pending->isEmpty(); ++n) {
            const App a = pending->takeFirst();
            grid->add(appCard(win, a.id, a.name, a.summary));
        }
        if (pending->isEmpty()) timer->deleteLater();
    };
    step();
    if (!pending->isEmpty()) {
        QObject::connect(timer, &QTimer::timeout, grid, step);
        timer->start(0);
    }
}
// ─────────────────────────────────────────────────────────────── Installées
static QFrame* appRow(MainWindow* win, const QString& id, const QString& name, const QString& subtitle) {
    auto* f = new QFrame;
    f->setObjectName("card");
    f->setFixedHeight(78);
    auto* l = new QHBoxLayout(f);
    l->setContentsMargins(16, 10, 16, 10);
    l->setSpacing(14);
    l->addWidget(new AppIcon(win->flathub(), id, name, 46));
    auto* col = new QVBoxLayout;
    col->setSpacing(2);
    col->addWidget(makeLabel(name, "cardTitle"));
    col->addWidget(makeLabel(subtitle, "small"));
    l->addLayout(col, 1);
    auto* actions = new AppActions(win->backend(), id, name);
    actions->setFixedWidth(150);
    l->addWidget(actions);
    return f;
}

InstalledPage::InstalledPage(MainWindow* win) : m_win(win) {
    connect(win->backend(), &Backend::installedChanged, this, &InstalledPage::rebuild);
    connect(win->backend(), &Backend::operationFinished, this, [this](Operation* op, bool) {
        if (op->kind == QLatin1String("tool-deb")) QTimer::singleShot(0, this, &InstalledPage::rebuild);
    });
    rebuild();
}

void InstalledPage::rebuild() {
    clear();
    const auto& inst = m_win->backend()->installed();
    header("Installées", QStringLiteral("%1 application(s) Flatpak sur cet ordinateur").arg(inst.size()));
    if (inst.isEmpty())
        lay->addWidget(makeLabel("Aucune application pour l'instant. Allez faire un tour dans « Découvrir » ✦", "muted"));
    QList<QPair<QString, QString>> sorted;
    for (auto it = inst.cbegin(); it != inst.cend(); ++it) sorted.append({it.key(), it.value()});
    std::sort(sorted.begin(), sorted.end(),
              [](const auto& a, const auto& b) { return a.second.compare(b.second, Qt::CaseInsensitive) < 0; });
    Backend* b = m_win->backend();
    auto* bar = new QHBoxLayout;
    bar->setSpacing(10);
    QPushButton* exportBtn = makeButton("Exporter la liste", "ghost", "upload", "#e6e8f5");
    exportBtn->setToolTip("Enregistre la liste de vos applications (.nebula-apps) pour les réinstaller ailleurs");
    exportBtn->setEnabled(!inst.isEmpty());
    QPushButton* importBtn = makeButton("Importer une liste", "ghost", "download", "#e6e8f5");
    QPushButton* usbBtn = makeButton("Copier sur une clé USB", "ghost", "usb", "#e6e8f5");
    usbBtn->setToolTip("Pour installer ces applications sur un autre PC sans Internet");
    usbBtn->setEnabled(!inst.isEmpty());
    bar->addWidget(exportBtn);
    bar->addWidget(importBtn);
    bar->addWidget(usbBtn);
    bar->addStretch(1);
    lay->addLayout(bar);
    connect(exportBtn, &QPushButton::clicked, this, [this, b] {
        const QString path = QFileDialog::getSaveFileName(this, "Exporter ma liste d'applications",
                                                          QDir::homePath() + "/mes-applications.nebula-apps",
                                                          "Liste Nébula (*.nebula-apps)");
        if (path.isEmpty()) return;
        QString err;
        const bool ok = Library::exportApps(path, b->installed(), &err);
        m_win->toast()->showMessage(ok ? QStringLiteral("Liste exportée") : err, ok);
    });
    connect(importBtn, &QPushButton::clicked, this, [this, b] {
        const QString path = QFileDialog::getOpenFileName(this, "Importer une liste d'applications", QDir::homePath(),
                                                          "Liste Nébula (*.nebula-apps)");
        if (path.isEmpty()) return;
        QString err;
        QMap<QString, QString> todo = Library::importApps(path, &err);
        for (auto it = todo.begin(); it != todo.end();)
            it = b->state(it.key()) == QLatin1String("available") ? std::next(it) : todo.erase(it);
        if (todo.isEmpty()) {
            m_win->toast()->showMessage(err.isEmpty() ? QStringLiteral("Rien de nouveau à installer") : err, err.isEmpty());
            return;
        }
        QStringList names = todo.values().mid(0, 12);
        if (todo.size() > 12) names << QStringLiteral("…");
        if (!askConfirm(this, "Importer une liste",
                        QStringLiteral("Installer %1 application(s) depuis Flathub ?\n\n%2%3")
                            .arg(todo.size())
                            .arg(names.join(", ").toHtmlEscaped(), err.isEmpty() ? QString() : "\n\n" + err),
                        "Installer"))
            return;
        for (auto it = todo.cbegin(); it != todo.cend(); ++it) b->install(it.key(), it.value());
    });
    connect(usbBtn, &QPushButton::clicked, this, [this, b] {
        const QStringList vols = Backend::usbVolumes();
        if (vols.isEmpty()) {
            m_win->toast()->showMessage("Branchez une clé USB (avec assez de place), puis réessayez", false);
            return;
        }
        QString vol = vols.first();
        if (vols.size() > 1) {
            bool ok = false;
            vol = QInputDialog::getItem(this, "Copier sur une clé USB", "Clé ou disque :", vols, 0, false, &ok);
            if (!ok) return;
        }
        if (!askConfirm(this, "Copier sur une clé USB",
                        QStringLiteral("Copier vos %1 applications sur %2 ?\n\nSur l'autre PC Nébula OS, branchez la clé : "
                                       "le store s'en servira tout seul pour installer sans Internet.")
                            .arg(b->installed().size())
                            .arg(vol.toHtmlEscaped()),
                        "Copier"))
            return;
        b->copyAppsToUsb(vol, b->installed().keys());
    });

    for (const auto& [id, name] : sorted) lay->addWidget(appRow(m_win, id, name, id));

    const QMap<QString, QString> wish = Library::wishlist();
    if (!wish.isEmpty()) {
        section("Liste de souhaits", "Les applications gardées pour plus tard");
        for (auto it = wish.cbegin(); it != wish.cend(); ++it) {
            QFrame* row = appRow(m_win, it.key(), it.value(), "Gardée pour plus tard");
            QPushButton* drop = makeButton("Retirer de la liste", "ghost", {}, "#e6e8f5");
            connect(drop, &QPushButton::clicked, this, [this, id = it.key()] {
                Library::setWished(id, {}, false);
                QTimer::singleShot(0, this, &InstalledPage::rebuild);
            });
            static_cast<QHBoxLayout*>(row->layout())->insertWidget(2, drop);
            lay->addWidget(row);
        }
    }

    const QStringList debs = b->debs();
    if (!debs.isEmpty()) {
        section("Paquets .deb", "Installés depuis un fichier, avec votre accord");
        for (const QString& pkg : debs) {
            auto* row = new QFrame;
            row->setObjectName("card");
            auto* h = new QHBoxLayout(row);
            h->setContentsMargins(16, 10, 16, 10);
            h->addWidget(makeLabel(pkg, "cardTitle"), 1);
            QPushButton* rm = makeButton("Retirer", "ghost", "trash", "#e6e8f5");
            connect(rm, &QPushButton::clicked, this, [this, b, pkg] {
                if (askConfirm(this, "Retirer un paquet", QStringLiteral("Désinstaller %1 ?").arg(pkg), "Retirer")) b->removeDeb(pkg);
            });
            h->addWidget(rm);
            lay->addWidget(row);
        }
    }

    const QList<Library::Event> hist = Library::history();
    if (!hist.isEmpty()) {
        section("Historique", "Ce que le store a installé, retiré ou mis à jour (gardé sur ce PC uniquement)");
        static const QHash<QString, QString> verbs{{"install", "Installé"}, {"remove", "Retiré"}, {"update", "Mis à jour"}};
        for (const Library::Event& e : hist.mid(0, 30))
            lay->addWidget(makeLabel(QStringLiteral("%1 — %2 : %3")
                                         .arg(QLocale().toString(e.when, QLocale::ShortFormat), verbs.value(e.kind), e.name),
                                     "small"));
        QPushButton* clearBtn = makeButton("Effacer l'historique", "ghost", "trash", "#e6e8f5");
        connect(clearBtn, &QPushButton::clicked, this, [this] {
            if (!askConfirm(this, "Effacer l'historique", "Effacer tout l'historique des installations ?", "Effacer")) return;
            Library::clearHistory();
            QTimer::singleShot(0, this, &InstalledPage::rebuild);
        });
        lay->addWidget(clearBtn, 0, Qt::AlignLeft);
    }
    lay->addStretch(1);
}

// ─────────────────────────────────────────────────────────────── Mises à jour
UpdatesPage::UpdatesPage(MainWindow* win) : m_win(win) {
    connect(win->backend(), &Backend::updatesChanged, this, &UpdatesPage::rebuild);
    rebuild();
}

void UpdatesPage::rebuild() {
    clear();
    Backend* b = m_win->backend();
    const QStringList ups = b->updates();
    header("Mises à jour");
    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    QPushButton* appsBtn = makeButton("Mettre à jour les applications", "primary", "download");
    appsBtn->setEnabled(!ups.isEmpty());
    connect(appsBtn, &QPushButton::clicked, this, [b] { b->updateApps(); });
    QPushButton* fullBtn = makeButton("Mise à jour complète du système", "ghost", "refresh", "#e6e8f5");
    connect(fullBtn, &QPushButton::clicked, this, [this] { m_win->runTool("update"); });
    QPushButton* checkBtn = makeButton("Vérifier", "ghost", "search", "#e6e8f5");
    connect(checkBtn, &QPushButton::clicked, this, [b] { b->refreshUpdates(); });
    row->addWidget(appsBtn);
    row->addWidget(fullBtn);
    row->addWidget(checkBtn);
    row->addStretch(1);
    lay->addLayout(row);
    // nouvelle version de Nébula OS (store, modes de performance, outils, thème)
    if (!b->systemUpdate().isEmpty()) {
        auto* card = new QFrame;
        card->setObjectName("panel");
        auto* h = new QHBoxLayout(card);
        h->setContentsMargins(20, 16, 20, 16);
        h->setSpacing(16);
        auto* logo = new QLabel;
        logo->setPixmap(gradientTile(52, Accent::primary(), "#22d3ee", "sparkles"));
        h->addWidget(logo);
        auto* col = new QVBoxLayout;
        col->setSpacing(2);
        col->addWidget(makeLabel(QStringLiteral("Nébula OS %1 est disponible").arg(b->systemUpdate()), "cardTitle"));
        col->addWidget(makeLabel(QStringLiteral("Vous avez la version %1. Nouveautés et corrections du store, des modes de "
                                                "performance, des outils et du thème. Sur Btrfs, un point de "
                                                "restauration est créé avant l'installation.").arg(b->systemVersion()),
                                 "small", true));
        h->addLayout(col, 1);
        QPushButton* go = makeButton("Mettre à jour Nébula OS", "primary", "download");
        connect(go, &QPushButton::clicked, this, [this] { m_win->runTool("update"); });
        h->addWidget(go);
        lay->addSpacing(8);
        lay->addWidget(card);
    }
    if (!ups.isEmpty()) {
        lay->addWidget(makeLabel(QStringLiteral("%1 application(s) peuvent être mises à jour").arg(ups.size()), "muted"));
        for (const QString& id : ups) {
            const QString name = b->installed().value(id, m_win->appName(id));
            auto* r = new QFrame;
            r->setObjectName("card");
            r->setFixedHeight(70);
            auto* h = new QHBoxLayout(r);
            h->setContentsMargins(16, 8, 16, 8);
            h->setSpacing(14);
            h->addWidget(new AppIcon(m_win->flathub(), id, name, 42));
            h->addWidget(makeLabel(name, "cardTitle"), 1);
            h->addWidget(makeLabel("Nouvelle version disponible", "chip"));
            lay->addWidget(r);
        }
    } else if (b->systemUpdate().isEmpty()) {
        auto* ok = new QHBoxLayout;
        ok->setSpacing(16);
        auto* tile = new QLabel;
        tile->setPixmap(gradientTile(64, "#10b981", "#22d3ee", "check"));
        ok->addWidget(tile);
        auto* col = new QVBoxLayout;
        col->addWidget(makeLabel("Tout est à jour", "h2"));
        col->addWidget(makeLabel("Vos applications sont dans leur dernière version.", "muted"));
        ok->addLayout(col);
        ok->addStretch(1);
        lay->addSpacing(20);
        lay->addLayout(ok);
    }
    lay->addStretch(1);
}

// ─────────────────────────────────────────────────────────────── Boîte à outils
FlowWidget* toolGrid(MainWindow* win, const QString& group) {
    auto* grid = new FlowWidget;
    const bool live = isLiveSession();
    for (const Tool& t : tools()) {
        if (t.group != group || (t.liveOnly && !live)) continue;
        // instantanés : seulement sur un système installé (pas sur la clé USB)
        if (live && (t.id == QLatin1String("undo-update") || t.id == QLatin1String("restore-point"))) continue;
        const QString text = (t.action.isEmpty() ? QString() : QStringLiteral("🔒 ")) + t.summary;
        auto* card = grid->add(new FeatureCard(t.name, text, t.icon, t.color1, t.color2, "Lancer"));
        auto run = [win, id = t.id] { win->runTool(id); };
        QObject::connect(card->action, &QPushButton::clicked, card, run);
        QObject::connect(card, &ClickableFrame::clicked, card, run);
        if (t.action.isEmpty()) continue;
        // 100 % modifiable : un outil installé par le store affiche son état et peut être retiré
        QPushButton* rm = makeButton("Retirer", "ghost", "trash");
        rm->setToolTip("Retire uniquement ce que cet outil a ajouté (paquets et réglages)");
        card->buttons->insertWidget(1, rm);
        Backend* b = win->backend();
        auto sync = [b, t, card, rm] {
            const bool on = b->toolInstalled(t);
            rm->setVisible(on);
            card->action->setText(on ? QStringLiteral("✓ Installé") : QStringLiteral("Lancer"));
            card->action->setToolTip(on ? QStringLiteral("Déjà installé : cliquez pour réinstaller ou mettre à jour") : QString());
        };
        sync();
        QObject::connect(rm, &QPushButton::clicked, card, [b, t] { b->removeTool(t); });
        QObject::connect(b, &Backend::operationFinished, card, [sync](Operation* op, bool) {
            if (op->kind.startsWith(QLatin1String("tool"))) sync();
        });
    }
    return grid;
}

ToolsPage::ToolsPage(MainWindow* win) {
    header("Boîte à outils", "Entretenez et personnalisez votre système sans ouvrir de terminal. "
                             "Les actions marquées 🔒 demandent votre mot de passe.");
    QPushButton* drivers = makeButton("Pilotes & matériel →", "ghost", "monitor", "#e6e8f5");
    connect(drivers, &QPushButton::clicked, this, [win] { win->go("drivers"); });
    lay->addWidget(drivers, 0, Qt::AlignLeft);
    section("Système");
    lay->addWidget(toolGrid(win, "system"));
    section("Jeux");
    lay->addWidget(toolGrid(win, "gaming"));
    section("Logiciels & services");
    lay->addWidget(toolGrid(win, "software"));
    section("Packs en un clic");
    lay->addWidget(packGrid(win));
    automationsSection(win);
    devicesSection(win);
    parentalSection(win);
    consoleSection(win);
    storeSection(win);
    lay->addStretch(1);
}

// 100 % modifiable : chaque automatisme du système a son interrupteur (pkexec nebula-helper auto …)
void ToolsPage::automationsSection(MainWindow* win) {
    Backend* b = win->backend();
    auto* card = new SettingsCard("Automatismes", "Ce que Nébula OS fait tout seul — à vous de choisir", "refresh",
                                  "#22c55e", "#0ea5e9");
    int shown = 0;
    for (const Backend::Automation& a : Backend::automations()) {
        if (!b->automationAvailable(a.id)) continue;
        auto* t = new ToggleSwitch(b->automationOn(a.id));
        t->setAccessibleName(a.title);
        QPointer<ToggleSwitch> g(t);
        auto sync = [b, g, id = a.id] {
            if (!g) return;
            const QSignalBlocker block(g);
            g->setChecked(b->automationOn(id));
        };
        connect(t, &ToggleSwitch::toggled, this, [b, id = a.id](bool on) { b->setAutomation(id, on); });
        // après l'opération (ou un mot de passe refusé), l'interrupteur montre l'état réel
        connect(b, &Backend::operationFinished, t, [sync](Operation* op, bool) {
            if (op->kind == QLatin1String("tool-auto")) sync();
        });
        card->row(a.title, a.summary, t);
        ++shown;
        if (a.id == QLatin1String("flatpak-updates")) {
            auto* hour = new Segmented({{-1, "Au démarrage"}, {3, "La nuit (3 h)"}, {12, "À midi"}, {20, "Le soir (20 h)"}},
                                       Library::updateHour());
            hour->setAccessibleName("Heure des mises à jour des applications");
            connect(hour, &Segmented::changed, this, [win](const QVariant& v) {
                const bool ok = Library::setUpdateHour(v.toInt());
                win->toast()->showMessage(ok ? QStringLiteral("Heure des mises à jour enregistrée")
                                             : QStringLiteral("Impossible d'enregistrer l'heure"), ok);
            });
            card->row("Heure des mises à jour", "Quand les applications se mettent à jour (si c'est activé)", hour);
        }
        if (a.id == QLatin1String("auto-clean")) {
            auto* freq = new Segmented({{"daily", "Chaque jour"}, {"weekly", "Chaque semaine"}, {"monthly", "Chaque mois"}},
                                       b->cleanFrequency());
            freq->setAccessibleName("Fréquence du nettoyage automatique");
            connect(freq, &Segmented::changed, this, [b](const QVariant& v) { b->setCleanFrequency(v.toString()); });
            card->row("Fréquence du nettoyage", "Quand le nettoyage automatique a lieu (s'il est activé)", freq);
        }
    }
    if (!shown) {
        delete card;
        return;
    }
    lay->addSpacing(28);
    lay->addWidget(card);
}

// Contrôle parental : horaires de connexion par compte enfant (le filtre familial est dans Automatismes)
void ToolsPage::parentalSection(MainWindow* win) {
    Backend* b = win->backend();
    if (isLiveSession() && !b->demo()) return;
    auto* card = new SettingsCard("Contrôle parental", "Horaires de connexion des comptes enfants (jamais des administrateurs)",
                                  "clock", "#22c55e", "#f59e0b");
    const QList<Backend::ChildAccount> kids = b->childAccounts();
    if (kids.isEmpty()) {
        QPushButton* users = makeButton("Créer un compte", "ghost", "plus", "#e6e8f5");
        connect(users, &QPushButton::clicked, this, [] { QProcess::startDetached("systemsettings", {"kcm_users"}); });
        card->row("Aucun compte enfant", "Créez d'abord un compte « standard » (pas administrateur) pour l'enfant", users);
    }
    for (const Backend::ChildAccount& k : kids) {
        auto* sg = new Segmented({{"off", "Sans limite"}, {"07-20", "7–20 h"}, {"08-21", "8–21 h"}, {"09-22", "9–22 h"}},
                                 k.hours.isEmpty() ? QStringLiteral("off") : k.hours);
        sg->setAccessibleName(QStringLiteral("Horaires de %1").arg(k.name));
        connect(sg, &Segmented::changed, this, [b, user = k.user](const QVariant& v) { b->setChildHours(user, v.toString()); });
        card->row(k.name, k.hours.isEmpty() ? QStringLiteral("Peut se connecter à toute heure")
                                            : QStringLiteral("Connexion possible de %1 h à %2 h (vérifiée à chaque connexion)")
                                                  .arg(k.hours.left(2).toInt()).arg(k.hours.mid(3, 2).toInt()),
                  sg);
    }
    lay->addSpacing(28);
    lay->addWidget(card);
}

// Mode console : session proposée au démarrage (visible une fois l'outil « Mode console » installé)
void ToolsPage::consoleSection(MainWindow* win) {
    Backend* b = win->backend();
    if (!b->consoleInstalled() || isLiveSession()) return;
    auto* card = new SettingsCard("Mode console", "Steam en plein écran à la manette (session « Nébula Console »)",
                                  "gamepad", "#f43f5e", "#22d3ee");
    auto* sg = new Segmented({{"desktop", "Bureau"}, {"console", "Console"}},
                             b->consoleDefault() ? QStringLiteral("console") : QStringLiteral("desktop"));
    sg->setAccessibleName("Session au démarrage");
    connect(sg, &Segmented::changed, this, [b](const QVariant& v) { b->setConsoleDefault(v.toString() == "console"); });
    card->row("Session au démarrage", "Présélectionnée à l'écran de connexion (et en connexion automatique)", sg);
    card->row("Revenir au bureau", "Dans Steam : Menu › Éteindre › Quitter Steam, puis choisissez « Plasma » à l'écran de connexion",
              nullptr);
    lay->addSpacing(28);
    lay->addWidget(card);
}

// Préférences du store lui-même
void ToolsPage::storeSection(MainWindow* win) {
    auto* card = new SettingsCard("Nébula Store", "Comment le store se comporte", "store", "#8b5cf6", "#22d3ee");
    auto* notes = new ToggleSwitch(Library::ratingsEnabled());
    notes->setAccessibleName("Notes publiques des applications");
    connect(notes, &ToggleSwitch::toggled, this, [](bool on) { Library::setRatingsEnabled(on); });
    card->row("Notes publiques des applications",
              "Étoiles venues d'ODRS (GNOME) sur les fiches ; seul l'identifiant de l'app est envoyé", notes);
    auto* assoc = new ToggleSwitch(Library::fileAssociations());
    assoc->setAccessibleName("Ouvrir les .deb et AppImage avec Nébula Store");
    connect(assoc, &ToggleSwitch::toggled, this, [win, assoc](bool on) {
        if (Library::setFileAssociations(on)) return;
        const QSignalBlocker block(assoc);
        assoc->setChecked(!on);
        win->toast()->showMessage("Réglage impossible à enregistrer", false);
    });
    auto* reboot = new ToggleSwitch(Library::rebootNotify());
    reboot->setAccessibleName("Prévenir quand un redémarrage est nécessaire");
    connect(reboot, &ToggleSwitch::toggled, this, [](bool on) { Library::setRebootNotify(on); });
    card->row("Prévenir quand il faut redémarrer", "Une notification après une mise à jour du noyau ou du système", reboot);
    auto* crash = new ToggleSwitch(Library::crashNotify());
    crash->setAccessibleName("Proposer un rapport après un plantage");
    connect(crash, &ToggleSwitch::toggled, this, [](bool on) { Library::setCrashNotify(on); });
    card->row("Proposer un rapport après un plantage",
              "Désactivé par défaut. Une notification propose de créer un rapport anonyme ; rien n'est envoyé sans vous",
              crash);
    card->row("Ouvrir les .deb et AppImage", "Double-clic dans l'explorateur : le store explique, demande confirmation, "
                                             "puis installe (.deb) ou lance (AppImage)", assoc);
    lay->addSpacing(28);
    lay->addWidget(card);
}

// Batterie (limite de charge) et point d'accès Wi-Fi : masqués si le matériel ne le permet pas
void ToolsPage::devicesSection(MainWindow* win) {
    Backend* b = win->backend();
    if (!b->batteryLimitSupported() && !b->hasWifi()) return;
    auto* card = new SettingsCard("Batterie et partage de connexion", "Réglages du matériel, modifiables à tout moment",
                                  "battery", "#22c55e", "#f59e0b");
    if (b->batteryLimitSupported()) {
        auto* on = new ToggleSwitch(b->batteryLimit() > 0);
        on->setAccessibleName("Limiter la charge de la batterie");
        auto* box = new QWidget;
        auto* h = new QHBoxLayout(box);
        h->setContentsMargins(0, 0, 0, 0);
        auto* slider = new QSlider(Qt::Horizontal);
        slider->setRange(60, 100);
        slider->setSingleStep(5);
        slider->setPageStep(5);
        slider->setValue(b->batteryLimit() > 0 ? b->batteryLimit() : 80);
        slider->setMinimumWidth(160);
        slider->setAccessibleName("Charge maximale de la batterie");
        auto* value = makeLabel(QStringLiteral("%1 %").arg(slider->value()), "small");
        h->addWidget(slider);
        h->addWidget(value);
        connect(slider, &QSlider::valueChanged, value, [value, slider](int v) {
            const int snapped = v / 5 * 5;
            if (snapped != v) slider->setValue(snapped);
            value->setText(QStringLiteral("%1 %").arg(snapped));
        });
        connect(on, &ToggleSwitch::toggled, this, [b, slider](bool checked) { b->setBatteryLimit(checked ? slider->value() : 0); });
        connect(slider, &QSlider::sliderReleased, this, [b, on, slider] {
            if (on->isChecked()) b->setBatteryLimit(slider->value());
        });
        QPointer<ToggleSwitch> g(on);
        connect(b, &Backend::operationFinished, on, [b, g](Operation* op, bool) {
            if (!g || op->kind != QLatin1String("tool-battery")) return;
            const QSignalBlocker block(g);
            g->setChecked(b->batteryLimit() > 0);
        });
        card->row("Limiter la charge de la batterie",
                  "Arrête la charge avant 100 % : la batterie s'use beaucoup moins vite (idéal pour un portable souvent branché)", on);
        card->row("Charge maximale", "Entre 60 et 100 %", box);
    }
    if (b->hasWifi()) {
        auto* ssid = new QLineEdit(QSysInfo::machineHostName().left(24) + "-wifi");
        ssid->setObjectName("field");
        ssid->setMaxLength(32);
        ssid->setAccessibleName("Nom du point d'accès Wi-Fi");
        auto* pass = new QLineEdit;
        pass->setObjectName("field");
        pass->setEchoMode(QLineEdit::Password);
        pass->setMaxLength(63);
        pass->setPlaceholderText("8 caractères minimum");
        pass->setAccessibleName("Mot de passe du point d'accès Wi-Fi");
        auto* on = new ToggleSwitch(b->hotspotOn());
        on->setAccessibleName("Point d'accès Wi-Fi");
        QPointer<ToggleSwitch> g(on);
        connect(on, &ToggleSwitch::toggled, this, [b, g, ssid, pass, win](bool checked) {
            if (!checked) {
                b->setHotspot(false);
                return;
            }
            if (ssid->text().trimmed().isEmpty() || pass->text().size() < 8) {
                win->toast()->showMessage("Choisissez un nom et un mot de passe d'au moins 8 caractères", false);
                const QSignalBlocker block(g);
                g->setChecked(false);
                return;
            }
            b->setHotspot(true, ssid->text().trimmed(), pass->text());
        });
        connect(b, &Backend::operationFinished, on, [b, g](Operation* op, bool) {
            if (!g || op->kind != QLatin1String("hotspot")) return;
            const QSignalBlocker block(g);
            g->setChecked(b->hotspotOn());
        });
        card->row("Nom du réseau", "Le nom que verront vos autres appareils", ssid);
        card->row("Mot de passe", "Choisi par vous, jamais enregistré par le store (NetworkManager le garde)", pass);
        card->row("Point d'accès Wi-Fi", "Partage la connexion de ce PC (câble ou autre Wi-Fi) avec vos appareils", on);
    }
    lay->addSpacing(28);
    lay->addWidget(card);
}

// ─────────────────────────────────────────────────────────────── Pilotes & matériel
struct Check { bool ok; QString text; };

// Rapport de l'optimisation automatique (service nebula-autotune + session).
struct AutotuneReport {
    bool found = false;
    QStringList applied, notes;
};
static AutotuneReport readAutotune(bool demo) {
    AutotuneReport r;
    QFile f(QStringLiteral("/var/lib/nebula/autotune.json"));
    if (f.size() < 64 * 1024 && f.open(QIODevice::ReadOnly)) {
        const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
        for (const auto& v : o.value("applied").toArray()) r.applied << v.toString().left(200);
        for (const auto& v : o.value("notes").toArray()) r.notes << v.toString().left(200);
        r.found = !o.isEmpty();
    }
    QFile s(QDir::homePath() + "/.local/state/nebula/autotune-session.txt");
    if (s.size() < 16 * 1024 && s.open(QIODevice::ReadOnly | QIODevice::Text))
        for (const QString& line : QString::fromUtf8(s.readAll()).split(QChar('\n'), Qt::SkipEmptyParts)) r.applied << line.left(200);
    if (!r.found && demo) {  // aperçu en mode démo (Windows / développement)
        r.found = true;
        r.applied = {"Profil d'énergie : performances maximales", "PC fixe : Wi-Fi sans mise en veille (moins de latence)",
                     "Mémoire compressée : moitié de la RAM", "Échange mémoire réglé pour 15931 Mo (swappiness 150)",
                     "GameMode : Radeon (carte 1) en performances maximales pendant les jeux",
                     "Processeur AMD : pilote de fréquence amd-pstate actif", "Écran DP-1 réglé sur sa fréquence maximale"};
    }
    return r;
}
struct Action { QString text, style; std::function<void()> slot; };

static QFrame* hardwareCard(const QString& title, const QString& subtitle, const QString& c1, const QString& c2,
                            const QString& icon, const QList<Check>& checks, const QList<Action>& actions) {
    auto* f = new QFrame;
    f->setObjectName("card");
    f->setMinimumWidth(460);
    f->setMaximumWidth(620);
    auto* v = new QVBoxLayout(f);
    v->setContentsMargins(22, 20, 22, 18);
    v->setSpacing(12);
    auto* top = new QHBoxLayout;
    top->setSpacing(14);
    auto* tile = new QLabel;
    tile->setPixmap(gradientTile(52, c1, c2, icon));
    top->addWidget(tile, 0, Qt::AlignTop);
    auto* col = new QVBoxLayout;
    col->setSpacing(2);
    col->addWidget(makeLabel(title, "h2"));
    col->addWidget(makeLabel(subtitle, "small", true));
    top->addLayout(col, 1);
    v->addLayout(top);
    for (const Check& c : checks) {
        auto* row = new QHBoxLayout;
        row->setSpacing(10);
        auto* ic = new QLabel;
        ic->setPixmap(Icons::pixmap(c.ok ? "check" : "info", c.ok ? "#34d399" : "#fbbf24", 16));
        row->addWidget(ic, 0, Qt::AlignTop);
        QLabel* lab = makeLabel(c.text, "cardText", true);
        lab->setStyleSheet(QStringLiteral("font-size: 13px; color: %1;").arg(c.ok ? "#c8cbe1" : "#fde68a"));
        row->addWidget(lab, 1);
        v->addLayout(row);
    }
    if (!actions.isEmpty()) {
        auto* row = new QHBoxLayout;
        row->setSpacing(8);
        for (const Action& a : actions) {
            QPushButton* b = makeButton(a.text, a.style);
            QObject::connect(b, &QPushButton::clicked, b, a.slot);
            row->addWidget(b);
        }
        row->addStretch(1);
        v->addSpacing(4);
        v->addLayout(row);
    }
    return f;
}

DriversPage::DriversPage(MainWindow* win) : m_win(win) {}

void DriversPage::showEvent(QShowEvent* e) {
    ScrollPage::showEvent(e);
    if (!m_loaded) {
        m_loaded = true;
        refresh();
    }
}

void DriversPage::refresh() {
    clear();
    header("Pilotes & matériel", "Nébula détecte votre matériel et installe les bons pilotes pour vous.");
    lay->addWidget(makeLabel("Analyse du matériel…", "muted"));
    m_win->backend()->detectHardware(this, [this](const Hardware& hw) { render(hw); });
}

void DriversPage::render(const Hardware& hw) {
    static const QHash<QString, QStringList> vendorStyle = {
        {"amd", {"AMD", "#ed1c24", "#f97316"}},       {"nvidia", {"NVIDIA", "#76b900", "#22c55e"}},
        {"intel", {"Intel", "#0071c5", "#22d3ee"}},   {"broadcom", {"Broadcom", "#cc092f", "#f97316"}},
        {"realtek", {"Realtek", "#2563eb", "#22d3ee"}}, {"mediatek", {"MediaTek", "#f59e0b", "#ef4444"}},
        {"atheros", {"Qualcomm Atheros", "#3253dc", "#22d3ee"}}, {"qualcomm", {"Qualcomm", "#3253dc", "#22d3ee"}}};
    clear();
    header("Pilotes & matériel", "Nébula détecte votre matériel et installe les bons pilotes pour vous.");
    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    QPushButton* autoBtn = makeButton("Tout configurer automatiquement", "primary", "sparkles");
    connect(autoBtn, &QPushButton::clicked, this, [this] { m_win->runTool("drivers-auto"); });
    QPushButton* again = makeButton("Analyser à nouveau", "ghost", "refresh", "#e6e8f5");
    connect(again, &QPushButton::clicked, this, [this] { refresh(); });
    row->addWidget(autoBtn);
    row->addWidget(again);
    row->addStretch(1);
    lay->addLayout(row);

    section("Votre configuration");
    auto* grid = new FlowWidget;
    for (const Device& d : hw.devices) {
        QString vendor = d.vendor;
        vendor[0] = vendor[0].toUpper();
        const QStringList st = vendorStyle.value(d.vendor, {vendor, "#64748b", "#8b5cf6"});
        if (d.kind == "gpu") grid->add(gpuCard(d, st[0], st[1], st[2], hw.kernel, hw.mesa));
        else grid->add(netCard(d, st[0], st[1], st[2]));
    }
    if (!hw.cpu.model.isEmpty()) grid->add(cpuCard(hw.cpu));
    lay->addWidget(grid);

    section("Optimisation automatique");
    lay->addWidget(makeLabel("À chaque démarrage, Nébula analyse ce PC (processeur, mémoire, cartes graphiques, "
                             "écrans, portable ou fixe) et adapte ses réglages. Vos changements manuels sont respectés.",
                             "muted", true));
    const AutotuneReport at = readAutotune(m_win->backend()->demo());
    QList<Check> atChecks;
    for (const QString& a : at.applied) atChecks.append({true, a});
    for (const QString& n : at.notes) atChecks.append({false, n});
    if (!at.found) atChecks.append({false, "Analyse pas encore faite : elle a lieu au prochain démarrage."});
    auto* atGrid = new FlowWidget;
    atGrid->add(hardwareCard("Réglé pour ce PC", QStringLiteral("%1 réglage(s) adapté(s) automatiquement").arg(at.applied.size()),
                             "#22c55e", "#0ea5e9", "sparkles", atChecks, {}));
    lay->addWidget(atGrid);
    section("Autres pilotes et périphériques");
    lay->addWidget(toolGrid(m_win, "drivers"));
    lay->addStretch(1);
}

QWidget* DriversPage::gpuCard(const Device& dev, const QString& vendor, const QString& c1, const QString& c2,
                              const QString& kernel, const QString& mesa) {
    MainWindow* win = m_win;
    const QString drv = dev.driver.isEmpty() ? QStringLiteral("aucun") : dev.driver;
    QList<Check> checks;
    QList<Action> actions;
    QString sub;
    if (dev.vendor == "amd") {
        sub = QStringLiteral("%1 · %2 · pilote libre amdgpu, intégré au noyau").arg(vendor, dev.rdna4 ? "RDNA 4" : "Radeon");
        checks.append({drv == "amdgpu", "Pilote actif : " + drv});
        const QPair<int, int> needK = dev.rdna4 ? qMakePair(6, 14) : qMakePair(6, 1);
        const QPair<int, int> needM = dev.rdna4 ? qMakePair(25, 0) : qMakePair(23, 0);
        const bool kOk = versionTuple(kernel) >= needK, mOk = versionTuple(mesa) >= needM;
        checks.append({kOk, QStringLiteral("Noyau Linux %1").arg(kernel.isEmpty() ? "?" : kernel) +
                                (kOk ? QString() : QStringLiteral(" — %1.%2+ recommandé pour cette carte").arg(needK.first).arg(needK.second))});
        checks.append({mOk, QStringLiteral("Mesa (Vulkan RADV) %1").arg(mesa.isEmpty() ? "?" : mesa) +
                                (mOk ? QString() : QStringLiteral(" — %1.%2+ recommandé").arg(needM.first).arg(needM.second))});
        checks.append({true, "GameMode règle la carte en performances maximales pendant les jeux"});
        if (dev.rdna4) checks.append({true, "Astuce : activez « Resizable BAR / Smart Access Memory » dans le BIOS"});
        checks.append({true, "Overclocking, undervolt et ventilateurs : CoreCtrl (installé par « Optimiser »)"});
        actions.append({"Optimiser ma Radeon", "primary", [win] { win->runTool("amd"); }});
        actions.append({"Optimisations gaming", "ghost", [win] { win->runTool("gaming"); }});
    } else if (dev.vendor == "nvidia") {
        sub = QStringLiteral("%1 · pilote actuel : %2").arg(vendor, drv);
        const bool ok = drv == "nvidia";
        checks.append({ok, ok ? "Pilote propriétaire NVIDIA actif" : "Pilote libre « nouveau » : performances limitées en jeu"});
        actions.append({ok ? "Réinstaller le pilote" : "Installer le pilote NVIDIA", "primary", [win] { win->runTool("nvidia"); }});
    } else if (dev.vendor == "intel") {
        sub = QStringLiteral("%1 · pilote libre %2").arg(vendor, drv);
        checks.append({drv == "i915" || drv == "xe", "Pilote actif : " + drv});
        actions.append({"Accélération vidéo Intel", "primary", [win] { win->runTool("intel"); }});
    } else {
        sub = QStringLiteral("%1 · pilote %2").arg(vendor, drv);
        checks.append({drv != "aucun", "Pilote actif : " + drv});
    }
    return hardwareCard(dev.name, sub, c1, c2, "monitor", checks, actions);
}

QWidget* DriversPage::netCard(const Device& dev, const QString& vendor, const QString& c1, const QString& c2) {
    const bool wifi = dev.kind == "wifi";
    QList<Check> checks = {{!dev.driver.isEmpty(), dev.driver.isEmpty() ? "Aucun pilote chargé" : "Pilote actif : " + dev.driver}};
    QList<Action> actions;
    if (dev.vendor == "broadcom" && wifi && dev.driver != "wl" && dev.driver != "brcmfmac") {
        MainWindow* win = m_win;
        actions.append({"Installer le pilote Wi-Fi", "primary", [win] { win->runTool("broadcom"); }});
    }
    return hardwareCard(dev.name, QStringLiteral("%1 · %2").arg(vendor, wifi ? "Wi-Fi" : "Ethernet"), c1, c2,
                        wifi ? "wifi" : "globe", checks, actions);
}

QWidget* DriversPage::cpuCard(const CpuInfo& cpu) {
    const bool amd = cpu.model.contains("AMD") || cpu.model.contains("Ryzen");
    const QString drv = cpu.driver.isEmpty() ? QStringLiteral("?") : cpu.driver;
    QList<Check> checks = {{true, QStringLiteral("%1 threads").arg(cpu.threads)}};
    if (amd) {
        const bool ok = drv.startsWith("amd-pstate");
        checks.append({ok, "Pilote de fréquence : " + drv +
                               (ok ? QString() : " — amd-pstate s'active au prochain démarrage (paramètre amd_pstate=active)")});
    } else {
        checks.append({true, "Pilote de fréquence : " + drv});
    }
    checks.append({true, "Microcode processeur à jour via les mises à jour système"});
    MainWindow* win = m_win;
    QList<Action> actions = {{"Mode performance", "primary", [win] { win->runTool("performance"); }},
                             {"Mode économie", "ghost", [win] { win->runTool("battery"); }}};
    QString name = cpu.model;
    name.replace("6-Core Processor", "").replace("Processor", "");
    return hardwareCard(name.trimmed(), "Processeur", amd ? "#ed1c24" : "#0071c5", amd ? "#f97316" : "#22d3ee", "cpu",
                        checks, actions);
}

// ─────────────────────────────────────────────────────────────── Recherche
SearchPage::SearchPage(MainWindow* win) : m_win(win) {}

void SearchPage::search(const QString& query) {
    m_query = query;
    const int gen = ++m_generation;
    clear();
    header(QStringLiteral("Résultats pour « %1 »").arg(query));

    // ── réglages : on cherche avec ses mots (« batterie », « lag », « flou »…) ──
    const QList<SettingEntry> settings = searchSettings(query);
    if (!settings.isEmpty()) {
        section("Réglages");
        auto* box = new QVBoxLayout;
        box->setSpacing(8);
        for (const SettingEntry& e : settings) {
            auto* row = new ClickableFrame;
            row->setObjectName("panel");
            row->setFocusPolicy(Qt::StrongFocus);
            row->setCursor(Qt::PointingHandCursor);
            row->setAccessibleName(e.title);
            row->setAccessibleDescription(e.hint);
            row->setMaximumWidth(860);
            auto* h = new QHBoxLayout(row);
            h->setContentsMargins(14, 10, 14, 10);
            h->setSpacing(12);
            auto* ic = new QLabel;
            ic->setPixmap(gradientTile(34, "#8b5cf6", "#0ea5e9", e.icon));
            h->addWidget(ic);
            auto* col = new QVBoxLayout;
            col->setSpacing(1);
            col->addWidget(makeLabel(e.title, "cardTitle"));
            col->addWidget(makeLabel(e.hint, "muted", true));
            h->addLayout(col, 1);
            h->addWidget(makeLabel("Ouvrir ›", "muted"));
            connect(row, &ClickableFrame::clicked, this, [this, e] { m_win->goToSetting(e.page, e.anchor); });
            box->addWidget(row);
        }
        lay->addLayout(box);
    }

    QStringList known;
    auto* flow = new FlowWidget;
    for (const App& a : apps()) {
        const Category* cat = findCategory(a.category);  // « osint », « jeux »… trouvent toute la catégorie
        if (a.name.contains(query, Qt::CaseInsensitive) || a.summary.contains(query, Qt::CaseInsensitive) ||
            a.id.contains(query, Qt::CaseInsensitive) || (cat && cat->name.contains(query, Qt::CaseInsensitive))) {
            flow->add(appCard(m_win, a.id, a.name, a.summary));
            known << a.id;
        }
    }
    if (!known.isEmpty()) {
        section("Sélection Nébula");
        lay->addWidget(flow);
    } else {
        flow->deleteLater();
    }
    section("Sur Flathub");
    m_status = makeLabel("Recherche en cours…", "muted");
    lay->addWidget(m_status);
    m_remote = new FlowWidget;
    lay->addWidget(m_remote);
    lay->addStretch(1);
    m_win->flathub()->search(query, this, [this, gen, known](const QList<SearchHit>& all) {
        if (gen != m_generation || !m_remote) return;  // une recherche plus récente a été lancée
        QList<SearchHit> hits;
        for (const auto& h : all)
            if (!known.contains(h.id) && hits.size() < 30) hits << h;
        m_status->setText(hits.isEmpty() ? QStringLiteral("Aucun résultat (ou pas de connexion Internet).")
                                         : QStringLiteral("%1 application(s) trouvée(s)").arg(hits.size()));
        for (const auto& h : hits) {
            m_win->rememberName(h.id, h.name);
            m_remote->add(appCard(m_win, h.id, h.name, h.summary, h.icon));
        }
        QTimer::singleShot(0, this, [this] { verticalScrollBar()->setValue(0); });
    });
}

// ─────────────────────────────────────────────────────────────── Fiche d'application
// Sécurité : la description vient d'Internet. On ne garde qu'une liste blanche de balises
// de mise en forme, SANS aucun attribut (ni lien, ni image, ni style), et tout autre « < »
// est neutralisé, même une balise non fermée.
QString sanitizeDescription(QString desc) {
    static const QRegularExpression allowed(
        QStringLiteral("<(/?)(p|ul|ol|li|em|strong|b|i|code)\\b[^>]*>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression anyTag(QStringLiteral("<[^>]*>"));
    desc = desc.left(20000);
    desc.remove(QChar(0x01)).remove(QChar(0x02));            // marqueurs internes interdits en entrée
    desc.replace(allowed, QStringLiteral("\x01\\1\\2\x02"));  // met de côté les balises autorisées
    desc.remove(anyTag);                                      // supprime toutes les autres
    desc.replace('<', QStringLiteral("&lt;"));                // « < » restants : simple texte
    desc.replace(QChar(0x01), QChar('<')).replace(QChar(0x02), QChar('>'));
    return desc;
}

DetailsPage::DetailsPage(MainWindow* win) : m_win(win) {}

void DetailsPage::openApp(const QString& appId) {
    m_appId = appId;
    clear();
    const App* app = findApp(appId);
    const QString name = app ? app->name : m_win->appName(appId);
    QPushButton* back = makeButton("Retour", "back", "arrow-left", "#9497b8");
    connect(back, &QPushButton::clicked, this, [this] { m_win->back(); });
    lay->addWidget(back, 0, Qt::AlignLeft);

    auto* top = new QHBoxLayout;
    top->setSpacing(22);
    top->addWidget(new AppIcon(m_win->flathub(), appId, name, 104), 0, Qt::AlignTop);
    auto* col = new QVBoxLayout;
    col->setSpacing(6);
    col->addWidget(makeLabel(name, "h1"));
    m_dev = makeLabel({}, "muted");
    col->addWidget(m_dev);
    m_summary = makeLabel(app ? app->summary : QString(), "muted", true);
    m_summary->setStyleSheet("font-size: 15px; color: #c8cbe1;");
    col->addWidget(m_summary);
    col->addSpacing(6);
    col->addWidget(new AppActions(m_win->backend(), appId, name, false));
    // souhaits, place des données, notes publiques
    auto* extras = new QHBoxLayout;
    extras->setSpacing(10);
    if (m_win->backend()->state(appId) == QLatin1String("available")) {
        QPushButton* wish = makeButton(Library::wished(appId) ? "♥ Dans vos souhaits" : "♡ Liste de souhaits", "ghost", {}, "#e6e8f5");
        wish->setToolTip("Garder cette application de côté pour plus tard (page Installées)");
        connect(wish, &QPushButton::clicked, wish, [wish, appId, name] {
            const bool on = !Library::wished(appId);
            Library::setWished(appId, name, on);
            wish->setText(on ? "♥ Dans vos souhaits" : "♡ Liste de souhaits");
        });
        extras->addWidget(wish);
    }
    m_dataSize = makeLabel({}, "small");
    m_dataSize->setVisible(false);
    extras->addWidget(m_dataSize);
    QPointer<QPushButton> wipe = makeButton("Effacer les données", "ghost", "trash", "#e6e8f5");
    wipe->setVisible(false);
    wipe->setToolTip("Réglages, comptes et fichiers internes de l'application (vos documents ne sont pas touchés)");
    extras->addWidget(wipe);
    m_rating = makeLabel({}, "small");
    extras->addWidget(m_rating);
    QPointer<QPushButton> showNotes = makeButton("Voir les notes", "ghost", "star", "#e6e8f5");
    showNotes->setVisible(!Library::ratingsEnabled());
    extras->addWidget(showNotes);
    extras->addStretch(1);
    col->addLayout(extras);
    top->addLayout(col, 1);
    lay->addLayout(top);

    Library::dataSize(appId, this, [this, appId, wipe](qint64 size) {
        if (appId != m_appId || !m_dataSize || !wipe || size < 0) return;
        m_dataSize->setText("Données : " + Library::humanSize(size));
        m_dataSize->setVisible(true);
        wipe->setVisible(size > 0);
    });
    connect(wipe, &QPushButton::clicked, this, [this, appId, name, wipe] {
        if (!askConfirm(this, "Effacer les données",
                        QStringLiteral("Effacer les réglages et les données internes de %1 ? Fermez-la avant : elle "
                                       "repartira comme au premier lancement. C'est définitif.").arg(name.toHtmlEscaped()),
                        "Effacer"))
            return;
        const bool ok = Library::clearData(appId);
        m_win->toast()->showMessage(ok ? QStringLiteral("Données effacées") : QStringLiteral("Certaines données n'ont pas pu être effacées"), ok);
        if (ok && m_dataSize && wipe) {
            m_dataSize->setText("Données : 0 Ko");
            wipe->setVisible(false);
        }
    });
    auto loadRatings = [this, appId] {
        m_win->flathub()->ratings(appId, this, [this, appId](const QList<int>& s) {
            if (appId != m_appId || !m_rating) return;
            if (s.size() != 5) {
                m_rating->setText("Pas encore de notes");
                return;
            }
            double total = 0, sum = 0;
            for (int i = 0; i < 5; ++i) {
                total += s[i];
                sum += (i + 1) * double(s[i]);
            }
            const double avg = sum / total;
            const int full = qBound(0, int(avg + 0.5), 5);
            m_rating->setText(QString(full, QChar(0x2605)) + QString(5 - full, QChar(0x2606)) +
                              QStringLiteral("  %1 / 5 · %2 avis (ODRS)").arg(avg, 0, 'f', 1).arg(qint64(total)));
        });
    };
    if (Library::ratingsEnabled()) loadRatings();
    connect(showNotes, &QPushButton::clicked, this, [this, showNotes, loadRatings] {
        if (!askConfirm(this, "Notes publiques",
                        "Les notes viennent d'ODRS, le service d'avis de GNOME. Seul l'identifiant de l'application "
                        "est envoyé : pas de compte, aucun avis publié. Désactivable dans Boîte à outils › Nébula Store.",
                        "Afficher les notes"))
            return;
        Library::setRatingsEnabled(true);
        if (showNotes) showNotes->setVisible(false);
        loadRatings();
    });

    // galerie de captures d'écran (toutes celles de Flathub, une à la fois)
    m_shots.clear();
    m_shotIndex = 0;
    m_gallery = new QWidget;
    auto* gl = new QVBoxLayout(m_gallery);
    gl->setContentsMargins(0, 0, 0, 0);
    gl->setSpacing(8);
    m_shot = new QLabel;
    gl->addWidget(m_shot);
    m_nav = new QWidget;
    auto* nav = new QHBoxLayout(m_nav);
    nav->setContentsMargins(0, 0, 0, 0);
    QPushButton* prev = makeButton("Précédente", "ghost", "arrow-left", "#e6e8f5");
    QPushButton* next = makeButton("Suivante", "ghost", "arrow-right", "#e6e8f5");
    m_shotCount = makeLabel({}, "small");
    nav->addWidget(prev);
    nav->addWidget(m_shotCount);
    nav->addWidget(next);
    nav->addStretch(1);
    gl->addWidget(m_nav);
    m_gallery->setVisible(false);
    lay->addWidget(m_gallery);
    connect(prev, &QPushButton::clicked, this, [this] { showShot(m_shotIndex - 1); });
    connect(next, &QPushButton::clicked, this, [this] { showShot(m_shotIndex + 1); });
    m_desc = makeLabel("Chargement de la fiche…", "muted", true);
    m_desc->setTextFormat(Qt::RichText);
    m_desc->setTextInteractionFlags(Qt::NoTextInteraction);
    m_desc->setOpenExternalLinks(false);
    m_desc->setStyleSheet("font-size: 14px; color: #c8cbe1;");
    m_desc->setMaximumWidth(860);
    lay->addWidget(m_desc);
    m_meta = makeLabel({}, "small", true);
    lay->addWidget(m_meta);
    if (app && (app->category == QLatin1String("games") || app->category == QLatin1String("emulation"))) {
        // « Optimiser ce jeu » : des conseils clairs, rien n'est modifié en cachette
        auto* card = new SettingsCard("Optimiser ce jeu", "Trois réglages simples, à appliquer vous-même", "gamepad",
                                      "#a855f7", "#22d3ee");
        QPushButton* copy = makeButton("Copier", "ghost", "copy", "#e6e8f5");
        connect(copy, &QPushButton::clicked, this, [this] {
            QGuiApplication::clipboard()->setText(QStringLiteral("gamemoderun %command%"));
            m_win->toast()->showMessage("Copié : collez-le dans les options de lancement Steam");
        });
        card->row("GameMode", "Steam › clic droit sur le jeu › Propriétés › Options de lancement : gamemoderun %command%", copy);
        QPushButton* proton = makeButton("ProtonUp-Qt", "ghost", "download", "#e6e8f5");
        connect(proton, &QPushButton::clicked, this, [this] { m_win->showDetails("net.davidotek.pupgui2"); });
        card->row("Proton (jeux Windows)", "Steam › Propriétés › Compatibilité : forcez Proton. ProtonUp-Qt ajoute Proton-GE "
                                           "si un jeu refuse de démarrer.", proton);
        QPushButton* perf = makeButton("Ouvrir", "ghost", "zap", "#e6e8f5");
        connect(perf, &QPushButton::clicked, this, [this] { m_win->go("perf"); });
        card->row("Mode Performance", "Passez en mode Performance avant de jouer (en haut à droite du store)", perf);
        lay->addSpacing(18);
        lay->addWidget(card);
    }
    if (app) {
        QList<App> similar;
        for (const App& a : apps())
            if (a.category == app->category && a.id != appId) similar << a;
        std::stable_sort(similar.begin(), similar.end(), [](const App& a, const App& b) { return a.featured > b.featured; });
        similar = similar.mid(0, 6);
        if (!similar.isEmpty()) {
            lay->addSpacing(18);
            lay->addWidget(makeLabel("Applications similaires", "h2"));
            auto* grid = new FlowWidget;
            lay->addWidget(grid);
            fillInBatches(this, grid, similar, m_win);
        }
    }
    lay->addStretch(1);
    verticalScrollBar()->setValue(0);

    m_win->flathub()->details(appId, this, [this, appId](const QJsonObject& d) {
        if (appId != m_appId || !m_desc) return;
        if (d.isEmpty()) {
            m_desc->setText("Impossible de charger la fiche (pas de connexion Internet ?).");
            return;
        }
        m_dev->setText(d.value("developer_name").toString());
        if (m_summary->text().isEmpty()) m_summary->setText(d.value("summary").toString());
        const QString desc = sanitizeDescription(d.value("description").toString());
        m_desc->setText(desc.isEmpty() ? d.value("summary").toString().toHtmlEscaped() : desc);
        const QString lic = d.value("project_license").toString();
        m_meta->setText(QStringLiteral("Identifiant : %1   ·   Licence : %2   ·   Source : Flathub")
                            .arg(appId, lic.isEmpty() ? "—" : lic));
        for (const QJsonValue& shot : d.value("screenshots").toArray()) {
            if (m_shots.size() >= 12) break;
            int bestW = 0;
            QString bestSrc;
            const QJsonValue sizes = shot.toObject().value("sizes");
            auto consider = [&](int w, const QString& src) {
                if (w >= 600 && w <= 1300 && w > bestW) { bestW = w; bestSrc = src; }
            };
            if (sizes.isArray()) {
                for (const auto& v : sizes.toArray())
                    consider(v.toObject().value("width").toVariant().toInt(), v.toObject().value("src").toString());
            } else {
                const QJsonObject o = sizes.toObject();
                for (auto it = o.begin(); it != o.end(); ++it) consider(it.key().section('x', 0, 0).toInt(), it.value().toString());
            }
            if (!bestSrc.isEmpty()) m_shots << bestSrc;
        }
        if (!m_shots.isEmpty()) showShot(0);
    });
}

void DetailsPage::showShot(int index) {
    if (m_shots.isEmpty() || !m_shot) return;
    m_shotIndex = (index % int(m_shots.size()) + int(m_shots.size())) % int(m_shots.size());
    m_shotCount->setText(QStringLiteral("%1 / %2").arg(m_shotIndex + 1).arg(m_shots.size()));
    m_nav->setVisible(m_shots.size() > 1);
    const QString appId = m_appId;
    const int wanted = m_shotIndex;
    {
        m_win->flathub()->image(m_shots.at(wanted), this, [this, appId, wanted](const QPixmap& pm) {
            if (appId != m_appId || wanted != m_shotIndex || pm.isNull() || !m_shot) return;
            const int w = qMin(760, pm.width());
            const int h = pm.height() * w / pm.width();
            QPixmap out(w * 2, h * 2);
            out.fill(Qt::transparent);
            QPainter p(&out);
            p.setRenderHint(QPainter::Antialiasing);
            p.setRenderHint(QPainter::SmoothPixmapTransform);
            QPainterPath path;
            path.addRoundedRect(QRectF(0, 0, w * 2, h * 2), 28, 28);
            p.setClipPath(path);
            p.drawPixmap(QRect(0, 0, w * 2, h * 2), pm);
            p.end();
            out.setDevicePixelRatio(2.0);
            m_shot->setPixmap(out);
            m_gallery->setVisible(true);
        });
    }
}
