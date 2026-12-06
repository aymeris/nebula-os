// Composants visuels de Nébula Store.
#pragma once
#include <QFrame>
#include <QLabel>
#include <QLayout>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>

class Backend;
class Flathub;
class QPropertyAnimation;
class QTimer;
struct Category;

QLabel* makeLabel(const QString& text = {}, const QString& name = {}, bool wrap = false);
QPushButton* makeButton(const QString& text, const QString& name = QStringLiteral("primary"),
                        const QString& iconName = {}, const QString& iconColor = QStringLiteral("white"));
QPixmap gradientTile(int size, const QString& c1, const QString& c2, const QString& iconName = {},
                     qreal iconRatio = 0.5, qreal radius = -1);
QPixmap letterAvatar(const QString& name, int size, const QString& appId = {});
QPixmap roundedPixmap(const QPixmap& pm, int size, qreal radiusRatio = 0.22);
void clearLayout(QLayout* layout);
// Demande de confirmation claire avant une action importante (Rétablir…). Vrai si l'utilisateur confirme.
bool askConfirm(QWidget* parent, const QString& title, const QString& text, const QString& okText);

// Icône chargée paresseusement : seulement quand elle est réellement dessinée à l'écran.
class AppIcon : public QLabel {
public:
    AppIcon(Flathub* flathub, const QString& appId, const QString& name, int size = 56, const QString& url = {});

protected:
    void paintEvent(QPaintEvent* e) override;

private:
    Flathub* m_flathub;
    QString m_appId, m_url;
    int m_size;
    bool m_requested = false;
};

class ClickableFrame : public QFrame {
    Q_OBJECT
public:
    explicit ClickableFrame(QWidget* parent = nullptr);

signals:
    void clicked();

protected:
    void mouseReleaseEvent(QMouseEvent* e) override;
    void keyPressEvent(QKeyEvent* e) override;
};

class AppActions : public QWidget {
public:
    AppActions(Backend* backend, const QString& appId, const QString& name, bool compact = true);

private:
    void refresh();
    Backend* m_backend;
    QString m_appId, m_name;
    QPushButton* m_main;
    QPushButton* m_remove;
};

class AppCard : public ClickableFrame {
public:
    AppCard(Backend* backend, Flathub* flathub, const QString& appId, const QString& name, const QString& summary,
            const QString& iconUrl = {});
};

class FeatureCard : public ClickableFrame {
public:
    FeatureCard(const QString& title, const QString& summary, const QString& icon, const QString& c1,
                const QString& c2, const QString& actionText, int width = 300, int height = 150);
    QPushButton* action;
    QHBoxLayout* buttons;  // rangée du bouton principal (pour ajouter « Retirer », un état…)
};

class CategoryTile : public ClickableFrame {
public:
    explicit CategoryTile(const Category& category);

protected:
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void paintEvent(QPaintEvent*) override;

private:
    QString m_name, m_icon, m_c1, m_c2;
    bool m_hover = false;
};

class HeroBanner : public QWidget {
public:
    explicit HeroBanner(QWidget* parent = nullptr);
    QPushButton* explore;
    QPushButton* tools;

protected:
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;
    void enterEvent(QEnterEvent* e) override;
    void leaveEvent(QEvent* e) override;
    void changeEvent(QEvent* e) override;
    void paintEvent(QPaintEvent*) override;

private:
    // L'animation ne tourne que pendant quelques secondes après l'apparition, ou au survol,
    // et jamais quand la fenêtre est en arrière-plan : 0 % de processeur au repos.
    void wake(int ms);
    const QPixmap& backgroundPixmap();
    QPixmap m_logo, m_bg;
    QString m_bgKey;
    qreal m_phase = 0;
    bool m_hover = false;
    qint64 m_awakeUntil = 0;
    QTimer* m_timer;
};

class FlowLayout : public QLayout {
public:
    explicit FlowLayout(QWidget* parent = nullptr, int spacing = 16);
    ~FlowLayout() override;
    void addItem(QLayoutItem* item) override { m_items.append(item); }
    int count() const override { return m_items.size(); }
    QLayoutItem* itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem* takeAt(int i) override { return (i >= 0 && i < m_items.size()) ? m_items.takeAt(i) : nullptr; }
    Qt::Orientations expandingDirections() const override { return {}; }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return doLayout(QRect(0, 0, w, 0), true); }
    void setGeometry(const QRect& r) override {
        QLayout::setGeometry(r);
        doLayout(r, false);
    }
    QSize sizeHint() const override { return minimumSize(); }
    QSize minimumSize() const override;
    void clear();

private:
    int doLayout(const QRect& rect, bool test) const;
    QList<QLayoutItem*> m_items;
    int m_spacing;
};

class FlowWidget : public QWidget {
public:
    explicit FlowWidget(int spacing = 16);
    template <typename T>
    T* add(T* w) {
        m_flow->addWidget(w);
        return w;
    }
    void clear();

private:
    FlowLayout* m_flow;
};

class ScrollPage : public QScrollArea {
public:
    ScrollPage();
    void header(const QString& title, const QString& subtitle = {});
    void section(const QString& title, const QString& subtitle = {});
    void clear() { clearLayout(lay); }
    QList<QWidget*> cards() const;

protected:
    void wheelEvent(QWheelEvent* e) override;
    QWidget* body;
    QVBoxLayout* lay;

private:
    int m_target = 0;
    QPropertyAnimation* m_scrollAnim;
};
