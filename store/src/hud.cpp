#include "hud.h"
#include "i18n.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QStyle>
#include <QTimer>
#include <QVBoxLayout>

#include "data.h"
#include "icons.h"
#include "mainwindow.h"
#include "settingsindex.h"
#include "theme.h"
#include "widgets.h"

const QList<PageEntry>& storePages() {
    static const QList<PageEntry> v = {
        {"discover", L("Découvrir"), "compass", L("Applications"), "accueil nouveautes selection"},
        {"explore", L("Explorer"), "grid", L("Applications"), "categories jeux internet bureautique"},
        {"installed", L("Installées"), "package", L("Applications"), "mes applications desinstaller supprimer"},
        {"updates", L("Mises à jour"), "refresh", L("Applications"), "mettre a jour mise jour"},
        {"customize", L("Personnaliser"), "palette", L("Système"), "apparence theme fond couleurs"},
        {"perf", L("Performance & Batterie"), "zap", L("Système"), "batterie autonomie performance lag lent"},
        {"tools", L("Boîte à outils"), "toolbox", L("Système"), "outils nettoyage reparer sauvegarde"},
        {"drivers", L("Pilotes & matériel"), "monitor", L("Système"), "pilotes nvidia amd wifi imprimante"},
    };
    return v;
}

// ─────────────────────────────────────────────────────────────── palette de recherche
SearchPopup::SearchPopup(MainWindow* win, QLineEdit* box, QWidget* overlayParent)
    : QFrame(overlayParent), m_win(win), m_box(box) {
    setObjectName("searchPopup");
    setStyleSheet(QStringLiteral(
        "#searchPopup { background: rgba(16,18,36,0.98); border: 1px solid rgba(255,255,255,0.12); border-radius: 18px; }"
        "#hit { background: transparent; border-radius: 12px; border: 1px solid transparent; }"
        "#hit[selected=\"true\"] { background: %1; border: 1px solid %2; }"
        "#hitKind { color: #8f93b8; font-size: 10px; font-weight: 700; letter-spacing: 1px; }"
        "#hitKey { color: #8f93b8; font-size: 11px; }")
                      .arg(rgba(Accent::primary(), 0.22), rgba(Accent::primary(), 0.6)));
    m_list = new QVBoxLayout(this);
    m_list->setContentsMargins(8, 8, 8, 8);
    m_list->setSpacing(2);
    box->installEventFilter(this);
    hide();
}

void SearchPopup::place() {
    if (!parentWidget()) return;
    const QPoint at = m_box->mapTo(parentWidget(), QPoint(0, m_box->height() + 6));
    setFixedWidth(qMax(m_box->width(), 480));
    adjustSize();
    move(at);
    raise();
}

void SearchPopup::refresh(bool force) {
    const QString q = m_box->text().trimmed();
    // vide la liste
    while (QLayoutItem* it = m_list->takeAt(0)) {
        if (it->widget()) it->widget()->deleteLater();
        delete it;
    }
    m_rows.clear();
    m_hits.clear();
    if (q.size() < 2 || (!force && !m_box->hasFocus())) {
        hide();
        return;
    }
    const QString nq = normalizeForSearch(q);
    // pages du store
    for (const PageEntry& p : storePages()) {
        const QStringList words = p.keywords.split(' ');
        const bool kw = nq.size() >= 3 && std::any_of(words.cbegin(), words.cend(),
                                                      [&nq](const QString& k) { return k.startsWith(nq); });
        if (kw || normalizeForSearch(p.title).contains(nq))
            m_hits.append({"Page", p.title, p.section, p.icon, {}, [w = m_win, key = p.key] { w->go(key); }});
    }
    // réglages (avec synonymes)
    for (const SettingEntry& s : searchSettings(q, 4))
        m_hits.append({"Réglage", L(s.title), L(s.hint), s.icon, {}, [w = m_win, s] { w->goToSetting(s.page, s.anchor); }});
    // applications de la sélection Nébula
    int apps = 0;
    for (const App& a : ::apps()) {
        if (apps >= 4) break;
        if (normalizeForSearch(a.name).contains(nq) || normalizeForSearch(a.summary).contains(nq)) {
            m_hits.append({"Application", a.name, a.summary, {}, a.id, [w = m_win, id = a.id] { w->showDetails(id); }});
            ++apps;
        }
    }
    // outils
    int tools = 0;
    for (const Tool& t : ::tools()) {
        if (tools >= 2) break;
        if (normalizeForSearch(t.name).contains(nq) || normalizeForSearch(t.summary).contains(nq)) {
            m_hits.append({"Outil", t.name, t.summary, t.icon, {}, [w = m_win] { w->go("tools"); }});
            ++tools;
        }
    }
    m_hits.append({"", L("Tout chercher : « %1 »").arg(q.left(60)), L("Applications Flathub, réglages et outils"),
                   "search", {}, [w = m_win] { w->doSearch(); }});

    QString lastKind;
    for (int i = 0; i < m_hits.size(); ++i) {
        const Hit& h = m_hits[i];
        if (h.kind != lastKind && !h.kind.isEmpty()) {
            QLabel* k = makeLabel(L(h.kind).toUpper() + (L(h.kind).endsWith('s') ? "" : "S"), "hitKind");
            k->setContentsMargins(10, i ? 8 : 2, 0, 2);
            m_list->addWidget(k);
        }
        lastKind = h.kind;
        auto* row = new ClickableFrame;
        row->setObjectName("hit");
        row->setFocusPolicy(Qt::NoFocus);  // la frappe reste dans la barre de recherche
        auto* lay = new QHBoxLayout(row);
        lay->setContentsMargins(10, 6, 10, 6);
        lay->setSpacing(10);
        if (!h.appId.isEmpty()) {
            auto* ic = new AppIcon(m_win->flathub(), h.appId, h.title, 30);
            ic->setFixedSize(30, 30);
            lay->addWidget(ic);
        } else {
            auto* ic = new QLabel;
            ic->setFixedSize(30, 30);
            ic->setPixmap(gradientTile(30, Accent::primary(), "#22d3ee", h.icon));
            lay->addWidget(ic);
        }
        auto* col = new QVBoxLayout;
        col->setSpacing(0);
        col->addWidget(makeLabel(h.title, "cardTitle"));
        QLabel* hint = makeLabel(h.hint, "small");
        hint->setMaximumWidth(380);
        hint->setText(hint->fontMetrics().elidedText(h.hint, Qt::ElideRight, 380));
        col->addWidget(hint);
        lay->addLayout(col, 1);
        QLabel* key = makeLabel(i == 0 ? L("Entrée ↵") : QString(), "hitKey");
        lay->addWidget(key);
        connect(row, &ClickableFrame::clicked, this, [this, i] { activate(i); });
        m_list->addWidget(row);
        m_rows << row;
    }
    select(0);
    show();
    place();
}

void SearchPopup::select(int i) {
    if (m_rows.isEmpty()) return;
    m_sel = (i + int(m_rows.size())) % int(m_rows.size());
    for (int r = 0; r < m_rows.size(); ++r) {
        m_rows[r]->setProperty("selected", r == m_sel);
        m_rows[r]->style()->unpolish(m_rows[r]);
        m_rows[r]->style()->polish(m_rows[r]);
        if (auto* key = m_rows[r]->findChild<QLabel*>("hitKey")) key->setText(r == m_sel ? L("Entrée ↵") : QString());
    }
}

void SearchPopup::activate(int i) {
    if (i < 0 || i >= m_hits.size()) return;
    const std::function<void()> run = m_hits[i].run;
    hide();
    run();
}

bool SearchPopup::eventFilter(QObject* watched, QEvent* e) {
    if (watched == m_box) {
        if (e->type() == QEvent::KeyPress && isVisible()) {
            auto* k = static_cast<QKeyEvent*>(e);
            switch (k->key()) {
            case Qt::Key_Down: select(m_sel + 1); return true;
            case Qt::Key_Up: select(m_sel - 1); return true;
            case Qt::Key_Return:
            case Qt::Key_Enter: activate(m_sel); return true;
            case Qt::Key_Escape: hide(); return true;
            default: break;
            }
        } else if (e->type() == QEvent::FocusOut) {
            QTimer::singleShot(180, this, [this] {
                if (!m_box->hasFocus() && !underMouse()) hide();
            });
        } else if (e->type() == QEvent::FocusIn) {
            QTimer::singleShot(0, this, [this] { refresh(); });
        }
    }
    return QFrame::eventFilter(watched, e);
}

// ─────────────────────────────────────────────────────────────── anneau d'activité
ActivityRing::ActivityRing(QWidget* parent) : QAbstractButton(parent), m_spin(new QTimer(this)) {
    setCursor(Qt::PointingHandCursor);
    setFixedSize(38, 38);
    setToolTip(L("Installations et outils en cours : afficher le journal"));
    setAccessibleName(L("Activité en cours"));
    m_spin->setInterval(16);
    connect(m_spin, &QTimer::timeout, this, [this] {
        m_angle = (m_angle + 6) % 360;
        update();
    });
}

void ActivityRing::setState(bool busy, int percent, int waiting, bool lastOk) {
    m_busy = busy;
    m_percent = percent;
    m_waiting = waiting;
    m_ok = lastOk;
    if (busy && percent < 0) m_spin->start();
    else m_spin->stop();
    setAccessibleDescription(busy ? L("En cours, %1 en attente").arg(waiting) : "Terminé");
    update();
}

void ActivityRing::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(4, 4, -4, -4);
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, underMouse() ? 30 : 16));
    p.drawEllipse(QRectF(rect()).adjusted(1, 1, -1, -1));
    QPen track(QColor(255, 255, 255, 40), 3);
    p.setPen(track);
    p.drawEllipse(r);
    QPen arc(QColor(m_busy ? Accent::primary() : m_ok ? "#22c55e" : "#f43f5e"), 3, Qt::SolidLine, Qt::RoundCap);
    p.setPen(arc);
    if (m_busy && m_percent < 0) p.drawArc(r, -m_angle * 16, 100 * 16);
    else p.drawArc(r, 90 * 16, -int((m_busy ? m_percent : 100) * 3.6 * 16));
    p.setPen(QColor(255, 255, 255, 230));
    QFont f = font();
    f.setPixelSize(11);
    f.setBold(true);
    p.setFont(f);
    const QString text = m_busy ? (m_waiting ? QStringLiteral("+%1").arg(m_waiting) : m_percent >= 0 ? QString::number(m_percent)
                                                                                                 : QStringLiteral("…"))
                                : (m_ok ? QStringLiteral("✓") : QStringLiteral("!"));
    p.drawText(rect(), Qt::AlignCenter, text);
}
