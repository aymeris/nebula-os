#include "customize.h"
#include "i18n.h"

#include <QPointer>
#include <QSignalBlocker>
#include <QButtonGroup>
#include <QColorDialog>
#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTimeZone>
#include <QDialog>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QProcess>
#include <QStandardPaths>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <QSlider>
#include <QVariantAnimation>

#include "data.h"
#include "desktop.h"
#include "daylight.h"
#include "fx.h"
#include "mainwindow.h"
#include "screencolors.h"
#include "session.h"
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

// Thèmes de curseurs vraiment installés (Bibata ou DMZ peuvent manquer) ; tous en mode démo
static QList<QPair<QVariant, QString>> installedCursors(bool demo) {
    QList<QPair<QVariant, QString>> out;
    QStringList roots = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "icons", QStandardPaths::LocateDirectory);
    roots << QDir::homePath() + "/.icons";
    for (const auto& c : cursors()) {
        bool found = demo;
        for (const QString& r : roots) found = found || QFileInfo::exists(r + "/" + c.value.toString() + "/cursors");
        if (found) out.append({c.value, c.label});
    }
    return out;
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

    m_button = makeButton(L("Appliquer ce pack"), "primary", "sparkles");
    connect(m_button, &QPushButton::clicked, this, &PackCard::apply);
    v->addWidget(m_button, 0, Qt::AlignLeft);
    setSelected(desktop->str("pack") == pack.id);
}

void PackCard::setSelected(bool on) {
    m_preview->setSelected(on);
    m_button->setText(on ? L("Pack actif — réappliquer") : L("Appliquer ce pack"));
}

SettingsCard::SettingsCard(const QString& title, const QString& subtitle, const QString& icon, const QString& c1,
                           const QString& c2) {
    setObjectName("panel");
    setProperty("anchor", title);  // cible de la recherche des réglages
    m_v = new QVBoxLayout(this);
    m_v->setContentsMargins(24, 20, 24, 20);
    m_v->setSpacing(14);
    auto* head = m_head = new QHBoxLayout;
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

void SettingsCard::addHeaderWidget(QWidget* w) { m_head->addWidget(w, 0, Qt::AlignVCenter); }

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
    t->setProperty("settingKey", key);
    connect(t, &ToggleSwitch::toggled, this, [this, key](bool on) {
        if (m_d->get(key).toBool() != on) m_d->set(key, on);
    });
    QPointer<ToggleSwitch> guard(t);
    m_syncers.insert(key, [guard](const QVariant& v) {
        if (guard && guard->isChecked() != v.toBool()) guard->setChecked(v.toBool());
    });
    return t;
}

QWidget* CustomizePage::seg(const QString& key, const QList<QPair<QVariant, QString>>& options) {
    QVariant current = m_d->get(key);
    if (!options.isEmpty() && options.first().first.typeId() == QMetaType::Int) current = current.toInt();
    auto* s = new Segmented(options, current);
    s->setProperty("settingKey", key);
    const bool asInt = !options.isEmpty() && options.first().first.typeId() == QMetaType::Int;
    connect(s, &Segmented::changed, this, [this, key](const QVariant& v) {
        if (m_d->get(key).toString() != v.toString()) m_d->set(key, v);
    });
    QPointer<Segmented> guard(s);
    m_syncers.insert(key, [guard, asInt](const QVariant& v) {
        if (guard) guard->setValue(asInt ? QVariant(v.toInt()) : v);
    });
    return s;
}

QWidget* CustomizePage::slider(const QString& key, int lo, int hi, std::function<QString(int)> fmt, bool live) {
    auto* box = new QWidget;
    box->setProperty("settingKey", key);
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
    QPointer<QSlider> guard(s);
    m_syncers.insert(key, [guard, val, fmt](const QVariant& v) {
        if (!guard || guard->isSliderDown() || guard->value() == v.toInt()) return;
        const QSignalBlocker block(guard);  // pas de nouvel enregistrement du réglage
        guard->setValue(v.toInt());
        val->setText(fmt(guard->value()));
    });
    return box;
}

// ── Schémas des styles Alt+Tab ─────────────────────────────────────
static void drawSwitcher(QPainter& p, const QRectF& r, const QString& id, const QColor& accent, const QPixmap& wall) {
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath clip;
    clip.addRoundedRect(r, 10, 10);
    p.setClipPath(clip);
    if (!wall.isNull()) p.drawPixmap(r.toRect(), wall);
    p.fillRect(r, QColor(6, 8, 20, 150));
    const qreal w = r.width(), h = r.height();
    auto win = [&](const QRectF& q, bool sel, qreal op = 1.0) {
        p.setOpacity(op);
        p.setPen(sel ? QPen(accent, 2) : QPen(QColor(255, 255, 255, 60), 1));
        QLinearGradient g(q.topLeft(), q.bottomLeft());
        g.setColorAt(0, QColor(236, 238, 250));
        g.setColorAt(1, QColor(190, 196, 225));
        p.setBrush(g);
        p.drawRoundedRect(q, 3, 3);
        p.setPen(Qt::NoPen);
        p.setBrush(sel ? accent : QColor(120, 126, 160));
        p.drawRoundedRect(QRectF(q.left(), q.top(), q.width(), qMin(6.0, q.height() * 0.18)), 2, 2);
        p.setOpacity(1.0);
    };
    auto panel = [&](const QRectF& q) {
        p.setPen(QPen(QColor(255, 255, 255, 40), 1));
        p.setBrush(QColor(20, 22, 44, 215));
        p.drawRoundedRect(q, 8, 8);
    };
    if (id == "thumbnail_grid") {
        panel(QRectF(r.left() + w * 0.12, r.top() + h * 0.16, w * 0.76, h * 0.68));
        for (int i = 0; i < 6; ++i) {
            const qreal cw = w * 0.2, ch = h * 0.22;
            win(QRectF(r.left() + w * 0.17 + (i % 3) * (cw + w * 0.04), r.top() + h * 0.24 + (i / 3) * (ch + h * 0.08), cw, ch),
                i == 1);
        }
    } else if (id == "coverswitch") {
        for (int i = -3; i <= 3; ++i) {
            if (i == 0) continue;
            const qreal cx = r.center().x() + i * w * 0.11 + (i > 0 ? w * 0.1 : -w * 0.1);
            const qreal ww = w * 0.12, hh = h * 0.42;
            QPolygonF poly;
            const qreal k = i < 0 ? 1 : -1;
            poly << QPointF(cx - ww / 2, r.center().y() - hh / 2 + k * -6) << QPointF(cx + ww / 2, r.center().y() - hh / 2 + k * 6)
                 << QPointF(cx + ww / 2, r.center().y() + hh / 2 - k * 6) << QPointF(cx - ww / 2, r.center().y() + hh / 2 + k * 6);
            p.setOpacity(1.0 - qAbs(i) * 0.18);
            p.setPen(QPen(QColor(255, 255, 255, 70), 1));
            p.setBrush(QColor(200, 205, 232));
            p.drawPolygon(poly);
        }
        p.setOpacity(1.0);
        win(QRectF(r.center().x() - w * 0.17, r.center().y() - h * 0.27, w * 0.34, h * 0.5), true);
        p.setOpacity(0.25);
        win(QRectF(r.center().x() - w * 0.17, r.center().y() + h * 0.25, w * 0.34, h * 0.12), false);
        p.setOpacity(1.0);
    } else if (id == "flipswitch") {
        for (int i = 4; i >= 0; --i)
            win(QRectF(r.left() + w * 0.22 + i * w * 0.07, r.top() + h * 0.18 + i * h * 0.07, w * 0.42, h * 0.42), i == 0,
                1.0 - i * 0.14);
    } else if (id == "big_icons") {
        panel(QRectF(r.left() + w * 0.1, r.center().y() - h * 0.18, w * 0.8, h * 0.36));
        const QColor cols[] = {QColor("#ef4444"), QColor("#22c55e"), QColor("#3b82f6"), QColor("#f59e0b")};
        for (int i = 0; i < 4; ++i) {
            const QRectF ic(r.left() + w * 0.16 + i * w * 0.18, r.center().y() - h * 0.11, w * 0.13, w * 0.13);
            if (i == 1) {
                p.setPen(Qt::NoPen);
                p.setBrush(QColor(accent.red(), accent.green(), accent.blue(), 110));
                p.drawRoundedRect(ic.adjusted(-5, -5, 5, 5), 8, 8);
            }
            p.setPen(Qt::NoPen);
            p.setBrush(cols[i]);
            p.drawRoundedRect(ic, 7, 7);
        }
    } else if (id == "sidebar") {
        panel(QRectF(r.left() + 6, r.top() + 6, w * 0.34, h - 12));
        for (int i = 0; i < 4; ++i)
            win(QRectF(r.left() + 14, r.top() + 14 + i * (h - 28) / 4, w * 0.34 - 16, (h - 28) / 4 - 7), i == 1);
    } else if (id == "compact") {
        panel(QRectF(r.center().x() - w * 0.24, r.top() + h * 0.2, w * 0.48, h * 0.6));
        for (int i = 0; i < 5; ++i) {
            const QRectF line(r.center().x() - w * 0.2, r.top() + h * 0.26 + i * h * 0.1, w * 0.4, h * 0.07);
            p.setPen(Qt::NoPen);
            p.setBrush(i == 2 ? accent : QColor(255, 255, 255, 50));
            p.drawRoundedRect(line, 3, 3);
        }
    } else {  // Breeze classique : liste avec aperçu à droite
        panel(QRectF(r.left() + w * 0.14, r.top() + h * 0.18, w * 0.72, h * 0.64));
        for (int i = 0; i < 4; ++i) {
            p.setPen(Qt::NoPen);
            p.setBrush(i == 1 ? accent : QColor(255, 255, 255, 45));
            p.drawRoundedRect(QRectF(r.left() + w * 0.18, r.top() + h * 0.25 + i * h * 0.13, w * 0.26, h * 0.09), 3, 3);
        }
        win(QRectF(r.left() + w * 0.5, r.top() + h * 0.27, w * 0.32, h * 0.44), true);
    }
    p.setClipping(false);
}

// ── Fenêtre de saisie d'un raccourci ───────────────────────────────
static QString shortcutText(const QString& s) { return s.isEmpty() ? "Aucun" : s; }

// ── Couleurs de l'écran : styles prêts à l'emploi et aperçu ────────
struct ScreenLook {
    QString id, name;
    screencolors::Look look;
};
static QList<ScreenLook> screenLooks() {
    return {{"natural", L("Naturel"), {100, 6500, 100}}, {"vivid", L("Vibrant"), {130, 6500, 104}},
            {"bright", L("Éclatant"), {155, 6700, 108}}, {"game", L("Jeu"), {140, 7000, 110}},
            {"cinema", L("Cinéma"), {92, 5800, 110}},    {"cold", L("Froid"), {108, 8500, 102}},
            {"warm", L("Chaud"), {100, 5000, 100}},      {"soft", L("Doux"), {82, 6000, 92}}};
}
static screencolors::Look currentLook(const Desktop* d) {
    return {d->get("screen_vibrance").toInt(), d->get("screen_temp").toInt(), d->get("screen_contrast").toInt()};
}
// Paysage de démonstration (ciel, soleil, prairie, fleurs, dégradé de gris), dessiné une fois par taille
static const QImage& sampleScene(const QSize& size) {
    static QHash<quint64, QImage> cache;
    const quint64 k = (quint64(size.width()) << 32) | quint32(size.height());
    if (const auto it = cache.constFind(k); it != cache.cend()) return *it;
    QImage img(size, QImage::Format_ARGB32_Premultiplied);
    const qreal w = size.width(), h = size.height();
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);
    QLinearGradient sky(0, 0, 0, h * 0.62);
    sky.setColorAt(0, QColor("#1e3a8a"));
    sky.setColorAt(0.55, QColor("#60a5fa"));
    sky.setColorAt(1, QColor("#fdba74"));
    p.fillRect(QRectF(0, 0, w, h), sky);
    QRadialGradient sun(QPointF(w * 0.74, h * 0.40), h * 0.22);
    sun.setColorAt(0, QColor("#fffbeb"));
    sun.setColorAt(0.35, QColor("#fde047"));
    sun.setColorAt(1, QColor(253, 186, 116, 0));
    p.fillRect(QRectF(0, 0, w, h), sun);
    QPainterPath hills;
    hills.moveTo(0, h * 0.62);
    hills.cubicTo(w * 0.25, h * 0.48, w * 0.5, h * 0.66, w, h * 0.54);
    hills.lineTo(w, h);
    hills.lineTo(0, h);
    QLinearGradient grass(0, h * 0.5, 0, h);
    grass.setColorAt(0, QColor("#65a30d"));
    grass.setColorAt(1, QColor("#14532d"));
    p.fillPath(hills, grass);
    const QColor flowers[] = {QColor("#ef4444"), QColor("#facc15"), QColor("#d946ef"), QColor("#3b82f6"), QColor("#f97316")};
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 26; ++i) {  // positions fixes : même aperçu à chaque ouverture
        const qreal x = w * std::fmod(i * 0.618034, 1.0), y = h * (0.72 + 0.14 * std::fmod(i * 0.414214, 1.0));
        p.setBrush(flowers[i % 5]);
        p.drawEllipse(QPointF(x, y), h * 0.028, h * 0.028);
    }
    QLinearGradient ramp(0, 0, w, 0);
    ramp.setColorAt(0, Qt::black);
    ramp.setColorAt(1, Qt::white);
    p.fillRect(QRectF(0, h * 0.92, w, h * 0.08), ramp);
    p.end();
    return *cache.insert(k, img);
}
// Le paysage tel qu'il s'affichera avec ce réglage ; split : moitié gauche d'origine (comparaison)
static void paintLook(QPainter& p, const QRectF& r, const screencolors::Look& look, bool split = false) {
    const qreal dpr = p.device() ? p.device()->devicePixelRatioF() : 1.0;
    QImage img = sampleScene(QSize(qMax(1, int(r.width() * dpr)), qMax(1, int(r.height() * dpr)))).copy();
    const screencolors::Simulator sim(look);
    for (int y = 0; y < img.height(); ++y) {
        auto* line = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = split ? img.width() / 2 : 0; x < img.width(); ++x) line[x] = sim.map(line[x]);
    }
    img.setDevicePixelRatio(dpr);
    QPainterPath clip;
    clip.addRoundedRect(r, 10, 10);
    p.save();
    p.setClipPath(clip);
    p.drawImage(r.topLeft(), img);
    if (split) {
        p.setPen(QPen(QColor(255, 255, 255, 220), 2));
        p.drawLine(QPointF(r.center().x(), r.top()), QPointF(r.center().x(), r.bottom()));
        QFont f = p.font();
        f.setPixelSize(11);
        f.setBold(true);
        p.setFont(f);
        const QRectF left(r.left() + 8, r.top() + 6, r.width() / 2 - 16, 18), right(r.center().x() + 8, r.top() + 6, r.width() / 2 - 16, 18);
        p.drawText(left, Qt::AlignLeft | Qt::AlignVCenter, L("Origine"));
        p.drawText(right, Qt::AlignRight | Qt::AlignVCenter, L("Avec réglage"));
    }
    p.restore();
}


CustomizePage::CustomizePage(MainWindow* win) : m_win(win), m_d(win->desktop()) {
    Desktop* d = m_d;
    header("Personnaliser", L("Couleurs, fond d'écran, barre des tâches, fenêtres, animations, flou… "
                            "Chaque réglage s'applique immédiatement à tout le système."));
    if (session::isHyprland()) {  // Hyprland : ces réglages sont ceux de la session KDE Plasma
        auto* note = new QFrame;
        note->setObjectName("card");
        auto* nl = new QVBoxLayout(note);
        nl->setContentsMargins(16, 12, 16, 12);
        nl->addWidget(makeLabel(L("Vous êtes sous Hyprland"), "h3"));
        nl->addWidget(makeLabel(session::hasCaelestia()
                                    ? L("Ces réglages s'appliquent à la session KDE Plasma. Sous Hyprland, c'est Caelestia qui gère "
                                        "l'apparence : « caelestia scheme » pour les couleurs, « caelestia wallpaper » pour le fond "
                                        "(ou la commande « fond » de Nébula), ~/.config/caelestia pour le reste.")
                                    : L("Ces réglages s'appliquent à la session KDE Plasma. Sous Hyprland, l'apparence se règle dans "
                                        "~/.config/hypr ; la commande « fond » de Nébula change le fond d'écran (swww ou hyprpaper)."),
                                "muted", true));
        if (d->hyprland())
            nl->addWidget(makeLabel(L("Exception : « Fenêtres gélatineuses », dans Animations, marche aussi sous Hyprland."),
                                    "muted", true));
        lay->addWidget(note);
    }

    // ── Packs de personnalisation ──────────────────────────────────
    section(L("Packs de personnalisation"));
    lay->addWidget(makeLabel(L("Une direction artistique complète en un clic : matière, couleurs, fond d'écran, "
                             "disposition, animations, flou et police. Vous pouvez tout retoucher ensuite."),
                             "muted", true));
    auto* packFlow = new FlowWidget(16);
    for (const ThemePack& pk : themePacks()) {
        auto* card = new PackCard(pk, d);
        connect(card, &PackCard::apply, this, [this, d, pk] {
            d->applyPack(pk);
            m_win->toast()->showMessage(L("Pack « %1 » appliqué — rouvrez vos applications pour "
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
    pvl->addWidget(makeLabel(L("Aperçu en direct"), "h3"));
    pvl->addWidget(makeLabel(L("Chaque réglage ci-dessous se reflète ici instantanément"), "small"));
    pvl->addStretch(1);
    pvl->addWidget(new DesktopPreview(d));
    pvl->addStretch(1);
    top->addWidget(pv, 3);

    auto* themes = new QFrame;
    themes->setObjectName("panel");
    auto* tl = new QVBoxLayout(themes);
    tl->setContentsMargins(18, 16, 18, 18);
    tl->addWidget(makeLabel(L("Thèmes complets"), "h3"));
    tl->addWidget(makeLabel(L("Couleur, fond d'écran et icônes en un clic"), "small"));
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
    auto* c = new SettingsCard("Couleurs", L("La couleur d'accent colore boutons, sélections, barre et ce store"),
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
        const QColor col = QColorDialog::getColor(QColor(d->str("accent")), this, L("Couleur d'accent"));
        if (col.isValid()) d->set("accent", col.name());
    });
    swl->addSpacing(8);
    swl->addWidget(custom);
    swl->addStretch(1);
    c->add(sw);
    c->row("Mode", L("Sombre pour le soir, clair pour la journée"), seg("mode", {{"dark", "Sombre"}, {"light", "Clair"}}));
    c->row("Matière", L("Liquid Glass rend fenêtres, menus et boutons translucides"), seg("material", choices(materials())));
    lay->addWidget(c);

    // ── Jour et nuit ───────────────────────────────────────────────
    c = new SettingsCard(L("Jour et nuit"), L("Le bureau passe tout seul en sombre le soir et en clair le matin"), "moon",
                         "#6366f1", "#f59e0b");
    QTime rise, set;
    Daylight::sunTimes(QDate::currentDate(), Daylight::placeForZone(QString::fromUtf8(QTimeZone::systemTimeZoneId())),
                       &rise, &set);
    c->row(L("Mode sombre automatique"),
           L("Au coucher du soleil : aujourd'hui sombre à %1, clair à %2 (calculé avec votre fuseau horaire, "
                          "sans localisation)").arg(set.toString(L("H' h 'mm")), rise.toString(L("H' h 'mm"))),
           seg("auto_dark", {{"off", "Non"}, {"hours", L("Aux heures choisies")}, {"sun", L("Au coucher du soleil")}}));
    c->row(L("Sombre à partir de"), L("Avec « Aux heures choisies »"),
           slider("dark_from", 0, 23, [](int v) { return L("%1 h").arg(v); }));
    c->row(L("Clair à partir de"), L("Avec « Aux heures choisies »"),
           slider("dark_to", 0, 23, [](int v) { return L("%1 h").arg(v); }));
    c->row(L("Fond d'écran au fil de la journée"), L("Aurore le matin, ciel clair la journée, soleil couchant le soir, abysses la nuit"),
           toggle("wallpaper_cycle"));
    lay->addWidget(c);

    // ── Fond d'écran ───────────────────────────────────────────────
    c = new SettingsCard(L("Fond d'écran"), L("Aussi utilisé pour l'écran de verrouillage"), "monitor", "#0ea5e9", "#8b5cf6");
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
    auto* add = flow->add(new ImageTile(L("Votre image…"), paintAdd, 176, 122));
    connect(add, &ClickableFrame::clicked, this, [this, d] {
        const QString path = QFileDialog::getOpenFileName(this, L("Choisir un fond d'écran"), QDir::homePath(),
                                                          L("Images (*.png *.jpg *.jpeg *.webp *.bmp)"));
        if (!path.isEmpty()) d->set("wallpaper", path);
    });
    c->add(flow);
    c->row(L("Photo du jour sur l'écran de verrouillage"), L("Une nouvelle photo chaque jour (téléchargée par KDE)"),
           toggle("lock_potd"));
    c->row(L("Source de la photo"), {},
           seg("potd_provider", {{"bing", "Bing"}, {"apod", "NASA"}, {"wcpotd", "Wikimedia"}, {"natgeo", L("National Geographic")}}));
    lay->addWidget(c);

    // ── Barre des tâches / disposition ─────────────────────────────
    c = new SettingsCard(L("Barre des tâches et disposition"), L("Choisissez votre HUD, puis affinez-le"), "grid", "#6366f1",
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
    c->row("Position", L("Où placer la barre principale"),
           seg("panel_position", {{"bottom", "Bas"}, {"top", "Haut"}, {"left", "Gauche"}, {"right", "Droite"}}));
    c->row("Taille", L("Hauteur de la barre (ou largeur si elle est sur le côté)"),
           slider("panel_size", 32, 80, [](int v) { return L("%1 px").arg(v); }, true));
    c->row(L("Barre flottante"), L("Détachée des bords, avec coins arrondis"), toggle("panel_floating"));
    c->row(L("Pleine largeur"), L("Occupe tout le bord de l'écran"), toggle("panel_fill"));
    c->row(L("Masquage automatique"), L("La barre apparaît quand la souris touche le bord"), toggle("panel_autohide"));
    lay->addWidget(c);

    // ── Fenêtres ───────────────────────────────────────────────────
    c = new SettingsCard("Fenêtres", L("Barre de titre, bordures et menus"), "layers", "#a855f7", "#6366f1");
    c->row(L("Boutons à gauche"), L("Fermer · Réduire · Agrandir à gauche, façon macOS"), toggle("buttons_left"));
    c->row("Bordures", L("Épaisseur du cadre autour des fenêtres"),
           seg("borders", {{"None", "Aucune"}, {"Tiny", "Fines"}, {"Normal", "Normales"}}));
    c->row(L("Transparence des menus"), L("Les menus deviennent translucides et floutés"),
           slider("menu_opacity", 50, 100, [](int v) { return L("%1 % opaque").arg(v); }));
    lay->addWidget(c);

    // ── Animations ─────────────────────────────────────────────────
    c = new SettingsCard("Animations", L("Vitesse et style des mouvements du bureau"), "zap", "#f43f5e", "#f97316");
    c->row("Vitesse", L("De l'instantané au cinématique"),
           slider("anim_speed", 0, speeds().size() - 1, [](int v) { return speeds().value(v).name; }));
    c->row(L("Ouverture des fenêtres"), {}, seg("open_effect", choices(openEffects())));
    c->row(L("Réduction des fenêtres"), {}, seg("minimize_effect", choices(minimizeEffects())));
    c->row(L("Changement de bureau virtuel"), {}, seg("desktop_effect", choices(desktopEffects())));
    c->row(L("Fenêtres gélatineuses"), L("Les fenêtres ondulent quand on les déplace"), toggle("wobbly"));
    if (d->hyprland())  // Hyprland 0.57+ : force réglable (decoration:wobble:intensity)
        c->row(L("Force de l'ondulation"), L("Sous Hyprland : de très léger à très mou"),
               slider("wobbly_strength", 1, 100, [](int v) { return QStringLiteral("%1 %").arg(v); }));
    c->row(L("Transparentes en mouvement"), L("Une fenêtre déplacée devient translucide"), toggle("translucent_move"));
    c->row(L("Assombrir les fenêtres inactives"), {}, toggle("dim_inactive"));
    c->row(L("Secouer pour trouver le curseur"), L("Le curseur grossit quand vous secouez la souris"), toggle("shake_cursor"));
    c->row(L("Explosion à la fermeture"), L("Les fenêtres se brisent en morceaux en se fermant"), toggle("fall_apart"));
    lay->addWidget(c);

    // ── Flou & transparence ────────────────────────────────────────
    c = new SettingsCard(L("Flou et transparence"), L("Le verre dépoli de la barre, des menus et des fenêtres"), "sparkles",
                         "#22d3ee", "#8b5cf6");
    auto level = [](int v) { return L("Niveau %1").arg(v); };
    c->row(L("Intensité du flou"), {}, slider("blur", 1, 15, level));
    c->row("Grain", L("Un léger bruit rend le verre plus réaliste"), slider("noise", 0, 14, level));
    c->row(L("Opacité du terminal"), {}, slider("terminal_opacity", 40, 100, [](int v) { return QStringLiteral("%1 %").arg(v); }));
    lay->addWidget(c);

    // ── Icônes, polices, curseur ───────────────────────────────────
    c = new SettingsCard(L("Icônes, texte et curseur"), {}, "type", "#10b981", "#0ea5e9");
    c->row("Icônes", {}, seg("icons", choices(iconThemes())));
    auto* combo = new QComboBox;
    combo->addItems(fonts());
    combo->setCurrentText(d->str("font"));
    connect(combo, &QComboBox::currentTextChanged, this, [d](const QString& f) { d->set("font", f); });
    c->row("Police", L("Utilisée par toutes les applications"), combo);
    c->row(L("Taille du texte"), {}, slider("font_size", 8, 18, [](int v) { return L("%1 pt").arg(v); }));
    c->row("Curseur", L("Nébula : curseurs en dégradé violet → cyan"), seg("cursor", installedCursors(d->demo())));
    c->row(L("Taille du curseur"), {}, seg("cursor_size", {{24, "Normal"}, {32, "Grand"}, {48, L("Très grand")}}));
    lay->addWidget(c);

    // ── Confort ────────────────────────────────────────────────────
    c = new SettingsCard("Confort", L("Pour les yeux et pour aller plus vite"), "moon", "#f59e0b", "#a855f7");
    c->row(L("Lumière nocturne"), L("Écran plus chaud, moins de lumière bleue le soir"), toggle("night_light"));
    c->row("Température", L("Plus la valeur est basse, plus l'écran est orangé"),
           slider("night_temp", 2500, 6500, [](int v) { return L("%1 K").arg(v); }));
    c->row(L("Ouvrir d'un simple clic"), L("Fichiers et dossiers s'ouvrent en un clic au lieu de deux"), toggle("single_click"));
    c->row(L("Coin actif"), L("Pointez le coin haut-gauche pour voir toutes vos fenêtres"), toggle("hot_corner"));
    c->row(L("Fenêtres agrandies sans bordure"), L("Plus de place pour le contenu"), toggle("borderless_max"));
    lay->addWidget(c);

    screenColorsCard();

    // ── Sons ───────────────────────────────────────────────────────
    c = new SettingsCard("Sons", L("Notifications, branchement d'une clé USB, corbeille…"), "music", "#ec4899", "#8b5cf6");
    c->row(L("Sons du système"), L("Sons originaux Nébula : doux, Cristal (clochettes de verre) ou Zen (bols chantants). Un aperçu est joué à chaque choix."),
           seg("sound_theme", {{"nebula", "Nébula"}, {"nebula-cristal", "Cristal"}, {"nebula-zen", "Zen"},
                               {"ocean", L("Océan (KDE)")}, {"freedesktop", "Classiques"}, {"none", "Aucun"}}));
    lay->addWidget(c);

    // ── Widgets Nébula ─────────────────────────────────────────────
    c = new SettingsCard(L("Widgets Nébula"), L("Ajoutés ou retirés d'un clic"), "grid", "#22d3ee", "#8b5cf6");
    c->row(L("Moniteur sur le bureau"), L("Températures et charge du processeur, de la carte graphique et de la mémoire"),
           toggle("widget_monitor"));
    c->row(L("Mode de performance dans la barre"), L("Voir et changer le mode (Éco, Équilibré, Performance…) d'un clic"),
           toggle("widget_perf"));
    lay->addWidget(c);
    displaysCard();

    // ── Accessibilité ──────────────────────────────────────────────
    c = new SettingsCard("Accessibilité", L("Pour voir, entendre et utiliser le clavier plus facilement"),
                         "accessibility", "#22c55e", "#0ea5e9");
    c->row(L("Lecteur d'écran"), L("Orca lit à voix haute ce qui est à l'écran (Meta + Alt + S)"), toggle("screen_reader"));
    c->row(L("Contraste élevé"), L("Texte blanc sur fond noir, sélection jaune, sans transparence"), toggle("high_contrast"));
    c->row(L("Zoom de l'écran"), L("Meta + = pour agrandir, Meta + - pour réduire"), toggle("zoom"));
    c->row(L("Texte plus grand"), L("Taille du texte de tout le système"),
           slider("font_size", 8, 18, [](int v) { return L("%1 pt").arg(v); }));
    c->row(L("Curseur plus grand"), {}, seg("cursor_size", {{24, "Normal"}, {32, "Grand"}, {48, L("Très grand")}}));
    c->row(L("Repérer le pointeur"), L("Maintenez Meta + Ctrl : un cercle entoure le pointeur de la souris"),
           toggle("locate_pointer"));
    c->row(L("Inversion des couleurs"), L("Meta + Ctrl + I inverse les couleurs de l'écran, et les remet"), toggle("invert"));
    c->row(L("Alerte visuelle"), L("L'écran clignote au lieu du bip sonore : utile si vous entendez mal"),
           toggle("visual_bell"));
    c->row(L("Touches rémanentes"), L("Ctrl, Maj et Alt restent appuyées : les raccourcis se font d'une main"),
           toggle("sticky_keys"));
    c->row(L("Touches lentes"), L("Une touche ne compte que si elle est tenue un court instant"), toggle("slow_keys"));
    c->row(L("Touches rebond"), L("Les appuis répétés trop rapides sur une même touche sont ignorés (tremblements)"),
           toggle("bounce_keys"));
    c->row(L("Souris au clavier"), L("Déplacez le pointeur avec le pavé numérique"), toggle("mouse_keys"));
    lay->addWidget(c);

    // ── Alt+Tab ────────────────────────────────────────────────────
    c = new SettingsCard("Alt+Tab", L("Choisissez l'animation du sélecteur de fenêtres"), "layers", "#0ea5e9", "#a855f7");
    flow = new FlowWidget(12);
    for (const Choice& sw : switchers()) {
        const QString id = sw.value.toString();
        auto paint = [d, id](QPainter& p, const QRectF& r) {
            const QPixmap wp = loadScaled(wallpaperPath(d->str("wallpaper")), int(r.width() * 2), int(r.height() * 2));
            drawSwitcher(p, r, id, QColor(d->str("accent")), wp);
        };
        auto* tile = flow->add(new ImageTile(sw.label, paint, 158, 104, d->str("switcher") == id));
        connect(tile, &ClickableFrame::clicked, this, [d, id] { d->set("switcher", id); });
        m_switcherTiles.insert(id, tile);
    }
    c->add(flow);
    c->row(L("Mettre en avant la fenêtre choisie"), L("Les autres fenêtres s'effacent pendant Alt+Tab"),
           toggle("switcher_highlight"));
    lay->addWidget(c);

    // ── Explorateur de fichiers ────────────────────────────────────
    c = new SettingsCard(L("Explorateur de fichiers"), L("Dolphin : vos dossiers Documents, Images, Musique…"), "folder",
                         "#f59e0b", "#ef4444");
    c->row("Affichage", L("Valable pour tous les dossiers"),
           seg("files_view", {{0, "Icônes"}, {1, "Détails"}, {2, "Compact"}}));
    c->row("Aperçus", L("Miniatures des photos, vidéos et PDF"), toggle("files_previews"));
    c->row(L("Fichiers cachés"), L("Afficher les fichiers qui commencent par un point"), toggle("files_hidden"));
    c->row(L("Chemin complet"), L("Afficher /home/… au lieu du fil d'Ariane"), toggle("files_fullpath"));
    c->row(L("Rouvrir les onglets"), L("Retrouver les dossiers ouverts la dernière fois"), toggle("files_tabs"));
    QPushButton* openFiles = makeButton(L("Ouvrir l'explorateur"), "ghost", "folder", "#e6e8f5");
    connect(openFiles, &QPushButton::clicked, this, [d] {
        if (!d->demo()) session::launch(session::fileManager(QDir::homePath()));  // Dolphin, ou l'explorateur choisi
    });
    auto* filesRow = new QHBoxLayout;
    filesRow->addWidget(openFiles);
    filesRow->addStretch(1);
    c->vbox()->addLayout(filesRow);
    lay->addWidget(c);

    // ── Raccourcis clavier ─────────────────────────────────────────
    c = new SettingsCard(L("Raccourcis clavier"), L("Cliquez sur une touche pour la changer · Meta = touche Windows"),
                         "command", "#6366f1", "#ec4899");
    for (const ShortcutDef& sc : shortcutDefs()) {
        auto* key = new QPushButton(shortcutText(d->str("sc_" + sc.id)));
        key->setObjectName("segment");
        key->setCursor(Qt::PointingHandCursor);
        key->setMinimumWidth(170);
        key->setToolTip(L("Cliquez pour modifier"));
        connect(key, &QPushButton::clicked, this, [this, id = sc.id] { editShortcut(id); });
        m_shortcutButtons.insert(sc.id, key);
        c->row(sc.label, {}, key);
    }
    auto* scRow = new QHBoxLayout;
    scRow->setSpacing(8);
    QPushButton* scReset = makeButton(L("Rétablir les raccourcis d'origine"), "ghost", "history", "#e6e8f5");
    connect(scReset, &QPushButton::clicked, this, [d] { d->resetShortcuts(); });
    QPushButton* scAll = makeButton(L("Tous les raccourcis de KDE…"), "ghost", "wrench", "#e6e8f5");
    connect(scAll, &QPushButton::clicked, this, [d] { d->openKcm("kcm_keys"); });
    scRow->addWidget(scReset);
    scRow->addWidget(scAll);
    scRow->addStretch(1);
    c->vbox()->addLayout(scRow);
    lay->addWidget(c);

    // ── Avancé ─────────────────────────────────────────────────────
    c = new SettingsCard(L("Encore plus loin"), L("Les réglages complets de KDE Plasma et vos profils"), "wrench", "#64748b",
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
    QPushButton* all = makeButton(L("Tout réappliquer"), "primary", "refresh");
    connect(all, &QPushButton::clicked, this, [d] { d->applyAll(); });
    QPushButton* exp = makeButton(L("Exporter mon thème"), "ghost", "download", "#e6e8f5");
    connect(exp, &QPushButton::clicked, this, [this, d] {
        const QString path = QFileDialog::getSaveFileName(this, L("Exporter mon thème"),
                                                          QDir::homePath() + "/mon-theme.nebula-theme",
                                                          L("Thème Nébula (*.nebula-theme)"));
        if (!path.isEmpty() && d->exportTo(path)) m_win->toast()->showMessage(L("Thème exporté"));
    });
    QPushButton* imp = makeButton("Importer", "ghost", "package", "#e6e8f5");
    connect(imp, &QPushButton::clicked, this, [this, d] {
        const QString path = QFileDialog::getOpenFileName(this, L("Importer un thème"), QDir::homePath(),
                                                          L("Thème Nébula (*.nebula-theme *.json)"));
        if (!path.isEmpty() && !d->importFrom(path)) m_win->toast()->showMessage(L("Fichier de thème invalide"), false);
    });
    QPushButton* rst = makeButton("Réinitialiser", "danger", "history", "#e6e8f5");
    connect(rst, &QPushButton::clicked, this, [this, d] {
        if (askConfirm(this, L("Rétablir l'apparence d'origine ?"),
                       L("Couleurs, fond d'écran, barre, animations et effets reviennent au thème Nébula. "
                       "Vos raccourcis clavier ne changent pas."), "Rétablir"))
            d->reset();
    });
    for (QPushButton* b : {all, exp, imp}) row->addWidget(b);
    row->addStretch(1);
    c->vbox()->addLayout(row);
    lay->addWidget(c);

    // ── Clair / Avancé : les réglages pointus sont repliés ─────────
    static const QStringList advancedCards = {"Fenêtres", "Alt+Tab", L("Explorateur de fichiers"), L("Raccourcis clavier"),
                                              L("Encore plus loin")};
    auto* advanced = new QWidget;
    auto* al = new QVBoxLayout(advanced);
    al->setContentsMargins(0, 0, 0, 0);
    al->setSpacing(lay->spacing());
    QList<QWidget*> moved;
    for (int i = 0; i < lay->count(); ++i)
        if (QWidget* w = lay->itemAt(i)->widget(); w && advancedCards.contains(w->property("anchor").toString())) moved << w;
    for (QWidget* w : moved) {
        lay->removeWidget(w);
        al->addWidget(w);
    }
    auto* foldRow = new QHBoxLayout;
    foldRow->setSpacing(8);
    QPushButton* fold = makeButton(L("Réglages avancés : fenêtres, Alt+Tab, explorateur, raccourcis  ▾"), "ghost", "wrench",
                                   "#e6e8f5");
    fold->setCheckable(true);
    fold->setAccessibleName(L("Afficher les réglages avancés"));
    advanced->setProperty("expander", QVariant::fromValue<QObject*>(fold));
    advanced->hide();
    connect(fold, &QPushButton::toggled, this, [fold, advanced](bool on) {
        advanced->setVisible(on);
        fold->setText(on ? L("Masquer les réglages avancés  ▴")
                         : L("Réglages avancés : fenêtres, Alt+Tab, explorateur, raccourcis  ▾"));
    });
    foldRow->addWidget(fold);
    foldRow->addStretch(1);
    // toujours visible et sans risque (une confirmation est demandée)
    rst->setText(L("Rétablir l'apparence d'origine"));
    foldRow->addWidget(rst);
    lay->addLayout(foldRow);
    lay->addWidget(advanced);
    lay->addStretch(1);

    connect(d, &Desktop::changed, this, &CustomizePage::sync);
    addCardResets();
}

// HDR et VRR : réglages de l'écran lui-même (pas du thème), lus et appliqués par kscreen-doctor.
// La carte n'apparaît que si un écran branché sait faire l'un ou l'autre.
void CustomizePage::displaysCard() {
    auto* card = new SettingsCard(L("Écrans : HDR et VRR"), L("Couleurs étendues et fréquence variable, si votre écran les gère"),
                                  "monitor", "#f59e0b", "#ef4444");
    card->setVisible(false);
    lay->addWidget(card);
    QPointer<SettingsCard> guard(card);
    const bool demo = m_d->demo();
    auto run = [this, demo](const QStringList& args) {
        if (demo) qInfo("[démo] kscreen-doctor %s", qPrintable(args.join(' ')));
        else QProcess::startDetached(QStringLiteral("kscreen-doctor"), args);
        m_win->toast()->showMessage(L("Écran mis à jour"));
    };
    auto build = [this, guard, run](const QString& raw) {
        if (!guard) return;
        static const QRegularExpression ansi("\x1b\\[[0-9;]*m");
        static const QRegularExpression name("^[A-Za-z0-9._-]{1,32}$");
        static const QRegularExpression vrrRe("Vrr:\\s*(\\w+)", QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression hdrRe("HDR:\\s*(\\w+)", QRegularExpression::CaseInsensitiveOption);
        QString text = raw;
        text.remove(ansi);
        QList<std::function<void()>> resets;
        for (const QString& chunk : text.split("Output:", Qt::SkipEmptyParts)) {
            const QString out = chunk.simplified().section(' ', 1, 1);
            if (!name.match(out).hasMatch()) continue;
            const QString vrr = vrrRe.match(chunk).captured(1).toLower();
            const QString hdr = hdrRe.match(chunk).captured(1).toLower();
            if (!hdr.isEmpty() && hdr != "incapable") {
                auto* t = new ToggleSwitch(hdr == "enabled");
                t->setAccessibleName(L("HDR %1").arg(out));
                connect(t, &ToggleSwitch::toggled, this, [run, out](bool on) {
                    run({QStringLiteral("output.%1.hdr.%2").arg(out, on ? "enable" : "disable")});
                });
                guard->row(L("HDR — %1").arg(out), L("Couleurs et luminosité étendues (films, jeux compatibles)"), t);
                QPointer<ToggleSwitch> tg(t);
                resets << [tg] { if (tg) tg->setChecked(false); };
            }
            if (!vrr.isEmpty() && vrr != "incapable") {
                auto* sg = new Segmented({{"never", "Jamais"}, {"automatic", "Automatique"}, {"always", "Toujours"}},
                                         vrr == "never" || vrr == "always" ? vrr : QStringLiteral("automatic"));
                sg->setAccessibleName(L("VRR %1").arg(out));
                connect(sg, &Segmented::changed, this, [run, out](const QVariant& v) {
                    run({QStringLiteral("output.%1.vrrpolicy.%2").arg(out, v.toString())});
                });
                guard->row(L("VRR — %1").arg(out), L("Fréquence variable : plus fluide en jeu, sans déchirure"), sg);
                QPointer<Segmented> sgg(sg);
                resets << [sgg] { if (sgg) { sgg->setValue("automatic"); emit sgg->changed("automatic"); } };
            }
        }
        if (resets.isEmpty()) return;
        QPushButton* b = makeButton("Réinitialiser", "ghost", "history", "#e6e8f5");
        b->setAccessibleName(L("Réinitialiser les écrans"));
        connect(b, &QPushButton::clicked, this, [resets] { for (const auto& r : resets) r(); });
        guard->addHeaderWidget(b);
        guard->setVisible(true);
    };
    if (demo) {
        build(L("Output: 1 DP-1 enabled connected priority 1 DisplayPort Vrr: Automatic RgbRange: Automatic "
                             "HDR: disabled Wide Color Gamut: disabled"));
        return;
    }
    auto* proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [proc, build] {
        build(QString::fromUtf8(proc->readAllStandardOutput().left(256 * 1024)));
        proc->deleteLater();
    });
    connect(proc, &QProcess::errorOccurred, proc, [proc](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) proc->deleteLater();
    });
    proc->start(QStringLiteral("kscreen-doctor"), {QStringLiteral("-o")});
}

// Couleurs de l'écran : vibrance, température (froid ↔ chaud) et contraste pour tout l'affichage.
// Appliqué par nebula-system screen-colors (profil ICC posé par KWin) ; « Naturel » rend l'écran d'origine.
void CustomizePage::screenColorsCard() {
    auto* c = new SettingsCard(L("Couleurs de l'écran"), L("Vibrance, froid ou chaud, contraste : pour tout ce qui s'affiche"),
                               "monitor", "#ec4899", "#22d3ee");
    auto* preview = new ImageTile(L("Avant / après"), [this](QPainter& p, const QRectF& r) {
        paintLook(p, r, currentLook(m_d), true);
    }, 420, 196);
    preview->setCursor(Qt::ArrowCursor);
    preview->setAccessibleName(L("Aperçu des couleurs de l'écran"));
    c->add(preview);

    auto* flow = new FlowWidget(10);
    for (const ScreenLook& sl : screenLooks()) {
        auto* tile = new ImageTile(sl.name, [look = sl.look](QPainter& p, const QRectF& r) { paintLook(p, r, look); }, 132,
                                   100, currentLook(m_d) == sl.look);
        tile->setAccessibleName(L("Style d'écran %1").arg(sl.name));
        connect(tile, &ClickableFrame::clicked, this, [this, look = sl.look] {
            // une seule application pour les trois valeurs
            m_d->set("screen_vibrance", look.vibrance, false);
            m_d->set("screen_temp", look.temperature, false);
            m_d->set("screen_contrast", look.contrast, false);
            m_d->set("screen_contrast", look.contrast);
        });
        flow->add(tile);
        m_lookTiles.insert(sl.id, tile);
    }
    c->add(flow);

    const QString kelvin = L("%1 K");
    c->row("Vibrance", L("Couleurs plus vives ou plus douces ; les gris ne changent pas"),
           slider("screen_vibrance", screencolors::kVibranceMin, screencolors::kVibranceMax,
                  [](int v) { return QStringLiteral("%1 %").arg(v); }));
    c->row("Température", L("Vers la gauche : plus chaud (orangé) ; vers la droite : plus froid (bleuté)"),
           slider("screen_temp", screencolors::kTempMin, screencolors::kTempMax, [kelvin](int v) {
               return kelvin.arg(v) + " · " + (v < 6300 ? L("chaud") : v > 6700 ? L("froid") : L("neutre"));
           }));
    c->row("Contraste", L("Noirs plus profonds et blancs plus nets, ou image plus douce"),
           slider("screen_contrast", screencolors::kContrastMin, screencolors::kContrastMax,
                  [](int v) { return QStringLiteral("%1 %").arg(v); }));
    if (qEnvironmentVariable("XDG_SESSION_TYPE") == QLatin1String("x11"))
        c->add(makeLabel(L("Ces réglages s'appliquent dans la session Wayland (celle de Nébula par défaut)."), "muted", true));
    else
        c->add(makeLabel(L("S'ajoute à la lumière nocturne. Désactivé automatiquement pendant le HDR."), "small", true));
    lay->addWidget(c);

    QPointer<ImageTile> pv(preview);
    connect(m_d, &Desktop::changed, this, [this, pv](const QString& key, const QVariant&) {
        if (!key.startsWith(QLatin1String("screen_"))) return;
        if (pv) pv->update();
        const screencolors::Look now = currentLook(m_d);
        for (const ScreenLook& sl : screenLooks())
            if (ImageTile* t = m_lookTiles.value(sl.id)) t->setSelected(now == sl.look);
    });
}

// 100 % modifiable : chaque carte peut revenir à ses valeurs d'origine, sans toucher au reste.
void CustomizePage::addCardResets() {
    const QVariantMap defs = defaultSettings();
    for (QFrame* frame : findChildren<QFrame*>()) {
        auto* card = dynamic_cast<SettingsCard*>(frame);
        if (!card) continue;
        QStringList keys;
        for (QWidget* w : card->findChildren<QWidget*>())
            if (const QString k = w->property("settingKey").toString(); !k.isEmpty() && defs.contains(k) && !keys.contains(k))
                keys << k;
        if (keys.isEmpty()) continue;
        const QString title = card->property("anchor").toString();
        QPushButton* b = makeButton("Réinitialiser", "ghost", "history", "#e6e8f5");
        b->setToolTip(L("Remet les réglages « %1 » à leur valeur d'origine").arg(title));
        b->setAccessibleName(L("Réinitialiser %1").arg(title));
        card->addHeaderWidget(b);
        auto refresh = [this, b, keys, defs] {
            bool same = true;
            for (const QString& k : keys) same = same && m_d->get(k) == defs.value(k);
            b->setEnabled(!same);
        };
        refresh();
        connect(m_d, &Desktop::changed, b, [refresh, keys](const QString& key, const QVariant&) {
            if (keys.contains(key)) refresh();
        });
        connect(b, &QPushButton::clicked, this, [this, keys, defs, title] {
            for (const QString& k : keys)
                if (m_d->get(k) != defs.value(k)) m_d->set(k, defs.value(k));
            m_win->toast()->showMessage(L("« %1 » : réglages d'origine rétablis").arg(title));
        });
    }
}

void CustomizePage::editShortcut(const QString& id) {
    const ShortcutDef* def = nullptr;
    for (const ShortcutDef& sc : shortcutDefs())
        if (sc.id == id) def = &sc;
    if (!def) return;
    QDialog dlg(this);
    dlg.setWindowTitle(L("Raccourci clavier"));
    dlg.setStyleSheet("QDialog { background: #141629; } QLabel { color: #e6e8f5; }"
                      "QLineEdit { background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.18);"
                      " border-radius: 10px; padding: 10px; color: white; font-size: 16px; }");
    auto* v = new QVBoxLayout(&dlg);
    v->setContentsMargins(22, 20, 22, 18);
    v->setSpacing(10);
    v->addWidget(makeLabel(def->label, "h3"));
    v->addWidget(makeLabel(L("Appuyez sur la nouvelle combinaison de touches (par exemple Meta+E ou Ctrl+Alt+T)."), "small", true));
    auto* edit = new QKeySequenceEdit(QKeySequence::fromString(m_d->str("sc_" + id), QKeySequence::PortableText));
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    edit->setMaximumSequenceLength(1);
#endif
    edit->setClearButtonEnabled(true);
    v->addWidget(edit);
    QLabel* error = makeLabel(QString(), "small", true);
    error->setStyleSheet("color: #fb7185;");
    v->addWidget(error);
    v->addWidget(makeLabel(L("Par défaut : %1").arg(def->def), "small"));
    auto* buttons = new QHBoxLayout;
    QPushButton* save = makeButton("Enregistrer", "primary", "check");
    QPushButton* byDefault = makeButton(L("Par défaut"), "ghost", "history", "#e6e8f5");
    QPushButton* none = makeButton("Aucun", "ghost", "x", "#e6e8f5");
    QPushButton* cancel = makeButton("Annuler", "ghost");
    for (QPushButton* b : {save, byDefault, none}) buttons->addWidget(b);
    buttons->addStretch(1);
    buttons->addWidget(cancel);
    v->addLayout(buttons);
    save->setDefault(true);

    // pendant la saisie, les raccourcis globaux sont suspendus (sinon Meta+E ouvrirait Dolphin)
    const QString busctl = m_d->demo() ? QString() : QStandardPaths::findExecutable("busctl");
    auto block = [busctl](bool on) {
        if (!busctl.isEmpty())
            QProcess::startDetached(busctl, {"--user", "call", "org.kde.kglobalaccel", "/kglobalaccel",
                                             "org.kde.KGlobalAccel", "blockGlobalShortcuts", "b", on ? "true" : "false"});
    };
    block(true);

    auto tryApply = [&](const QString& raw) {
        bool ok = false;
        const QString canon = canonicalShortcut(raw, &ok);
        if (!ok) {
            error->setText(L("Ce raccourci n'est pas possible : utilisez Ctrl, Alt ou Meta avec une touche."));
            return;
        }
        if (!canon.isEmpty())
            for (const ShortcutDef& other : shortcutDefs())
                if (other.id != id && m_d->str("sc_" + other.id) == canon) {
                    error->setText(L("Déjà utilisé par « %1 ». Changez-le d'abord.").arg(other.label));
                    return;
                }
        m_d->set("sc_" + id, canon);
        dlg.accept();
    };
    connect(save, &QPushButton::clicked, &dlg, [&] { tryApply(edit->keySequence().toString(QKeySequence::PortableText)); });
    connect(byDefault, &QPushButton::clicked, &dlg, [&] { tryApply(def->def); });
    connect(none, &QPushButton::clicked, &dlg, [&] { tryApply(QString()); });
    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    dlg.exec();
    block(false);
}

void CustomizePage::sync(const QString& key, const QVariant& value) {
    for (auto it = m_syncers.constFind(key); it != m_syncers.cend() && it.key() == key; ++it) it.value()(value);
    if (key.startsWith("sc_"))
        if (QPushButton* b = m_shortcutButtons.value(key.mid(3))) b->setText(shortcutText(value.toString()));
    if (key == "switcher")
        for (auto it = m_switcherTiles.begin(); it != m_switcherTiles.end(); ++it) it.value()->setSelected(it.key() == value.toString());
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
        for (ImageTile* t : m_switcherTiles) t->update();
    }
}
