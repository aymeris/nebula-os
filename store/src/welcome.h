// Assistant d'accueil (premier démarrage) : 3 étapes pour régler les modes de performance.
//   1. Quel est votre ordinateur ? (portable, PC fixe, PC modeste ou machine virtuelle)
//   2. Votre mode de départ (le palier recommandé est présélectionné)
//   3. Bascules automatiques (batterie / secteur, jeux)
#pragma once
#include <QDialog>
#include <QHash>
#include <functional>

class ClickableFrame;
class ModeCard;
class PerfEngine;
class QLabel;
class QPushButton;
class QStackedWidget;
class ToggleSwitch;

class WelcomeWizard : public QDialog {
public:
    explicit WelcomeWizard(bool demo, QWidget* parent = nullptr);
    void setStep(int step);
    static QString markerFile();  // ~/.local/state/nebula/welcome-done
    static bool shouldRun();      // pas encore fait, et pas en session live

private:
    void selectMachine(const QString& id);
    void selectMode(const QString& id);
    void updateSummary();
    void finish();
    void chain(QList<std::function<void()>> steps);

    PerfEngine* m_engine;
    QStackedWidget* m_stack;
    QLabel *m_stepLabel, *m_modeExplain, *m_summary, *m_autoNote;
    QPushButton *m_back, *m_next;
    QHash<QString, ClickableFrame*> m_machines;
    QHash<QString, ModeCard*> m_modes;
    ToggleSwitch *m_auto, *m_games;
    QString m_machine, m_mode;
    int m_step = 0;
    bool m_failed = false;
};
