// Réglages rapides dans la barre des tâches (nebula-store --tray) : icône du mode actif et,
// d'un clic, un panneau avec le choix du palier, ses jauges, les mesures, et les bascules
// Wi-Fi, Bluetooth, son, luminosité, mode nuit et mode performance.
#pragma once
#include <QFrame>
#include <QHash>
#include <QSystemTrayIcon>
#include <functional>

class Desktop;
class GaugeBar;
class PerfEngine;
class QLabel;
class QMenu;
class QSlider;
class QTimer;
class QToolButton;

class QuickPanel : public QFrame {
    Q_OBJECT
public:
    QuickPanel(PerfEngine* engine, Desktop* desktop);
    void popupAt(const QPoint& near);

signals:
    void openSettings();

protected:
    void keyPressEvent(QKeyEvent* e) override;
    void changeEvent(QEvent* e) override;
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;

private:
    struct Tile {
        QToolButton* button;
        QString label;
    };
    QWidget* makeTile(const QString& key, const QString& icon, const QString& label, std::function<void()> onClick);
    void setTile(const QString& key, bool on, const QString& sub, bool available = true);
    void updateMode();
    void readSystem();
    void run(const QStringList& cmd, std::function<void(bool, const QString&)> done = {});

    PerfEngine* m_engine;
    Desktop* m_desktop;
    bool m_demo;
    QHash<QString, Tile> m_tiles;
    QHash<QString, bool> m_state;
    QHash<QString, QToolButton*> m_modeButtons;
    QLabel *m_icon, *m_title, *m_reason, *m_metrics;
    GaugeBar *m_power, *m_fluid, *m_effects;
    QSlider *m_volume, *m_brightness;
    QLabel* m_brightnessHint;
    QString m_previousMode = QStringLiteral("balanced");
};

class QuickSettings : public QObject {
    Q_OBJECT
public:
    QuickSettings(Desktop* desktop, bool demo, QObject* parent = nullptr);
    void showPanel();
    QuickPanel* panel() const { return m_panel; }

private:
    void updateTray();
    void openSettings();

    PerfEngine* m_engine;
    QuickPanel* m_panel;
    QSystemTrayIcon* m_tray;
    QMenu* m_menu;
    QTimer* m_slow;
    QTimer* m_reboot;
    QString m_rebootShown;
    QString m_lastMessage;  // « reboot » ou « crash » : action au clic sur la notification  // raison déjà notifiée (une seule notification par mise à jour)
};
