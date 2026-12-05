// HUD du store : pages du menu, palette de recherche instantanée, anneau d'activité.
#pragma once
#include <QAbstractButton>
#include <QFrame>
#include <QList>
#include <functional>

class ClickableFrame;
class MainWindow;
class QLabel;
class QLineEdit;
class QTimer;
class QVBoxLayout;

struct PageEntry {
    QString key, title, icon, section, keywords;
};
// Pages du menu latéral, dans l'ordre (sections « Applications » puis « Système »).
const QList<PageEntry>& storePages();

// Palette sous la barre de recherche : réglages, applications et pages pendant la frappe.
// ↑ ↓ pour choisir, Entrée pour ouvrir, Échap pour fermer.
class SearchPopup : public QFrame {
    Q_OBJECT
public:
    SearchPopup(MainWindow* win, QLineEdit* box, QWidget* overlayParent);
    void refresh(bool force = false);  // force : affiche même sans focus (captures de test)
    void place();

protected:
    bool eventFilter(QObject* watched, QEvent* e) override;

private:
    struct Hit {
        QString kind, title, hint, icon, appId;
        std::function<void()> run;
    };
    void select(int i);
    void activate(int i);

    MainWindow* m_win;
    QLineEdit* m_box;
    QVBoxLayout* m_list;
    QList<Hit> m_hits;
    QList<ClickableFrame*> m_rows;
    int m_sel = 0;
};

// Anneau de progression des installations et outils en cours (clic : ouvre le journal).
class ActivityRing : public QAbstractButton {
public:
    explicit ActivityRing(QWidget* parent = nullptr);
    void setState(bool busy, int percent, int waiting, bool lastOk);
    QSize sizeHint() const override { return {38, 38}; }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QTimer* m_spin;
    int m_angle = 0, m_percent = -1, m_waiting = 0;
    bool m_busy = false, m_ok = true;
};
