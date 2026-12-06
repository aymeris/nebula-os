// Fenêtre principale de Nébula Store.
#pragma once
#include <QFrame>
#include <QHash>
#include <QMainWindow>
#include <QPointer>
#include <functional>

class AnimatedStack;
class Backend;
class Desktop;
class Flathub;
class GlassBackground;
class NavIndicator;
class Operation;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProgressBar;
class QPropertyAnimation;
class QPushButton;
class QTimer;
class Toast;
class ActivityRing;
class ClickableFrame;
class PerfEngine;
class SearchPopup;
class QVariantAnimation;
struct Pack;

class OperationsDrawer : public QFrame {
public:
    explicit OperationsDrawer(Backend* backend);
    void toggle();  // bouton d'activité de la barre du haut

private:
    void slideIn();
    void slideOut();
    void resizeToContent();
    void animate(int from, int to, bool hideAfter);
    int targetHeight();
    void toggleLog();
    void started(Operation* op);
    void finished(Operation* op, bool ok);
    void queueChanged();

    Backend* m_backend;
    QLabel* m_tile;
    QLabel* m_title;
    QLabel* m_status;
    QProgressBar* m_bar;
    QPlainTextEdit* m_log;
    QPropertyAnimation* m_anim;
    QTimer* m_hideTimer;
};

class MainWindow : public QMainWindow {
public:
    MainWindow(Backend* backend, Flathub* flathub, Desktop* desktop);

    Backend* backend() const { return m_backend; }
    Flathub* flathub() const { return m_flathub; }
    Desktop* desktop() const { return m_desktop; }
    Toast* toast() const { return m_toast; }
    QLineEdit* searchBox() const { return m_search; }
    PerfEngine* perfEngine() const { return m_perf; }  // partagé par le menu, la barre du haut et la page
    SearchPopup* searchPopup() const { return m_popup; }

    void go(const QString& key, bool remember = true, int direction = 0);
    void back();
    void forward();
    void setCompact(bool on, bool remember = true);  // menu latéral réduit aux icônes (Ctrl+B)
    void toggleShortcuts();
    void step(int delta);
    void showExplore(const QString& category);
    void showDetails(const QString& appId);
    void openPackageFile(const QString& path);  // .deb ou AppImage ouvert depuis l'explorateur
    void doSearch();
    // Ouvre une page et amène la carte « anchor » à l'écran (en dépliant les réglages avancés si besoin).
    void goToSetting(const QString& page, const QString& anchor);
    void runTool(const QString& toolId);
    void installPack(const Pack& pack);
    QString appName(const QString& appId) const;
    QWidget* page(const QString& key);  // construit la page à sa première ouverture
    void rememberName(const QString& appId, const QString& name) { m_names.insert(appId, name); }

protected:
    void wheelEvent(QWheelEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    QWidget* buildSidebar();
    QWidget* buildTopbar();
    int order(QWidget* page) const;
    void selectNav(QWidget* page);
    void prepare(QWidget* page);
    void pageShown(QWidget* page);
    void desktopChanged(const QString& key, const QVariant& value);
    void operationToast(Operation* op, bool ok);
    void updateBadge();
    void updatePerfStatus();
    void updateHistoryButtons();
    void applyCompact(bool on, bool animate);
    QWidget* buildShortcutsSheet();

    Backend* m_backend;
    Flathub* m_flathub;
    Desktop* m_desktop;
    GlassBackground* m_root;
    AnimatedStack* m_stack;
    NavIndicator* m_indicator;
    OperationsDrawer* m_drawer;
    Toast* m_toast;
    QLineEdit* m_search;
    QLabel* m_badge = nullptr;
    QTimer* m_searchTimer;
    QTimer* m_swipeTimer;
    int m_swipe = 0;
    QHash<QString, QWidget*> m_pages;
    QHash<QString, std::function<QWidget*()>> m_factories;
    QHash<QString, QPushButton*> m_navButtons;
    QStringList m_navOrder;
    QList<QPointer<QWidget>> m_history;
    QList<QPointer<QWidget>> m_forward;
    PerfEngine* m_perf;
    SearchPopup* m_popup = nullptr;
    ActivityRing* m_ring = nullptr;
    QWidget* m_sidebar = nullptr;
    QList<QLabel*> m_sideTexts;  // textes cachés quand le menu est réduit
    QHash<QString, QString> m_navTexts;
    ClickableFrame* m_statusCard = nullptr;
    QLabel* m_statusTile = nullptr;
    QLabel* m_statusName = nullptr;
    QLabel* m_statusDetail = nullptr;
    QPushButton* m_backBtn = nullptr;
    QPushButton* m_fwdBtn = nullptr;
    QPushButton* m_perfChip = nullptr;
    QPushButton* m_updChip = nullptr;
    QPushButton* m_collapseBtn = nullptr;
    QWidget* m_sheet = nullptr;
    QLabel* m_versionLabel = nullptr;
    QVariantAnimation* m_sideAnim = nullptr;
    bool m_compact = false;
    bool m_userCompact = false;
    bool m_lastOk = true;
    QHash<QString, QString> m_names;
};
