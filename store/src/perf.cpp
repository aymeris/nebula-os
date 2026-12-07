#include "perf.h"
#include "i18n.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QKeyEvent>
#include <QLocale>
#include <QPainter>
#include <QProcess>
#include <QProgressBar>
#include <QSlider>
#include <QStandardPaths>
#include <QTimer>
#include <QtMath>

#include "customize.h"
#include "desktop.h"
#include "fx.h"
#include "mainwindow.h"
#include "session.h"

// ─────────────────────────────────────────────────────────────── moteur
QString PerfEngine::modesFile() {
    const QString system = QStringLiteral("/usr/share/nebula/perf-modes.json");
    if (QFileInfo::exists(system)) return system;
#ifdef NEBULA_DEV_DIR
    return QStringLiteral(NEBULA_DEV_DIR "/livebuild/config/includes.chroot_after_packages/usr/share/nebula/perf-modes.json");
#else
    return system;
#endif
}

PerfEngine::PerfEngine(bool demo, QObject* parent) : QObject(parent), m_poll(new QTimer(this)) {
    m_demo = demo || QStandardPaths::findExecutable("nebula-perf").isEmpty();
    load();
    m_poll->setInterval(2000);
    connect(m_poll, &QTimer::timeout, this, &PerfEngine::refresh);
    if (m_demo) {
        m_demoState = {{"active", "balanced"}, {"mode", "balanced"}, {"reason", "manuel"}};
        QJsonObject autoRules{{"enabled", true}, {"battery_mode", "eco"}, {"ac_mode", "balanced"},
                              {"low_threshold", 20}, {"low_mode", "ultra-eco"}, {"games", true},
                              {"game_mode", "performance"}};
        m_demoState.insert("auto", autoRules);
    }
    refresh();
}

const PerfMode* PerfEngine::mode(const QString& id) const {
    for (const PerfMode& m : m_modes)
        if (m.id == id) return &m;
    return nullptr;
}

void PerfEngine::load() {
    QFile f(modesFile());
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject db = QJsonDocument::fromJson(f.readAll()).object();
    auto parse = [](const QJsonObject& o) {
        PerfMode m;
        m.id = o.value("id").toString();
        m.name = L(o.value("name").toString());  // traduit ici : affichage seulement (l'identifiant est m.id)
        m.subtitle = L(o.value("subtitle").toString());
        m.description = L(o.value("description").toString());
        m.icon = o.value("icon").toString();
        m.color = o.value("color").toString("#8b5cf6");
        const QJsonObject g = o.value("gauges").toObject();
        m.power = qBound(0, g.value("power").toInt(3), 5);
        m.fluidity = qBound(0, g.value("fluidity").toInt(3), 5);
        m.effects = qBound(0, g.value("effects").toInt(3), 5);
        m.system = o.value("system").toObject();
        m.session = o.value("session").toObject();
        return m;
    };
    for (const QJsonValue& v : db.value("modes").toArray()) m_modes << parse(v.toObject());
    PerfMode custom = parse(db.value("custom").toObject());
    if (const PerfMode* base = mode(db.value("custom").toObject().value("base").toString("balanced"))) {
        custom.system = base->system;
        custom.session = base->session;
        custom.power = base->power;
        custom.fluidity = base->fluidity;
        custom.effects = base->effects;
    }
    if (!custom.id.isEmpty()) m_modes << custom;
}

void PerfEngine::setPolling(bool on) {
    if (on) {
        refresh();
        m_poll->start();
    } else {
        m_poll->stop();
    }
}

void PerfEngine::refresh() {
    if (m_demo) {
        demoStatus();
        return;
    }
    // lecture directe de /sys et /proc par le moteur C++ : quelques millisecondes, sans processus
    if (m_caps.isEmpty()) {
        m_env = perf::Env::current();
        m_env.cpuCache.clear();  // charge du processeur mesurée en mémoire entre deux rafraîchissements
        if (!m_db.load(m_env.modesFile)) return;
        m_caps = perf::capabilities(m_env.root);
    }
    m_status = perf::status(m_db, m_env, m_cpu, m_caps);
    emit statusChanged();
}

void PerfEngine::demoStatus() {
    const double t = QDateTime::currentMSecsSinceEpoch() / 1000.0;
    const QString active = m_demoState.value("active").toString();
    const PerfMode* m = mode(active);
    const double load = m ? 0.6 + m->power * 0.25 : 1.0;
    QJsonObject metrics{{"cpu", qRound((9 + 6 * qSin(t / 3)) * load * 10) / 10.0},
                        {"ram", 41.3},
                        {"gpu", qRound(4 + 3 * qSin(t / 5) * load)},
                        {"battery", true},
                        {"ac", false},
                        {"percent", 76},
                        {"charging", false},
                        {"power_w", qRound((5.5 + (m ? m->power : 3) * 1.6 + qSin(t)) * 10) / 10.0},
                        {"remaining_min", m ? 420 - m->power * 55 : 240}};
    QJsonObject caps{{"battery", true}, {"virtual", "none"}, {"session", "wayland"}, {"refresh", true},
                     {"notes", QJsonArray{L("Mode démo : les mesures sont simulées, rien n'est modifié.")}}};
    QJsonObject custom;
    if (const PerfMode* c = mode("custom")) {
        QJsonObject sys = c->system, sess = c->session;
        const QJsonObject saved = m_demoState.value("custom").toObject();
        for (auto it = saved.begin(); it != saved.end(); ++it) {
            if (sys.contains(it.key())) sys.insert(it.key(), it.value());
            if (sess.contains(it.key())) sess.insert(it.key(), it.value());
        }
        custom = {{"system", sys}, {"session", sess}};
    }
    m_status = {{"active", active},
                {"mode", m_demoState.value("mode")},
                {"reason", m_demoState.value("reason")},
                {"name", m ? m->name : active},
                {"auto", m_demoState.value("auto")},
                {"custom", custom},
                {"capabilities", caps},
                {"recommended", "balanced"},
                {"machine", "laptop"},
                {"metrics", metrics}};
    emit statusChanged();
}

void PerfEngine::run(const QStringList& args, const QString& doneText) {
    if (m_demo) {
        emit message(doneText + " (démo)", true);
        demoStatus();
        return;
    }
    m_busy = true;
    emit busyChanged(true);
    auto* proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc, doneText] {
        const QList<QByteArray> lines = proc->readAllStandardOutput().trimmed().split('\n');
        const QJsonObject res = QJsonDocument::fromJson(lines.value(lines.size() - 1)).object();
        m_busy = false;
        emit busyChanged(false);
        if (res.value("ok").toBool())
            emit message(doneText, true);
        else
            emit message(res.value("error").toString(
                             L("Le mode n'a pas pu être appliqué. Réessayez dans un instant.")),
                         false);
        proc->deleteLater();
        refresh();
    });
    connect(proc, &QProcess::errorOccurred, this, [this, proc](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart) return;
        m_busy = false;
        emit busyChanged(false);
        emit message(L("La commande nebula-perf est introuvable : lancez « Tout mettre à jour » "
                                    "dans la boîte à outils."),
                     false);
        proc->deleteLater();
    });
    proc->start("nebula-perf", args + QStringList{"--json"});
}

void PerfEngine::setMode(const QString& id) {
    const PerfMode* m = mode(id);
    if (!m) return;
    if (m_demo) {
        m_demoState.insert("active", id);
        m_demoState.insert("mode", id);
        m_demoState.insert("reason", "manuel");
    }
    run({"set", id}, L("Mode %1 activé").arg(m->name));
}

void PerfEngine::custom(const QStringList& pairs) {
    if (m_demo) {
        QJsonObject saved = m_demoState.value("custom").toObject();
        for (const QString& p : pairs) {
            const QString k = p.section('=', 0, 0), v = p.section('=', 1);
            bool num = false;
            const double d = v.toDouble(&num);
            saved.insert(k, v == "on" ? QJsonValue(true) : v == "off" ? QJsonValue(false) : num ? QJsonValue(d) : QJsonValue(v));
        }
        m_demoState.insert("custom", saved);
        m_demoState.insert("active", "custom");
        m_demoState.insert("mode", "custom");
    }
    run(QStringList{"custom"} + pairs, L("Profil personnalisé appliqué"));
}

void PerfEngine::autoRules(const QStringList& args) {
    if (m_demo) {
        QJsonObject a = m_demoState.value("auto").toObject();
        for (const QString& p : args) {
            if (p == "on" || p == "off") a.insert("enabled", p == "on");
            const QString k = p.section('=', 0, 0), v = p.section('=', 1);
            if (k == "battery") a.insert("battery_mode", v);
            if (k == "ac") a.insert("ac_mode", v);
            if (k == "low") a.insert("low_threshold", v.toInt());
            if (k == "games") a.insert("games", v == "on");
        }
        m_demoState.insert("auto", a);
    }
    run(QStringList{"auto"} + args, L("Bascules automatiques mises à jour"));
}

void PerfEngine::reset() {
    if (m_demo) {
        m_demoState.insert("active", "balanced");
        m_demoState.insert("mode", "balanced");
        m_demoState.remove("custom");
    }
    run({"reset"}, L("Réglages de performance d'origine rétablis"));
}

QString PerfEngine::explain(const PerfMode& m) {
    QStringList parts;
    const QString cpu = m.system.value("cpu").toString();
    parts << (cpu == "power-saver" ? L("Processeur économe") : cpu == "performance" ? L("Processeur à pleine puissance")
                                                                                  : L("Processeur équilibré"));
    if (!m.system.value("turbo").toBool(true)) parts << L("turbo coupé");
    const QString fx = m.session.value("effects").toString();
    parts << (fx == "none" ? "aucun effet visuel" : fx == "light" ? L("sans flou ni transparence")
              : fx == "max" ? L("tous les effets au maximum") : L("vos effets visuels"));
    const QJsonValue anim = m.session.value("animation");
    if (anim.isString()) parts << L("vos animations");
    else parts << (anim.toDouble() == 0 ? L("animations instantanées") : anim.toDouble() < 1 ? "animations rapides"
                                                                                          : "animations fluides");
    parts << (m.session.value("refresh").toString() == "60" ? L("écran à 60 Hz") : L("fréquence native de l'écran"));
    if (!m.session.value("indexing").toBool(true)) parts << L("tâches de fond en pause");
    return parts.join(QStringLiteral(" · "));
}

// ─────────────────────────────────────────────────────────────── carte d'un palier
void GaugeBar::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal w = (width() - 4 * 3) / 5.0;
    for (int i = 0; i < 5; ++i) {
        p.setPen(Qt::NoPen);
        p.setBrush(i < m_value ? m_color : QColor(255, 255, 255, 30));
        p.drawRoundedRect(QRectF(i * (w + 3), 0, w, height()), 3, 3);
    }
}

ModeCard::ModeCard(const PerfMode& mode, bool compact) : m_id(mode.id), m_color(mode.color) {
    setFocusPolicy(Qt::StrongFocus);
    setFixedWidth(compact ? 200 : 228);
    setToolTip(mode.description);
    setAccessibleName(mode.name + " — " + mode.subtitle);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(16, 16, 16, 16);
    v->setSpacing(8);
    auto* top = new QHBoxLayout;
    auto* tile = new QLabel;
    tile->setPixmap(gradientTile(38, mode.color, QColor(mode.color).darker(150).name(), mode.icon));
    top->addWidget(tile);
    top->addStretch(1);
    m_badge = makeLabel("Recommandé", "chip");
    m_badge->setVisible(false);
    top->addWidget(m_badge, 0, Qt::AlignTop);
    v->addLayout(top);
    v->addWidget(makeLabel(mode.name, "cardTitle"));
    v->addWidget(makeLabel(mode.subtitle, "cardText"));
    if (!compact) {
        auto* grid = new QGridLayout;
        grid->setHorizontalSpacing(10);
        grid->setVerticalSpacing(5);
        const QList<QPair<QString, int>> rows = {
            {"Consommation", mode.power}, {"Fluidité", mode.fluidity}, {"Effets", mode.effects}};
        for (int i = 0; i < rows.size(); ++i) {
            grid->addWidget(makeLabel(rows[i].first, "small"), i, 0);
            grid->addWidget(new GaugeBar(rows[i].second, QColor(mode.color)), i, 1, Qt::AlignVCenter);
        }
        v->addLayout(grid);
    }
    restyle();
}

void ModeCard::setSelected(bool on) {
    if (m_selected == on) return;
    m_selected = on;
    restyle();
}

void ModeCard::setRecommended(bool on) { m_badge->setVisible(on); }

void ModeCard::restyle() {
    const QColor c(m_color);
    const QString border = m_selected ? L("2px solid %1").arg(c.name())
                           : hasFocus() ? QStringLiteral("2px solid rgba(255,255,255,0.55)")
                                        : QStringLiteral("1px solid rgba(255,255,255,0.08)");
    const QString bg = m_selected ? QStringLiteral("rgba(%1,%2,%3,0.20)").arg(c.red()).arg(c.green()).arg(c.blue())
                                  : QStringLiteral("rgba(24,26,52,0.58)");
    setStyleSheet(QStringLiteral("ModeCard { background: %1; border: %2; border-radius: 18px; }").arg(bg, border));
}

void ModeCard::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Return || e->key() == Qt::Key_Enter || e->key() == Qt::Key_Space) {
        emit clicked();
        return;
    }
    ClickableFrame::keyPressEvent(e);
}

void ModeCard::focusInEvent(QFocusEvent* e) {
    restyle();
    ClickableFrame::focusInEvent(e);
}

void ModeCard::focusOutEvent(QFocusEvent* e) {
    restyle();
    ClickableFrame::focusOutEvent(e);
}

// ─────────────────────────────────────────────────────────────── page
static QList<QPair<QVariant, QString>> modeChoices(PerfEngine* e) {
    QList<QPair<QVariant, QString>> out;
    for (const PerfMode& m : e->modes()) out.append({m.id, m.name});
    return out;
}

QWidget* PerformancePage::metricTile(const QString& key, const QString& title, const QString& icon, const QString& c1,
                                     const QString& c2) {
    auto* f = new QFrame;
    f->setObjectName("card");
    f->setMinimumWidth(150);
    auto* v = new QVBoxLayout(f);
    v->setContentsMargins(14, 12, 14, 12);
    v->setSpacing(4);
    auto* h = new QHBoxLayout;
    h->setSpacing(8);
    auto* tile = new QLabel;
    tile->setPixmap(gradientTile(22, c1, c2, icon));
    h->addWidget(tile);
    h->addWidget(makeLabel(title, "small"), 1);
    v->addLayout(h);
    QLabel* value = makeLabel("—", "h2");
    value->setAccessibleName(title);
    v->addWidget(value);
    auto* bar = new QProgressBar;
    bar->setRange(0, 100);
    bar->setTextVisible(false);
    bar->setFixedHeight(6);
    v->addWidget(bar);
    QLabel* hint = makeLabel(QString(), "small", true);
    v->addWidget(hint);
    m_metricValues.insert(key, value);
    m_metricBars.insert(key, bar);
    m_metricHints.insert(key, hint);
    return f;
}

PerformancePage::PerformancePage(MainWindow* win) : m_win(win) {
    m_engine = win->perfEngine();  // moteur partagé avec la barre du haut et le menu
    header(L("Performance & Batterie"),
           L("Choisissez en un clic l'équilibre entre autonomie, fluidité et effets visuels. "
           "Tout s'applique immédiatement, sans redémarrer, et reste choisi au prochain démarrage."));

    // ── mode actif + mesures en direct ─────────────────────────────
    auto* hero = new QFrame;
    hero->setObjectName("panel");
    auto* hh = new QHBoxLayout(hero);
    hh->setContentsMargins(24, 20, 24, 20);
    hh->setSpacing(24);
    auto* left = new QVBoxLayout;
    left->setSpacing(6);
    left->addWidget(makeLabel(L("Mode actif"), "small"));
    m_activeTitle = makeLabel("—", "h1");
    left->addWidget(m_activeTitle);
    m_activeReason = makeLabel(QString(), "muted", true);
    left->addWidget(m_activeReason);
    m_explain = makeLabel(QString(), "small", true);
    m_explain->setMaximumWidth(360);
    left->addWidget(m_explain);
    left->addStretch(1);
    hh->addLayout(left, 2);
    auto* grid = new QGridLayout;
    grid->setSpacing(10);
    grid->addWidget(metricTile("power", "Consommation", "zap", "#f59e0b", "#ef4444"), 0, 0);
    grid->addWidget(metricTile("battery", "Autonomie", "battery", "#22c55e", "#14b8a6"), 0, 1);
    grid->addWidget(metricTile("effects", L("Effets visuels"), "sparkles", "#ec4899", "#8b5cf6"), 0, 2);
    grid->addWidget(metricTile("cpu", "Processeur", "cpu", "#6366f1", "#22d3ee"), 1, 0);
    grid->addWidget(metricTile("gpu", L("Carte graphique"), "monitor", "#0ea5e9", "#8b5cf6"), 1, 1);
    grid->addWidget(metricTile("ram", "Mémoire", "layers", "#a855f7", "#ec4899"), 1, 2);
    hh->addLayout(grid, 3);
    lay->addWidget(hero);

    // ── paliers ────────────────────────────────────────────────────
    section(L("Choisissez votre mode"), L("Du plus économe au plus beau. Survolez une carte pour le détail."));
    auto* flow = new FlowWidget(14);
    for (const PerfMode& m : m_engine->modes()) {
        auto* card = new ModeCard(m);
        connect(card, &ClickableFrame::clicked, this, [this, id = m.id] {
            if (!m_engine->busy()) m_engine->setMode(id);
        });
        m_cards.insert(m.id, card);
        flow->add(card);
    }
    lay->addWidget(flow);

    m_notesBox = new QFrame;
    m_notesBox->setObjectName("panel");
    auto* nh = new QHBoxLayout(m_notesBox);
    nh->setContentsMargins(20, 14, 20, 14);
    auto* info = new QLabel;
    info->setPixmap(gradientTile(28, "#64748b", "#0ea5e9", "info"));
    nh->addWidget(info, 0, Qt::AlignTop);
    m_notes = makeLabel(QString(), "muted", true);
    nh->addWidget(m_notes, 1);
    m_notesBox->hide();
    lay->addWidget(m_notesBox);

    // ── bascules automatiques ──────────────────────────────────────
    auto* c = new SettingsCard(L("Bascules automatiques"), L("Nébula change de mode tout seul, puis revient"), "refresh",
                               "#22c55e", "#0ea5e9");
    auto autoToggle = [this](const QString& key, const QString& arg) {
        auto* t = new ToggleSwitch(false);
        connect(t, &ToggleSwitch::toggled, this, [this, arg](bool on) {
            if (!m_updating) m_engine->autoRules({arg.isEmpty() ? (on ? "on" : "off") : arg + (on ? "=on" : "=off")});
        });
        QPointer<ToggleSwitch> g(t);
        m_syncers.insert("auto." + key, [g, key](const QJsonObject& a) {
            if (g && g->isChecked() != a.value(key).toBool()) g->setChecked(a.value(key).toBool());
        });
        return t;
    };
    auto autoSeg = [this](const QString& key, const QString& arg) {
        auto* s = new Segmented(modeChoices(m_engine), QString());
        connect(s, &Segmented::changed, this, [this, arg](const QVariant& v) {
            if (!m_updating) m_engine->autoRules({arg + "=" + v.toString()});
        });
        QPointer<Segmented> g(s);
        m_syncers.insert("auto." + key, [g, key](const QJsonObject& a) {
            if (g) g->setValue(a.value(key).toString());
        });
        return s;
    };
    QWidget* autoOn = autoToggle("enabled", QString());
    c->row(L("Changer de mode automatiquement"), L("Selon que le PC est branché ou sur batterie"), autoOn);
    m_syncers.insert("auto.enabled.caps", [autoOn](const QJsonObject& st) {
        const bool battery = st.value("capabilities").toObject().value("battery").toBool();
        autoOn->setEnabled(battery);
        autoOn->setToolTip(battery ? QString() : L("Votre PC n'a pas de batterie : rien à basculer."));
    });
    c->row(L("Sur batterie"), L("Le mode utilisé quand le PC est débranché"), autoSeg("battery_mode", "battery"));
    c->row(L("Sur secteur"), L("Le mode utilisé quand le PC est branché"), autoSeg("ac_mode", "ac"));
    auto* low = new QWidget;
    auto* lh = new QHBoxLayout(low);
    lh->setContentsMargins(0, 0, 0, 0);
    auto* slider = new QSlider(Qt::Horizontal);
    slider->setRange(5, 50);
    slider->setFixedWidth(220);
    QLabel* lowVal = makeLabel(QString(), "small");
    lowVal->setMinimumWidth(48);
    connect(slider, &QSlider::valueChanged, lowVal, [lowVal](int v) { lowVal->setText(QStringLiteral("%1 %").arg(v)); });
    connect(slider, &QSlider::sliderReleased, this, [this, slider] {
        m_engine->autoRules({QStringLiteral("low=%1").arg(slider->value())});
    });
    lh->addWidget(slider);
    lh->addWidget(lowVal);
    QPointer<QSlider> sg(slider);
    m_syncers.insert("auto.low_threshold", [sg](const QJsonObject& a) {
        if (sg && !sg->isSliderDown()) sg->setValue(a.value("low_threshold").toInt(20));
    });
    c->row(L("Batterie faible"), L("Sous ce niveau, passage en Ultra Éco pour tenir plus longtemps"), low);
    c->row(L("Pendant les jeux"), L("Performance pendant un jeu (Steam, Lutris, Heroic…), puis retour au mode d'avant"),
           autoToggle("games", "games"));
    lay->addWidget(c);

    // ── réglages avancés (profil personnalisé) ─────────────────────
    m_advancedBtn = makeButton(L("Réglages avancés : profil personnalisé  ▾"), "ghost", "wrench", "#e6e8f5");
    m_advancedBtn->setCheckable(true);
    auto* advRow = new QHBoxLayout;
    advRow->addWidget(m_advancedBtn);
    advRow->addStretch(1);
    lay->addLayout(advRow);
    auto* adv = new SettingsCard(L("Profil personnalisé"), L("Chaque réglage modifié active le mode Personnalisé"),
                                 "wrench", "#64748b", "#8b5cf6");
    m_advanced = adv;
    m_advanced->setProperty("expander", QVariant::fromValue<QObject*>(m_advancedBtn));  // la recherche peut déplier
    m_advanced->hide();
    connect(m_advancedBtn, &QPushButton::toggled, this, [this](bool on) {
        m_advanced->setVisible(on);
        m_advancedBtn->setText(on ? L("Masquer les réglages avancés  ▴")
                                  : L("Réglages avancés : profil personnalisé  ▾"));
    });
    auto customSeg = [this](const QString& part, const QString& key, const QList<QPair<QVariant, QString>>& options) {
        auto* s = new Segmented(options, QString());
        connect(s, &Segmented::changed, this, [this, key](const QVariant& v) {
            if (!m_updating) m_engine->custom({key + "=" + v.toString()});
        });
        QPointer<Segmented> g(s);
        m_syncers.insert("custom." + key, [g, part, key](const QJsonObject& custom) {
            if (!g) return;
            const QJsonValue v = custom.value(part).toObject().value(key);
            g->setValue(v.isDouble() ? QVariant(QString::number(v.toDouble())) : QVariant(v.toString()));
        });
        return s;
    };
    auto customToggle = [this](const QString& part, const QString& key) {
        auto* t = new ToggleSwitch(false);
        connect(t, &ToggleSwitch::toggled, this, [this, key](bool on) {
            if (!m_updating) m_engine->custom({key + (on ? "=on" : "=off")});
        });
        QPointer<ToggleSwitch> g(t);
        m_syncers.insert("custom." + key, [g, part, key](const QJsonObject& custom) {
            const bool on = custom.value(part).toObject().value(key).toBool();
            if (g && g->isChecked() != on) g->setChecked(on);
        });
        return t;
    };
    adv->row("Processeur", L("Économie : moins de chaleur et de bruit. Performance : réactivité maximale"),
             customSeg("system", "cpu", {{"power-saver", "Économie"}, {"balanced", "Équilibré"}, {"performance", "Performance"}}));
    adv->row("Turbo", L("Fréquences maximales du processeur quand il en a besoin (chauffe davantage)"),
             customToggle("system", "turbo"));
    adv->row(L("Carte graphique"), L("Économie : moins de consommation, moins de FPS"),
             customSeg("system", "gpu", {{"low", "Économie"}, {"auto", "Automatique"}, {"high", "Maximum"}}));
    adv->row(L("Effets visuels"), L("Réduit les effets de flou pour gagner en fluidité et en batterie"),
             customSeg("session", "effects", {{"none", "Aucun"}, {"light", "Légers"}, {"user", L("Les vôtres")}, {"max", "Maximum"}}));
    adv->row("Animations", L("Ouverture, réduction et changement de bureau"),
             customSeg("session", "animation", {{"0", "Instantanées"}, {"0.5", "Rapides"}, {"user", L("Les vôtres")}, {"1", "Fluides"}}));
    adv->row(L("Fréquence de l'écran"), L("60 Hz consomme moins ; la fréquence native est plus fluide"),
             customSeg("session", "refresh", {{"60", "60 Hz"}, {"max", "Maximum"}}));
    adv->row(L("Ombres des fenêtres"), {},
             customSeg("session", "shadows", {{"none", "Aucune"}, {"small", "Petites"}, {"user", L("Les vôtres")}, {"large", "Grandes"}}));
    adv->row(L("Indexation des fichiers"), L("La recherche de fichiers ; en pause, le disque et le processeur se reposent"),
             customToggle("session", "indexing"));
    adv->row(L("Économie PCIe"), L("Met en veille les liaisons des cartes et SSD inutilisées"),
             customSeg("system", "aspm", {{"powersupersave", "Maximale"}, {"powersave", "Économie"}, {"default", "Auto"},
                                          {"performance", "Désactivée"}}));
    adv->row(L("Disques SATA"), {},
             customSeg("system", "disk", {{"med_power_with_dipm", "Économie"}, {"max_performance", "Performance"}}));
    lay->addWidget(m_advanced);

    // ── rétablir ───────────────────────────────────────────────────
    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(8);
    QPushButton* reset = makeButton(L("Rétablir les réglages par défaut"), "danger", "history", "#e6e8f5");
    connect(reset, &QPushButton::clicked, this, [this] {
        if (askConfirm(this, L("Rétablir les réglages par défaut ?"),
                       L("Le mode Équilibré et les bascules automatiques d'origine seront rétablis. "
                       "Votre profil personnalisé sera effacé."),
                       "Rétablir"))
            m_engine->reset();
    });
    QPushButton* monitor = makeButton(L("Gestionnaire des tâches"), "ghost", "activity", "#e6e8f5");
    connect(monitor, &QPushButton::clicked, this, [this] {
        if (!m_engine->demo()) session::launch(session::taskManager());  // Plasma, Mission Center ou btop
    });
    QPushButton* wizard = makeButton(L("Assistant de démarrage"), "ghost", "sparkles", "#e6e8f5");
    wizard->setToolTip(L("Les 3 questions du premier démarrage : type de PC, mode, bascules automatiques"));
    connect(wizard, &QPushButton::clicked, this, [] {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--welcome"});
    });
    bottom->addWidget(reset);
    bottom->addWidget(monitor);
    bottom->addWidget(wizard);
    bottom->addStretch(1);
    lay->addLayout(bottom);
    lay->addStretch(1);

    connect(m_engine, &PerfEngine::statusChanged, this, [this] { update(); });
    connect(m_engine, &PerfEngine::message, this, [this](const QString& text, bool ok) {
        m_win->toast()->showMessage(text, ok, ok ? "zap" : "info");
    });
    connect(m_engine, &PerfEngine::busyChanged, this, [this](bool busy) {
        if (busy) m_activeReason->setText(L("Application du mode…"));
        for (ModeCard* card : m_cards) card->setEnabled(!busy);
    });
    update();
}

void PerformancePage::showEvent(QShowEvent* e) {
    m_engine->setPolling(true);
    ScrollPage::showEvent(e);
}

void PerformancePage::hideEvent(QHideEvent* e) {
    m_engine->setPolling(false);
    ScrollPage::hideEvent(e);
}

void PerformancePage::update() {
    const QJsonObject st = m_engine->status();
    if (st.isEmpty()) return;
    m_updating = true;
    const QString active = st.value("active").toString();
    const PerfMode* m = m_engine->mode(active);
    m_activeTitle->setText(m ? m->name : active);
    const QString reason = st.value("reason").toString();
    static const QHash<QString, QString> reasons = {
        {"manuel", L("Choisi par vous")},
        {"batterie", L("Automatique : PC sur batterie")},
        {"batterie faible", L("Automatique : batterie faible")},
        {"secteur", L("Automatique : PC branché")},
        {"jeu", L("Automatique : un jeu est lancé")}};
    m_activeReason->setText(reasons.value(reason, reason));
    if (m) {
        PerfMode shown = *m;
        if (active == "custom") {
            const QJsonObject custom = st.value("custom").toObject();
            shown.system = custom.value("system").toObject();
            shown.session = custom.value("session").toObject();
        }
        m_explain->setText(m->description + "\n" + PerfEngine::explain(shown));
    }
    const QString rec = st.value("recommended").toString();
    for (auto it = m_cards.begin(); it != m_cards.end(); ++it) {
        it.value()->setSelected(it.key() == active);
        it.value()->setRecommended(it.key() == rec);
    }

    const QJsonObject mt = st.value("metrics").toObject();
    auto pct = [this, &mt](const QString& key) {
        const QJsonValue v = mt.value(key);
        if (v.isNull() || v.isUndefined()) {
            m_metricValues[key]->setText("—");
            m_metricBars[key]->setValue(0);
            m_metricHints[key]->setText(key == "gpu" ? L("Mesure non disponible pour cette carte")
                                                     : QString());
        } else {
            m_metricValues[key]->setText(QStringLiteral("%1 %").arg(qRound(v.toDouble())));
            m_metricBars[key]->setValue(qRound(v.toDouble()));
            m_metricHints[key]->setText(QString());
        }
    };
    pct("cpu");
    pct("gpu");
    pct("ram");
    const bool battery = mt.value("battery").toBool();
    const QJsonValue watts = mt.value("power_w");
    if (watts.isDouble()) {
        m_metricValues["power"]->setText(L("%1 W").arg(QLocale(QLocale::French).toString(watts.toDouble(), 'f', 1)));
        m_metricBars["power"]->setValue(qMin(100, qRound(watts.toDouble() * 2.5)));
        m_metricHints["power"]->setText(L("Mesurée par la batterie"));
    } else {
        m_metricValues["power"]->setText("—");
        m_metricBars["power"]->setValue(0);
        m_metricHints["power"]->setText(battery ? L("Branché : mesure indisponible")
                                                : L("Mesurable seulement sur batterie"));
    }
    if (!battery) {
        m_metricValues["battery"]->setText("Secteur");
        m_metricBars["battery"]->setValue(100);
        m_metricHints["battery"]->setText(L("PC fixe, sans batterie"));
    } else {
        const int percent = mt.value("percent").toInt();
        const int minutes = mt.value("remaining_min").toInt();
        m_metricValues["battery"]->setText(minutes > 0 ? L("%1 h %2").arg(minutes / 60).arg(minutes % 60, 2, 10, QChar('0'))
                                                       : QStringLiteral("%1 %").arg(percent));
        m_metricBars["battery"]->setValue(percent);
        m_metricHints["battery"]->setText(mt.value("ac").toBool() ? L("%1 % · branché").arg(percent)
                                                                   : L("%1 % · sur batterie").arg(percent));
    }
    const QString fx = m ? (active == "custom" ? st.value("custom").toObject().value("session").toObject().value("effects").toString()
                                               : m->session.value("effects").toString())
                         : QString();
    static const QHash<QString, QPair<QString, int>> fxText = {
        {"none", {"Aucun", 5}}, {"light", {"Légers", 35}}, {"user", {L("Les vôtres"), 70}}, {"max", {"Maximum", 100}}};
    m_metricValues["effects"]->setText(fxText.value(fx, {"—", 0}).first);
    m_metricBars["effects"]->setValue(fxText.value(fx, {"—", 0}).second);
    m_metricHints["effects"]->setText(L("Flou, transparence, ombres"));

    QStringList notes;
    for (const QJsonValue& n : st.value("capabilities").toObject().value("notes").toArray()) notes << n.toString();
    m_notes->setText(notes.join("\n"));
    m_notesBox->setVisible(!notes.isEmpty());

    const QJsonObject autoRules = st.value("auto").toObject();
    const QJsonObject custom = st.value("custom").toObject();
    for (auto it = m_syncers.begin(); it != m_syncers.end(); ++it) {
        if (it.key().endsWith(".caps")) it.value()(st);
        else if (it.key().startsWith("auto.")) it.value()(autoRules);
        else it.value()(custom);
    }
    m_updating = false;
}
