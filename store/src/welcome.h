// Assistant d'accueil (premier démarrage) : 4 étapes.
//   1. Quel est votre ordinateur ? (portable, PC fixe, PC modeste ou machine virtuelle)
//   2. Votre mode de départ (le palier recommandé est présélectionné)
//   3. Bascules automatiques (batterie / secteur, jeux)
//   4. Applications de départ (bureautique cochée par défaut) : la liste est écrite dans
//      ~/.local/state/nebula/starter-apps.list, puis le store les installe par sa file normale.
#pragma once
#include <QDialog>
#include <QHash>
#include <QStringList>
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
    static QString starterFile(); // ~/.local/state/nebula/starter-apps.list
    // Applications de départ lues dans le fichier : seulement des identifiants valides du catalogue, sans doublon.
    static QStringList readStarterApps(const QString& file);
    QStringList starterApps() const;  // cochées à l'étape 4

private:
    void selectMachine(const QString& id);
    void selectMode(const QString& id);
    void updateSummary();
    void finish();
    void chain(QList<std::function<void()>> steps);
    void saveStarterApps() const;

    PerfEngine* m_engine;
    QStackedWidget* m_stack;
    QLabel *m_stepLabel, *m_modeExplain, *m_summary, *m_autoNote;
    QPushButton *m_back, *m_next;
    QHash<QString, ClickableFrame*> m_machines;
    QHash<QString, ModeCard*> m_modes;
    ToggleSwitch *m_auto, *m_games;
    QHash<QString, ToggleSwitch*> m_starters;
    QString m_machine, m_mode;
    int m_step = 0;
    bool m_failed = false;
};
