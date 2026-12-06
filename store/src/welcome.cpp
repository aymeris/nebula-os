#include "welcome.h"
#include "i18n.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QPushButton>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "backend.h"
#include "customize.h"
#include "data.h"
#include "fx.h"
#include "perf.h"
#include "theme.h"
#include "widgets.h"

namespace {
struct Machine {
    const char *id, *title, *text, *icon, *c1, *c2, *mode;
};
const Machine MACHINES[] = {
    {"laptop", "Portable", "Souvent sur batterie : l'autonomie compte, la fluidité revient sur secteur.", "battery",
     "#22c55e", "#0ea5e9", "balanced"},
    {"desktop", "PC fixe", "Toujours branché : fluidité et beaux effets, sans souci d'autonomie.", "monitor", "#8b5cf6",
     "#ec4899", "balanced"},
    {"modest", "PC modeste ou machine virtuelle", "Peu de mémoire ou matériel ancien : priorité à la réactivité.", "cpu",
     "#f59e0b", "#f97316", "eco"},
};

// Applications proposées à l'étape 4 (identifiants du catalogue ; la bureautique est cochée par défaut)
struct Starter {
    const char *id, *title, *text;
    bool on;
};
const Starter STARTERS[] = {
    {"org.libreoffice.LibreOffice", "LibreOffice", "Bureautique : textes, tableurs et présentations, compatibles Office", true},
    {"org.onlyoffice.desktopeditors", "ONLYOFFICE", "Autre suite bureautique, à l'allure très proche de Microsoft Office", false},
    {"org.mozilla.Thunderbird", "Thunderbird", "Mails, agenda et contacts", false},
    {"org.videolan.VLC", "VLC", "Lit toutes les vidéos et toutes les musiques", false},
};
constexpr int LAST_STEP = 3;

QLabel* title(const QString& text) {
    QLabel* l = makeLabel(text, "h1");
    l->setWordWrap(true);
    return l;
}
}  // namespace

QString WelcomeWizard::markerFile() {
    const QString x = qEnvironmentVariable("XDG_STATE_HOME");
    return (x.isEmpty() ? QDir::homePath() + "/.local/state" : x) + "/nebula/welcome-done";
}

QString WelcomeWizard::starterFile() {
    return QFileInfo(markerFile()).absolutePath() + "/starter-apps.list";
}

QStringList WelcomeWizard::readStarterApps(const QString& file) {
    QStringList ids;
    QFile f(file);
    if (f.size() > 4096 || !f.open(QIODevice::ReadOnly | QIODevice::Text)) return ids;
    for (const QByteArray& raw : f.readAll().split('\n')) {
        const QString id = QString::fromUtf8(raw).trimmed();
        if (isValidAppId(id) && findApp(id) && !ids.contains(id)) ids << id;
    }
    return ids;
}

QStringList WelcomeWizard::starterApps() const {
    QStringList ids;
    for (const Starter& s : STARTERS)
        if (m_starters.value(s.id) && m_starters.value(s.id)->isChecked()) ids << s.id;
    return ids;
}

void WelcomeWizard::saveStarterApps() const {
    const QStringList ids = starterApps();
    if (ids.isEmpty()) {
        QFile::remove(starterFile());
        return;
    }
    QDir().mkpath(QFileInfo(starterFile()).absolutePath());
    QFile f(starterFile());
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) f.write(ids.join('\n').toUtf8() + '\n');
}

bool WelcomeWizard::shouldRun() {
    // session live (clé USB) : l'installateur a son propre accueil
    return !QFileInfo::exists(markerFile()) && !QFileInfo::exists("/run/live/medium");
}

WelcomeWizard::WelcomeWizard(bool demo, QWidget* parent) : QDialog(parent), m_engine(new PerfEngine(demo, this)) {
    setWindowTitle(L("Bienvenue dans Nébula OS"));
    setObjectName("welcome");
    setMinimumSize(860, 600);
    setStyleSheet("#welcome { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #0d0f22, stop:1 #1a1033); }");
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(40, 32, 40, 28);
    root->setSpacing(18);

    m_stepLabel = makeLabel({}, "muted");
    root->addWidget(m_stepLabel);
    m_stack = new QStackedWidget;
    root->addWidget(m_stack, 1);

    // ── 1. type de PC ──
    auto* p1 = new QWidget;
    auto* l1 = new QVBoxLayout(p1);
    l1->setContentsMargins(0, 0, 0, 0);
    l1->setSpacing(10);
    l1->addWidget(title("Quel est votre ordinateur ?"));
    l1->addWidget(makeLabel(L("Nébula choisit pour vous le bon équilibre entre autonomie, fluidité et effets visuels. "
                            "Tout se change plus tard dans « Performance & Batterie »."),
                            "muted", true));
    l1->addSpacing(12);
    auto* row1 = new QHBoxLayout;
    row1->setSpacing(14);
    for (const Machine& m : MACHINES) {
        auto* card = new ClickableFrame;
        card->setObjectName("card");
        card->setFocusPolicy(Qt::StrongFocus);
        card->setAccessibleName(L(m.title));
        card->setAccessibleDescription(L(m.text));
        card->setMinimumHeight(220);
        auto* v = new QVBoxLayout(card);
        v->setContentsMargins(22, 22, 22, 22);
        v->setSpacing(10);
        auto* ic = new QLabel;
        ic->setPixmap(gradientTile(56, m.c1, m.c2, m.icon));
        v->addWidget(ic);
        v->addWidget(makeLabel(m.title, "cardTitle", true));
        v->addWidget(makeLabel(m.text, "muted", true));
        v->addStretch(1);
        const QString id = m.id;
        connect(card, &ClickableFrame::clicked, this, [this, id] { selectMachine(id); });
        row1->addWidget(card, 1);
        m_machines.insert(id, card);
    }
    l1->addLayout(row1);
    l1->addStretch(1);
    m_stack->addWidget(p1);

    // ── 2. mode de départ ──
    auto* p2 = new QWidget;
    auto* l2 = new QVBoxLayout(p2);
    l2->setContentsMargins(0, 0, 0, 0);
    l2->setSpacing(10);
    l2->addWidget(title(L("Votre mode de départ")));
    l2->addWidget(makeLabel(L("Le mode recommandé pour votre PC est déjà choisi. Il s'applique tout de suite, sans redémarrer."),
                            "muted", true));
    l2->addSpacing(8);
    auto* grid = new FlowWidget(12);
    for (const PerfMode& m : m_engine->modes()) {
        if (m.id == "custom") continue;
        auto* card = new ModeCard(m);  // avec les jauges consommation / fluidité / effets
        connect(card, &ClickableFrame::clicked, this, [this, id = m.id] { selectMode(id); });
        grid->add(card);
        m_modes.insert(m.id, card);
    }
    l2->addWidget(grid);
    m_modeExplain = makeLabel({}, "muted", true);
    l2->addWidget(m_modeExplain);
    l2->addStretch(1);
    m_stack->addWidget(p2);

    // ── 3. bascules automatiques ──
    auto* p3 = new QWidget;
    auto* l3 = new QVBoxLayout(p3);
    l3->setContentsMargins(0, 0, 0, 0);
    l3->setSpacing(10);
    l3->addWidget(title(L("Bascules automatiques")));
    l3->addWidget(makeLabel(L("Nébula peut changer de mode tout seul, puis revenir à votre choix."), "muted", true));
    l3->addSpacing(8);
    auto* card = new SettingsCard("Quand changer de mode ?", {}, "refresh", "#22c55e", "#0ea5e9");
    m_auto = new ToggleSwitch(true);
    m_auto->setAccessibleName(L("Changer de mode selon la batterie"));
    card->row(L("Selon la batterie"), L("Éco sur batterie, votre mode sur secteur, Ultra Éco sous 20 %"), m_auto);
    m_games = new ToggleSwitch(true);
    m_games->setAccessibleName(L("Mode Performance pendant les jeux"));
    card->row(L("Pendant les jeux"), L("Performance le temps d'une partie (Steam, GameMode), puis retour"), m_games);
    l3->addWidget(card);
    m_autoNote = makeLabel({}, "muted", true);
    l3->addWidget(m_autoNote);
    m_summary = makeLabel({}, "muted", true);
    m_summary->setStyleSheet("font-size: 14px; color: #c8cbe1;");
    l3->addWidget(m_summary);
    l3->addStretch(1);
    m_stack->addWidget(p3);
    connect(m_auto, &QAbstractButton::toggled, this, [this] { updateSummary(); });
    connect(m_games, &QAbstractButton::toggled, this, [this] { updateSummary(); });

    // ── 4. applications de départ ──
    auto* p4 = new QWidget;
    auto* l4 = new QVBoxLayout(p4);
    l4->setContentsMargins(0, 0, 0, 0);
    l4->setSpacing(10);
    l4->addWidget(title(L("Vos applications de départ")));
    l4->addWidget(makeLabel(L("Cochez ce que vous voulez trouver tout de suite. Le store les installe en arrière-plan ; "
                              "vous pourrez retirer chacune d'un seul clic."),
                            "muted", true));
    l4->addSpacing(8);
    auto* apps = new SettingsCard(L("Applications de départ"), {}, "file", "#10b981", "#0ea5e9");
    for (const Starter& s : STARTERS) {
        auto* sw = new ToggleSwitch(s.on);
        sw->setAccessibleName(L("Installer %1").arg(s.title));
        apps->row(s.title, L(s.text), sw);
        m_starters.insert(s.id, sw);
    }
    l4->addWidget(apps);
    l4->addWidget(makeLabel(L("Le navigateur Firefox est déjà installé. Plus de 200 autres applications vous attendent dans le store."),
                            "muted", true));
    l4->addStretch(1);
    m_stack->addWidget(p4);

    // ── navigation ──
    auto* nav = new QHBoxLayout;
    nav->setSpacing(10);
    QPushButton* later = makeButton(L("Plus tard"), "ghost");
    later->setToolTip(L("L'assistant se relance depuis « Performance & Batterie »"));
    connect(later, &QPushButton::clicked, this, &QDialog::reject);
    m_back = makeButton("Retour", "ghost", "arrow-left", "#e6e8f5");
    connect(m_back, &QPushButton::clicked, this, [this] { setStep(m_step - 1); });
    m_next = makeButton("Suivant", "primary");
    m_next->setDefault(true);  // Entrée = étape suivante
    connect(m_next, &QPushButton::clicked, this, [this] {
        if (m_step < LAST_STEP) setStep(m_step + 1);
        else finish();
    });
    nav->addWidget(later);
    nav->addStretch(1);
    nav->addWidget(m_back);
    nav->addWidget(m_next);
    root->addLayout(nav);

    // erreur expliquée (autorisation refusée…) : l'assistant reste ouvert pour réessayer
    connect(m_engine, &PerfEngine::message, this, [this](const QString& text, bool ok) {
        if (ok) return;
        m_failed = true;
        m_autoNote->setText(text);
    });

    // préréglages d'après le matériel détecté
    const QJsonObject st = m_engine->status();
    const QString machine = st.value("machine").toString();
    selectMachine(machine == "modest" || machine == "desktop" ? machine : "laptop");
    if (m_modes.contains(st.value("recommended").toString())) selectMode(st.value("recommended").toString());
    for (auto it = m_modes.begin(); it != m_modes.end(); ++it) it.value()->setRecommended(it.key() == m_mode);
    setStep(0);
}

void WelcomeWizard::selectMachine(const QString& id) {
    m_machine = id;
    for (auto it = m_machines.begin(); it != m_machines.end(); ++it)
        it.value()->setStyleSheet(it.key() == id ? QStringLiteral("#card { border: 2px solid %1; background: %2; }")
                                                       .arg(Accent::primary(), rgba(Accent::primary(), 0.16))
                                                 : QString());
    for (const Machine& m : MACHINES)
        if (id == m.id) selectMode(m.mode);
    const bool battery = m_engine->status().value("capabilities").toObject().value("battery").toBool();
    m_auto->setEnabled(battery);
    m_auto->setChecked(battery && id == "laptop");
    m_autoNote->setText(battery ? QString() : L("Pas de batterie détectée : la bascule secteur / batterie ne sert pas ici."));
    updateSummary();
}

void WelcomeWizard::selectMode(const QString& id) {
    if (!m_modes.contains(id)) return;
    m_mode = id;
    for (auto it = m_modes.begin(); it != m_modes.end(); ++it) it.value()->setSelected(it.key() == id);
    if (const PerfMode* m = m_engine->mode(id)) m_modeExplain->setText(m->description + "\n" + PerfEngine::explain(*m));
    updateSummary();
}

void WelcomeWizard::updateSummary() {
    auto name = [this](const QString& id) {
        const PerfMode* m = m_engine->mode(id);
        return m ? m->name : id;
    };
    QStringList lines;
    if (m_auto->isChecked())
        lines << L("Sur secteur : ") + name(m_mode) << L("Sur batterie : ") + name("eco") << L("Sous 20 % : ") + name("ultra-eco");
    else
        lines << L("Toujours : ") + name(m_mode);
    if (m_games->isChecked()) lines << L("Pendant un jeu : ") + name("performance");
    m_summary->setText("✓ " + lines.join("\n✓ "));
}

void WelcomeWizard::setStep(int step) {
    m_step = qBound(0, step, LAST_STEP);
    m_stack->setCurrentIndex(m_step);
    m_stepLabel->setText(L("Étape %1 sur %2").arg(m_step + 1).arg(LAST_STEP + 1));
    m_back->setVisible(m_step > 0);
    m_next->setText(m_step == LAST_STEP ? "Terminer" : "Suivant");
    // focus clavier sur le choix de l'étape
    if (m_step == 0 && m_machines.value(m_machine)) m_machines.value(m_machine)->setFocus();
    if (m_step == 1 && m_modes.value(m_mode)) m_modes.value(m_mode)->setFocus();
    if (m_step >= 2) m_next->setFocus();
}

// Exécute les commandes l'une après l'autre (chaque nebula-perf attend la fin du précédent).
void WelcomeWizard::chain(QList<std::function<void()>> steps) {
    if (m_failed) {
        m_failed = false;
        m_next->setEnabled(true);
        m_next->setText("Réessayer");
        return;
    }
    if (steps.isEmpty()) {
        QDir().mkpath(QFileInfo(markerFile()).absolutePath());
        QFile f(markerFile());
        if (f.open(QIODevice::WriteOnly)) f.write("1\n");
        // applications de départ : le store s'ouvre et les installe (liste lue puis effacée)
        if (!m_engine->demo() && QFileInfo::exists(starterFile()))
            QProcess::startDetached(QCoreApplication::applicationFilePath(), {"--page", "installed"});
        accept();
        return;
    }
    const std::function<void()> first = steps.takeFirst();
    if (m_engine->demo()) {
        first();
        chain(steps);
        return;
    }
    auto* conn = new QMetaObject::Connection;
    *conn = connect(m_engine, &PerfEngine::busyChanged, this, [this, conn, steps](bool busy) {
        if (busy) return;
        disconnect(*conn);
        delete conn;
        chain(steps);
    });
    first();
}

void WelcomeWizard::finish() {
    m_next->setEnabled(false);
    m_next->setText("Application…");
    saveStarterApps();
    const bool autoOn = m_auto->isChecked();
    const QString games = m_games->isChecked() ? "games=on" : "games=off";
    if (autoOn)  // le mode choisi devient celui du secteur ; la règle applique le bon mode tout de suite
        chain({[this, games] { m_engine->autoRules({"on", "ac=" + m_mode, "battery=eco", games}); }});
    else
        chain({[this, games] { m_engine->autoRules({"off", games}); }, [this] { m_engine->setMode(m_mode); }});
}
