#include "fx.h"
#include "i18n.h"

#include <QDateTime>
#include <QDir>
#include <QEasingCurve>
#include <QFileInfo>
#include <QImageReader>
#include <QStandardPaths>
#include <QEvent>
#include <QGraphicsBlurEffect>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QRadialGradient>
#include <QSequentialAnimationGroup>
#include <QTimer>

#include "theme.h"
#include "widgets.h"

// ─────────────────────────────────────────────────────────────── flou
QPixmap blurPixmap(const QPixmap& pm, qreal radius) {
    QGraphicsScene scene;
    auto* item = new QGraphicsPixmapItem(pm);
    auto* eff = new QGraphicsBlurEffect;
    eff->setBlurRadius(radius);
    eff->setBlurHints(QGraphicsBlurEffect::QualityHint);
    item->setGraphicsEffect(eff);
    scene.addItem(item);
    QImage out(pm.size(), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QPainter p(&out);
    scene.render(&p, QRectF(out.rect()), QRectF(pm.rect()));
    p.end();
    return QPixmap::fromImage(out);
}

QPixmap softBlur(const QPixmap& pm, int factor, qreal radius) {
    if (pm.isNull()) return pm;
    QPixmap small = pm.scaled(qMax(1, pm.width() / factor), qMax(1, pm.height() / factor), Qt::IgnoreAspectRatio,
                              Qt::SmoothTransformation);
    small = blurPixmap(small, radius);
    return small.scaled(pm.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
}

// ─────────────────────────────────────────────────────────────── fond en verre
GlassBackground::GlassBackground(const QString& wallpaper, QWidget* parent) : QWidget(parent) {
    setObjectName(QStringLiteral("root"));
    setWallpaper(wallpaper);
}

void GlassBackground::setWallpaper(const QString& path) {
    // Le fond flouté est mis en cache sur disque : il n'est calculé qu'une seule fois par fond d'écran.
    const QFileInfo info(path);
    const QString key = QString::number(qHash(info.absoluteFilePath() + QString::number(info.lastModified().toSecsSinceEpoch())), 16);
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + "/nebula-store";
    const QString cached = dir + "/glass-" + key + ".jpg";
    if (QFileInfo::exists(cached) && m_source.load(cached)) {
        m_cache = QPixmap();
        update();
        return;
    }
    // Décodage directement à petite taille (évite de décoder un 2560×1440 complet)
    QImageReader reader(path);
    const QSize full = reader.size();
    if (full.isValid()) reader.setScaledSize(full.scaled(640, 360, Qt::KeepAspectRatioByExpanding));
    const QImage img = reader.read();
    if (!img.isNull()) {
        m_source = softBlur(softBlur(QPixmap::fromImage(img), 3, 14), 2, 10);
        QDir().mkpath(dir);
        m_source.save(cached, "JPG", 90);
    }
    m_cache = QPixmap();
    update();
}

void GlassBackground::refresh() {
    m_cache = QPixmap();
    update();
}

const QPixmap& GlassBackground::background() {
    if (m_cache.size() != size()) m_cache = render();
    return m_cache;
}

QPixmap GlassBackground::render() const {
    const int w = qMax(1, width()), h = qMax(1, height());
    QPixmap pm(w, h);
    pm.fill(QColor(QStringLiteral("#07080f")));
    QPainter p(&pm);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    if (!m_source.isNull()) {
        QPixmap src = m_source.scaled(w, h, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        p.drawPixmap((w - src.width()) / 2, (h - src.height()) / 2, src);
    }
    p.fillRect(0, 0, w, h, QColor(7, 8, 18, 175));
    struct Glow { qreal x, y, r; QString col; int a; };
    const Glow glows[] = {{w * 0.95, -h * 0.05, w * 0.55, Accent::primary(), 70},
                          {w * 0.05, h * 1.05, w * 0.45, Accent::secondary(), 55}};
    for (const auto& g : glows) {
        QRadialGradient rg(QPointF(g.x, g.y), g.r);
        QColor c(g.col);
        c.setAlpha(g.a);
        rg.setColorAt(0, c);
        c.setAlpha(0);
        rg.setColorAt(1, c);
        p.fillRect(0, 0, w, h, QBrush(rg));
    }
    p.end();
    return pm;
}

void GlassBackground::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.drawPixmap(0, 0, background());
}

// ─────────────────────────────────────────────────────────────── transitions
TransitionOverlay::TransitionOverlay(QWidget* stack, GlassBackground* root) : QWidget(stack), m_root(root) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
}

static void drawLayer(QPainter& p, qreal x, const QPixmap& sharp, const QPixmap& blurred, qreal alpha, qreal blur) {
    if (sharp.isNull()) return;
    const QRectF r(x, 0, sharp.width() / sharp.devicePixelRatio(), sharp.height() / sharp.devicePixelRatio());
    p.setOpacity(alpha * (1 - blur));
    p.drawPixmap(r, sharp, QRectF(sharp.rect()));
    p.setOpacity(alpha * blur);
    p.drawPixmap(r, blurred, QRectF(blurred.rect()));
}

void TransitionOverlay::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    if (m_root) {
        const QPoint off = mapTo(m_root, QPoint(0, 0));
        p.drawPixmap(QPoint(0, 0), m_root->background(), QRect(off, size()));
    }
    const qreal dist = width() * 0.22;
    // ancienne page : glisse, s'efface et se floute
    if (t < 1) drawLayer(p, -direction * dist * t, oldPm, oldBlur, 1 - t, t);
    // nouvelle page : arrive floutée puis devient nette
    drawLayer(p, direction * dist * (1 - t), newPm, newBlur, t, 1 - t);
}

AnimatedStack::AnimatedStack(GlassBackground* root, QWidget* parent)
    : QStackedWidget(parent), m_overlay(new TransitionOverlay(this, root)), m_anim(new QVariantAnimation(this)) {
    m_overlay->hide();
    m_anim->setDuration(420);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_overlay->t = v.toReal();
        m_overlay->update();
    });
    connect(m_anim, &QVariantAnimation::finished, this, &AnimatedStack::done);
}

void AnimatedStack::resizeEvent(QResizeEvent* e) {
    QStackedWidget::resizeEvent(e);
    m_overlay->setGeometry(rect());
}

void AnimatedStack::slideTo(QWidget* widget, int direction, std::function<void(QWidget*)> prepare) {
    QWidget* current = currentWidget();
    if (!current || current == widget || !isVisible()) {
        setCurrentWidget(widget);
        if (prepare) prepare(widget);
        emit transitionFinished(widget);
        return;
    }
    if (m_anim->state() == QAbstractAnimation::Running) {
        m_anim->stop();
        done();
    }
    const QPixmap old = current->grab();
    m_overlay->oldPm = old;
    m_overlay->oldBlur = softBlur(old, 3, 9);
    m_overlay->newPm = QPixmap();
    m_overlay->direction = direction;
    m_overlay->t = 0;
    m_overlay->setGeometry(rect());
    m_overlay->show();
    m_overlay->raise();
    setCurrentWidget(widget);
    m_target = widget;
    m_prepare = std::move(prepare);
    QTimer::singleShot(0, this, &AnimatedStack::start);
}

void AnimatedStack::start() {
    if (!m_target) return;
    if (m_prepare) m_prepare(m_target);
    const QPixmap pm = m_target->grab();
    m_overlay->newPm = pm;
    m_overlay->newBlur = softBlur(pm, 3, 9);
    m_overlay->raise();
    m_anim->setStartValue(0.0);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void AnimatedStack::done() {
    m_overlay->hide();
    m_overlay->oldPm = m_overlay->newPm = m_overlay->oldBlur = m_overlay->newBlur = QPixmap();
    QPointer<QWidget> target = m_target;
    m_target = nullptr;
    if (target) emit transitionFinished(target);
}

// ─────────────────────────────────────────────────────────────── menu latéral
NavIndicator::NavIndicator(QWidget* parent) : QWidget(parent), m_anim(new QPropertyAnimation(this, "geometry", this)) {
    setAttribute(Qt::WA_TransparentForMouseEvents);
    m_anim->setDuration(380);
    m_anim->setEasingCurve(QEasingCurve::OutBack);
    hide();
}

void NavIndicator::moveTo(const QRect& rect, bool animate) {
    lower();
    if (!isVisible() || !animate) {
        setGeometry(rect);
        show();
        return;
    }
    m_anim->stop();
    m_anim->setStartValue(geometry());
    m_anim->setEndValue(rect);
    m_anim->start();
}

void NavIndicator::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    QLinearGradient g(r.topLeft(), r.topRight());
    QColor c1(Accent::primary()), c2(Accent::secondary());
    c1.setAlpha(150);
    c2.setAlpha(25);
    g.setColorAt(0, c1);
    g.setColorAt(1, c2);
    QPainterPath path;
    path.addRoundedRect(r, 12, 12);
    p.fillPath(path, g);
    p.setPen(QColor(255, 255, 255, 30));
    p.drawPath(path);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(Accent::light()));
    p.drawRoundedRect(QRectF(3, r.height() * 0.25, 3.5, r.height() * 0.5), 2, 2);
}

// ─────────────────────────────────────────────────────────────── survol des cartes
HoverGlow::HoverGlow(QWidget* widget) : QObject(widget), m_widget(widget) {
    widget->setAttribute(Qt::WA_Hover);
    widget->installEventFilter(this);
}

bool HoverGlow::eventFilter(QObject*, QEvent* ev) {
    if (ev->type() == QEvent::Enter) animate(true);
    else if (ev->type() == QEvent::Leave) animate(false);
    return false;
}

void HoverGlow::animate(bool on) {
    QGraphicsEffect* current = m_widget->graphicsEffect();
    if (current && current != m_effect) return;  // une autre animation (apparition) est en cours
    if (!m_effect) {
        m_effect = new QGraphicsDropShadowEffect(m_widget);
        m_effect->setOffset(0, 0);
        m_effect->setBlurRadius(0);
        m_widget->setGraphicsEffect(m_effect);
    }
    QColor c(Accent::primary());
    c.setAlpha(150);
    m_effect->setColor(c);
    if (m_anim) m_anim->stop();
    m_anim = new QPropertyAnimation(m_effect, "blurRadius", this);
    m_anim->setDuration(on ? 260 : 320);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    m_anim->setStartValue(m_effect->blurRadius());
    m_anim->setEndValue(on ? 34.0 : 0.0);
    if (!on) {
        connect(m_anim, &QPropertyAnimation::finished, this, [this] {
            if (m_effect && m_effect->blurRadius() < 0.5) {
                m_widget->setGraphicsEffect(nullptr);  // supprime aussi l'effet
                m_effect = nullptr;
            }
        });
    }
    m_anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// ─────────────────────────────────────────────────────────────── cascade
void hideForStagger(const QList<QWidget*>& widgets) {
    for (QWidget* w : widgets) {
        auto* eff = new QGraphicsOpacityEffect(w);
        eff->setOpacity(0.0);
        w->setGraphicsEffect(eff);
    }
}

void staggerIn(const QList<QWidget*>& widgets, int delay, int duration) {
    if (widgets.isEmpty()) return;
    auto* group = new QParallelAnimationGroup(widgets.first());
    QList<QPointer<QWidget>> guarded;
    for (int i = 0; i < widgets.size(); ++i) {
        QWidget* w = widgets[i];
        auto* eff = qobject_cast<QGraphicsOpacityEffect*>(w->graphicsEffect());
        if (!eff) {
            eff = new QGraphicsOpacityEffect(w);
            eff->setOpacity(0.0);
            w->setGraphicsEffect(eff);
        }
        auto* seq = new QSequentialAnimationGroup;
        seq->addPause(i * delay);
        auto* a = new QPropertyAnimation(eff, "opacity");
        a->setDuration(duration);
        a->setStartValue(0.0);
        a->setEndValue(1.0);
        a->setEasingCurve(QEasingCurve::OutCubic);
        seq->addAnimation(a);
        group->addAnimation(seq);
        guarded << w;
    }
    QObject::connect(group, &QParallelAnimationGroup::finished, [guarded] {
        for (const auto& w : guarded)
            if (w && qobject_cast<QGraphicsOpacityEffect*>(w->graphicsEffect())) w->setGraphicsEffect(nullptr);
    });
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

// ─────────────────────────────────────────────────────────────── notifications
Toast::Toast(QWidget* parent) : QFrame(parent), m_icon(new QLabel), m_text(new QLabel),
    m_opacity(new QGraphicsOpacityEffect(this)), m_timer(new QTimer(this)) {
    setObjectName(QStringLiteral("toast"));
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(14, 10, 18, 10);
    lay->setSpacing(12);
    m_text->setStyleSheet(QStringLiteral("font-size: 13px; font-weight: 600;"));
    m_text->setTextFormat(Qt::PlainText);
    lay->addWidget(m_icon);
    lay->addWidget(m_text);
    setGraphicsEffect(m_opacity);
    m_timer->setSingleShot(true);
    connect(m_timer, &QTimer::timeout, this, &Toast::dismiss);
    hide();
}

void Toast::showMessage(const QString& text, bool ok, const QString& iconName) {
    const QString c1 = ok ? Accent::primary() : QStringLiteral("#f43f5e");
    const QString c2 = ok ? QStringLiteral("#22d3ee") : QStringLiteral("#f97316");
    m_icon->setPixmap(gradientTile(30, c1, c2, iconName.isEmpty() ? (ok ? "check" : "x") : iconName, 0.55));
    m_text->setText(L(text));
    adjustSize();
    QWidget* p = parentWidget();
    const int x = p->width() - width() - 28;
    const QPoint end(x, p->height() - height() - 28);
    run(end + QPoint(0, 40), end, 0.0, 1.0, false);
    m_timer->start(3200);
}

void Toast::dismiss() {
    run(pos(), pos() + QPoint(0, 30), m_opacity->opacity(), 0.0, true);
}

void Toast::run(const QPoint& start, const QPoint& end, qreal o0, qreal o1, bool hideAfter) {
    if (m_group) m_group->stop();
    move(start);
    show();
    raise();
    m_group = new QParallelAnimationGroup(this);
    auto* a = new QPropertyAnimation(this, "pos");
    a->setDuration(420);
    a->setStartValue(start);
    a->setEndValue(end);
    a->setEasingCurve(hideAfter ? QEasingCurve::InCubic : QEasingCurve::OutBack);
    auto* b = new QPropertyAnimation(m_opacity, "opacity");
    b->setDuration(320);
    b->setStartValue(o0);
    b->setEndValue(o1);
    m_group->addAnimation(a);
    m_group->addAnimation(b);
    if (hideAfter) connect(m_group, &QParallelAnimationGroup::finished, this, &QWidget::hide);
    m_group->start(QAbstractAnimation::DeleteWhenStopped);
}

// ─────────────────────────────────────────────────────────────── interrupteur
ToggleSwitch::ToggleSwitch(bool checked, QWidget* parent)
    : QAbstractButton(parent), m_pos(checked ? 1.0 : 0.0), m_anim(new QPropertyAnimation(this, "knob", this)) {
    setCheckable(true);
    setChecked(checked);
    setCursor(Qt::PointingHandCursor);
    setFixedSize(50, 28);
    m_anim->setDuration(240);
    m_anim->setEasingCurve(QEasingCurve::OutBack);
    connect(this, &QAbstractButton::toggled, this, [this](bool on) {
        m_anim->stop();
        m_anim->setStartValue(m_pos);
        m_anim->setEndValue(on ? 1.0 : 0.0);
        m_anim->start();
    });
}

void ToggleSwitch::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r(1, 1, width() - 2, height() - 2);
    const qreal t = qBound(0.0, m_pos, 1.0);
    auto mix = [t](const QColor& a, const QColor& b) {
        return QColor(int(a.red() + (b.red() - a.red()) * t), int(a.green() + (b.green() - a.green()) * t),
                      int(a.blue() + (b.blue() - a.blue()) * t), int(a.alpha() + (b.alpha() - a.alpha()) * t));
    };
    const QColor off(255, 255, 255, 30);
    QLinearGradient g(r.topLeft(), r.topRight());
    g.setColorAt(0, mix(off, QColor(Accent::secondary())));
    g.setColorAt(1, mix(off, QColor(Accent::primary())));
    p.setPen(Qt::NoPen);
    p.setBrush(g);
    p.drawRoundedRect(r, r.height() / 2, r.height() / 2);
    const qreal d = r.height() - 6;
    const qreal x = r.left() + 3 + (r.width() - d - 6) * m_pos;
    p.setBrush(QColor(0, 0, 0, 50));
    p.drawEllipse(QRectF(x, r.top() + 4, d, d));
    p.setBrush(Qt::white);
    p.drawEllipse(QRectF(x, r.top() + 3, d, d));
}
