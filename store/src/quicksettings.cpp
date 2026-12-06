#include "quicksettings.h"
#include "i18n.h"
#include "library.h"
#include <QDateTime>

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScreen>
#include <QSlider>
#include <QStandardPaths>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include "desktop.h"
#include "icons.h"
#include "perf.h"
#include "theme.h"

static QString hours(int minutes) {
    return L("%1 h %2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'));
}

// Résumé des mesures en une ligne : « Batterie 76 % · 9,5 W · 4 h 00 restantes ».
static QString metricsLine(const QJsonObject& st) {
    const QJsonObject m = st.value("metrics").toObject();
    const QLocale fr(QLocale::French);
    QStringList parts;
    if (m.value("battery").toBool()) {
        parts << QStringLiteral("%1 %2 %").arg(m.value("ac").toBool() ? L("Secteur ·") : "Batterie").arg(m.value("percent").toInt());
        if (!m.value("power_w").isNull()) parts << fr.toString(m.value("power_w").toDouble(), 'f', 1) + " W";
        if (m.value("remaining_min").toInt() > 0) parts << hours(m.value("remaining_min").toInt()) + " restantes";
    } else {
        parts << "Secteur";
    }
    if (!m.value("cpu").isNull()) parts << L("Processeur ") + fr.toString(m.value("cpu").toDouble(), 'f', 0) + " %";
    return parts.join(" · ");
}

// ─────────────────────────────────────────────────────────────── panneau
QuickPanel::QuickPanel(PerfEngine* engine, Desktop* desktop)
    : m_engine(engine), m_desktop(desktop), m_demo(engine->demo()) {
    setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowTitle(L("Réglages rapides"));
    setObjectName("QuickPanel");
    setFixedWidth(392);
    setStyleSheet(QStringLiteral(
        "#QuickPanelBody { background: rgba(18,20,38,0.97); border: 1px solid rgba(255,255,255,0.10);"
        " border-radius: 22px; }"
        "QLabel { color: %1; background: transparent; }"
        "QLabel#muted { color: %2; font-size: 9pt; }"
        "QLabel#title { font-size: 14pt; font-weight: 700; }"
        "QToolButton#mode { background: rgba(255,255,255,0.05); border: 1px solid rgba(255,255,255,0.07);"
        " border-radius: 12px; color: %1; padding: 6px 2px; font-size: 8pt; }"
        "QToolButton#mode:hover { background: rgba(255,255,255,0.10); }"
        "QToolButton#mode:focus, QToolButton#tile:focus { border: 2px solid %3; }"
        "QToolButton#tile { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.07);"
        " border-radius: 14px; color: %1; padding: 8px; font-weight: 600; text-align: left; }"
        "QToolButton#tile:hover { background: rgba(255,255,255,0.11); }"
        "QToolButton#tile:checked { background: %3; border-color: transparent; color: white; }"
        "QToolButton#tile:disabled { color: rgba(255,255,255,0.35); }")
                      .arg(TEXT_COLOR, MUTED_COLOR, Accent::primary()));

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    auto* body = new QFrame;
    body->setObjectName("QuickPanelBody");
    outer->addWidget(body);
    auto* lay = new QVBoxLayout(body);
    lay->setContentsMargins(18, 16, 18, 16);
    lay->setSpacing(12);

    // ── en-tête : mode actif, raison, mesures ──
    auto* head = new QHBoxLayout;
    m_icon = new QLabel;
    m_icon->setFixedSize(44, 44);
    m_icon->setAlignment(Qt::AlignCenter);
    head->addWidget(m_icon);
    auto* titles = new QVBoxLayout;
    titles->setSpacing(1);
    m_title = new QLabel;
    m_title->setObjectName("title");
    m_reason = new QLabel;
    m_reason->setObjectName("muted");
    titles->addWidget(m_title);
    titles->addWidget(m_reason);
    head->addLayout(titles, 1);
    auto* gear = new QToolButton;
    gear->setIcon(Icons::icon("settings", MUTED_COLOR, 18));
    gear->setToolTip(L("Tous les réglages de performance et de batterie"));
    gear->setAccessibleName(gear->toolTip());
    gear->setAutoRaise(true);
    gear->setCursor(Qt::PointingHandCursor);
    connect(gear, &QToolButton::clicked, this, [this] {
        hide();
        emit openSettings();
    });
    head->addWidget(gear, 0, Qt::AlignTop);
    lay->addLayout(head);
    m_metrics = new QLabel;
    m_metrics->setObjectName("muted");
    lay->addWidget(m_metrics);

    // ── paliers ──
    auto* modes = new QHBoxLayout;
    modes->setSpacing(6);
    for (const PerfMode& m : engine->modes()) {
        if (m.id == "custom") continue;
        auto* b = new QToolButton;
        b->setObjectName("mode");
        b->setToolButtonStyle(Qt::ToolButtonTextUnderIcon);
        b->setIcon(Icons::icon(m.icon, m.color, 20));
        b->setIconSize(QSize(20, 20));
        b->setText(m.name);
        b->setToolTip(m.name + " — " + m.subtitle + "\n" + PerfEngine::explain(m));
        b->setAccessibleName("Mode " + m.name);
        b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        b->setFocusPolicy(Qt::StrongFocus);
        b->setCursor(Qt::PointingHandCursor);
        const QString id = m.id;
        connect(b, &QToolButton::clicked, this, [this, id] { m_engine->setMode(id); });
        modes->addWidget(b);
        m_modeButtons.insert(id, b);
    }
    lay->addLayout(modes);

    // ── jauges du mode actif ──
    auto* gauges = new QGridLayout;
    gauges->setHorizontalSpacing(10);
    gauges->setVerticalSpacing(4);
    const QStringList names = {"Consommation", "Fluidité", "Effets"};
    QList<GaugeBar**> bars = {&m_power, &m_fluid, &m_effects};
    for (int i = 0; i < 3; ++i) {
        auto* l = new QLabel(names[i]);
        l->setObjectName("muted");
        gauges->addWidget(l, 0, i);
        *bars[i] = new GaugeBar(0, QColor("#8b5cf6"));
        (*bars[i])->setFixedSize(104, 7);
        gauges->addWidget(*bars[i], 1, i);
    }
    lay->addLayout(gauges);

    // ── bascules ──
    auto* grid = new QGridLayout;
    grid->setSpacing(8);
    grid->addWidget(makeTile("wifi", "wifi", "Wi-Fi", [this] {
        const bool on = !m_state.value("wifi");
        run({"nmcli", "radio", "wifi", on ? "on" : "off"}, [this](bool, const QString&) { readSystem(); });
        if (m_demo) setTile("wifi", on, on ? "Maison" : "Désactivé");
    }), 0, 0);
    grid->addWidget(makeTile("bluetooth", "bluetooth", "Bluetooth", [this] {
        const bool on = !m_state.value("bluetooth");
        if (on) run({"rfkill", "unblock", "bluetooth"});
        run({"bluetoothctl", "power", on ? "on" : "off"}, [this](bool, const QString&) { readSystem(); });
        if (m_demo) setTile("bluetooth", on, on ? "Activé" : "Désactivé");
    }), 0, 1);
    grid->addWidget(makeTile("sound", "volume", "Son", [this] {
        const bool on = !m_state.value("sound");
        run({"pactl", "set-sink-mute", "@DEFAULT_SINK@", on ? "0" : "1"}, [this](bool, const QString&) { readSystem(); });
        if (m_demo) setTile("sound", on, on ? QStringLiteral("%1 %").arg(m_volume->value()) : "Coupé");
    }), 1, 0);
    grid->addWidget(makeTile("night", "moon", L("Mode nuit"), [this] {
        const bool on = !m_desktop->get("night_light").toBool();
        m_desktop->set("night_light", on);
        setTile("night", on, on ? L("Couleurs chaudes") : "Désactivé");
    }), 1, 1);
    grid->addWidget(makeTile("perf", "zap", L("Mode performance"), [this] {
        const QString active = m_engine->active();
        if (active == "performance") {
            m_engine->setMode(m_previousMode == "performance" ? "balanced" : m_previousMode);
        } else {
            m_previousMode = active.isEmpty() ? "balanced" : active;
            m_engine->setMode("performance");
        }
    }), 2, 0, 1, 2);
    lay->addLayout(grid);

    // ── curseurs : volume et luminosité ──
    auto slider = [lay](const QString& icon, const QString& name) {
        auto* row = new QHBoxLayout;
        auto* ic = new QLabel;
        ic->setPixmap(Icons::pixmap(icon, MUTED_COLOR, 18));
        row->addWidget(ic);
        auto* s = new QSlider(Qt::Horizontal);
        s->setRange(0, 100);
        s->setAccessibleName(name);
        s->setToolTip(name);
        row->addWidget(s, 1);
        lay->addLayout(row);
        return s;
    };
    m_volume = slider("volume", "Volume");
    connect(m_volume, &QSlider::valueChanged, this, [this](int v) {
        run({"pactl", "set-sink-volume", "@DEFAULT_SINK@", QString::number(v) + "%"});
    });
    m_brightness = slider("sun", L("Luminosité de l'écran"));
    connect(m_brightness, &QSlider::valueChanged, this, [this](int v) {
        run({"brightnessctl", "-q", "set", QString::number(qMax(v, 5)) + "%"});  // jamais d'écran noir
    });
    m_brightnessHint = new QLabel(L("Écran externe : réglez la luminosité avec les boutons de l'écran."));
    m_brightnessHint->setObjectName("muted");
    m_brightnessHint->setWordWrap(true);
    m_brightnessHint->hide();
    lay->addWidget(m_brightnessHint);

    auto* all = new QPushButton("Performance && batterie : tous les réglages");
    all->setObjectName("ghost");
    all->setCursor(Qt::PointingHandCursor);
    connect(all, &QPushButton::clicked, this, [this] {
        hide();
        emit openSettings();
    });
    lay->addWidget(all);

    connect(engine, &PerfEngine::statusChanged, this, &QuickPanel::updateMode);
    connect(engine, &PerfEngine::busyChanged, this, [this](bool busy) {
        for (QToolButton* b : std::as_const(m_modeButtons)) b->setEnabled(!busy);
    });
    updateMode();
}

QWidget* QuickPanel::makeTile(const QString& key, const QString& icon, const QString& label, std::function<void()> onClick) {
    auto* b = new QToolButton;
    b->setObjectName("tile");
    b->setCheckable(true);
    b->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    b->setIcon(Icons::icon(icon, "#ffffff", 18));
    b->setIconSize(QSize(18, 18));
    b->setText(label);
    b->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    b->setMinimumHeight(54);
    b->setFocusPolicy(Qt::StrongFocus);
    b->setCursor(Qt::PointingHandCursor);
    b->setAccessibleName(label);
    // l'état est piloté par le système, pas par le clic : on remet la case comme elle était
    connect(b, &QToolButton::clicked, this, [this, key, b, onClick] {
        b->setChecked(m_state.value(key));
        onClick();
    });
    m_tiles.insert(key, {b, label});
    return b;
}

void QuickPanel::setTile(const QString& key, bool on, const QString& sub, bool available) {
    const Tile t = m_tiles.value(key);
    if (!t.button) return;
    m_state.insert(key, on);
    t.button->setChecked(on);
    t.button->setEnabled(available);
    t.button->setText(t.label + QChar(u'\n') + sub);
    t.button->setAccessibleName(t.label);
    t.button->setAccessibleDescription(sub);
}

void QuickPanel::updateMode() {
    const QJsonObject& st = m_engine->status();
    const QString active = m_engine->active();
    const PerfMode* m = m_engine->mode(active);
    if (!m) return;
    m_icon->setPixmap(Icons::pixmap(m->icon, m->color, 26));
    m_icon->setStyleSheet(QStringLiteral("background: %1; border-radius: 14px;").arg(rgba(m->color, 0.18)));
    m_title->setText(m->name);
    const QString reason = st.value("reason").toString();
    m_reason->setText(reason == "manuel" ? m->subtitle : L("%1 · choisi automatiquement (%2)").arg(m->subtitle, reason));
    m_metrics->setText(metricsLine(st));
    const QJsonObject custom = st.value("custom").toObject().value("gauges").toObject();
    const bool isCustom = active == "custom" && !custom.isEmpty();
    const QColor c(m->color);
    m_power->setValue(isCustom ? custom.value("power").toInt() : m->power, c);
    m_fluid->setValue(isCustom ? custom.value("fluidity").toInt() : m->fluidity, c);
    m_effects->setValue(isCustom ? custom.value("effects").toInt() : m->effects, c);
    for (auto it = m_modeButtons.begin(); it != m_modeButtons.end(); ++it) {
        const PerfMode* bm = m_engine->mode(it.key());
        const bool sel = it.key() == active;
        it.value()->setStyleSheet(sel ? QStringLiteral("QToolButton#mode { background: %1; border: 1px solid %2; font-weight: 700; }")
                                            .arg(rgba(bm->color, 0.28), bm->color)
                                      : QString());
        it.value()->setAccessibleDescription(sel ? L("Mode actif") : QString());
    }
    setTile("perf", active == "performance", active == "performance" ? "Activé" : "Désactivé");
}

void QuickPanel::run(const QStringList& cmd, std::function<void(bool, const QString&)> done) {
    if (m_demo || QStandardPaths::findExecutable(cmd.first()).isEmpty()) {
        if (done) done(false, {});
        return;
    }
    auto* p = new QProcess(this);
    connect(p, &QProcess::finished, this, [p, done](int code, QProcess::ExitStatus st) {
        if (done) done(st == QProcess::NormalExit && code == 0, QString::fromUtf8(p->readAllStandardOutput()));
        p->deleteLater();
    });
    connect(p, &QProcess::errorOccurred, p, [p, done](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;
        if (done) done(false, {});
        p->deleteLater();
    });
    p->start(cmd.first(), cmd.mid(1));
}

// Lit l'état réel du Wi-Fi, du Bluetooth, du son et de la luminosité (sans bloquer l'interface).
void QuickPanel::readSystem() {
    const bool night = m_desktop->get("night_light").toBool();
    setTile("night", night, night ? L("Couleurs chaudes") : "Désactivé");
    if (m_demo) {
        if (!m_state.contains("wifi")) {
            setTile("wifi", true, "Maison");
            setTile("bluetooth", false, "Désactivé");
            setTile("sound", true, "60 %");
            const QSignalBlocker b1(m_volume), b2(m_brightness);
            m_volume->setValue(60);
            m_brightness->setValue(70);
        }
        return;
    }
    run({"nmcli", "-t", "-f", "WIFI", "radio"}, [this](bool ok, const QString& out) {
        if (!ok) return setTile("wifi", false, "Indisponible", false);
        const bool on = out.trimmed() == "enabled";
        if (!on) return setTile("wifi", false, "Désactivé");
        run({"nmcli", "-t", "-f", "ACTIVE,SSID", "dev", "wifi"}, [this](bool, const QString& list) {
            QString ssid = L("Non connecté");
            for (const QString& line : list.split('\n'))
                if (line.startsWith("yes:")) ssid = line.mid(4).left(24);
            setTile("wifi", true, ssid);
        });
    });
    run({"bluetoothctl", "show"}, [this](bool ok, const QString& out) {
        if (!ok || !out.contains("Controller")) return setTile("bluetooth", false, L("Absent sur ce PC"), false);
        const bool on = out.contains(L("Powered: yes"));
        setTile("bluetooth", on, on ? "Activé" : "Désactivé");
    });
    run({"pactl", "get-sink-volume", "@DEFAULT_SINK@"}, [this](bool ok, const QString& out) {
        const QRegularExpressionMatch m = QRegularExpression("(\\d+)%").match(out);
        if (ok && m.hasMatch()) {
            const QSignalBlocker block(m_volume);
            m_volume->setValue(m.captured(1).toInt());
        }
        m_volume->setEnabled(ok);
        run({"pactl", "get-sink-mute", "@DEFAULT_SINK@"}, [this, ok](bool okMute, const QString& mute) {
            if (!ok || !okMute) return setTile("sound", false, L("Aucune sortie audio"), false);
            const bool on = !mute.contains("yes");
            setTile("sound", on, on ? QStringLiteral("%1 %").arg(m_volume->value()) : "Coupé");
        });
    });
    // « intel_backlight,backlight,400,40%,1000 »
    run({"brightnessctl", "-m", "-c", "backlight"}, [this](bool ok, const QString& out) {
        const QStringList f = out.trimmed().split(',');
        const bool has = ok && f.size() >= 4;
        m_brightness->setEnabled(has);
        m_brightnessHint->setVisible(!has);
        if (has) {
            const QSignalBlocker block(m_brightness);
            m_brightness->setValue(QString(f[3]).remove('%').toInt());
        }
    });
}

void QuickPanel::popupAt(const QPoint& near) {
    adjustSize();
    const QScreen* screen = QGuiApplication::screenAt(near);
    if (!screen) screen = QGuiApplication::primaryScreen();
    const QRect area = screen->availableGeometry();
    // au-dessus de la barre (en bas) ou en dessous (en haut), sans dépasser de l'écran
    QPoint pos(near.x() - width() / 2, near.y() > area.center().y() ? area.bottom() - height() - 8 : area.top() + 8);
    pos.setX(qBound(area.left() + 8, pos.x(), area.right() - width() - 8));
    move(pos);
    show();
    raise();
    activateWindow();
    if (QToolButton* b = m_modeButtons.value(m_engine->active())) b->setFocus();
}

void QuickPanel::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Escape) return hide();
    QFrame::keyPressEvent(e);
}

void QuickPanel::changeEvent(QEvent* e) {
    // se ferme quand on clique ailleurs, comme un menu
    if (e->type() == QEvent::ActivationChange && !isActiveWindow() && isVisible())
        QTimer::singleShot(150, this, [this] {
            if (!isActiveWindow()) hide();
        });
    QFrame::changeEvent(e);
}

void QuickPanel::showEvent(QShowEvent* e) {
    m_engine->setPolling(true);
    readSystem();
    QFrame::showEvent(e);
}

void QuickPanel::hideEvent(QHideEvent* e) {
    m_engine->setPolling(false);
    QFrame::hideEvent(e);
}

// ─────────────────────────────────────────────────────────────── icône de la barre
QuickSettings::QuickSettings(Desktop* desktop, bool demo, QObject* parent)
    : QObject(parent), m_engine(new PerfEngine(demo, this)), m_tray(new QSystemTrayIcon(this)),
      m_menu(new QMenu), m_slow(new QTimer(this)) {
    m_panel = new QuickPanel(m_engine, desktop);
    connect(m_panel, &QuickPanel::openSettings, this, &QuickSettings::openSettings);

    // menu du clic droit : paliers, panneau, réglages
    auto* group = new QActionGroup(this);
    for (const PerfMode& m : m_engine->modes()) {
        if (m.id == "custom") continue;
        QAction* a = m_menu->addAction(Icons::icon(m.icon, m.color, 16), m.name + " — " + m.subtitle);
        a->setCheckable(true);
        a->setData(m.id);
        group->addAction(a);
        connect(a, &QAction::triggered, this, [this, id = m.id] { m_engine->setMode(id); });
    }
    m_menu->addSeparator();
    m_menu->addAction(L("Réglages rapides…"), this, &QuickSettings::showPanel);
    m_menu->addAction("Performance && batterie…", this, &QuickSettings::openSettings);
    connect(m_menu, &QMenu::aboutToShow, this, [this, group] {
        for (QAction* a : group->actions()) a->setChecked(a->data().toString() == m_engine->active());
    });
    m_tray->setContextMenu(m_menu);
    connect(m_tray, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason r) {
        if (r == QSystemTrayIcon::Trigger || r == QSystemTrayIcon::DoubleClick) {
            if (m_panel->isVisible()) m_panel->hide();
            else showPanel();
        }
    });
    connect(m_engine, &PerfEngine::statusChanged, this, &QuickSettings::updateTray);
    connect(m_engine, &PerfEngine::message, this, [this](const QString& text, bool ok) {
        if (!ok) m_tray->showMessage(L("Modes de performance"), text, QSystemTrayIcon::Warning, 6000);
    });
    // panneau fermé : l'icône suit les bascules automatiques toutes les 15 s
    m_slow->setInterval(15000);
    connect(m_slow, &QTimer::timeout, this, [this] {
        if (!m_panel->isVisible()) m_engine->refresh();
    });
    m_slow->start();
    // « redémarrage nécessaire » : vérifié toutes les 10 minutes, notifié une fois par mise à jour
    m_reboot = new QTimer(this);
    m_reboot->setInterval(10 * 60 * 1000);
    m_reboot->setTimerType(Qt::VeryCoarseTimer);
    const auto checkReboot = [this] {
        QString why;
        if (!Library::rebootNotify() || !Library::rebootNeeded(&why) || why == m_rebootShown) return;
        m_rebootShown = why;
        m_lastMessage = "reboot";
        m_tray->showMessage(L("Redémarrage nécessaire"), why + L(" (Désactivable : Boîte à outils › Nébula Store)"),
                            QSystemTrayIcon::Information, 15000);
    };
    // plantages (opt-in) : coredumpctl, seulement les programmes de l'utilisateur, rien n'est envoyé
    const auto checkCrash = [this] {
        if (!Library::crashNotify()) return;
        const qint64 since = Library::crashSince();
        Library::setCrashSince(QDateTime::currentSecsSinceEpoch());
        auto* p = new QProcess(this);
        connect(p, &QProcess::errorOccurred, p, &QObject::deleteLater);
        connect(p, &QProcess::finished, this, [this, p] {
            p->deleteLater();
            const QStringList apps = Library::parseCrashes(p->readAllStandardOutput(), Library::currentUid());
            if (apps.isEmpty()) return;
            m_lastMessage = "crash";
            m_tray->showMessage(L("Une application s'est fermée brutalement"),
                                L("« %1 » a planté. Cliquez ici pour créer un rapport anonyme "
                                               "(rien n'est envoyé sans vous).")
                                    .arg(apps.join(", ")),
                                QSystemTrayIcon::Warning, 15000);
        });
        p->start("coredumpctl", {"--json=short", "--no-pager", "--since=@" + QString::number(since), "list"});
    };
    connect(m_reboot, &QTimer::timeout, this, checkReboot);
    connect(m_reboot, &QTimer::timeout, this, checkCrash);
    connect(m_tray, &QSystemTrayIcon::messageClicked, this, [this] {
        if (m_lastMessage == QLatin1String("crash")) QProcess::startDetached("nebula-store", {"--tools"});
    });
    if (!demo) {
        m_reboot->start();
        QTimer::singleShot(2 * 60 * 1000, this, checkReboot);
    }
    updateTray();
    m_tray->show();
}

void QuickSettings::updateTray() {
    const PerfMode* m = m_engine->mode(m_engine->active());
    if (!m) {
        m_tray->setIcon(Icons::icon("zap", "#8b5cf6", 22));
        m_tray->setToolTip(L("Nébula — réglages rapides"));
        return;
    }
    m_tray->setIcon(Icons::icon(m->icon, m->color, 22));
    m_tray->setToolTip(L("Mode %1\n%2").arg(m->name, metricsLine(m_engine->status())));
}

void QuickSettings::showPanel() {
    const QRect g = m_tray->geometry();  // vide sous Plasma (icône StatusNotifier) : position de la souris
    m_panel->popupAt(g.isValid() && !g.isEmpty() ? g.center() : QCursor::pos());
}

void QuickSettings::openSettings() {
    QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--page", "perf"});
}
