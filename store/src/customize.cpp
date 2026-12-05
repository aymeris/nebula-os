#include "customize.h"

#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QPainter>
#include <QPainterPath>
#include <QSlider>
#include <QVariantAnimation>

#include "data.h"
#include "desktop.h"
#include "fx.h"
#include "mainwindow.h"
#include "theme.h"

static QPixmap loadScaled(const QString& path, int w, int h) {
    static QHash<QString, QPixmap> cache;
    const QString key = QStringLiteral("%1|%2|%3").arg(path).arg(w).arg(h);
    if (cache.contains(key)) return cache.value(key);
    QPixmap pm(path);
    if (!pm.isNull()) {
        pm = pm.scaled(w, h, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        pm = pm.copy((pm.width() - w) / 2, (pm.height() - h) / 2, w, h);
    }
    cache.insert(key, pm);
    return pm;
}

static QList<QPair<QVariant, QString>> choices(const QVector<Choice>& v) {
    QList<QPair<QVariant, QString>> out;
    for (const auto& c : v) out.append({c.value, c.label});
    return out;
}

// ─────────────────────────────────────────────────────────────── bureau miniature
void drawDesktop(QPainter& p, const QRectF& r, const QVariantMap& s, const QPixmap& wallpaper, bool windows) {
    const bool light = s.value("mode").toString() == "light";
    const QColor accent(s.value("accent").toString());
    QPainterPath clip;
    clip.addRoundedRect(r, r.width() * 0.035, r.width() * 0.035);
    p.save();
    p.setClipPath(clip);
    if (!wallpaper.isNull()) {
        p.drawPixmap(r, wallpaper, QRectF(wallpaper.rect()));
    } else {
        QLinearGradient g(r.topLeft(), r.bottomRight());
        g.setColorAt(0, QColor("#1e1b4b"));
        g.setColorAt(1, QColor("#0e7490"));
        p.fillRect(r, g);
    }
    const qreal u = r.width() / 100.0;
    // Liquid Glass : panneaux beaucoup plus transparents, bord lumineux et reflet en haut
    const bool glass = s.value("material").toString() == "liquidglass";
    const QColor panelBg = glass ? (light ? QColor(255, 255, 255, 105) : QColor(28, 28, 36, 120))
                                 : (light ? QColor(255, 255, 255, 215) : QColor(12, 13, 28, 200));
    const QColor border = glass ? QColor(255, 255, 255, light ? 190 : 90)
                                : (light ? QColor(0, 0, 0, 25) : QColor(255, 255, 255, 40));

    auto iconRow = [&](qreal x, qreal y, int n, qreal size, bool vertical) {
        static const char* cols[] = {"#60a5fa", "#f97316", "#22c55e", "#e5e7eb", "#a78bfa", "#f43f5e", "#14b8a6"};
        for (int i = 0; i < n; ++i) {
            const qreal cx = x + (vertical ? 0 : i * size * 1.45), cy = y + (vertical ? i * size * 1.45 : 0);
            if (i == 0) {
                QLinearGradient g(cx, cy, cx + size, cy + size);
                g.setColorAt(0, accent.lighter(130));
                g.setColorAt(1, accent);
                p.setBrush(g);
                p.drawEllipse(QRectF(cx, cy, size, size));
            } else {
                p.setBrush(QColor(cols[i % 7]));
                p.drawRoundedRect(QRectF(cx, cy, size, size), size * 0.28, size * 0.28);
            }
        }
    };
    auto bar = [&](const QRectF& rect, qreal radius) {
        if (glass && radius > 0) radius = qMin(rect.width(), rect.height()) / 2;  // forme de capsule
        p.setPen(QPen(border, glass ? 1.2 : 1));
        p.setBrush(panelBg);
        p.drawRoundedRect(rect, radius, radius);
        if (glass) {  // reflet spéculaire sur la moitié haute
            QLinearGradient hl(rect.topLeft(), QPointF(rect.left(), rect.center().y()));
            hl.setColorAt(0, QColor(255, 255, 255, light ? 150 : 70));
            hl.setColorAt(1, QColor(255, 255, 255, 0));
            p.setPen(Qt::NoPen);
            p.setBrush(hl);
            p.drawRoundedRect(rect.adjusted(1, 1, -1, -rect.height() / 2), radius, radius);
        }
        p.setPen(Qt::NoPen);
    };

    const QString layout = s.value("layout").toString();
    const QString pos = s.value("panel_position").toString();
    const qreal th = qMax(3.2, s.value("panel_size").toInt() / 52.0 * 6.0) * u;
    const qreal gap = s.value("panel_floating").toBool() ? 1.6 * u : 0;
    const bool hidden = s.value("panel_autohide").toBool() || layout == "minimal";
    const qreal topH = 3.4 * u;
    const bool reserveTop = layout == "macos" || layout == "unity" || layout == "gnome" || layout == "island";

    if (windows) {
        const QColor wbg = glass ? (light ? QColor(255, 255, 255, 175) : QColor(30, 30, 40, 185))
                                 : (light ? QColor(250, 250, 253, 238) : QColor(24, 26, 48, 225));
        const QColor tbg = light ? QColor(238, 238, 246, 245) : QColor(16, 17, 34, 240);
        const QColor line = light ? QColor(0, 0, 0, 30) : QColor(255, 255, 255, 30);
        const qreal y0 = r.top() + (reserveTop ? topH : 0);
        struct W { qreal x, y, w, h; bool active; };
        for (const W& win : {W{0.10, 0.14, 0.46, 0.46, false}, W{0.36, 0.26, 0.50, 0.50, true}}) {
            const QRectF wr(r.left() + win.x * r.width(), y0 + win.y * r.height(), win.w * r.width(), win.h * r.height());
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 0, 0, win.active ? 70 : 40));
            const qreal wrad = glass ? 2.6 * u : 1.4 * u;
            p.drawRoundedRect(wr.translated(0, 1.2 * u), wrad, wrad);
            p.setBrush(wbg);
            if (glass) p.setPen(QPen(QColor(255, 255, 255, light ? 200 : 80), 1));
            p.drawRoundedRect(wr, wrad, wrad);
            p.setPen(Qt::NoPen);
            const QRectF tb(wr.left(), wr.top(), wr.width(), 3.6 * u);
            QPainterPath tp;
            tp.addRoundedRect(tb, wrad, wrad);
            p.fillPath(tp, tbg);
            const qreal d = 1.3 * u;
            const bool left = s.value("buttons_left").toBool();
            for (int j = 0; j < 3; ++j) {
                QString col;
                qreal cx;
                if (left) {
                    cx = tb.left() + 1.6 * u + j * 2.1 * u;
                    col = win.active ? QString(QStringList{"#ef4444", "#f59e0b", "#22c55e"}[j])
                                     : QString(light ? "#9ca3af" : "#4b5070");
                } else {
                    cx = tb.right() - 1.6 * u - d - j * 2.1 * u;
                    col = win.active ? (j == 0 ? accent.name() : QString(light ? "#9ca3af" : "#5b6080"))
                                     : QString(light ? "#c4c4cc" : "#3b3f5c");
                }
                p.setBrush(QColor(col));
                p.drawEllipse(QRectF(cx, tb.center().y() - d / 2, d, d));
            }
            p.setBrush(line);
            for (int li = 0; li < 4; ++li)
                p.drawRoundedRect(QRectF(wr.left() + 2.5 * u, tb.bottom() + 2.5 * u + li * 3 * u,
                                         wr.width() * (0.7 - li * 0.12), 1.1 * u), 0.5 * u, 0.5 * u);
            if (win.active) {
                p.setBrush(accent);
                p.drawRoundedRect(QRectF(wr.left() + 2.5 * u, wr.bottom() - 5.5 * u, 11 * u, 3 * u), 1.5 * u, 1.5 * u);
            }
        }
    }

    p.setPen(Qt::NoPen);
    if (hidden) p.setOpacity(0.35);
    auto dock = [&](const QString& position, int n, bool fill) {
        const qreal isz = th * 0.56;
        if (position == "left" || position == "right") {
            const qreal avail = r.height() - 2 * gap - (reserveTop ? topH : 0);
            const qreal length = fill ? avail : n * isz * 1.45 + isz * 0.9;
            const qreal x = position == "left" ? r.left() + gap : r.right() - gap - th;
            const qreal y = r.top() + (reserveTop ? topH : 0) + gap + (fill ? 0 : (avail - length) / 2);
            bar(QRectF(x, y, th, length), gap > 0 ? 1.6 * u : 0);
            iconRow(x + (th - isz) / 2, y + isz * 0.45, n, isz, true);
        } else {
            const qreal length = fill ? r.width() - 2 * gap : n * isz * 1.45 + isz * 0.9;
            const qreal x = fill ? r.left() + gap : r.center().x() - length / 2;
            const qreal y = position == "bottom" ? r.bottom() - gap - th : r.top() + gap + (reserveTop ? topH : 0);
            bar(QRectF(x, y, length, th), gap > 0 ? 1.6 * u : 0);
            iconRow(x + isz * 0.45, y + (th - isz) / 2, n, isz, false);
            if (fill) {
                p.setBrush(light ? QColor(0, 0, 0, 60) : QColor(255, 255, 255, 90));
                p.drawRoundedRect(QRectF(x + length - 9 * u, y + th / 2 - 0.6 * u, 7 * u, 1.2 * u), 0.6 * u, 0.6 * u);
            }
        }
    };
    auto topbar = [&](bool centeredClock) {
        p.setOpacity(1.0);
        bar(QRectF(r.left(), r.top(), r.width(), topH), 0);
        p.setBrush(accent);
        p.drawEllipse(QRectF(r.left() + 1.2 * u, r.top() + 0.8 * u, 1.8 * u, 1.8 * u));
        p.setBrush(light ? QColor(0, 0, 0, 110) : QColor(255, 255, 255, 140));
        const qreal cx = centeredClock ? r.center().x() - 3 * u : r.right() - 8 * u;
        p.drawRoundedRect(QRectF(cx, r.top() + 1.2 * u, 6 * u, 1.0 * u), 0.5 * u, 0.5 * u);
        if (hidden) p.setOpacity(0.35);
    };
    if (layout == "island") {
        // barre d'état transparente : heure à gauche, indicateurs à droite
        p.setOpacity(1.0);
        p.setBrush(light ? QColor(0, 0, 0, 150) : QColor(255, 255, 255, 190));
        p.drawRoundedRect(QRectF(r.left() + 2.4 * u, r.top() + 1.2 * u, 5 * u, 1.1 * u), 0.55 * u, 0.55 * u);
        for (int i = 0; i < 3; ++i)
            p.drawEllipse(QRectF(r.right() - 3.6 * u - i * 2 * u, r.top() + 1.15 * u, 1.2 * u, 1.2 * u));
        if (hidden) p.setOpacity(0.35);
        dock("bottom", 6, false);
    } else if (layout == "macos") {
        topbar(false);
        dock(pos == "top" ? "bottom" : pos, 6, false);
    } else if (layout == "windows") {
        dock(pos, 7, true);
    } else if (layout == "unity") {
        topbar(false);
        dock(pos == "right" ? "right" : "left", 6, true);
    } else if (layout == "gnome") {
        topbar(true);
        p.setOpacity(0.35);
        dock("bottom", 5, false);
    } else {
        dock(pos, 6, s.value("panel_fill").toBool());
    }
    p.setOpacity(1.0);
    p.restore();
}

DesktopPreview::DesktopPreview(Desktop* desktop) : m_desktop(desktop), m_anim(new QVariantAnimation(this)) {
    setMinimumSize(560, 315);
    setMaximumSize(760, 428);
    m_anim->setDuration(360);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_t = v.toReal();
        update();
    });
    connect(desktop, &Desktop::changed, this, [this] { refresh(); });
}

QPixmap DesktopPreview::render() const {
    QPixmap pm(size() * 2);
    pm.setDevicePixelRatio(2);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QPixmap wp = loadScaled(wallpaperPath(m_desktop->str("wallpaper")), width() * 2, height() * 2);
    drawDesktop(p, QRectF(0, 0, width(), height()), m_desktop->settings(), wp);
    return pm;
}

void DesktopPreview::refresh() {
    if (isVisible()) {
        if (m_t >= 1) m_old = render();
        m_t = 0;
        m_anim->stop();
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        m_anim->start();
    }
    update();
}

void DesktopPreview::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPixmap current = render();
    if (!m_old.isNull() && m_t < 1) {
        p.setOpacity(1 - m_t);
        p.drawPixmap(0, 0, m_old);
    }
    p.setOpacity(m_old.isNull() ? 1.0 : m_t);
    p.drawPixmap(0, 0, current);
    p.setOpacity(1);
    p.setPen(QPen(QColor(255, 255, 255, 40), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(0.5, 0.5, width() - 1, height() - 1), width() * 0.035, width() * 0.035);
}

// ─────────────────────────────────────────────────────────────── commandes
Segmented::Segmented(const QList<QPair<QVariant, QString>>& options, const QVariant& current) {
    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);
    auto* group = new QButtonGroup(this);
    for (const auto& [value, text] : options) {
        auto* b = new QPushButton(text);
        b->setObjectName("segment");
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setChecked(value == current);
        group->addButton(b);
        m_buttons.append({value, b});
        connect(b, &QPushButton::clicked, this, [this, value = value] { emit changed(value); });
        lay->addWidget(b);
    }
}

void Segmented::setValue(const QVariant& v) {
    for (const auto& [value, b] : m_buttons)
        if (value == v) b->setChecked(true);
}

Swatch::Swatch(const QString& color, bool selected) : m_color(color), m_anim(new QVariantAnimation(this)) {
    setCheckable(true);
    setChecked(selected);
    setFixedSize(36, 36);
    setCursor(Qt::PointingHandCursor);
    setToolTip(color);
    m_anim->setDuration(180);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_hover = v.toReal();
        update();
    });
}

void Swatch::enterEvent(QEnterEvent*) {
    m_anim->stop();
    m_anim->setStartValue(m_hover);
    m_anim->setEndValue(1.0);
    m_anim->start();
}

void Swatch::leaveEvent(QEvent*) {
    m_anim->stop();
    m_anim->setStartValue(m_hover);
    m_anim->setEndValue(0.0);
    m_anim->start();
}

void Swatch::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QPointF c(18, 18);
    const qreal rad = 11 + 2.5 * m_hover;
    if (isChecked()) {
        p.setPen(QPen(Qt::white, 2.5));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(c, 16, 16);
    }
    p.setPen(Qt::NoPen);
    QLinearGradient g(c.x() - rad, c.y() - rad, c.x() + rad, c.y() + rad);
    g.setColorAt(0, m_color.lighter(125));
    g.setColorAt(1, m_color);
    p.setBrush(g);
    p.drawEllipse(c, rad, rad);
}

ImageTile::ImageTile(const QString& title, PaintFn fn, int w, int h, bool selected)
    : m_title(title), m_fn(std::move(fn)), m_selected(selected), m_anim(new QVariantAnimation(this)) {
    setFixedSize(w, h);
    m_anim->setDuration(220);
    m_anim->setEasingCurve(QEasingCurve::OutCubic);
    connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
        m_hover = v.toReal();
        update();
    });
    new HoverGlow(this);
}

void ImageTile::enterEvent(QEnterEvent* e) {
    m_anim->stop();
    m_anim->setStartValue(m_hover);
    m_anim->setEndValue(1.0);
    m_anim->start();
    ClickableFrame::enterEvent(e);
}

void ImageTile::leaveEvent(QEvent* e) {
    m_anim->stop();
    m_anim->setStartValue(m_hover);
    m_anim->setEndValue(0.0);
    m_anim->start();
    ClickableFrame::leaveEvent(e);
}

void ImageTile::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF img(4, 4 - 3 * m_hover, width() - 8, height() - 30);
    m_fn(p, img);
    if (m_selected) {
        p.setPen(QPen(QColor(Accent::primary()), 3));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(img.adjusted(-1.5, -1.5, 1.5, 1.5), 11, 11);
    }
    QFont f = font();
    f.setPixelSize(13);
    f.setBold(m_selected);
    p.setFont(f);
    p.setPen((m_selected || m_hover > 0.5) ? QColor(Qt::white) : QColor("#c3c6e2"));
    p.drawText(QRectF(0, height() - 24, width(), 22), Qt::AlignCenter, m_title);
}

// ─────────────────────────────────────────────────────────────── carte de pack
PackCard::PackCard(const ThemePack& pack, Desktop* desktop) : m_pack(pack) {
    setObjectName("card");
    setFixedWidth(312);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(14, 14, 14, 16);
    v->setSpacing(10);
    const ThemePack pk = pack;
    auto paint = [pk](QPainter& p, const QRectF& r) {
        const QPixmap wp = loadScaled(wallpaperPath(pk.settings.value("wallpaper").toString()), int(r.width() * 2),
                                      int(r.height() * 2));
        drawDesktop(p, r, pk.settings, wp);
    };
    m_preview = new ImageTile(QString(), paint, 284, 184, desktop->str("pack") == pack.id);
    connect(m_preview, &ClickableFrame::clicked, this, &PackCard::apply);
    v->addWidget(m_preview);

    auto* titleRow = new QHBoxLayout;
    titleRow->setSpacing(8);
    auto* tile = new QLabel;
    tile->setPixmap(gradientTile(30, pack.color1, pack.color2, "sparkles"));
    titleRow->addWidget(tile);
    titleRow->addWidget(makeLabel(pack.name, "h3"));
    if (!pack.badge.isEmpty()) {
        QLabel* badge = makeLabel(pack.badge, "small");
        badge->setStyleSheet(QStringLiteral("color: white; font-weight: 600; padding: 2px 9px; border-radius: 9px;"
                                            "background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 %1, stop:1 %2);")
                                 .arg(pack.color1, pack.color2));
        titleRow->addWidget(badge);
    }
    titleRow->addStretch(1);
    v->addLayout(titleRow);
    v->addWidget(makeLabel(pack.tagline, "small", true));

    auto* chips = new FlowWidget(6);
    for (const QString& f : pack.features) {
        QLabel* chip = makeLabel(f, "small");
        chip->setStyleSheet(QStringLiteral("padding: 3px 9px; border-radius: 10px; color: #dfe2f5;"
                                           "background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.10);"));
        chips->add(chip);
    }
    v->addWidget(chips);

    m_button = makeButton("Appliquer ce pack", "primary", "sparkles");
    connect(m_button, &QPushButton::clicked, this, &PackCard::apply);
    v->addWidget(m_button, 0, Qt::AlignLeft);
    setSelected(desktop->str("pack") == pack.id);
}

void PackCard::setSelected(bool on) {
    m_preview->setSelected(on);
    m_button->setText(on ? QStringLiteral("Pack actif — réappliquer") : QStringLiteral("Appliquer ce pack"));
}

SettingsCard::SettingsCard(const QString& title, const QString& subtitle, const QString& icon, const QString& c1,
                           const QString& c2) {
    setObjectName("panel");
    m_v = new QVBoxLayout(this);
    m_v->setContentsMargins(24, 20, 24, 20);
    m_v->setSpacing(14);
    auto* head = new QHBoxLayout;
    head->setSpacing(14);
    auto* tile = new QLabel;
    tile->setPixmap(gradientTile(40, c1, c2, icon));
    head->addWidget(tile);
    auto* col = new QVBoxLayout;
    col->setSpacing(0);
    col->addWidget(makeLabel(title, "h2"));
    if (!subtitle.isEmpty()) col->addWidget(makeLabel(subtitle, "small"));
    head->addLayout(col, 1);
    m_v->addLayout(head);
}

void SettingsCard::row(const QString& title, const QString& desc, QWidget* control) {
    auto* line = new QFrame;
    line->setFixedHeight(1);
    line->setStyleSheet("background: rgba(255,255,255,0.06);");
    m_v->addWidget(line);
    auto* h = new QHBoxLayout;
    h->setSpacing(16);
    auto* col = new QVBoxLayout;
    col->setSpacing(1);
    col->addWidget(makeLabel(title, "h3"));
    if (!desc.isEmpty()) col->addWidget(makeLabel(desc, "small", true));
    h->addLayout(col, 1);
    h->addWidget(control, 0, Qt::AlignVCenter);
    m_v->addLayout(h);
}

// ─────────────────────────────────────────────────────────────── la page
QWidget* CustomizePage::toggle(const QString& key) {
    auto* t = new ToggleSwitch(m_d->get(key).toBool());
    connect(t, &ToggleSwitch::toggled, this, [this, key](bool on) { m_d->set(key, on); });
    return t;
}

QWidget* CustomizePage::seg(const QString& key, const QList<QPair<QVariant, QString>>& options) {
    QVariant current = m_d->get(key);
    if (!options.isEmpty() && options.first().first.typeId() == QMetaType::Int) current = current.toInt();
    auto* s = new Segmented(options, current);
    connect(s, &Segmented::changed, this, [this, key](const QVariant& v) { m_d->set(key, v); });
    return s;
}

QWidget* CustomizePage::slider(const QString& key, int lo, int hi, std::function<QString(int)> fmt, bool live) {
    auto* box = new QWidget;
    auto* h = new QHBoxLayout(box);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(12);
    auto* s = new QSlider(Qt::Horizontal);
    s->setRange(lo, hi);
    s->setValue(m_d->get(key).toInt());
    s->setFixedWidth(260);
    s->setCursor(Qt::PointingHandCursor);
    QLabel* val = makeLabel(fmt(s->value()), "small");
    val->setMinimumWidth(92);
    connect(s, &QSlider::valueChanged, val, [val, fmt](int v) { val->setText(fmt(v)); });
    if (live) connect(s, &QSlider::valueChanged, this, [this, key](int v) { m_d->set(key, v, false); });
    connect(s, &QSlider::sliderReleased, this, [this, key, s] { m_d->set(key, s->value()); });
    connect(s, &QSlider::valueChanged, this, [this, key, s](int v) {
        if (!s->isSliderDown()) m_d->set(key, v);
    });
    h->addWidget(s);
    h->addWidget(val);
    return box;
}

CustomizePage::CustomizePage(MainWindow* win) : m_win(win), m_d(win->desktop()) {
    Desktop* d = m_d;
    header("Personnaliser", "Couleurs, fond d'écran, barre des tâches, fenêtres, animations, flou… "
                            "Chaque réglage s'applique immédiatement à tout le système.");

    // ── Packs de personnalisation ──────────────────────────────────
    section("Packs de personnalisation");
    lay->addWidget(makeLabel("Une direction artistique complète en un clic : matière, couleurs, fond d'écran, "
                             "disposition, animations, flou et police. Vous pouvez tout retoucher ensuite.",
                             "muted", true));
    auto* packFlow = new FlowWidget(16);
    for (const ThemePack& pk : themePacks()) {
        auto* card = new PackCard(pk, d);
        connect(card, &PackCard::apply, this, [this, d, pk] {
            d->applyPack(pk);
            m_win->toast()->showMessage(QStringLiteral("Pack « %1 » appliqué — rouvrez vos applications pour "
                                                       "voir la nouvelle matière").arg(pk.name));
        });
        m_packCards.insert(pk.id, card);
        packFlow->add(card);
    }
    lay->addWidget(packFlow);

    // ── Aperçu + thèmes complets ───────────────────────────────────
    auto* top = new QHBoxLayout;
    top->setSpacing(22);
    auto* pv = new QFrame;
    pv->setObjectName("panel");
    auto* pvl = new QVBoxLayout(pv);
    pvl->setContentsMargins(18, 16, 18, 18);
    pvl->setSpacing(10);
    pvl->addWidget(makeLabel("Aperçu en direct", "h3"));
    pvl->addWidget(makeLabel("Chaque réglage ci-dessous se reflète ici instantanément", "small"));
    pvl->addStretch(1);
    pvl->addWidget(new DesktopPreview(d));
    pvl->addStretch(1);
    top->addWidget(pv, 3);

    auto* themes = new QFrame;
    themes->setObjectName("panel");
    auto* tl = new QVBoxLayout(themes);
    tl->setContentsMargins(18, 16, 18, 18);
    tl->addWidget(makeLabel("Thèmes complets", "h3"));
    tl->addWidget(makeLabel("Couleur, fond d'écran et icônes en un clic", "small"));
    auto* grid = new FlowWidget(10);
    for (const Preset& pr : presets()) {
        auto paint = [d, pr](QPainter& p, const QRectF& r) {
            const QPixmap wp = loadScaled(wallpaperPath(pr.wallpaper), int(r.width() * 2), int(r.height() * 2));
            QVariantMap s = d->settings();
            s.insert("accent", pr.accent);
            s.insert("mode", pr.mode);
            drawDesktop(p, r, s, wp);
        };
        auto* tile = grid->add(new ImageTile(pr.name, paint, 150, 106, d->str("preset") == pr.id));
        connect(tile, &ClickableFrame::clicked, this, [d, pr] { d->applyPreset(pr); });
        m_presetTiles.insert(pr.id, tile);
    }
    tl->addWidget(grid);
    tl->addStretch(1);
    top->addWidget(themes, 2);
    lay->addLayout(top);

    // ── Couleurs ───────────────────────────────────────────────────
    auto* c = new SettingsCard("Couleurs", "La couleur d'accent colore boutons, sélections, barre et ce store",
                               "palette", Accent::primary(), "#ec4899");
    auto* sw = new QWidget;
    auto* swl = new QHBoxLayout(sw);
    swl->setContentsMargins(0, 0, 0, 0);
    swl->setSpacing(4);
    auto* swGroup = new QButtonGroup(this);
    for (const QString& col : accents()) {
        auto* s = new Swatch(col, col.compare(d->str("accent"), Qt::CaseInsensitive) == 0);
        swGroup->addButton(s);
        m_swatches << s;
        connect(s, &Swatch::clicked, this, [d, col] { d->set("accent", col); });
        swl->addWidget(s);
    }
    QPushButton* custom = makeButton("Autre…", "ghost", "palette", "#e6e8f5");
    connect(custom, &QPushButton::clicked, this, [this, d] {
        const QColor col = QColorDialog::getColor(QColor(d->str("accent")), this, "Couleur d'accent");
        if (col.isValid()) d->set("accent", col.name());
    });
    swl->addSpacing(8);
    swl->addWidget(custom);
    swl->addStretch(1);
    c->add(sw);
    c->row("Mode", "Sombre pour le soir, clair pour la journée", seg("mode", {{"dark", "Sombre"}, {"light", "Clair"}}));
    c->row("Matière", "Liquid Glass rend fenêtres, menus et boutons translucides", seg("material", choices(materials())));
    lay->addWidget(c);

    // ── Fond d'écran ───────────────────────────────────────────────
    c = new SettingsCard("Fond d'écran", "Aussi utilisé pour l'écran de verrouillage", "monitor", "#0ea5e9", "#8b5cf6");
    auto* flow = new FlowWidget(12);
    for (const Wallpaper& w : listWallpapers()) {
        auto paint = [thumb = w.thumb](QPainter& p, const QRectF& r) {
            const QPixmap pm = loadScaled(thumb, int(r.width() * 2), int(r.height() * 2));
            QPainterPath clip;
            clip.addRoundedRect(r, 10, 10);
            p.save();
            p.setClipPath(clip);
            p.drawPixmap(r, pm, QRectF(pm.rect()));
            p.restore();
        };
        auto* tile = flow->add(new ImageTile(w.name, paint, 176, 122, d->str("wallpaper") == w.id));
        connect(tile, &ClickableFrame::clicked, this, [d, id = w.id] { d->set("wallpaper", id); });
        m_wallTiles.insert(w.id, tile);
    }
    auto paintAdd = [](QPainter& p, const QRectF& r) {
        p.setPen(QPen(QColor(255, 255, 255, 70), 1.5, Qt::DashLine));
        p.setBrush(QColor(255, 255, 255, 12));
        p.drawRoundedRect(r, 10, 10);
        p.setPen(QPen(QColor(Accent::light()), 2.5));
        const QPointF ctr = r.center();
        p.drawLine(QPointF(ctr.x() - 10, ctr.y()), QPointF(ctr.x() + 10, ctr.y()));
        p.drawLine(QPointF(ctr.x(), ctr.y() - 10), QPointF(ctr.x(), ctr.y() + 10));
    };
    auto* add = flow->add(new ImageTile("Votre image…", paintAdd, 176, 122));
    connect(add, &ClickableFrame::clicked, this, [this, d] {
        const QString path = QFileDialog::getOpenFileName(this, "Choisir un fond d'écran", QDir::homePath(),
                                                          "Images (*.png *.jpg *.jpeg *.webp *.bmp)");
        if (!path.isEmpty()) d->set("wallpaper", path);
    });
    c->add(flow);
    lay->addWidget(c);

    // ── Barre des tâches / disposition ─────────────────────────────
    c = new SettingsCard("Barre des tâches et disposition", "Choisissez votre HUD, puis affinez-le", "grid", "#6366f1",
                         "#22d3ee");
    flow = new FlowWidget(12);
    for (const LayoutInfo& li : layouts()) {
        auto paint = [d, id = li.id](QPainter& p, const QRectF& r) {
            QVariantMap s = d->settings();
            s.insert("layout", id);
            s.insert("panel_position", id == "unity" ? "left" : "bottom");
            s.insert("panel_fill", id == "windows");
            const QPixmap wp = loadScaled(wallpaperPath(d->str("wallpaper")), int(r.width() * 2), int(r.height() * 2));
            drawDesktop(p, r, s, wp, false);
        };
        auto* tile = flow->add(new ImageTile(li.name, paint, 176, 122, d->str("layout") == li.id));
        tile->setToolTip(li.description);
        connect(tile, &ClickableFrame::clicked, this, [d, id = li.id] { d->set("layout", id); });
        m_layoutTiles.insert(li.id, tile);
    }
    c->add(flow);
    c->row("Position", "Où placer la barre principale",
           seg("panel_position", {{"bottom", "Bas"}, {"top", "Haut"}, {"left", "Gauche"}, {"right", "Droite"}}));
    c->row("Taille", "Hauteur de la barre (ou largeur si elle est sur le côté)",
           slider("panel_size", 32, 80, [](int v) { return QStringLiteral("%1 px").arg(v); }, true));
    c->row("Barre flottante", "Détachée des bords, avec coins arrondis", toggle("panel_floating"));
    c->row("Pleine largeur", "Occupe tout le bord de l'écran", toggle("panel_fill"));
    c->row("Masquage automatique", "La barre apparaît quand la souris touche le bord", toggle("panel_autohide"));
    lay->addWidget(c);

    // ── Fenêtres ───────────────────────────────────────────────────
    c = new SettingsCard("Fenêtres", "Barre de titre, bordures et menus", "layers", "#a855f7", "#6366f1");
    c->row("Boutons à gauche", "Fermer · Réduire · Agrandir à gauche, façon macOS", toggle("buttons_left"));
    c->row("Bordures", "Épaisseur du cadre autour des fenêtres",
           seg("borders", {{"None", "Aucune"}, {"Tiny", "Fines"}, {"Normal", "Normales"}}));
    c->row("Transparence des menus", "Les menus deviennent translucides et floutés",
           slider("menu_opacity", 50, 100, [](int v) { return QStringLiteral("%1 % opaque").arg(v); }));
    lay->addWidget(c);

    // ── Animations ─────────────────────────────────────────────────
    c = new SettingsCard("Animations", "Vitesse et style des mouvements du bureau", "zap", "#f43f5e", "#f97316");
    c->row("Vitesse", "De l'instantané au cinématique",
           slider("anim_speed", 0, speeds().size() - 1, [](int v) { return speeds().value(v).name; }));
    c->row("Ouverture des fenêtres", {}, seg("open_effect", choices(openEffects())));
    c->row("Réduction des fenêtres", {}, seg("minimize_effect", choices(minimizeEffects())));
    c->row("Changement de bureau virtuel", {}, seg("desktop_effect", choices(desktopEffects())));
    c->row("Fenêtres gélatineuses", "Les fenêtres ondulent quand on les déplace", toggle("wobbly"));
    c->row("Transparentes en mouvement", "Une fenêtre déplacée devient translucide", toggle("translucent_move"));
    c->row("Assombrir les fenêtres inactives", {}, toggle("dim_inactive"));
    c->row("Secouer pour trouver le curseur", "Le curseur grossit quand vous secouez la souris", toggle("shake_cursor"));
    c->row("Explosion à la fermeture", "Les fenêtres se brisent en morceaux en se fermant", toggle("fall_apart"));
    lay->addWidget(c);

    // ── Flou & transparence ────────────────────────────────────────
    c = new SettingsCard("Flou et transparence", "Le verre dépoli de la barre, des menus et des fenêtres", "sparkles",
                         "#22d3ee", "#8b5cf6");
    auto level = [](int v) { return QStringLiteral("Niveau %1").arg(v); };
    c->row("Intensité du flou", {}, slider("blur", 1, 15, level));
    c->row("Grain", "Un léger bruit rend le verre plus réaliste", slider("noise", 0, 14, level));
    c->row("Opacité du terminal", {}, slider("terminal_opacity", 40, 100, [](int v) { return QStringLiteral("%1 %").arg(v); }));
    lay->addWidget(c);

    // ── Icônes, polices, curseur ───────────────────────────────────
    c = new SettingsCard("Icônes, texte et curseur", {}, "type", "#10b981", "#0ea5e9");
    c->row("Icônes", {}, seg("icons", choices(iconThemes())));
    auto* combo = new QComboBox;
    combo->addItems(fonts());
    combo->setCurrentText(d->str("font"));
    connect(combo, &QComboBox::currentTextChanged, this, [d](const QString& f) { d->set("font", f); });
    c->row("Police", "Utilisée par toutes les applications", combo);
    c->row("Taille du texte", {}, slider("font_size", 8, 14, [](int v) { return QStringLiteral("%1 pt").arg(v); }));
    c->row("Curseur", {}, seg("cursor", choices(cursors())));
    c->row("Taille du curseur", {}, seg("cursor_size", {{24, "Normal"}, {32, "Grand"}, {48, "Très grand"}}));
    lay->addWidget(c);

    // ── Confort ────────────────────────────────────────────────────
    c = new SettingsCard("Confort", "Pour les yeux et pour aller plus vite", "moon", "#f59e0b", "#a855f7");
    c->row("Lumière nocturne", "Écran plus chaud, moins de lumière bleue le soir", toggle("night_light"));
    c->row("Température", "Plus la valeur est basse, plus l'écran est orangé",
           slider("night_temp", 2500, 6500, [](int v) { return QStringLiteral("%1 K").arg(v); }));
    c->row("Ouvrir d'un simple clic", "Fichiers et dossiers s'ouvrent en un clic au lieu de deux", toggle("single_click"));
    c->row("Coin actif", "Pointez le coin haut-gauche pour voir toutes vos fenêtres", toggle("hot_corner"));
    c->row("Fenêtres agrandies sans bordure", "Plus de place pour le contenu", toggle("borderless_max"));
    lay->addWidget(c);

    // ── Avancé ─────────────────────────────────────────────────────
    c = new SettingsCard("Encore plus loin", "Les réglages complets de KDE Plasma et vos profils", "wrench", "#64748b",
                         "#8b5cf6");
    flow = new FlowWidget(8);
    for (const auto& [title, kcm] : kcms()) {
        QPushButton* b = makeButton(title, "ghost");
        connect(b, &QPushButton::clicked, this, [d, kcm = kcm] { d->openKcm(kcm); });
        flow->add(b);
    }
    c->add(flow);
    auto* row = new QHBoxLayout;
    row->setSpacing(8);
    QPushButton* all = makeButton("Tout réappliquer", "primary", "refresh");
    connect(all, &QPushButton::clicked, this, [d] { d->applyAll(); });
    QPushButton* exp = makeButton("Exporter mon thème", "ghost", "download", "#e6e8f5");
    connect(exp, &QPushButton::clicked, this, [this, d] {
        const QString path = QFileDialog::getSaveFileName(this, "Exporter mon thème",
                                                          QDir::homePath() + "/mon-theme-nebula.json", "Thème Nébula (*.json)");
        if (!path.isEmpty() && d->exportTo(path)) m_win->toast()->showMessage("Thème exporté");
    });
    QPushButton* imp = makeButton("Importer", "ghost", "package", "#e6e8f5");
    connect(imp, &QPushButton::clicked, this, [this, d] {
        const QString path = QFileDialog::getOpenFileName(this, "Importer un thème", QDir::homePath(), "Thème Nébula (*.json)");
        if (!path.isEmpty() && !d->importFrom(path)) m_win->toast()->showMessage("Fichier de thème invalide", false);
    });
    QPushButton* rst = makeButton("Réinitialiser", "danger", "history", "#e6e8f5");
    connect(rst, &QPushButton::clicked, this, [d] { d->reset(); });
    for (QPushButton* b : {all, exp, imp, rst}) row->addWidget(b);
    row->addStretch(1);
    c->vbox()->addLayout(row);
    lay->addWidget(c);
    lay->addStretch(1);

    connect(d, &Desktop::changed, this, &CustomizePage::sync);
}

void CustomizePage::sync(const QString& key, const QVariant& value) {
    if (key == "wallpaper")
        for (auto it = m_wallTiles.begin(); it != m_wallTiles.end(); ++it) it.value()->setSelected(it.key() == value.toString());
    else if (key == "layout")
        for (auto it = m_layoutTiles.begin(); it != m_layoutTiles.end(); ++it) it.value()->setSelected(it.key() == value.toString());
    else if (key == "accent")
        for (Swatch* s : m_swatches) s->setChecked(s->color().compare(value.toString(), Qt::CaseInsensitive) == 0);
    for (auto it = m_presetTiles.begin(); it != m_presetTiles.end(); ++it) it.value()->setSelected(it.key() == m_d->str("preset"));
    for (auto it = m_packCards.begin(); it != m_packCards.end(); ++it) it.value()->setSelected(it.key() == m_d->str("pack"));
    if (key == "accent" || key == "mode" || key == "wallpaper") {
        for (ImageTile* t : m_presetTiles) t->update();
        for (ImageTile* t : m_layoutTiles) t->update();
    }
}
