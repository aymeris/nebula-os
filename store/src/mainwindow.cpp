#include "mainwindow.h"
#include "distro.h"
#include "i18n.h"

#include <cstdlib>
#include <functional>
#include <QApplication>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QFileInfo>
#include <QUrl>
#include <QDesktopServices>
#include <QProcess>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QScrollBar>
#include <QAbstractButton>
#include <QSettings>
#include <QStyle>
#include <QShortcut>
#include <QVariantAnimation>
#include <QGridLayout>
#include <QTimer>
#include <QWheelEvent>

#include "backend.h"
#include "customize.h"
#include "data.h"
#include "desktop.h"
#include "fx.h"
#include "hud.h"
#include "migration.h"
#include "deploydialog.h"
#include "icons.h"
#include "pages.h"
#include "perf.h"
#include "profile.h"
#include "theme.h"
#include "widgets.h"

// ─────────────────────────────────────────────────────────────── tiroir des opérations
OperationsDrawer::OperationsDrawer(Backend* backend)
    : m_backend(backend), m_tile(new QLabel), m_title(makeLabel({}, "drawerTitle")), m_status(makeLabel({}, "small")),
      m_bar(new QProgressBar), m_log(new QPlainTextEdit), m_anim(new QPropertyAnimation(this, "maximumHeight", this)),
      m_hideTimer(new QTimer(this)) {
    setObjectName("drawer");
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(24, 12, 24, 12);
    lay->setSpacing(8);
    auto* row = new QHBoxLayout;
    row->setSpacing(12);
    row->addWidget(m_tile);
    auto* col = new QVBoxLayout;
    col->setSpacing(4);
    auto* top = new QHBoxLayout;
    top->addWidget(m_title);
    top->addStretch(1);
    top->addWidget(m_status);
    col->addLayout(top);
    m_bar->setTextVisible(false);
    m_bar->setFixedHeight(8);
    col->addWidget(m_bar);
    row->addLayout(col, 1);
    QPushButton* toggle = makeButton("Journal", "ghost", "terminal", "#e6e8f5");
    connect(toggle, &QPushButton::clicked, this, [this] { toggleLog(); });
    QPushButton* close = makeButton("", "ghost", "x", "#e6e8f5");
    close->setFixedWidth(38);
    connect(close, &QPushButton::clicked, this, [this] { slideOut(); });
    row->addWidget(toggle);
    row->addWidget(close);
    lay->addLayout(row);
    m_log->setObjectName("log");
    m_log->setReadOnly(true);
    m_log->setFixedHeight(170);
    m_log->setVisible(false);
    lay->addWidget(m_log);
    m_anim->setDuration(420);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_hideTimer->setSingleShot(true);
    connect(m_hideTimer, &QTimer::timeout, this, [this] {
        if (!m_backend->busy() && !m_log->isVisible()) slideOut();
    });
    connect(backend, &Backend::operationStarted, this, [this](Operation* op) { started(op); });
    connect(backend, &Backend::operationFinished, this, [this](Operation* op, bool ok) { finished(op, ok); });
    connect(backend, &Backend::queueChanged, this, [this] { queueChanged(); });
    hide();
}

int OperationsDrawer::targetHeight() {
    setMaximumHeight(QWIDGETSIZE_MAX);
    return sizeHint().height();
}

void OperationsDrawer::animate(int from, int to, bool hideAfter) {
    m_anim->stop();
    disconnect(m_anim, &QPropertyAnimation::finished, nullptr, nullptr);
    m_anim->setStartValue(from);
    m_anim->setEndValue(to);
    if (hideAfter) connect(m_anim, &QPropertyAnimation::finished, this, &QWidget::hide);
    m_anim->start();
}

void OperationsDrawer::slideIn() {
    if (isVisible() && m_anim->endValue().toInt() != 0) {
        resizeToContent();
        return;
    }
    const int target = targetHeight();
    setMaximumHeight(0);
    show();
    animate(0, target, false);
}

void OperationsDrawer::slideOut() {
    if (isVisible()) animate(height(), 0, true);
}

void OperationsDrawer::resizeToContent() {
    const int start = height();
    const int target = targetHeight();
    setMaximumHeight(start);
    animate(start, target, false);
}

void OperationsDrawer::toggle() {
    if (isVisible() && m_anim->endValue().toInt() != 0) {
        slideOut();
        return;
    }
    if (!m_backend->current() && m_title->text().isEmpty()) {
        m_tile->setPixmap(gradientTile(38, Accent::primary(), "#22d3ee", "activity"));
        m_title->setText(L("Aucune installation en cours"));
        m_status->setText(L("Le journal des opérations s'affiche ici"));
    }
    m_hideTimer->stop();
    slideIn();
}

void OperationsDrawer::toggleLog() {
    m_log->setVisible(!m_log->isVisible());
    resizeToContent();
}

void OperationsDrawer::started(Operation* op) {
    m_hideTimer->stop();
    QString icon = op->icon;
    if (icon.isEmpty()) icon = op->kind == "install" ? "download" : op->kind == "remove" ? "trash"
                               : op->kind == "update" ? "refresh" : "toolbox";
    const bool rm = op->kind == "remove";
    m_tile->setPixmap(gradientTile(38, rm ? "#f43f5e" : Accent::primary(), rm ? "#f97316" : "#22d3ee", icon));
    m_title->setText(op->title);
    m_bar->setRange(0, 0);
    m_log->appendPlainText(QStringLiteral("\n━━ %1 ━━").arg(op->title));
    connect(op, &Operation::output, m_log, &QPlainTextEdit::appendPlainText);
    connect(op, &Operation::progress, m_bar, [this](int pct) {
        m_bar->setRange(0, 100);
        m_bar->setValue(pct);
    });
    if (op->kind.startsWith(QLatin1String("tool"))) m_log->setVisible(true);
    queueChanged();
    slideIn();
}

void OperationsDrawer::finished(Operation*, bool ok) {
    m_bar->setRange(0, 100);
    m_bar->setValue(ok ? 100 : 0);
    m_status->setText(ok ? L("Terminé ✓") : L("Échec ✗ — voir le journal"));
    if (!ok && !m_log->isVisible()) toggleLog();
    if (!m_backend->busy()) m_hideTimer->start(4500);
}

void OperationsDrawer::queueChanged() {
    if (!m_backend->current()) return;
    const int n = m_backend->queued();
    m_status->setText(n ? L("%1 en attente").arg(n) : L("En cours…"));
}

// ─────────────────────────────────────────────────────────────── fenêtre
static constexpr int kSideWide = 252;
static constexpr int kSideCompact = 78;
static constexpr int kAutoCompactWidth = 1180;  // en dessous, le menu se réduit aux icônes

MainWindow::MainWindow(Backend* backend, Flathub* flathub, Desktop* desktop)
    : m_backend(backend), m_flathub(flathub), m_desktop(desktop), m_searchTimer(new QTimer(this)),
      m_swipeTimer(new QTimer(this)), m_perf(new PerfEngine(desktop->demo(), this)) {
    setWindowTitle(L("Nébula Store"));
    setWindowIcon(QIcon(Icons::svg(":/assets/store.svg", 128)));
    resize(1320, 860);
    setMinimumSize(940, 640);
    for (const PageEntry& p : storePages()) m_navOrder << p.key;
    for (const App& a : apps()) m_names.insert(a.id, a.name);
    m_swipeTimer->setSingleShot(true);
    connect(m_swipeTimer, &QTimer::timeout, this, [this] { m_swipe = 0; });
    m_userCompact = QSettings("Nebula", "store").value("sidebarCompact", false).toBool();

    QString wp = wallpaperPath(desktop->str("wallpaper"));
    Profile::mark("  fenêtre : début");
    m_root = new GlassBackground(wp.isEmpty() ? QStringLiteral(":/assets/wallpaper.jpg") : wp);
    setCentralWidget(m_root);
    auto* h = new QHBoxLayout(m_root);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(0);
    Profile::mark("  fond en verre (flou du fond d'écran)");
    h->addWidget(buildSidebar());
    Profile::mark("  menu latéral");
    auto* right = new QVBoxLayout;
    right->setContentsMargins(0, 0, 0, 0);
    right->setSpacing(0);
    right->addWidget(buildTopbar());
    Profile::mark("  barre du haut");
    m_stack = new AnimatedStack(m_root);
    connect(m_stack, &AnimatedStack::transitionFinished, this, [this](QWidget* p) { pageShown(p); });
    right->addWidget(m_stack, 1);
    m_drawer = new OperationsDrawer(backend);
    right->addWidget(m_drawer);
    h->addLayout(right, 1);
    m_toast = new Toast(m_root);
    m_popup = new SearchPopup(this, m_search, m_root);
    m_sheet = buildShortcutsSheet();
    Profile::mark("  tiroir, recherche, raccourcis");

    m_factories = {{"discover", [this] { return new DiscoverPage(this); }},
                   {"explore", [this] { return new ExplorePage(this); }},
                   {"installed", [this] { return new InstalledPage(this); }},
                   {"updates", [this] { return new UpdatesPage(this); }},
                   {"customize", [this] { return new CustomizePage(this); }},
                   {"perf", [this] { return new PerformancePage(this); }},
                   {"tools", [this] { return new ToolsPage(this); }},
                   {"drivers", [this] { return new DriversPage(this); }},
                   {"search", [this] { return new SearchPage(this); }},
                   {"details", [this] { return new DetailsPage(this); }}};

    connect(backend, &Backend::updatesChanged, this, [this] { updateBadge(); });
    connect(backend, &Backend::operationFinished, this, [this](Operation* op, bool ok) { operationToast(op, ok); });
    // anneau d'activité : progression de l'opération en cours et file d'attente
    connect(backend, &Backend::operationStarted, this, [this](Operation* op) {
        m_ring->setState(true, -1, m_backend->queued(), m_lastOk);
        connect(op, &Operation::progress, m_ring, [this](int pct) { m_ring->setState(true, pct, m_backend->queued(), m_lastOk); });
    });
    connect(backend, &Backend::operationFinished, this, [this](Operation*, bool ok) {
        m_lastOk = ok;
        if (!m_backend->busy()) m_ring->setState(false, 100, 0, ok);
    });
    connect(backend, &Backend::queueChanged, this, [this] {
        if (m_backend->busy()) m_ring->setState(true, -1, m_backend->queued(), m_lastOk);
    });
    connect(desktop, &Desktop::changed, this, [this](const QString& k, const QVariant& v) { desktopChanged(k, v); });
    connect(desktop, &Desktop::message, this, [this](const QString& text, bool ok) {
        m_toast->showMessage(text + (m_desktop->demo() ? " (démo)" : ""), ok, "sparkles");
    });
    // mode de performance : état partagé, relu toutes les 12 s (toutes les 2 s sur la page dédiée)
    connect(m_perf, &PerfEngine::statusChanged, this, [this] { updatePerfStatus(); });
    auto* perfTimer = new QTimer(this);
    connect(perfTimer, &QTimer::timeout, m_perf, &PerfEngine::refresh);
    perfTimer->start(12000);
    updatePerfStatus();
    updateBadge();
    Profile::mark("  connexions, mode de performance");
    go("discover", false);
    Profile::mark("  page Découvrir");
    backend->refresh();

    QList<QPair<QString, std::function<void()>>> shortcuts = {
        {"Alt+Left", [this] { back(); }},
        {"Alt+Right", [this] { forward(); }},
        {"Ctrl+F", [this] { m_search->setFocus(); m_search->selectAll(); }},
        {"Ctrl+K", [this] { m_search->setFocus(); m_search->selectAll(); }},
        {"Ctrl+B", [this] { setCompact(!m_compact); }},
        {"F1", [this] { toggleShortcuts(); }},
        {"Ctrl+Tab", [this] { step(1); }},
        {"Ctrl+Shift+Tab", [this] { step(-1); }},
        {"Ctrl+,", [this] { go("customize"); }}};
    for (int i = 0; i < m_navOrder.size() && i < 9; ++i)
        shortcuts.append({QStringLiteral("Ctrl+%1").arg(i + 1), [this, key = m_navOrder[i]] { go(key); }});
    for (const auto& [seq, fn] : shortcuts) connect(new QShortcut(QKeySequence(seq), this), &QShortcut::activated, this, fn);
    applyCompact(m_userCompact, false);
    // PC installé avec une clé de déploiement : applications et apparence proposées une fois
    if (!m_backend->demo())
        QTimer::singleShot(2500, this, [this] { offerDeployImport(m_backend, m_desktop, this); });
}

QWidget* MainWindow::buildSidebar() {
    auto* side = new QFrame;
    m_sidebar = side;
    side->setObjectName("sidebar");
    side->setFixedWidth(kSideWide);
    auto* v = new QVBoxLayout(side);
    v->setContentsMargins(13, 20, 13, 16);
    v->setSpacing(3);

    // marque + bouton pour réduire le menu
    auto* brand = new QHBoxLayout;
    brand->setContentsMargins(4, 0, 0, 0);
    brand->setSpacing(10);
    auto* logo = new QLabel;
    logo->setPixmap(Icons::svg(":/assets/store.svg", 40));
    logo->setToolTip(L("Nébula Store"));
    brand->addWidget(logo);
    auto* txt = new QVBoxLayout;
    txt->setSpacing(0);
    QLabel* name = makeLabel(L("Nébula Store"), "brandName");
    QLabel* sub = makeLabel(L("Applications & réglages"), "brandSub");
    txt->addWidget(name);
    txt->addWidget(sub);
    m_sideTexts << name << sub;
    brand->addLayout(txt, 1);
    v->addLayout(brand);
    v->addSpacing(18);

    m_indicator = new NavIndicator(side);
    auto* group = new QButtonGroup(this);
    QString section;
    for (const PageEntry& p : storePages()) {
        if (p.section != section) {
            section = p.section;
            QLabel* s = makeLabel(section.toUpper(), "navSection");
            s->setContentsMargins(14, section == storePages().first().section ? 0 : 14, 0, 4);
            s->setFixedHeight(section == storePages().first().section ? 18 : 32);
            m_sideTexts << s;
            v->addWidget(s);
        }
        const QString text = QString(p.title).replace('&', "&&");
        auto* b = new QPushButton("  " + text);
        b->setObjectName("navButton");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setIcon(Icons::icon(p.icon, "#d4d6ee", 18));
        b->setIconSize(QSize(18, 18));
        const int n = int(m_navTexts.size()) + 1;
        b->setToolTip(L("%1   Ctrl+%2").arg(p.title).arg(n));
        b->setAccessibleName(p.title);
        connect(b, &QPushButton::clicked, this, [this, key = p.key] { go(key); });
        group->addButton(b);
        m_navButtons.insert(p.key, b);
        m_navTexts.insert(p.key, "  " + text);
        if (p.key == "updates") {
            m_badge = makeLabel({}, "navBadge");
            m_badge->setFixedHeight(18);
            m_badge->setAlignment(Qt::AlignCenter);
            auto* bl = new QHBoxLayout(b);
            bl->setContentsMargins(0, 0, 10, 0);
            bl->addStretch(1);
            bl->addWidget(m_badge);
        }
        v->addWidget(b);  // enfant direct du menu : l'indicateur animé se cale sur sa géométrie
    }
    v->addStretch(1);

    // carte d'état en direct : mode de performance + batterie (clic : page Performance)
    m_statusCard = new ClickableFrame;
    m_statusCard->setObjectName("statusCard");
    m_statusCard->setToolTip(L("Performance & Batterie"));
    m_statusCard->setAccessibleName(L("État du système : ouvrir Performance et batterie"));
    auto* sl = new QHBoxLayout(m_statusCard);
    sl->setContentsMargins(10, 10, 10, 10);
    sl->setSpacing(10);
    m_statusTile = new QLabel;
    m_statusTile->setFixedSize(34, 34);
    sl->addWidget(m_statusTile);
    auto* st = new QVBoxLayout;
    st->setSpacing(0);
    m_statusName = makeLabel("—", "cardTitle");
    m_statusDetail = makeLabel(QString(), "small");
    st->addWidget(m_statusName);
    st->addWidget(m_statusDetail);
    m_sideTexts << m_statusName << m_statusDetail;
    sl->addLayout(st, 1);
    connect(m_statusCard, &ClickableFrame::clicked, this, [this] { go("perf"); });
    v->addWidget(m_statusCard);
    v->addSpacing(8);

    auto* foot = new QHBoxLayout;
    foot->setContentsMargins(4, 0, 0, 0);
    foot->setSpacing(6);
    QLabel* version = m_versionLabel = makeLabel(L("Nébula OS 1.0 « Orion »"), "sideVersion");
    m_sideTexts << version;
    foot->addWidget(version, 1);
    if (m_backend->demo()) {
        QLabel* demo = makeLabel("DÉMO", "demoChip");
        demo->setFixedHeight(20);
        demo->setAlignment(Qt::AlignCenter);
        demo->setToolTip(L("Mode démo : les installations et réglages sont simulés."));
        m_sideTexts << demo;
        foot->addWidget(demo);
    }
    m_collapseBtn = makeButton("", "ghost", "sidebar", "#c3c6e2");
    m_collapseBtn->setObjectName("iconButton");
    m_collapseBtn->setFixedSize(34, 34);
    m_collapseBtn->setToolTip(L("Réduire le menu (Ctrl+B)"));
    m_collapseBtn->setAccessibleName(L("Réduire ou agrandir le menu"));
    connect(m_collapseBtn, &QPushButton::clicked, this, [this] { setCompact(!m_compact); });
    foot->addWidget(m_collapseBtn);
    v->addLayout(foot);
    return side;
}

QWidget* MainWindow::buildTopbar() {
    auto* bar = new QWidget;
    bar->setObjectName("topbar");
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(28, 16, 28, 10);
    h->setSpacing(8);
    auto iconButton = [](const QString& icon, const QString& tip) {
        QPushButton* b = makeButton("", "ghost", icon, "#e6e8f5");
        b->setObjectName("iconButton");
        b->setFixedSize(38, 38);
        b->setToolTip(tip);
        b->setAccessibleName(tip);
        return b;
    };
    m_backBtn = iconButton("arrow-left", L("Précédent (Alt+←)"));
    connect(m_backBtn, &QPushButton::clicked, this, [this] { back(); });
    m_fwdBtn = iconButton("arrow-right", L("Suivant (Alt+→)"));
    connect(m_fwdBtn, &QPushButton::clicked, this, [this] { forward(); });
    h->addWidget(m_backBtn);
    h->addWidget(m_fwdBtn);
    h->addSpacing(6);

    m_search = new QLineEdit;
    m_search->setObjectName("searchBox");
    m_search->setPlaceholderText(L("Rechercher une application, un réglage, un outil…"));
    m_search->setToolTip("Ctrl+K");
    m_search->setAccessibleName("Recherche");
    m_search->setClearButtonEnabled(true);
    m_search->setMinimumWidth(320);
    m_search->setMaximumWidth(620);
    m_search->addAction(Icons::icon("search", "#a2a5c4", 18), QLineEdit::LeadingPosition);
    // indication du raccourci, à droite dans la barre (cachée pendant la frappe)
    QLabel* kbd = makeLabel(L("Ctrl K"), "kbd");
    kbd->setParent(m_search);
    kbd->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(110);
    connect(m_searchTimer, &QTimer::timeout, this, [this] { m_popup->refresh(); });
    connect(m_search, &QLineEdit::textChanged, this, [this, kbd](const QString& t) {
        kbd->setVisible(t.isEmpty());
        m_searchTimer->start();
        // barre vidée sur la page de résultats : retour à la page précédente
        if (t.trimmed().isEmpty() && m_stack->currentWidget() == m_pages.value("search")) back();
    });
    connect(m_search, &QLineEdit::returnPressed, this, [this] { doSearch(); });
    h->addWidget(m_search, 1);
    QTimer::singleShot(0, kbd, [kbd, box = m_search] {
        kbd->adjustSize();
        kbd->move(box->width() - kbd->width() - 12, (box->height() - kbd->height()) / 2);
    });
    h->addStretch(0);
    h->addSpacing(10);

    // à droite : mode de performance, mises à jour, activité, aide
    m_perfChip = makeButton("—", "hudChip", "zap", "#facc15");
    m_perfChip->setToolTip(L("Mode de performance : ouvrir Performance & Batterie"));
    connect(m_perfChip, &QPushButton::clicked, this, [this] { go("perf"); });
    h->addWidget(m_perfChip);
    m_updChip = makeButton(L("À jour"), "hudChip", "refresh", "#86efac");
    m_updChip->setToolTip(L("Mises à jour"));
    connect(m_updChip, &QPushButton::clicked, this, [this] { go("updates"); });
    h->addWidget(m_updChip);
    m_ring = new ActivityRing;
    m_ring->setState(false, 100, 0, true);
    connect(m_ring, &QAbstractButton::clicked, this, [this] { m_drawer->toggle(); });
    h->addWidget(m_ring);
    QPushButton* help = iconButton("help", L("Raccourcis clavier (F1)"));
    connect(help, &QPushButton::clicked, this, [this] { toggleShortcuts(); });
    h->addWidget(help);
    return bar;
}

QWidget* MainWindow::buildShortcutsSheet() {
    auto* sheet = new QFrame(m_root);
    sheet->setObjectName("searchPopup");
    sheet->setStyleSheet("#searchPopup { background: rgba(16,18,36,0.98); border: 1px solid rgba(255,255,255,0.12);"
                         " border-radius: 18px; }");
    auto* v = new QVBoxLayout(sheet);
    v->setContentsMargins(22, 18, 22, 18);
    v->setSpacing(10);
    auto* top = new QHBoxLayout;
    top->addWidget(makeLabel(L("Raccourcis clavier"), "cardTitle"), 1);
    QPushButton* close = makeButton("", "ghost", "x", "#e6e8f5");
    close->setFixedSize(30, 30);
    connect(close, &QPushButton::clicked, sheet, &QWidget::hide);
    top->addWidget(close);
    v->addLayout(top);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(18);
    grid->setVerticalSpacing(8);
    const QList<QPair<QString, QString>> rows = {
        {L("Ctrl K"), L("Rechercher (applications, réglages, outils)")},
        {L("↑ ↓  Entrée"), L("Choisir un résultat et l'ouvrir")},
        {L("Ctrl 1 … 8"), L("Aller directement à une page du menu")},
        {L("Ctrl Tab"), L("Page suivante (Ctrl Maj Tab : précédente)")},
        {L("Alt ←  Alt →"), L("Précédent / suivant")},
        {L("Ctrl B"), L("Réduire ou agrandir le menu")},
        {L("Ctrl ,"), "Personnaliser"},
        {L("Deux doigts ↔"), L("Glisser sur le pavé tactile pour changer de page")},
        {"F1", L("Afficher cette aide")}};
    int r = 0;
    for (const auto& [keys, text] : rows) {
        grid->addWidget(makeLabel(keys, "kbd"), r, 0, Qt::AlignLeft);
        grid->addWidget(makeLabel(text, "muted"), r, 1);
        ++r;
    }
    v->addLayout(grid);
    sheet->hide();
    return sheet;
}

void MainWindow::toggleShortcuts() {
    if (m_sheet->isVisible()) {
        m_sheet->hide();
        return;
    }
    m_popup->hide();
    m_sheet->adjustSize();
    m_sheet->move(m_root->width() - m_sheet->width() - 28, 66);
    m_sheet->raise();
    m_sheet->show();
}

// ── menu réduit aux icônes ─────────────────────────────────────────
void MainWindow::setCompact(bool on, bool remember) {
    if (remember) {
        m_userCompact = on;
        QSettings("Nebula", "store").setValue("sidebarCompact", on);
    }
    applyCompact(on, true);
}

void MainWindow::applyCompact(bool on, bool animate) {
    if (on == m_compact && animate) return;
    m_compact = on;
    m_sidebar->setProperty("compact", on);
    for (QLabel* l : m_sideTexts) l->setVisible(!on);
    for (auto it = m_navButtons.cbegin(); it != m_navButtons.cend(); ++it)
        it.value()->setText(on ? QString() : m_navTexts.value(it.key()));
    m_badge->setProperty("compact", on);
    m_collapseBtn->setToolTip(on ? L("Agrandir le menu (Ctrl+B)") : L("Réduire le menu (Ctrl+B)"));
    for (QWidget* w : m_sidebar->findChildren<QWidget*>()) {
        w->style()->unpolish(w);
        w->style()->polish(w);
    }
    const int to = on ? kSideCompact : kSideWide;
    if (!animate || !isVisible()) {
        m_sidebar->setFixedWidth(to);
        QTimer::singleShot(0, this, [this] { selectNav(m_stack->currentWidget()); });
        return;
    }
    if (!m_sideAnim) {
        m_sideAnim = new QVariantAnimation(this);
        m_sideAnim->setDuration(260);
        m_sideAnim->setEasingCurve(QEasingCurve::OutCubic);
        connect(m_sideAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_sidebar->setFixedWidth(v.toInt());
        });
        connect(m_sideAnim, &QVariantAnimation::finished, this, [this] { selectNav(m_stack->currentWidget()); });
    }
    m_sideAnim->stop();
    m_sideAnim->setStartValue(m_sidebar->width());
    m_sideAnim->setEndValue(to);
    m_sideAnim->start();
}

// ── état en direct (mode de performance, batterie) ─────────────────
void MainWindow::updatePerfStatus() {
    const QJsonObject st = m_perf->status();
    const PerfMode* m = m_perf->mode(m_perf->active());
    const QString color = m ? m->color : Accent::primary();
    const QString name = m ? m->name : "Performance";
    const QJsonObject mt = st.value("metrics").toObject();
    QString detail;
    if (mt.value("battery").toBool()) {
        const int pct = mt.value("percent").toInt();
        const int min = mt.value("remaining_min").toInt();
        detail = mt.value("ac").toBool() ? L("%1 % · branché").arg(pct)
                 : min > 0 ? L("%1 % · %2 h %3").arg(pct).arg(min / 60).arg(min % 60, 2, 10, QChar('0'))
                           : L("%1 % · sur batterie").arg(pct);
    } else if (mt.value("cpu").isDouble()) {
        detail = L("Secteur · processeur %1 %").arg(qRound(mt.value("cpu").toDouble()));
    } else {
        detail = "Secteur";
    }
    m_statusTile->setPixmap(gradientTile(34, color, Accent::secondary(), m ? m->icon : QStringLiteral("zap")));
    m_statusName->setText(name);
    m_statusDetail->setText(detail);
    m_statusCard->setToolTip(L("%1 — %2\nCliquer pour changer de mode").arg(name, detail));
    m_perfChip->setText(" " + name);
    m_perfChip->setIcon(Icons::icon(m ? m->icon : QStringLiteral("zap"), color, 16));
    m_perfChip->setToolTip(L("Mode %1 · %2\nCliquer pour changer").arg(name, detail));
}

// ── navigation animée ─────────────────────────────────────────────
int MainWindow::order(QWidget* page) const {
    const QStringList keys = m_navOrder + QStringList{"search", "details"};
    for (auto it = m_pages.cbegin(); it != m_pages.cend(); ++it)
        if (it.value() == page) return keys.indexOf(it.key());
    return 0;
}

void MainWindow::go(const QString& key, bool remember, int direction) {
    QWidget* page = this->page(key);
    if (!page) return;
    QWidget* current = m_stack->currentWidget();
    if (remember && current && current != page) {
        m_history.append(current);
        m_forward.clear();
    }
    if (direction == 0) direction = (!current || order(page) >= order(current)) ? 1 : -1;
    if (m_popup) m_popup->hide();
    if (m_sheet) m_sheet->hide();
    m_stack->slideTo(page, direction, [this](QWidget* p) { prepare(p); });
    selectNav(page);
    updateHistoryButtons();
}

void MainWindow::prepare(QWidget* page) {
    if (auto* sp = dynamic_cast<ScrollPage*>(page)) hideForStagger(sp->cards());
}

void MainWindow::pageShown(QWidget* page) {
    if (auto* sp = dynamic_cast<ScrollPage*>(page)) staggerIn(sp->cards());
}

void MainWindow::selectNav(QWidget* page) {
    for (auto it = m_pages.cbegin(); it != m_pages.cend(); ++it) {
        if (it.value() != page || !m_navButtons.contains(it.key())) continue;
        QPushButton* b = m_navButtons.value(it.key());
        b->setChecked(true);
        QTimer::singleShot(0, this, [this, b] { m_indicator->moveTo(b->geometry()); });
    }
}

void MainWindow::back() {
    QWidget* current = m_stack->currentWidget();
    while (!m_history.isEmpty()) {
        QPointer<QWidget> page = m_history.takeLast();
        if (!page || page == current) continue;
        if (current) m_forward.append(current);
        m_stack->slideTo(page, -1, [this](QWidget* p) { prepare(p); });
        selectNav(page);
        updateHistoryButtons();
        return;
    }
    if (current != page("discover")) go("discover", false, -1);
}

void MainWindow::forward() {
    QWidget* current = m_stack->currentWidget();
    while (!m_forward.isEmpty()) {
        QPointer<QWidget> page = m_forward.takeLast();
        if (!page || page == current) continue;
        if (current) m_history.append(current);
        m_stack->slideTo(page, 1, [this](QWidget* p) { prepare(p); });
        selectNav(page);
        updateHistoryButtons();
        return;
    }
}

void MainWindow::updateHistoryButtons() {
    if (!m_backBtn) return;
    QWidget* current = m_stack->currentWidget();
    m_backBtn->setEnabled(!m_history.isEmpty() || (current && current != m_pages.value("discover")));
    m_fwdBtn->setEnabled(!m_forward.isEmpty());
}

void MainWindow::step(int delta) {
    QString cur = "discover";
    for (auto it = m_pages.cbegin(); it != m_pages.cend(); ++it)
        if (it.value() == m_stack->currentWidget()) cur = it.key();
    const int i = qMax(0, m_navOrder.indexOf(cur));
    const int j = qBound(0, i + delta, int(m_navOrder.size()) - 1);
    if (j != i) go(m_navOrder[j], true, delta > 0 ? 1 : -1);
}

// gestes : glissement horizontal à deux doigts / molette inclinable / boutons de souris
void MainWindow::wheelEvent(QWheelEvent* e) {
    const QPoint d = e->angleDelta();
    if (d.x() && std::abs(d.x()) > std::abs(d.y())) {
        m_swipe += d.x();
        m_swipeTimer->start(350);
        if (std::abs(m_swipe) > 260) {
            step(m_swipe > 0 ? -1 : 1);
            m_swipe = m_swipe > 0 ? -10000 : 10000;  // un seul changement par geste
        }
        e->accept();
        return;
    }
    QMainWindow::wheelEvent(e);
}

void MainWindow::mousePressEvent(QMouseEvent* e) {
    if (e->button() == Qt::BackButton) back();
    else if (e->button() == Qt::ForwardButton) forward();
    else QMainWindow::mousePressEvent(e);
}

void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    // fenêtre étroite : le menu se réduit aux icônes (sauf choix contraire mémorisé)
    const bool narrow = width() < kAutoCompactWidth;
    if ((m_userCompact || narrow) != m_compact) applyCompact(m_userCompact || narrow, isVisible());
    if (QLabel* kbd = m_search->findChild<QLabel*>("kbd")) {
        kbd->adjustSize();
        kbd->move(m_search->width() - kbd->width() - 12, (m_search->height() - kbd->height()) / 2);
    }
    if (m_popup->isVisible()) m_popup->place();
    if (m_sheet->isVisible()) m_sheet->move(m_root->width() - m_sheet->width() - 28, 66);
    QTimer::singleShot(0, this, [this] {
        selectNav(m_stack->currentWidget());
        if (QLabel* kbd = m_search->findChild<QLabel*>("kbd"))
            kbd->move(m_search->width() - kbd->width() - 12, (m_search->height() - kbd->height()) / 2);
    });
}

void MainWindow::showExplore(const QString& category) {
    static_cast<ExplorePage*>(page("explore"))->setCategory(category);
    go("explore");
}

void MainWindow::showDetails(const QString& appId) {
    static_cast<DetailsPage*>(page("details"))->openApp(appId);
    go("details", true, 1);
}

void MainWindow::doSearch() {
    m_searchTimer->stop();
    m_popup->hide();
    const QString q = m_search->text().trimmed();
    QWidget* searchPage = page("search");
    if (q.size() < 2) {
        if (m_stack->currentWidget() == searchPage) back();
        return;
    }
    static_cast<SearchPage*>(searchPage)->search(q);
    if (m_stack->currentWidget() != searchPage) go("search", true, 1);
}

void MainWindow::goToSetting(const QString& key, const QString& anchor) {
    go(key);
    if (anchor.isEmpty()) return;
    QWidget* p = page(key);
    QWidget* target = nullptr;
    for (QWidget* w : p->findChildren<QWidget*>())
        if (const QString a = w->property("anchor").toString(); a == anchor || a == L(anchor)) target = w;
    if (!target) return;
    // réglage replié (« Réglages avancés ») : on déplie d'abord
    for (QWidget* a = target; a && a != p; a = a->parentWidget())
        if (auto* b = qobject_cast<QAbstractButton*>(a->property("expander").value<QObject*>()); b && !a->isVisibleTo(p))
            b->setChecked(true);
    QPointer<QWidget> t(target);
    QTimer::singleShot(380, this, [p, t] {
        auto* sa = qobject_cast<QScrollArea*>(p);
        if (!t || !sa || !sa->widget()) return;
        sa->verticalScrollBar()->setValue(t->mapTo(sa->widget(), QPoint(0, 0)).y() - 24);
        // repère visuel pendant 1,6 s, puis le focus clavier va dans la carte
        const QString before = t->styleSheet();
        t->setStyleSheet(QStringLiteral("#panel { border: 2px solid %1; }").arg(Accent::primary()));
        QTimer::singleShot(1600, t, [t, before] { t->setStyleSheet(before); });
        for (QWidget* w : t->findChildren<QWidget*>())
            if ((w->focusPolicy() & Qt::TabFocus) && w->isVisible()) {
                w->setFocus(Qt::TabFocusReason);
                break;
            }
    });
}

void MainWindow::updateBadge() {
    const int n = m_backend->updateCount();
    if (!m_backend->systemVersion().isEmpty())  // version réelle du paquet installé
        m_versionLabel->setText(distro::isArch() ? L("Nébula Store %1 · %2").arg(m_backend->systemVersion(), distro::name())
                                                 : L("Nébula OS %1 « Orion »").arg(m_backend->systemVersion()));
    m_badge->setText(QString::number(n));
    m_badge->setVisible(n > 0);
    m_updChip->setText(n ? L(" %1 mise%2 à jour").arg(n).arg(n > 1 ? "s" : "") : L(" À jour"));
    m_updChip->setIcon(Icons::icon(n ? "download" : "check", n ? Accent::light() : "#86efac", 16));
    m_updChip->setProperty("alert", n > 0);
    m_updChip->style()->unpolish(m_updChip);
    m_updChip->style()->polish(m_updChip);
}

QString MainWindow::appName(const QString& appId) const { return m_names.value(appId, appId); }

QWidget* MainWindow::page(const QString& key) {
    if (!m_pages.contains(key)) {
        const auto factory = m_factories.value(key);
        if (!factory) return nullptr;
        QWidget* w = factory();
        m_pages.insert(key, w);
        m_stack->addWidget(w);
    }
    return m_pages.value(key);
}

// ── thème en direct ───────────────────────────────────────────────
void MainWindow::desktopChanged(const QString& key, const QVariant& value) {
    if (key == "accent") {
        qApp->setStyleSheet(makeStyle(value.toString()));
        m_root->refresh();
        m_indicator->update();
        for (QWidget* w : findChildren<QWidget*>())
            if (dynamic_cast<HeroBanner*>(w)) w->update();
    } else if (key == "wallpaper") {
        const QString path = wallpaperPath(value.toString());
        if (!path.isEmpty()) m_root->setWallpaper(path);
    }
}

void MainWindow::operationToast(Operation* op, bool ok) {
    if (op->kind == "setup") return;  // préparation interne : pas de notification
    QString text;
    if (op->kind == "install")
        text = QString(op->title).remove(L("Installation de ")) + (ok ? L(" est installé") : L(" : échec de l'installation"));
    else if (op->kind == "remove")
        text = QString(op->title).remove(L("Désinstallation de ")) + (ok ? L(" a été désinstallé") : L(" : échec"));
    else
        text = op->title + (ok ? L(" : terminé") : L(" : échec"));
    m_toast->showMessage(text, ok);
}

// ── actions ───────────────────────────────────────────────────────
void MainWindow::openPackageFile(const QString& path) {
    const QFileInfo fi(path);
    QByteArray head;
    if (QFile f(fi.absoluteFilePath()); fi.isFile() && f.open(QIODevice::ReadOnly)) head = f.read(64);
    // paquet de la distribution : .deb (Debian) ou .pkg.tar.zst / .xz (Arch : archive zstd ou xz)
    const QString fname = fi.fileName();
    const bool deb = distro::isArch()
                         ? ((head.startsWith("\x28\xb5\x2f\xfd") && fname.endsWith(QLatin1String(".pkg.tar.zst"))) ||
                            (head.startsWith("\xfd" "7zXZ") && fname.endsWith(QLatin1String(".pkg.tar.xz"))))
                         : head.startsWith("!<arch>\ndebian-binary");
    const bool appimage = head.startsWith("\x7f" "ELF") && head.size() > 10 && head.at(8) == 'A' && head.at(9) == 'I';
    if (!deb && !appimage) {
        m_toast->showMessage(distro::isArch() ? L("Ce fichier n'est ni un paquet Arch ni une AppImage")
                                              : L("Ce fichier n'est ni un paquet .deb ni une AppImage"), false);
        return;
    }
    const QString warning = distro::isArch()
                                ? L("Ce fichier ne vient ni de Flathub ni des dépôts de %1 : Nébula Store ne peut pas "
                                    "vérifier son contenu. Continuez seulement si vous faites confiance à son auteur.")
                                      .arg(distro::name())
                                : L("Ce fichier ne vient ni de Flathub ni de Debian : Nébula OS ne peut pas vérifier "
                                    "son contenu. Continuez seulement si vous faites confiance à son auteur.");
    const QString name = fi.fileName().toHtmlEscaped();
    if (deb) {
        if (!askConfirm(this, distro::isArch() ? L("Installer un paquet Arch") : L("Installer un paquet .deb"),
                        L("%1\n\n%2\n\nVotre mot de passe sera demandé. Le paquet restera retirable dans "
                                       "« Installées ».").arg(name, warning),
                        "Installer"))
            return;
        m_backend->installDeb(fi.absoluteFilePath());
        go("installed");
        return;
    }
    if (!askConfirm(this, L("Lancer une AppImage"),
                    L("%1\n\n%2\n\nElle sera rendue exécutable puis lancée, sans rien installer.").arg(name, warning),
                    "Lancer"))
        return;
    QFile::setPermissions(fi.absoluteFilePath(), QFile::permissions(fi.absoluteFilePath()) | QFileDevice::ExeOwner | QFileDevice::ExeUser);
    if (!QProcess::startDetached(fi.absoluteFilePath(), {}))
        m_toast->showMessage(L("Impossible de lancer cette AppImage"), false);
}

void MainWindow::runTool(const QString& toolId) {
    const Tool* t = findTool(toolId);
    if (!t) return;
    if (t->shell == QLatin1String("nebula:help")) {
        const QString en = "/usr/share/nebula/aide/en/index.html";
        const QString page = (I18n::active() == QLatin1String("en") && QFileInfo::exists(en))
                                 ? en : QStringLiteral("/usr/share/nebula/aide/index.html");
        if (QFileInfo::exists(page)) QDesktopServices::openUrl(QUrl::fromLocalFile(page));
        else m_toast->showMessage(L("Le centre d'aide est installé avec Nébula OS"), false);
        return;
    }
    if (t->shell == QLatin1String("nebula:deploy")) {
        DeployDialog dlg(m_backend, m_desktop, this);
        dlg.exec();
        return;
    }
    if (t->shell == QLatin1String("nebula:migrate")) {
        MigrationDialog dlg(m_backend->demo(), this);
        dlg.exec();
        return;
    }
    if (t->shell.startsWith(QLatin1String("nebula:search:"))) {  // guide vers des apps du catalogue
        m_search->setText(t->shell.mid(14));
        doSearch();
        return;
    }
    m_backend->runTool(*t);
}

void MainWindow::installPack(const Pack& pack) {
    m_backend->installPack(pack, m_names);
    m_toast->showMessage(pack.name + L(" ajouté à la file d'installation"), true, pack.icon);
}
