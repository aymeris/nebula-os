#include "widgets.h"

#include <algorithm>
#include <QDateTime>
#include <QDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPropertyAnimation>
#include <QRadialGradient>
#include <QScrollBar>
#include <QStyle>
#include <QTimer>
#include <QWheelEvent>
#include <cmath>

#include "backend.h"
#include "data.h"
#include "fx.h"
#include "i18n.h"
#include "icons.h"
#include "theme.h"

QLabel* makeLabel(const QString& text, const QString& name, bool wrap) {
    auto* l = new QLabel(L(text));
    // Sécurité : texte brut par défaut. Un nom ou un résumé venu d'Internet ne peut pas
    // contenir de HTML interprété (images, liens…). Le texte riche doit être demandé explicitement.
    l->setTextFormat(Qt::PlainText);
    if (!name.isEmpty()) l->setObjectName(name);
    l->setWordWrap(wrap);
    return l;
}

QPushButton* makeButton(const QString& text, const QString& name, const QString& iconName, const QString& iconColor) {
    auto* b = new QPushButton(L(text).replace('&', "&&"));
    b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    if (!iconName.isEmpty()) {
        b->setIcon(Icons::icon(iconName, iconColor, 16));
        b->setIconSize(QSize(16, 16));
    }
    return b;
}

QPixmap gradientTile(int size, const QString& c1, const QString& c2, const QString& iconName, qreal iconRatio,
                     qreal radius) {
    const qreal ratio = 2.0;
    QPixmap pm(int(size * ratio), int(size * ratio));
    pm.setDevicePixelRatio(ratio);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient g(0, 0, size, size);
    g.setColorAt(0, QColor(c1));
    g.setColorAt(1, QColor(c2));
    const qreal r = radius >= 0 ? radius : size * 0.28;
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, size, size), r, r);
    p.fillPath(path, g);
    QLinearGradient shine(0, 0, 0, size);
    shine.setColorAt(0, QColor(255, 255, 255, 60));
    shine.setColorAt(0.5, QColor(255, 255, 255, 0));
    p.fillPath(path, shine);
    if (!iconName.isEmpty()) {
        const int isz = int(size * iconRatio);
        p.drawPixmap((size - isz) / 2, (size - isz) / 2, Icons::pixmap(iconName, "#ffffff", isz, ratio, 2.0));
    }
    return pm;
}

QPixmap letterAvatar(const QString& name, int size, const QString& appId) {
    static const QPair<const char*, const char*> palette[] = {
        {"#8b5cf6", "#22d3ee"}, {"#ec4899", "#8b5cf6"}, {"#14b8a6", "#6366f1"}, {"#f97316", "#ec4899"},
        {"#6366f1", "#0ea5e9"}};
    int sum = 0;
    for (QChar c : (appId.isEmpty() ? name : appId)) sum += c.unicode();
    const auto& col = palette[sum % 5];
    QPixmap pm = gradientTile(size, col.first, col.second);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f;
    f.setPixelSize(int(size * 0.45));
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(0, 0, size, size), Qt::AlignCenter, name.isEmpty() ? "?" : name.left(1).toUpper());
    return pm;
}

QPixmap roundedPixmap(const QPixmap& src, int size, qreal radiusRatio) {
    const qreal ratio = 2.0;
    QPixmap out(int(size * ratio), int(size * ratio));
    out.setDevicePixelRatio(ratio);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, size, size), size * radiusRatio, size * radiusRatio);
    p.setClipPath(path);
    p.drawPixmap(QRectF(0, 0, size, size), src, QRectF(src.rect()));
    return out;
}

bool askConfirm(QWidget* parent, const QString& title, const QString& text, const QString& okText) {
    QDialog dlg(parent);
    dlg.setWindowTitle(L(title));
    dlg.setStyleSheet("QDialog { background: #141629; } QLabel { color: #e6e8f5; }");
    auto* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(24, 22, 24, 18);
    v->setSpacing(12);
    v->addWidget(makeLabel(title, "h3"));
    QLabel* body = makeLabel(text, "muted", true);
    body->setMinimumWidth(380);
    v->addWidget(body);
    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    QPushButton* cancel = makeButton("Annuler", "ghost");
    QPushButton* ok = makeButton(okText, "danger");  // makeLabel / makeButton traduisent
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    v->addLayout(buttons);
    cancel->setDefault(true);  // Entrée n'efface rien par erreur
    QObject::connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dlg, &QDialog::accept);
    return dlg.exec() == QDialog::Accepted;
}

void clearLayout(QLayout* layout) {
    while (QLayoutItem* item = layout->takeAt(0)) {
        if (QWidget* w = item->widget()) w->deleteLater();
        else if (QLayout* l = item->layout()) clearLayout(l);
        delete item;
    }
}

// ─────────────────────────────────────────────────────────────── icône d'appli
AppIcon::AppIcon(Flathub* flathub, const QString& appId, const QString& name, int size, const QString& url)
    : m_flathub(flathub), m_appId(appId), m_url(url), m_size(size) {
    setFixedSize(size, size);
    setPixmap(letterAvatar(name, size, appId));
}

void AppIcon::paintEvent(QPaintEvent* e) {
    if (!m_requested) {
        m_requested = true;
        m_flathub->icon(m_appId, this, [this](const QPixmap& pm) { setPixmap(roundedPixmap(pm, m_size, 0.0)); }, m_url);
    }
    QLabel::paintEvent(e);
}

ClickableFrame::ClickableFrame(QWidget* parent) : QFrame(parent) {
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_Hover);
    setFocusPolicy(Qt::TabFocus);  // atteignable au clavier (Tab), activé par Entrée ou Espace
}

void ClickableFrame::mouseReleaseEvent(QMouseEvent* e) {
    if (e->button() == Qt::LeftButton && rect().contains(e->position().toPoint())) emit clicked();
    QFrame::mouseReleaseEvent(e);
}

void ClickableFrame::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) {
        emit clicked();
        return;
    }
    QFrame::keyPressEvent(e);
}

// ─────────────────────────────────────────────────────────────── boutons d'action
AppActions::AppActions(Backend* backend, const QString& appId, const QString& name, bool compact)
    : m_backend(backend), m_appId(appId), m_name(name) {
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);
    m_main = makeButton("Installer");
    m_main->setMinimumWidth(compact ? 96 : 140);
    m_remove = makeButton("", "danger", "trash", "#fca5a5");
    m_remove->setToolTip("Désinstaller");
    m_remove->setFixedWidth(36);
    lay->addWidget(m_main);
    lay->addWidget(m_remove);
    lay->addStretch(1);
    connect(m_main, &QPushButton::clicked, this, [this] {
        const QString st = m_backend->state(m_appId);
        if (st == "installed") m_backend->launch(m_appId);
        else if (st == "available") m_backend->install(m_appId, m_name);
    });
    connect(m_remove, &QPushButton::clicked, this, [this] { m_backend->remove(m_appId, m_name); });
    connect(backend, &Backend::appStateChanged, this, [this](const QString& id) { if (id == m_appId) refresh(); });
    connect(backend, &Backend::appProgress, this, [this](const QString& id, int) { if (id == m_appId) refresh(); });
    refresh();
}

void AppActions::refresh() {
    const QString st = m_backend->state(m_appId);
    m_remove->setVisible(st == "installed");
    m_main->setEnabled(st == "installed" || st == "available");
    m_main->setStyleSheet(QString());
    if (st == "installed") {
        m_main->setObjectName("ghost");
        m_main->setText("Ouvrir");
    } else if (st == "available") {
        m_main->setObjectName("primary");
        m_main->setText("Installer");
    } else if (st == "queued") {
        m_main->setObjectName("ghost");
        m_main->setText(L("En attente…"));
    } else {
        const int pct = m_backend->progressOf(m_appId);
        const QString verb = st == "removing" ? "Suppression" : "Installation";
        m_main->setObjectName("primary");
        m_main->setText(pct >= 0 ? QStringLiteral("%1 %2%").arg(verb).arg(pct) : verb + "…");
        if (pct >= 0) {
            const double f = qBound(0.001, pct / 100.0, 0.999);
            m_main->setStyleSheet(QStringLiteral(
                "QPushButton#primary:disabled { color: white; background: qlineargradient(x1:0, y1:0, x2:1, y2:0,"
                " stop:0 %1, stop:%2 #22d3ee, stop:%3 rgba(255,255,255,0.08), stop:1 rgba(255,255,255,0.08)); }")
                .arg(Accent::primary()).arg(f, 0, 'f', 3).arg(f + 0.001, 0, 'f', 3));
        }
    }
    m_main->style()->unpolish(m_main);
    m_main->style()->polish(m_main);
}

// ─────────────────────────────────────────────────────────────── cartes
AppCard::AppCard(Backend* backend, Flathub* flathub, const QString& appId, const QString& name, const QString& summary,
                 const QString& iconUrl) {
    setObjectName("card");
    setFixedSize(300, 138);
    new HoverGlow(this);
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(16, 16, 16, 14);
    lay->setSpacing(14);
    lay->addWidget(new AppIcon(flathub, appId, name, 58, iconUrl), 0, Qt::AlignTop);
    auto* col = new QVBoxLayout;
    col->setSpacing(4);
    col->addWidget(makeLabel(name, "cardTitle"));
    QLabel* text = makeLabel(summary, "cardText", true);
    text->setMaximumHeight(34);
    text->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    col->addWidget(text);
    col->addStretch(1);
    col->addWidget(new AppActions(backend, appId, name));
    lay->addLayout(col, 1);
}

FeatureCard::FeatureCard(const QString& title, const QString& summary, const QString& icon, const QString& c1,
                         const QString& c2, const QString& actionText, int width, int height) {
    setObjectName("card");
    setFixedSize(width, height);
    new HoverGlow(this);
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(18, 18, 18, 16);
    lay->setSpacing(6);
    auto* top = new QHBoxLayout;
    top->setSpacing(12);
    auto* tile = new QLabel;
    tile->setPixmap(gradientTile(44, c1, c2, icon));
    top->addWidget(tile);
    top->addWidget(makeLabel(title, "cardTitle"), 1);
    lay->addLayout(top);
    QLabel* text = makeLabel(summary, "cardText", true);
    text->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    lay->addWidget(text, 1);
    action = makeButton(actionText, "ghost");
    buttons = new QHBoxLayout;
    buttons->setSpacing(8);
    buttons->addWidget(action);
    buttons->addStretch(1);
    lay->addLayout(buttons);
}

CategoryTile::CategoryTile(const Category& c) : m_name(L(c.name)), m_icon(c.icon), m_c1(c.color1), m_c2(c.color2) {
    setFixedSize(166, 96);
    setToolTip(m_name);
    new HoverGlow(this);
}

void CategoryTile::enterEvent(QEnterEvent* e) {
    m_hover = true;
    update();
    ClickableFrame::enterEvent(e);
}

void CategoryTile::leaveEvent(QEvent* e) {
    m_hover = false;
    update();
    ClickableFrame::leaveEvent(e);
}

void CategoryTile::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    QLinearGradient g(r.topLeft(), r.bottomRight());
    QColor c0(m_c1), c1(m_c2);
    if (!m_hover) {
        c0.setAlpha(200);
        c1.setAlpha(170);
    }
    g.setColorAt(0, c0);
    g.setColorAt(1, c1);
    QPainterPath path;
    path.addRoundedRect(r, 18, 18);
    p.fillPath(path, g);
    p.setClipPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 30));
    p.drawEllipse(QPointF(r.right() - 10, r.top() + 8), 46, 46);
    p.setClipping(false);
    p.drawPixmap(16, 16, Icons::pixmap(m_icon, "#ffffff", 26));
    QFont f = font();
    f.setPixelSize(15);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Qt::white);
    p.drawText(QRectF(16, 52, r.width() - 24, 30), Qt::AlignLeft | Qt::AlignVCenter, m_name);
}

// ─────────────────────────────────────────────────────────────── bannière animée
HeroBanner::HeroBanner(QWidget* parent) : QWidget(parent), m_logo(Icons::svg(":/assets/logo.svg", 240)), m_timer(new QTimer(this)) {
    setMinimumHeight(250);
    setMaximumHeight(250);
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(40, 36, 40, 36);
    lay->setSpacing(8);
    QLabel* kicker = makeLabel(L("NÉBULA STORE"));
    kicker->setStyleSheet("color: rgba(255,255,255,0.75); font-size: 12px; font-weight: 700; letter-spacing: 3px;");
    QLabel* title = makeLabel(L("Votre univers d'applications"));
    title->setStyleSheet("color: white; font-size: 32px; font-weight: 800;");
    QLabel* sub = makeLabel(L("Des milliers d'applications Flathub et les outils essentiels du système, en un clic."), {},
                            true);
    sub->setStyleSheet("color: rgba(255,255,255,0.82); font-size: 15px;");
    sub->setMaximumWidth(520);
    lay->addWidget(kicker);
    lay->addWidget(title);
    lay->addWidget(sub);
    lay->addStretch(1);
    auto* row = new QHBoxLayout;
    row->setSpacing(10);
    explore = makeButton(L("Explorer les applications"), "heroButton");
    tools = makeButton(L("Boîte à outils"), "heroGhost", "toolbox", "white");
    row->addWidget(explore);
    row->addWidget(tools);
    row->addStretch(1);
    lay->addLayout(row);
    m_timer->setTimerType(Qt::CoarseTimer);
    connect(m_timer, &QTimer::timeout, this, [this] {
        const bool active = window()->isActiveWindow() && isVisible();
        if (!active || (!m_hover && QDateTime::currentMSecsSinceEpoch() > m_awakeUntil)) {
            m_timer->stop();
            return;
        }
        m_phase += 0.035;
        update();
    });
}

void HeroBanner::wake(int ms) {
    m_awakeUntil = qMax(m_awakeUntil, QDateTime::currentMSecsSinceEpoch() + ms);
    if (!m_timer->isActive() && isVisible()) m_timer->start(33);
}

void HeroBanner::showEvent(QShowEvent* e) {
    wake(6000);
    QWidget::showEvent(e);
}

void HeroBanner::hideEvent(QHideEvent* e) {
    m_timer->stop();
    QWidget::hideEvent(e);
}

void HeroBanner::enterEvent(QEnterEvent* e) {
    m_hover = true;
    wake(0);
    QWidget::enterEvent(e);
}

void HeroBanner::leaveEvent(QEvent* e) {
    m_hover = false;
    wake(1500);  // ralentit doucement après le départ de la souris
    QWidget::leaveEvent(e);
}

void HeroBanner::changeEvent(QEvent* e) {
    if (e->type() == QEvent::ActivationChange && window()->isActiveWindow()) wake(3000);
    QWidget::changeEvent(e);
}

const QPixmap& HeroBanner::backgroundPixmap() {
    const QString key = QStringLiteral("%1x%2/%3").arg(width()).arg(height()).arg(Accent::primary());
    if (key == m_bgKey) return m_bg;
    const int w = width(), h = height();
    m_bg = QPixmap(w, h);
    m_bg.fill(Qt::transparent);
    QPainter p(&m_bg);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath path;
    path.addRoundedRect(QRectF(0, 0, w, h), 26, 26);
    p.setClipPath(path);
    QColor a1(Accent::primary()), a2(Accent::secondary());
    QLinearGradient g(0, 0, w, h);
    g.setColorAt(0, a2.darker(210));
    g.setColorAt(0.55, a1.darker(140));
    g.setColorAt(1, QColor("#0e7490"));
    p.fillPath(path, g);
    struct Glow { qreal x, y, r; const char* col; int a; };
    const Glow glows[] = {{w * 0.85, h * 0.1, w * 0.4, "#f472b6", 100}, {w * 0.1, h * 1.1, w * 0.35, "#22d3ee", 90}};
    for (const auto& gl : glows) {
        QRadialGradient rg(QPointF(gl.x, gl.y), gl.r);
        QColor c(gl.col);
        c.setAlpha(gl.a);
        rg.setColorAt(0, c);
        c.setAlpha(0);
        rg.setColorAt(1, c);
        p.fillRect(0, 0, w, h, QBrush(rg));
    }
    p.end();
    m_bgKey = key;
    return m_bg;
}

void HeroBanner::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal w = width(), h = height();
    p.drawPixmap(0, 0, backgroundPixmap());
    QPainterPath clip;
    clip.addRoundedRect(QRectF(0, 0, w, h), 26, 26);
    p.setClipPath(clip);
    // rubans de lumière qui ondulent
    for (int i = 0; i < 40; ++i) {
        const qreal t = i / 40.0;
        p.setPen(QPen(QColor(255, 255, 255, 10 + int(10 * std::sin(t * 3.1 + m_phase))), 1.2));
        QPainterPath rib;
        for (int s = 0; s <= 48; ++s) {
            const qreal u = s / 48.0;
            const qreal x = w * 0.30 + w * 0.75 * u;
            const qreal y = h * 0.62 + h * 0.22 * std::sin(u * 5.0 + t * 1.4 + m_phase) +
                            h * 0.08 * std::sin(u * 11 - t * 3 - m_phase * 1.6) + (t - 0.5) * 40;
            if (s == 0) rib.moveTo(x, y);
            else rib.lineTo(x, y);
        }
        p.drawPath(rib);
    }
    if (!m_logo.isNull()) {
        const qreal size = h * 0.78;
        const qreal bob = std::sin(m_phase * 1.3) * 6;
        p.setOpacity(0.96);
        p.drawPixmap(QRectF(w - size - 36, (h - size) / 2 + bob, size, size), m_logo, QRectF(m_logo.rect()));
    }
}

// ─────────────────────────────────────────────────────────────── grille fluide
FlowLayout::FlowLayout(QWidget* parent, int spacing) : QLayout(parent), m_spacing(spacing) {
    setContentsMargins(0, 0, 0, 0);
}

FlowLayout::~FlowLayout() {
    while (QLayoutItem* item = takeAt(0)) delete item;
}

QSize FlowLayout::minimumSize() const {
    QSize s;
    for (auto* item : m_items) s = s.expandedTo(item->minimumSize());
    return s;
}

void FlowLayout::clear() {
    while (QLayoutItem* item = takeAt(0)) {
        if (item->widget()) item->widget()->deleteLater();
        delete item;
    }
}

int FlowLayout::doLayout(const QRect& rect, bool test) const {
    int x = rect.x(), y = rect.y(), lineH = 0;
    for (auto* item : m_items) {
        if (item->widget() && item->widget()->isHidden()) continue;
        const QSize hint = item->sizeHint();
        if (x + hint.width() > rect.right() + 1 && lineH > 0) {
            x = rect.x();
            y += lineH + m_spacing;
            lineH = 0;
        }
        if (!test) item->setGeometry(QRect(QPoint(x, y), hint));
        x += hint.width() + m_spacing;
        lineH = qMax(lineH, hint.height());
    }
    return y + lineH - rect.y();
}

FlowWidget::FlowWidget(int spacing) : m_flow(new FlowLayout(this, spacing)) {
    QSizePolicy sp(QSizePolicy::Preferred, QSizePolicy::Preferred);
    sp.setHeightForWidth(true);
    setSizePolicy(sp);
}

void FlowWidget::clear() {
    m_flow->clear();
    m_flow->invalidate();
}

// ─────────────────────────────────────────────────────────────── page défilante
ScrollPage::ScrollPage() {
    setWidgetResizable(true);
    setFrameShape(QFrame::NoFrame);
    setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    viewport()->setAutoFillBackground(false);
    body = new QWidget;
    body->setObjectName("page");
    body->setAutoFillBackground(false);
    lay = new QVBoxLayout(body);
    lay->setContentsMargins(36, 8, 36, 36);
    lay->setSpacing(18);
    setWidget(body);
    m_scrollAnim = new QPropertyAnimation(verticalScrollBar(), "value", this);
    m_scrollAnim->setDuration(380);
    m_scrollAnim->setEasingCurve(QEasingCurve::OutCubic);
}

void ScrollPage::wheelEvent(QWheelEvent* e) {
    const QPoint d = e->angleDelta();
    if (std::abs(d.x()) > std::abs(d.y())) {
        e->ignore();  // glissement horizontal → navigation entre pages
        return;
    }
    QScrollBar* bar = verticalScrollBar();
    if (!e->pixelDelta().isNull()) {  // pavé tactile : déjà fluide
        QScrollArea::wheelEvent(e);
        m_target = bar->value();
        return;
    }
    if (m_scrollAnim->state() != QAbstractAnimation::Running) m_target = bar->value();
    m_target = qBound(bar->minimum(), m_target - int(d.y() / 120.0 * 150), bar->maximum());
    m_scrollAnim->stop();
    m_scrollAnim->setStartValue(bar->value());
    m_scrollAnim->setEndValue(m_target);
    m_scrollAnim->start();
    e->accept();
}

void ScrollPage::header(const QString& title, const QString& subtitle) {
    lay->addWidget(makeLabel(title, "h1"));
    if (!subtitle.isEmpty()) lay->addWidget(makeLabel(subtitle, "muted", true));
}

void ScrollPage::section(const QString& title, const QString& subtitle) {
    auto* box = new QVBoxLayout;
    box->setSpacing(2);
    box->setContentsMargins(0, 14, 0, 2);
    QLabel* head = makeLabel(title, "h2");
    head->setProperty("anchor", title);  // un titre de section est aussi une cible de la recherche Ctrl+K
    box->addWidget(head);
    if (!subtitle.isEmpty()) box->addWidget(makeLabel(subtitle, "small"));
    lay->addLayout(box);
}

QList<QWidget*> ScrollPage::cards() const {
    const QRect vp = viewport()->rect();
    struct Item { int y, x; QWidget* w; };
    QList<Item> found;
    for (QFrame* w : body->findChildren<QFrame*>()) {
        const QString n = w->objectName();
        if (!(n == "card" || n == "panel" || dynamic_cast<CategoryTile*>(w)) || !w->isVisible()) continue;
        const QPoint pos = w->mapTo(viewport(), QPoint(0, 0));
        if (QRect(pos, w->size()).intersects(vp)) found.append({pos.y(), pos.x(), w});
    }
    std::sort(found.begin(), found.end(), [](const Item& a, const Item& b) { return a.y != b.y ? a.y < b.y : a.x < b.x; });
    QList<QWidget*> result;
    for (const auto& it : found) {  // pas de cartes imbriquées
        bool nested = false;
        for (QWidget* r : result)
            if (r->isAncestorOf(it.w)) { nested = true; break; }
        if (!nested) result << it.w;
        if (result.size() >= 36) break;
    }
    return result;
}
