// Modes de performance (façon paliers de qualité) : moteur et page « Performance & Batterie ».
// Le moteur (perfcore, C++ sans interface) est séparé de l'interface : l'état et les mesures
// sont lus directement, les changements passent par la commande nebula-perf (verrou, outil root
// via pkexec). Profils : /usr/share/nebula/perf-modes.json. En mode démo, tout est simulé.
#pragma once
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <functional>

#include "perfcore.h"
#include "widgets.h"

class MainWindow;
class QProcess;
class QTimer;
class Segmented;
class ToggleSwitch;
class QSlider;
class QProgressBar;

struct PerfMode {
    QString id, name, subtitle, description, icon, color;
    int power = 0, fluidity = 0, effects = 0;  // jauges 0 à 5
    QJsonObject system, session;
};

class PerfEngine : public QObject {
    Q_OBJECT
public:
    explicit PerfEngine(bool demo, QObject* parent = nullptr);
    bool demo() const { return m_demo; }
    bool busy() const { return m_busy; }
    const QList<PerfMode>& modes() const { return m_modes; }  // 5 paliers + « custom »
    const PerfMode* mode(const QString& id) const;
    const QJsonObject& status() const { return m_status; }
    QString active() const { return m_status.value("active").toString(); }

    void refresh();
    void setPolling(bool on);
    void setMode(const QString& id);
    void custom(const QStringList& pairs);
    void autoRules(const QStringList& args);
    void reset();

    static QString modesFile();
    // Explication en langage courant de ce que fait un mode (« Processeur économe · Sans flou … »).
    static QString explain(const PerfMode& m);

signals:
    void statusChanged();
    void busyChanged(bool busy);
    void message(const QString& text, bool ok);

private:
    void load();
    void run(const QStringList& args, const QString& doneText);
    void demoStatus();

    bool m_demo;
    bool m_busy = false;
    QList<PerfMode> m_modes;
    QJsonObject m_status;
    QTimer* m_poll;
    perf::Env m_env;
    perf::Database m_db;
    perf::CpuMeter m_cpu;
    QJsonObject m_caps;
    QJsonObject m_demoState;
};

// Jauge à 5 segments (consommation, fluidité, effets).
class GaugeBar : public QWidget {
public:
    GaugeBar(int value, const QColor& color) : m_value(value), m_color(color) { setFixedSize(84, 8); }
    void setValue(int v, const QColor& color) {
        m_value = v;
        m_color = color;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    int m_value;
    QColor m_color;
};

// Carte d'un palier : icône, nom, trois jauges (consommation, fluidité, effets).
class ModeCard : public ClickableFrame {
public:
    ModeCard(const PerfMode& mode, bool compact = false);
    void setSelected(bool on);
    void setRecommended(bool on);
    QString id() const { return m_id; }

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void focusInEvent(QFocusEvent* e) override;
    void focusOutEvent(QFocusEvent* e) override;

private:
    void restyle();
    QString m_id, m_color;
    bool m_selected = false;
    QLabel* m_badge;
};

class PerformancePage : public ScrollPage {
public:
    explicit PerformancePage(MainWindow* win);

protected:
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;

private:
    void update();
    QWidget* metricTile(const QString& key, const QString& title, const QString& icon, const QString& c1,
                        const QString& c2);

    MainWindow* m_win;
    PerfEngine* m_engine;
    bool m_updating = false;
    QHash<QString, ModeCard*> m_cards;
    QHash<QString, QLabel*> m_metricValues, m_metricHints;
    QHash<QString, QProgressBar*> m_metricBars;
    QLabel *m_activeTitle, *m_activeReason, *m_explain, *m_notes;
    QWidget* m_notesBox;
    QHash<QString, std::function<void(const QJsonObject&)>> m_syncers;
    QWidget* m_advanced;
    QPushButton* m_advancedBtn;
};
