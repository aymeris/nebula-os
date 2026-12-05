// Effets visuels et animations de Nébula Store.
//  GlassBackground : fond « verre dépoli » (fond d'écran flouté + lueurs d'accent)
//  AnimatedStack   : changement de page en glissé (swipe) avec flou de mouvement
//  NavIndicator    : pastille lumineuse qui glisse sous le menu
//  HoverGlow       : halo animé autour des cartes survolées
//  staggerIn       : apparition en cascade des cartes
//  Toast           : notification glissante
//  ToggleSwitch    : interrupteur animé
#pragma once
#include <QAbstractButton>
#include <QFrame>
#include <QPixmap>
#include <QPointer>
#include <QStackedWidget>
#include <QVariantAnimation>
#include <functional>

class QLabel;
class QGraphicsDropShadowEffect;
class QGraphicsOpacityEffect;
class QParallelAnimationGroup;
class QPropertyAnimation;
class QTimer;

QPixmap blurPixmap(const QPixmap& pm, qreal radius);
QPixmap softBlur(const QPixmap& pm, int factor = 4, qreal radius = 10);

class GlassBackground : public QWidget {
public:
    explicit GlassBackground(const QString& wallpaper, QWidget* parent = nullptr);
    void setWallpaper(const QString& path);
    void refresh();
    const QPixmap& background();

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QPixmap render() const;
    QPixmap m_source, m_cache;
};

class TransitionOverlay : public QWidget {
public:
    TransitionOverlay(QWidget* stack, GlassBackground* root);
    QPixmap oldPm, oldBlur, newPm, newBlur;
    qreal t = 0;
    int direction = 1;

protected:
    void paintEvent(QPaintEvent*) override;

private:
    GlassBackground* m_root;
};

class AnimatedStack : public QStackedWidget {
    Q_OBJECT
public:
    explicit AnimatedStack(GlassBackground* root, QWidget* parent = nullptr);
    void slideTo(QWidget* widget, int direction = 1, std::function<void(QWidget*)> prepare = {});

signals:
    void transitionFinished(QWidget* page);

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    void start();
    void done();
    TransitionOverlay* m_overlay;
    QVariantAnimation* m_anim;
    QPointer<QWidget> m_target;
    std::function<void(QWidget*)> m_prepare;
};

class NavIndicator : public QWidget {
public:
    explicit NavIndicator(QWidget* parent);
    void moveTo(const QRect& rect, bool animate = true);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QPropertyAnimation* m_anim;
};

class HoverGlow : public QObject {
public:
    explicit HoverGlow(QWidget* widget);

protected:
    bool eventFilter(QObject* obj, QEvent* ev) override;

private:
    void animate(bool on);
    QWidget* m_widget;
    QPointer<QGraphicsDropShadowEffect> m_effect;
    QPointer<QPropertyAnimation> m_anim;
};

void hideForStagger(const QList<QWidget*>& widgets);
void staggerIn(const QList<QWidget*>& widgets, int delay = 28, int duration = 360);

class Toast : public QFrame {
public:
    explicit Toast(QWidget* parent);
    void showMessage(const QString& text, bool ok = true, const QString& iconName = QString());
    void dismiss();

private:
    void run(const QPoint& start, const QPoint& end, qreal o0, qreal o1, bool hideAfter);
    QLabel* m_icon;
    QLabel* m_text;
    QGraphicsOpacityEffect* m_opacity;
    QTimer* m_timer;
    QPointer<QParallelAnimationGroup> m_group;
};

class ToggleSwitch : public QAbstractButton {
    Q_OBJECT
    Q_PROPERTY(qreal knob READ knob WRITE setKnob)
public:
    explicit ToggleSwitch(bool checked = false, QWidget* parent = nullptr);
    QSize sizeHint() const override { return {50, 28}; }
    qreal knob() const { return m_pos; }
    void setKnob(qreal v) { m_pos = v; update(); }

protected:
    void paintEvent(QPaintEvent*) override;

private:
    qreal m_pos = 0;
    QPropertyAnimation* m_anim;
};
