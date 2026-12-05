#include "mainwindow.h"

#include <cstdlib>
#include <functional>
#include <QApplication>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QScrollBar>
#include <QAbstractButton>
#include <QShortcut>
#include <QTimer>
#include <QWheelEvent>

#include "backend.h"
#include "customize.h"
#include "data.h"
#include "desktop.h"
#include "fx.h"
#include "icons.h"
#include "pages.h"
#include "perf.h"
#include "profile.h"
#include "theme.h"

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
    if (op->kind == "tool") m_log->setVisible(true);
    queueChanged();
    slideIn();
}

void OperationsDrawer::finished(Operation*, bool ok) {
    m_bar->setRange(0, 100);
    m_bar->setValue(ok ? 100 : 0);
    m_status->setText(ok ? "Terminé ✓" : "Échec ✗ — voir le journal");
    if (!ok && !m_log->isVisible()) toggleLog();
    if (!m_backend->busy()) m_hideTimer->start(4500);
}

void OperationsDrawer::queueChanged() {
    if (!m_backend->current()) return;
    const int n = m_backend->queued();
    m_status->setText(n ? QStringLiteral("%1 en attente").arg(n) : QStringLiteral("En cours…"));
}

// ─────────────────────────────────────────────────────────────── fenêtre
struct NavEntry { const char* key; const char* text; const char* icon; };
static const NavEntry NAV[] = {{"discover", "Découvrir", "compass"},      {"explore", "Explorer", "grid"},
                               {"installed", "Installées", "package"},     {"updates", "Mises à jour", "refresh"},
                               {"customize", "Personnaliser", "palette"},  {"perf", "Performance & Batterie", "zap"},
                               {"tools", "Boîte à outils", "toolbox"},
                               {"drivers", "Pilotes & matériel", "monitor"}};

MainWindow::MainWindow(Backend* backend, Flathub* flathub, Desktop* desktop)
    : m_backend(backend), m_flathub(flathub), m_desktop(desktop), m_searchTimer(new QTimer(this)),
      m_swipeTimer(new QTimer(this)) {
    setWindowTitle("Nébula Store");
    setWindowIcon(QIcon(Icons::svg(":/assets/store.svg", 128)));
    resize(1320, 860);
    setMinimumSize(1000, 660);
    for (const auto& n : NAV) m_navOrder << n.key;
    for (const App& a : apps()) m_names.insert(a.id, a.name);
    m_swipeTimer->setSingleShot(true);
    connect(m_swipeTimer, &QTimer::timeout, this, [this] { m_swipe = 0; });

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
    m_stack = new AnimatedStack(m_root);
    connect(m_stack, &AnimatedStack::transitionFinished, this, [this](QWidget* p) { pageShown(p); });
    right->addWidget(m_stack, 1);
    m_drawer = new OperationsDrawer(backend);
    right->addWidget(m_drawer);
    h->addLayout(right, 1);
    m_toast = new Toast(m_root);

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
    connect(desktop, &Desktop::changed, this, [this](const QString& k, const QVariant& v) { desktopChanged(k, v); });
    connect(desktop, &Desktop::message, this, [this](const QString& text, bool ok) {
        m_toast->showMessage(text + (m_desktop->demo() ? " (démo)" : ""), ok, "sparkles");
    });
    updateBadge();
    go("discover", false);
    Profile::mark("  page Découvrir");
    backend->refresh();

    const QList<QPair<QString, std::function<void()>>> shortcuts = {
        {"Alt+Left", [this] { back(); }}, {"Ctrl+F", [this] { m_search->setFocus(); }},
        {"Ctrl+Tab", [this] { step(1); }}, {"Ctrl+Shift+Tab", [this] { step(-1); }},
        {"Ctrl+,", [this] { go("customize"); }}};
    for (const auto& [seq, fn] : shortcuts) connect(new QShortcut(QKeySequence(seq), this), &QShortcut::activated, this, fn);
}

QWidget* MainWindow::buildSidebar() {
    auto* side = new QFrame;
    side->setObjectName("sidebar");
    side->setFixedWidth(250);
    auto* v = new QVBoxLayout(side);
    v->setContentsMargins(18, 22, 18, 18);
    v->setSpacing(4);
    auto* brand = new QHBoxLayout;
    brand->setSpacing(12);
    auto* logo = new QLabel;
    logo->setPixmap(Icons::svg(":/assets/store.svg", 42));
    brand->addWidget(logo);
    auto* txt = new QVBoxLayout;
    txt->setSpacing(0);
    txt->addWidget(makeLabel("Nébula Store", "brandName"));
    txt->addWidget(makeLabel("Applications & outils", "brandSub"));
    brand->addLayout(txt);
    brand->addStretch(1);
    v->addLayout(brand);
    v->addSpacing(26);

    m_indicator = new NavIndicator(side);
    auto* group = new QButtonGroup(this);
    for (const auto& n : NAV) {
        auto* b = new QPushButton("  " + QString::fromUtf8(n.text).replace('&', "&&"));
        b->setObjectName("navButton");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setIcon(Icons::icon(n.icon, "#d4d6ee", 18));
        b->setIconSize(QSize(18, 18));
        connect(b, &QPushButton::clicked, this, [this, key = QString(n.key)] { go(key); });
        group->addButton(b);
        m_navButtons.insert(n.key, b);
        if (QString(n.key) == "updates") {
            m_badge = makeLabel({}, "navBadge");
            m_badge->setFixedHeight(18);
            m_badge->setAlignment(Qt::AlignCenter);
            auto* bl = new QHBoxLayout(b);
            bl->setContentsMargins(0, 0, 12, 0);
            bl->addStretch(1);
            bl->addWidget(m_badge);
        }
        v->addWidget(b);
    }
    v->addStretch(1);

    auto* foot = new QFrame;
    foot->setObjectName("card");
    auto* fl = new QHBoxLayout(foot);
    fl->setContentsMargins(12, 10, 12, 10);
    auto* osLogo = new QLabel;
    osLogo->setPixmap(Icons::svg(":/assets/logo.svg", 30));
    fl->addWidget(osLogo);
    auto* ft = new QVBoxLayout;
    ft->setSpacing(0);
    ft->addWidget(makeLabel("Nébula OS", "cardTitle"));
    ft->addWidget(makeLabel("Version 1.0 « Orion »", "small"));
    fl->addLayout(ft, 1);
    v->addWidget(foot);
    if (m_backend->demo()) {
        QLabel* note = makeLabel("Mode démo : les actions\nsont simulées.", "demoNote");
        note->setContentsMargins(4, 8, 0, 0);
        v->addWidget(note);
    }
    return side;
}

QWidget* MainWindow::buildTopbar() {
    auto* bar = new QWidget;
    auto* h = new QHBoxLayout(bar);
    h->setContentsMargins(36, 20, 36, 12);
    QPushButton* backBtn = makeButton("", "ghost", "arrow-left", "#e6e8f5");
    backBtn->setFixedWidth(40);
    backBtn->setToolTip("Retour (Alt+←)");
    connect(backBtn, &QPushButton::clicked, this, [this] { back(); });
    h->addWidget(backBtn);
    m_search = new QLineEdit;
    m_search->setObjectName("searchBox");
    m_search->setPlaceholderText("Rechercher une application ou un réglage (batterie, flou, raccourcis…)");
    m_search->setToolTip("Ctrl+F");
    m_search->setClearButtonEnabled(true);
    m_search->setMaximumWidth(560);
    m_search->setMinimumWidth(360);
    m_search->addAction(Icons::icon("search", "#a2a5c4", 18), QLineEdit::LeadingPosition);
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(380);
    connect(m_searchTimer, &QTimer::timeout, this, [this] { doSearch(); });
    connect(m_search, &QLineEdit::textChanged, this, [this] { m_searchTimer->start(); });
    connect(m_search, &QLineEdit::returnPressed, this, [this] { doSearch(); });
    h->addWidget(m_search);
    h->addStretch(1);
    QLabel* hint = makeLabel("Glissez à deux doigts pour changer de page", "small");
    hint->setStyleSheet("color: rgba(255,255,255,0.35); font-size: 11px;");
    h->addWidget(hint);
    return bar;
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
    if (remember && current && current != page) m_history.append(current);
    if (direction == 0) direction = (!current || order(page) >= order(current)) ? 1 : -1;
    m_stack->slideTo(page, direction, [this](QWidget* p) { prepare(p); });
    selectNav(page);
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
    while (!m_history.isEmpty()) {
        QPointer<QWidget> page = m_history.takeLast();
        if (!page) continue;
        m_stack->slideTo(page, -1, [this](QWidget* p) { prepare(p); });
        selectNav(page);
        return;
    }
    go("discover", false, -1);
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
    else if (e->button() == Qt::ForwardButton) step(1);
    else QMainWindow::mousePressEvent(e);
}

void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    QTimer::singleShot(0, this, [this] { selectNav(m_stack->currentWidget()); });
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
    m_searchTimer->stop();  // évite de lancer deux fois la même recherche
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
        if (w->property("anchor").toString() == anchor) target = w;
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
    const int n = m_backend->updates().size();
    m_badge->setText(QString::number(n));
    m_badge->setVisible(n > 0);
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
        text = QString(op->title).remove("Installation de ") + (ok ? " est installé" : " : échec de l'installation");
    else if (op->kind == "remove")
        text = QString(op->title).remove("Désinstallation de ") + (ok ? " a été désinstallé" : " : échec");
    else
        text = op->title + (ok ? " : terminé" : " : échec");
    m_toast->showMessage(text, ok);
}

// ── actions ───────────────────────────────────────────────────────
void MainWindow::runTool(const QString& toolId) {
    if (const Tool* t = findTool(toolId)) m_backend->runTool(*t);
}

void MainWindow::installPack(const Pack& pack) {
    m_backend->installPack(pack, m_names);
    m_toast->showMessage(pack.name + " ajouté à la file d'installation", true, pack.icon);
}
