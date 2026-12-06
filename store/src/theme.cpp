// Fichier GÉNÉRÉ depuis l'ancienne feuille de style.
#include "theme.h"

#include <QStringList>

namespace {
QString g_primary = QStringLiteral("#8b5cf6");
}

namespace Accent {
QString primary() { return g_primary; }
void setPrimary(const QString& c) { if (!c.isEmpty()) g_primary = c; }
QString secondary() {
    QColor c(g_primary);
    int h, s, l, a;
    c.getHsl(&h, &s, &l, &a);
    if (h < 0) return QStringLiteral("#6366f1");
    return QColor::fromHsl((h - 28 + 360) % 360, s, l).name();
}
QString light() { return QColor(g_primary).lighter(135).name(); }
}  // namespace Accent

QString rgba(const QString& hex, double alpha) {
    QColor c(hex);
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(alpha);
}

QString makeStyle(const QString& accent) {
    Accent::setPrimary(accent);
    const QString a1 = Accent::primary(), a2 = Accent::secondary(), al = Accent::light();
    QString css = QStringLiteral(
        "* { color: #eef0fb; outline: none; }\n"
        "QMainWindow { background: #07080f; }\n"
        "QToolTip { background: rgba(20,22,42,0.95); color: #eef0fb; border: 1px solid @RGBA1_0.5@;\n"
        "            padding: 6px 9px; border-radius: 8px; }\n"
        "\n"
        "#sidebar { background: rgba(9,10,24,0.50); border-right: 1px solid rgba(255,255,255,0.06); }\n"
        "#brandName { font-size: 17px; font-weight: 700; }\n"
        "#brandSub { color: #a2a5c4; font-size: 11px; }\n"
        "#navButton {\n"
        "    text-align: left; padding: 10px 14px; border: none; border-radius: 12px;\n"
        "    font-size: 14px; color: #c3c6e2; background: transparent;\n"
        "}\n"
        "#navButton:hover { background: rgba(255,255,255,0.05); color: white; }\n"
        "#navButton:checked { color: white; font-weight: 650; background: transparent; }\n"
        "#navBadge { background: @A1@; color: white; border-radius: 9px; font-size: 11px; font-weight: 700; padding: 0 6px; }\n"
        "#demoNote { color: #f9a8d4; font-size: 11px; }\n"
        "#sidebar[compact=\"true\"] #navButton { padding: 10px 0px 10px 17px; }\n"
        "#navSection { color: #7d81a6; font-size: 10px; font-weight: 700; letter-spacing: 1px; }\n"
        "#navBadge[compact=\"true\"] { font-size: 9px; padding: 0 4px; }\n"
        "#statusCard { background: rgba(255,255,255,0.05); border: 1px solid rgba(255,255,255,0.08); border-radius: 14px; }\n"
        "#statusCard:hover { background: rgba(255,255,255,0.09); border-color: @RGBA1_0.5@; }\n"
        "#sidebar[compact=\"true\"] #statusCard { background: transparent; border-color: transparent; }\n"
        "#sideVersion { color: #6f7396; font-size: 11px; }\n"
        "#demoChip { color: #f9a8d4; background: rgba(236,72,153,0.14); border: 1px solid rgba(236,72,153,0.35);\n"
        "            border-radius: 8px; font-size: 9px; font-weight: 700; padding: 2px 6px; }\n"
        "#kbd { color: #a2a5c4; background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.12);\n"
        "       border-radius: 6px; font-size: 11px; padding: 2px 7px; }\n"
        "QPushButton#iconButton { background: transparent; border: 1px solid transparent; border-radius: 12px; }\n"
        "QPushButton#iconButton:hover { background: rgba(255,255,255,0.08); border-color: rgba(255,255,255,0.10); }\n"
        "QPushButton#iconButton:pressed { background: @RGBA1_0.25@; }\n"
        "QPushButton#iconButton:disabled { background: transparent; border-color: transparent; }\n"
        "QPushButton#hudChip { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.09);\n"
        "    border-radius: 19px; padding: 0 14px; min-height: 36px; font-size: 13px; font-weight: 600; color: #e6e8f5; }\n"
        "QPushButton#hudChip:hover { background: rgba(255,255,255,0.11); border-color: @RGBA1_0.5@; }\n"
        "QPushButton#hudChip[alert=\"true\"] { background: @RGBA1_0.25@; border-color: @RGBA1_0.55@; }\n"
        "\n"
        "#searchBox {\n"
        "    background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.09); border-radius: 20px;\n"
        "    padding: 9px 16px 9px 12px; font-size: 14px; selection-background-color: @A1@;\n"
        "}\n"
        "#searchBox:focus { border: 1px solid @A1@; background: rgba(255,255,255,0.10); }\n"
        "#field { background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.09); border-radius: 10px;\n"
        "    padding: 7px 12px; min-width: 220px; selection-background-color: @A1@; }\n"
        "#field:focus { border: 1px solid @A1@; }\n"
        "\n"
        "QScrollArea, QScrollArea > QWidget, #page { background: transparent; border: none; }\n"
        "QScrollBar:vertical { background: transparent; width: 10px; margin: 4px; }\n"
        "QScrollBar::handle:vertical { background: rgba(255,255,255,0.14); border-radius: 3px; min-height: 40px; }\n"
        "QScrollBar::handle:vertical:hover { background: @A1@; }\n"
        "QScrollBar::add-line, QScrollBar::sub-line, QScrollBar::add-page, QScrollBar::sub-page { background: none; height: 0; }\n"
        "\n"
        "#h1 { font-size: 30px; font-weight: 800; }\n"
        "#h2 { font-size: 19px; font-weight: 700; }\n"
        "#h3 { font-size: 15px; font-weight: 650; }\n"
        "#muted { color: #a2a5c4; font-size: 13px; }\n"
        "#small { color: #a2a5c4; font-size: 12px; }\n"
        "\n"
        "#card { background: rgba(24,26,52,0.58); border: 1px solid rgba(255,255,255,0.07); border-radius: 18px; }\n"
        "#card:hover { background: rgba(34,37,72,0.72); border: 1px solid @RGBA1_0.55@; }\n"
        "#panel { background: rgba(20,22,44,0.55); border: 1px solid rgba(255,255,255,0.07); border-radius: 22px; }\n"
        "#cardTitle { font-size: 15px; font-weight: 650; }\n"
        "ClickableFrame:focus, #card:focus, #panel:focus { border: 2px solid @A1@; }\n"
        "#cardText { color: #a2a5c4; font-size: 12px; }\n"
        "#chip { background: rgba(255,255,255,0.08); color: #c3c6e2; border-radius: 9px; padding: 2px 9px; font-size: 11px; }\n"
        "\n"
        "QPushButton#primary {\n"
        "    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 @A1@, stop:1 @A2@);\n"
        "    color: white; border: none; border-radius: 15px; padding: 7px 18px; font-weight: 650; font-size: 13px;\n"
        "}\n"
        "QPushButton#primary:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 @AL@, stop:1 @A1@); }\n"
        "QPushButton#primary:pressed { padding-top: 8px; padding-bottom: 6px; }\n"
        "QPushButton#primary:disabled { background: rgba(255,255,255,0.10); color: #a2a5c4; }\n"
        "QPushButton#ghost {\n"
        "    background: rgba(255,255,255,0.07); color: #eef0fb; border: 1px solid rgba(255,255,255,0.12);\n"
        "    border-radius: 15px; padding: 7px 16px; font-weight: 600; font-size: 13px;\n"
        "}\n"
        "QPushButton#ghost:hover { background: rgba(255,255,255,0.13); border-color: @A1@; }\n"
        "QPushButton#ghost:pressed { background: @RGBA1_0.25@; }\n"
        "QPushButton#danger {\n"
        "    background: rgba(248,113,113,0.10); border: 1px solid rgba(248,113,113,0.35);\n"
        "    border-radius: 15px; padding: 7px 10px;\n"
        "}\n"
        "QPushButton#danger:hover { background: rgba(248,113,113,0.25); }\n"
        "QPushButton#heroButton {\n"
        "    background: white; color: #1e1b4b; border: none; border-radius: 18px;\n"
        "    padding: 10px 22px; font-weight: 700; font-size: 14px;\n"
        "}\n"
        "QPushButton#heroButton:hover { background: #f1ecff; }\n"
        "QPushButton#heroGhost {\n"
        "    background: rgba(255,255,255,0.14); color: white; border: 1px solid rgba(255,255,255,0.35);\n"
        "    border-radius: 18px; padding: 10px 22px; font-weight: 650; font-size: 14px;\n"
        "}\n"
        "QPushButton#heroGhost:hover { background: rgba(255,255,255,0.24); }\n"
        "QPushButton#filterChip, QPushButton#segment {\n"
        "    background: rgba(255,255,255,0.06); border: 1px solid rgba(255,255,255,0.10); border-radius: 16px;\n"
        "    padding: 7px 15px; font-size: 13px; color: #c3c6e2;\n"
        "}\n"
        "QPushButton#filterChip:hover, QPushButton#segment:hover { border-color: @A1@; color: white; }\n"
        "QPushButton#filterChip:checked, QPushButton#segment:checked {\n"
        "    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 @A1@, stop:1 @A2@);\n"
        "    border-color: transparent; color: white; font-weight: 600;\n"
        "}\n"
        "QPushButton#back { background: transparent; border: none; color: #a2a5c4; font-size: 13px; padding: 4px 2px; text-align: left; }\n"
        "QPushButton#back:hover { color: white; }\n"
        "\n"
        "QSlider::groove:horizontal { height: 6px; border-radius: 3px; background: rgba(255,255,255,0.10); }\n"
        "QSlider::sub-page:horizontal { border-radius: 3px;\n"
        "    background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 @A2@, stop:1 @A1@); }\n"
        "QSlider::handle:horizontal { width: 18px; height: 18px; margin: -7px 0; border-radius: 9px;\n"
        "    background: white; border: 3px solid @A1@; }\n"
        "QSlider::handle:horizontal:hover { border-width: 4px; }\n"
        "QComboBox { background: rgba(255,255,255,0.07); border: 1px solid rgba(255,255,255,0.12); border-radius: 12px;\n"
        "    padding: 6px 12px; min-width: 150px; }\n"
        "QComboBox:hover { border-color: @A1@; }\n"
        "QComboBox QAbstractItemView { background: #15172c; border: 1px solid @RGBA1_0.5@;\n"
        "    selection-background-color: @A1@; border-radius: 8px; padding: 4px; }\n"
        "\n"
        "#drawer { background: rgba(10,11,26,0.86); border-top: 1px solid rgba(255,255,255,0.07); }\n"
        "#drawerTitle { font-weight: 650; font-size: 13px; }\n"
        "QProgressBar { background: rgba(255,255,255,0.08); border: none; border-radius: 4px; height: 8px; }\n"
        "QProgressBar::chunk { border-radius: 4px; background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 @A1@, stop:1 #22d3ee); }\n"
        "#log {\n"
        "    background: rgba(3,4,10,0.75); border: 1px solid rgba(255,255,255,0.07); border-radius: 12px; padding: 8px;\n"
        "    font-family: \"JetBrains Mono\", \"Cascadia Mono\", \"DejaVu Sans Mono\", monospace; font-size: 12px; color: #c8cbe1;\n"
        "}\n"
        "#toast { background: rgba(18,20,40,0.92); border: 1px solid @RGBA1_0.6@; border-radius: 16px; }\n");
    css.replace(QStringLiteral("@A1@"), a1).replace(QStringLiteral("@A2@"), a2).replace(QStringLiteral("@AL@"), al);
    css.replace(QStringLiteral("@RGBA1_0.25@"), rgba(a1, 0.25));
    css.replace(QStringLiteral("@RGBA1_0.5@"), rgba(a1, 0.5));
    css.replace(QStringLiteral("@RGBA1_0.55@"), rgba(a1, 0.55));
    css.replace(QStringLiteral("@RGBA1_0.6@"), rgba(a1, 0.6));
    return css;
}
