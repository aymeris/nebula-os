// Pages de Nébula Store.
#pragma once
#include <QButtonGroup>
#include <QPointer>
#include <functional>

#include "widgets.h"

class MainWindow;
struct Device;
struct CpuInfo;
struct Hardware;
struct App;

class DiscoverPage : public ScrollPage {
public:
    explicit DiscoverPage(MainWindow* win);
};

class ExplorePage : public ScrollPage {
public:
    explicit ExplorePage(MainWindow* win);
    void setCategory(const QString& cid);

private:
    MainWindow* m_win;
    QButtonGroup* m_group;
    FlowWidget* m_grid;
    int m_generation = 0;  // annule les lots d'une catégorie précédente
};

class InstalledPage : public ScrollPage {
public:
    explicit InstalledPage(MainWindow* win);
    void rebuild();

private:
    MainWindow* m_win;
};

class UpdatesPage : public ScrollPage {
public:
    explicit UpdatesPage(MainWindow* win);
    void rebuild();

private:
    MainWindow* m_win;
};

class ToolsPage : public ScrollPage {
public:
    explicit ToolsPage(MainWindow* win);

private:
    void automationsSection(MainWindow* win);
    void devicesSection(MainWindow* win);
    void storeSection(MainWindow* win);
    void parentalSection(MainWindow* win);
    void consoleSection(MainWindow* win);
};

class DriversPage : public ScrollPage {
public:
    explicit DriversPage(MainWindow* win);
    void refresh();

protected:
    void showEvent(QShowEvent* e) override;

private:
    void render(const Hardware& hw);
    QWidget* gpuCard(const Device& dev, const QString& vendor, const QString& c1, const QString& c2,
                     const QString& kernel, const QString& mesa);
    QWidget* netCard(const Device& dev, const QString& vendor, const QString& c1, const QString& c2);
    QWidget* cpuCard(const CpuInfo& cpu);
    MainWindow* m_win;
    bool m_loaded = false;
};

class SearchPage : public ScrollPage {
public:
    explicit SearchPage(MainWindow* win);
    void search(const QString& query);

private:
    MainWindow* m_win;
    QString m_query;
    int m_generation = 0;  // numéro de la recherche en cours : les réponses périmées sont ignorées
    QPointer<QLabel> m_status;
    QPointer<FlowWidget> m_remote;
};

class DetailsPage : public ScrollPage {
public:
    explicit DetailsPage(MainWindow* win);
    void openApp(const QString& appId);

private:
    MainWindow* m_win;
    QString m_appId;
    void showShot(int index);
    QPointer<QLabel> m_dev, m_summary, m_shot, m_desc, m_meta, m_shotCount, m_rating, m_dataSize;
    QPointer<QWidget> m_gallery, m_nav;
    QStringList m_shots;
    int m_shotIndex = 0;
};

FlowWidget* toolGrid(MainWindow* win, const QString& group);

// Filtre la description HTML d'une application (liste blanche, sans attributs).
QString sanitizeDescription(QString desc);

// Remplit une grille par lots (24 cartes par image) pour ne jamais bloquer l'interface.
// Cartes créées par lots de 24 sans bloquer l'interface. firstDelayMs < 0 : premier lot tout de suite ;
// sinon, premier lot après ce délai (contenu hors écran, qui ne doit pas retarder la première image).
void fillInBatches(QObject* ctx, FlowWidget* grid, QList<App> items, MainWindow* win, std::function<bool()> stillValid = {},
                   int firstDelayMs = -1);
