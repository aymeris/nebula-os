// Centre de personnalisation : tout le bureau se modifie ici, avec un aperçu en direct.
#pragma once
#include <QAbstractButton>
#include <QHash>
#include <QPointer>
#include <QVariant>
#include <functional>

#include "widgets.h"

class Desktop;
class MainWindow;
class QButtonGroup;
class QVariantAnimation;

void drawDesktop(QPainter& p, const QRectF& r, const QVariantMap& s, const QPixmap& wallpaper, bool windows = true);

class DesktopPreview : public QWidget {
public:
    explicit DesktopPreview(Desktop* desktop);
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override { return w * 9 / 16; }
    QSize sizeHint() const override { return {620, 349}; }
    void refresh();

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QPixmap render() const;
    Desktop* m_desktop;
    QPixmap m_old;
    qreal m_t = 1.0;
    QVariantAnimation* m_anim;
};

class Segmented : public QWidget {
    Q_OBJECT
public:
    Segmented(const QList<QPair<QVariant, QString>>& options, const QVariant& current);
    void setValue(const QVariant& v);

signals:
    void changed(const QVariant& value);

private:
    QList<QPair<QVariant, QAbstractButton*>> m_buttons;
};

class Swatch : public QAbstractButton {
public:
    explicit Swatch(const QString& color, bool selected = false);
    QString color() const { return m_color.name(); }

protected:
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;
    void paintEvent(QPaintEvent*) override;

private:
    QColor m_color;
    qreal m_hover = 0;
    QVariantAnimation* m_anim;
};

class ImageTile : public ClickableFrame {
public:
    using PaintFn = std::function<void(QPainter&, const QRectF&)>;
    ImageTile(const QString& title, PaintFn fn, int w = 176, int h = 118, bool selected = false);
    void setSelected(bool on) { m_selected = on; update(); }

protected:
    void enterEvent(QEnterEvent*) override;
    void leaveEvent(QEvent*) override;
    void paintEvent(QPaintEvent*) override;

private:
    QString m_title;
    PaintFn m_fn;
    bool m_selected;
    qreal m_hover = 0;
    QVariantAnimation* m_anim;
};

struct ThemePack;

// Carte d'un pack de personnalisation : aperçu du bureau, points forts et bouton « Appliquer ».
class PackCard : public QFrame {
    Q_OBJECT
public:
    PackCard(const ThemePack& pack, Desktop* desktop);
    void setSelected(bool on);

signals:
    void apply();

private:
    const ThemePack& m_pack;
    ImageTile* m_preview;
    QPushButton* m_button;
};

class SettingsCard : public QFrame {
public:
    SettingsCard(const QString& title, const QString& subtitle, const QString& icon, const QString& c1, const QString& c2);
    void row(const QString& title, const QString& desc, QWidget* control);
    void add(QWidget* w) { m_v->addWidget(w); }
    QVBoxLayout* vbox() const { return m_v; }
    void addHeaderWidget(QWidget* w);

private:
    QVBoxLayout* m_v;
    QHBoxLayout* m_head;
};

class CustomizePage : public ScrollPage {
public:
    explicit CustomizePage(MainWindow* win);

private:
    QWidget* toggle(const QString& key);
    QWidget* seg(const QString& key, const QList<QPair<QVariant, QString>>& options);
    QWidget* slider(const QString& key, int lo, int hi, std::function<QString(int)> fmt, bool live = false);
    void sync(const QString& key, const QVariant& value);
    void addCardResets();
    void editShortcut(const QString& id);
    void displaysCard();  // HDR et VRR (kscreen-doctor), seulement pour les écrans compatibles
    void screenColorsCard();  // vibrance, température et contraste de l'écran (profil ICC)

    QMultiHash<QString, std::function<void(const QVariant&)>> m_syncers;  // contrôles à remettre à jour (parfois plusieurs par réglage)
    QHash<QString, QPushButton*> m_shortcutButtons;
    QHash<QString, ImageTile*> m_switcherTiles;
    QHash<QString, ImageTile*> m_lookTiles;  // styles des couleurs de l'écran

    MainWindow* m_win;
    Desktop* m_d;
    QHash<QString, ImageTile*> m_presetTiles, m_wallTiles, m_layoutTiles;
    QHash<QString, PackCard*> m_packCards;
    QList<Swatch*> m_swatches;
};
