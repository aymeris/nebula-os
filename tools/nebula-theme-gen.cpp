// Nébula OS — curseurs et sons du système, générés en C++ à la compilation (aucun fichier binaire dans le dépôt) :
//   icons/Nebula-cursors        curseurs Nébula : dégradé violet → cyan, contour blanc
//   icons/Nebula-cursors-light  curseurs Nébula clairs : blancs, contour violet
//   sounds/nebula-cristal       sons « Cristal » : clochettes de verre, claires et brèves
//   sounds/nebula-zen           sons « Zen » : bols chantants, graves et doux
//
//   nebula-theme-gen <dossier de sortie>
//
// Curseurs au format XCursor (lu par Plasma, Hyprland, GNOME…), en 24, 32 et 48 pixels, avec les noms
// standard et leurs alias (liens). Sons : WAV 16 bits stéréo 44,1 kHz, synthétisés (partiels de cloche,
// enveloppes), selon la spécification freedesktop des thèmes de sons. Sortie identique à chaque compilation.
#include <QBrush>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <iterator>
#include <vector>

namespace {

constexpr double kTau = 6.283185307179586;

bool writeFile(const QString& path, const QByteArray& data) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate) || f.write(data) != data.size()) {
        std::fprintf(stderr, "✗ écriture impossible : %s\n", qPrintable(path));
        return false;
    }
    return true;
}

void putU32(QByteArray& b, uint32_t v) {
    for (int i = 0; i < 4; ++i) b.append(char((v >> (8 * i)) & 0xff));
}
void putU16(QByteArray& b, uint16_t v) {
    b.append(char(v & 0xff));
    b.append(char((v >> 8) & 0xff));
}

// ───────────────────────────────────────────────────────────── curseurs
struct Style {
    bool light;
    QColor outline() const { return light ? QColor("#6d28d9") : QColor("#ffffff"); }
    QBrush fill(double s) const {
        if (light) return QColor("#ffffff");
        QLinearGradient g(QPointF(4 * s, 3 * s), QPointF(24 * s, 28 * s));
        g.setColorAt(0, QColor("#8b5cf6"));
        g.setColorAt(1, QColor("#22d3ee"));
        return g;
    }
};

// Une image : chemin dessiné sur une grille de 32 unités, mis à l'échelle de la taille voulue
using Painter = std::function<void(QPainter&, double scale, int frame)>;

struct Shape {
    QString name;       // nom principal (fichier)
    QStringList alias;  // autres noms (liens vers le fichier)
    QPointF hot;        // point actif, en unités de la grille de 32
    int frames;         // > 1 : curseur animé
    int delayMs;
    Painter paint;
};

QPainterPath arrowPath() {
    QPainterPath p;
    p.moveTo(4, 3);
    p.lineTo(4, 25);
    p.lineTo(9.6, 19.6);
    p.lineTo(13.4, 28.2);
    p.lineTo(17.6, 26.4);
    p.lineTo(13.8, 17.8);
    p.lineTo(21.6, 17.8);
    p.closeSubpath();
    return p;
}

QPainterPath handPath() {
    auto rr = [](double x, double y, double w, double h, double r) {
        QPainterPath p;
        p.addRoundedRect(QRectF(x, y, w, h), r, r);
        return p;
    };
    QPainterPath p = rr(10.5, 2.5, 5, 16, 2.5);   // index tendu
    p = p.united(rr(15, 10, 4.2, 9, 2.1));        // majeur
    p = p.united(rr(18.8, 11, 4.2, 9, 2.1));      // annulaire
    p = p.united(rr(22.4, 12.5, 3.8, 8, 1.9));    // auriculaire
    p = p.united(rr(10.5, 14, 15.7, 14.5, 4.5));  // paume
    QPainterPath thumb = rr(4.5, 14.5, 9, 4.6, 2.3);
    thumb = QTransform().translate(9, 17).rotate(38).translate(-9, -17).map(thumb);  // pouce
    return p.united(thumb).simplified();
}

QPainterPath doubleArrow() {  // flèche à deux pointes, horizontale, centrée en (16, 16)
    QPainterPath p;
    const QPointF pts[] = {{3.5, 16}, {10, 9.5}, {10, 13.6}, {22, 13.6}, {22, 9.5}, {28.5, 16},
                           {22, 22.5}, {22, 18.4}, {10, 18.4}, {10, 22.5}};
    p.moveTo(pts[0]);
    for (size_t i = 1; i < std::size(pts); ++i) p.lineTo(pts[i]);
    p.closeSubpath();
    return p;
}
QPainterPath rotated(const QPainterPath& p, double deg) {
    return QTransform().translate(16, 16).rotate(deg).translate(-16, -16).map(p);
}

// Ombre douce, contour, remplissage : le même rendu pour toutes les formes
void drawShape(QPainter& g, const QPainterPath& path, double s, const Style& st) {
    const QTransform t = QTransform::fromScale(s, s);
    const QPainterPath scaled = t.map(path);
    g.setPen(Qt::NoPen);
    for (int i = 3; i >= 1; --i) {  // ombre : trois couches décalées, de plus en plus nettes
        g.setBrush(QColor(0, 0, 0, 22 + 12 * (3 - i)));
        g.drawPath(scaled.translated(0.35 * i * s, 0.55 * i * s));
    }
    g.setPen(QPen(st.outline(), 1.6 * s, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    g.setBrush(st.fill(s));
    g.drawPath(scaled);
}

// Anneau qui tourne (attente) : fond translucide + arc en dégradé
void drawSpinner(QPainter& g, QPointF c, double r, double width, double s, int frame, int frames, const Style& st) {
    const QRectF box((c.x() - r) * s, (c.y() - r) * s, 2 * r * s, 2 * r * s);
    g.setBrush(Qt::NoBrush);
    g.setPen(QPen(QColor(0, 0, 0, 70), (width + 2.2) * s, Qt::SolidLine, Qt::RoundCap));
    g.drawEllipse(box);
    g.setPen(QPen(st.light ? QColor(255, 255, 255, 235) : QColor(255, 255, 255, 90), width * s, Qt::SolidLine, Qt::RoundCap));
    g.drawEllipse(box);
    QConicalGradient cg(box.center(), -360.0 * frame / frames);
    cg.setColorAt(0, QColor("#22d3ee"));
    cg.setColorAt(0.5, QColor("#8b5cf6"));
    cg.setColorAt(1, QColor("#22d3ee"));
    g.setPen(QPen(QBrush(cg), width * s, Qt::SolidLine, Qt::RoundCap));
    g.drawArc(box, int(-360.0 * frame / frames * 16), 120 * 16);
}

QByteArray xcursor(const Shape& sh, const Style& st, const std::vector<int>& sizes) {
    struct Img { int size; QImage img; };
    std::vector<Img> imgs;
    for (int size : sizes)
        for (int f = 0; f < sh.frames; ++f) {
            QImage img(size, size, QImage::Format_ARGB32_Premultiplied);
            img.fill(Qt::transparent);
            QPainter g(&img);
            g.setRenderHint(QPainter::Antialiasing);
            sh.paint(g, size / 32.0, f);
            g.end();
            imgs.push_back({size, img});
        }
    QByteArray b;
    b.append("Xcur", 4);
    putU32(b, 16);       // taille de l'en-tête
    putU32(b, 0x10000);  // version
    putU32(b, uint32_t(imgs.size()));
    uint32_t pos = 16 + 12 * uint32_t(imgs.size());
    for (const Img& i : imgs) {  // table des matières
        putU32(b, 0xfffd0002);
        putU32(b, uint32_t(i.size));
        putU32(b, pos);
        pos += 36 + 4 * uint32_t(i.size * i.size);
    }
    for (const Img& i : imgs) {
        const double s = i.size / 32.0;
        putU32(b, 36);
        putU32(b, 0xfffd0002);
        putU32(b, uint32_t(i.size));
        putU32(b, 1);
        putU32(b, uint32_t(i.size));
        putU32(b, uint32_t(i.size));
        putU32(b, uint32_t(std::clamp(int(std::lround(sh.hot.x() * s)), 0, i.size - 1)));
        putU32(b, uint32_t(std::clamp(int(std::lround(sh.hot.y() * s)), 0, i.size - 1)));
        putU32(b, uint32_t(sh.frames > 1 ? sh.delayMs : 0));
        for (int y = 0; y < i.size; ++y) {
            const auto* line = reinterpret_cast<const QRgb*>(i.img.constScanLine(y));
            for (int x = 0; x < i.size; ++x) putU32(b, line[x]);  // ARGB prémultiplié, comme XCursor
        }
    }
    return b;
}

std::vector<Shape> shapes(const Style& st) {
    const QPainterPath arrow = arrowPath(), hand = handPath(), dbl = doubleArrow();
    auto still = [st](QPainterPath p) { return [st, p](QPainter& g, double s, int) { drawShape(g, p, s, st); }; };
    auto rect = [](QRectF r, double radius) {
        QPainterPath p;
        p.addRoundedRect(r, radius, radius);
        return p;
    };
    const QPainterPath ibeam = rect(QRectF(14.8, 6.5, 2.4, 19), 1)
                                   .united(rect(QRectF(10.5, 4.5, 11, 2.6), 1.3))
                                   .united(rect(QRectF(10.5, 24.9, 11, 2.6), 1.3));
    QPainterPath cross;
    cross.setFillRule(Qt::WindingFill);
    for (const QRectF& r : {QRectF(15, 3, 2, 10), QRectF(15, 19, 2, 10), QRectF(3, 15, 10, 2), QRectF(19, 15, 10, 2)})
        cross.addRoundedRect(r, 1, 1);
    cross.addEllipse(QPointF(16, 16), 1.6, 1.6);
    const QPainterPath move = dbl.united(rotated(dbl, 90)).simplified();
    QPainterPath badge;
    badge.addEllipse(QPointF(23.5, 24), 5, 5);
    const QPainterPath help = arrow.united(badge);

    std::vector<Shape> v;
    v.push_back({"default", {"left_ptr", "arrow", "top_left_arrow", "left_arrow", "right_ptr", "center_ptr", "draft",
                             "context-menu", "copy", "alias", "dnd-copy", "dnd-link", "dnd-ask", "dnd-none", "cell",
                             "vertical-text", "zoom-in", "zoom-out", "X_cursor", "x-cursor", "pirate"},
                 {4, 3}, 1, 0, still(arrow)});
    v.push_back({"pointer", {"hand1", "hand2", "hand", "pointing_hand", "openhand", "grab", "e29285e634086352946a0e7090d73106",
                             "9d800788f1b08800ae810202380a0822", "5aca4d189052212118709018842178c0"},
                 {13, 3}, 1, 0, still(hand)});
    v.push_back({"text", {"xterm", "ibeam"}, {16, 16}, 1, 0, still(ibeam)});
    v.push_back({"crosshair", {"cross", "tcross", "cross_reverse", "diamond_cross", "color-picker"}, {16, 16}, 1, 0, still(cross)});
    v.push_back({"move", {"fleur", "all-scroll", "size_all", "grabbing", "closedhand", "dnd-move", "pointer-move",
                          "4498f0e0c1937ffe01fd06f973665830", "9081237383d90e509aa00d00170e968f"},
                 {16, 16}, 1, 0, still(move)});
    v.push_back({"ew-resize", {"sb_h_double_arrow", "h_double_arrow", "col-resize", "size_hor", "left_side", "right_side",
                               "e-resize", "w-resize", "split_h", "14fef782d02440884392942c11205230",
                               "028006030e0e7ebffc7f7070c0600140"},
                 {16, 16}, 1, 0, still(dbl)});
    v.push_back({"ns-resize", {"sb_v_double_arrow", "v_double_arrow", "row-resize", "size_ver", "top_side", "bottom_side",
                               "n-resize", "s-resize", "split_v", "2870a09082c103050810ffdffffe0204",
                               "00008160000006810000408080010102"},
                 {16, 16}, 1, 0, still(rotated(dbl, 90))});
    v.push_back({"nwse-resize", {"size_fdiag", "bd_double_arrow", "top_left_corner", "bottom_right_corner", "nw-resize",
                                 "se-resize", "c7088f0f3e6c8088236ef8e1e3e70000"},
                 {16, 16}, 1, 0, still(rotated(dbl, 45))});
    v.push_back({"nesw-resize", {"size_bdiag", "fd_double_arrow", "top_right_corner", "bottom_left_corner", "ne-resize",
                                 "sw-resize", "fcf1c3c7cd4491d801f1e1c78f100000"},
                 {16, 16}, 1, 0, still(rotated(dbl, -45))});
    v.push_back({"help", {"question_arrow", "whats_this", "left_ptr_help", "5c6cd98b3f3ebcb1f9c7f1c204630408",
                          "d9ce0ab605698f320427677b458ad60b"},
                 {4, 3}, 1, 0, still(help)});
    v.push_back({"not-allowed", {"crossed_circle", "forbidden", "no-drop", "circle", "dnd-no-drop", "03b6e0fcb3499374a867c041f52298f0"},
                 {16, 16}, 1, 0, [st](QPainter& g, double s, int) {
                     g.setBrush(Qt::NoBrush);
                     g.setPen(QPen(QColor(0, 0, 0, 80), 5.4 * s, Qt::SolidLine, Qt::RoundCap));
                     g.drawEllipse(QPointF(16.4 * s, 16.6 * s), 10 * s, 10 * s);
                     g.drawLine(QPointF(9.4 * s, 23.6 * s), QPointF(23.4 * s, 9.6 * s));
                     g.setPen(QPen(st.light ? QColor("#e11d48") : QColor("#f43f5e"), 3.4 * s, Qt::SolidLine, Qt::RoundCap));
                     g.drawEllipse(QPointF(16 * s, 16 * s), 10 * s, 10 * s);
                     g.drawLine(QPointF(9 * s, 23 * s), QPointF(23 * s, 9 * s));
                 }});
    v.push_back({"wait", {"watch", "busy"}, {16, 16}, 12, 60,
                 [st](QPainter& g, double s, int f) { drawSpinner(g, {16, 16}, 10, 3.6, s, f, 12, st); }});
    v.push_back({"progress", {"left_ptr_watch", "half-busy", "3ecb610c1bf2410f44200f48c40d3599", "08e8e1c95fe2fc01f976f1e063a24ccd"},
                 {4, 3}, 12, 60, [st, arrow](QPainter& g, double s, int f) {
                     drawShape(g, arrow, s, st);
                     drawSpinner(g, {23.5, 24}, 5, 2.6, s, f, 12, st);
                 }});
    return v;
}

bool cursorTheme(const QString& out, const QString& dir, const QString& name, const QString& comment, bool light) {
    const QString base = out + "/icons/" + dir;
    QDir(base).removeRecursively();
    bool ok = writeFile(base + "/index.theme", QStringLiteral("[Icon Theme]\nName=%1\nComment=%2\nInherits=breeze_cursors,Adwaita\n")
                                                   .arg(name, comment).toUtf8());
    const std::vector<int> sizes = {24, 32, 48};
    for (const Shape& sh : shapes(Style{light})) {
        ok &= writeFile(base + "/cursors/" + sh.name, xcursor(sh, Style{light}, sizes));
        for (const QString& a : sh.alias) ok &= QFile::link(sh.name, base + "/cursors/" + a);  // lien relatif
    }
    std::printf("  ✓ icons/%s\n", qPrintable(dir));
    return ok;
}

// ───────────────────────────────────────────────────────────── sons
constexpr int kRate = 44100;

struct Note {
    double start;  // secondes
    double freq;   // Hz
    double gain;
    double length;  // durée de la résonance (secondes)
};
enum class Voice { Cristal, Zen };

// Une note : partiels de cloche (Cristal) ou de bol chantant (Zen), attaque douce, décroissance exponentielle
double voice(Voice v, double f, double t, double len) {
    if (t < 0 || t > len) return 0;
    struct Partial { double ratio, gain, decay; };
    static const Partial cristal[] = {{1, 1.0, 1.0}, {2.756, 0.42, 2.2}, {5.404, 0.18, 3.6}, {8.933, 0.07, 5.5}};
    static const Partial zen[] = {{1, 1.0, 1.0}, {2.0, 0.22, 1.6}, {2.98, 0.12, 2.4}, {0.5, 0.18, 0.8}};
    const Partial* parts = v == Voice::Cristal ? cristal : zen;
    const double attack = v == Voice::Cristal ? 0.004 : 0.035;
    const double env = (t < attack ? t / attack : 1.0) * std::exp(-t * (v == Voice::Cristal ? 5.5 : 3.2) / len);
    const double fade = t > len - 0.04 ? (len - t) / 0.04 : 1.0;  // pas de clic en fin de note
    double s = 0;
    for (int i = 0; i < 4; ++i) {
        const double vibrato = v == Voice::Zen ? 1 + 0.0025 * std::sin(kTau * 4.5 * t) : 1.0;  // battement des bols
        s += parts[i].gain * std::exp(-t * parts[i].decay * 2.5 / len) * std::sin(kTau * f * parts[i].ratio * vibrato * t);
    }
    return s * env * fade;
}

double hz(int semitonesFromA4) { return 440.0 * std::pow(2.0, semitonesFromA4 / 12.0); }

QByteArray wav(Voice v, const std::vector<Note>& notes, double noise = 0) {
    double total = 0;
    for (const Note& n : notes) total = std::max(total, n.start + n.length);
    total = std::max(total, noise > 0 ? 0.4 : 0.0) + 0.02;
    const int frames = int(total * kRate);
    std::vector<double> l(frames), r(frames);
    for (const Note& n : notes)
        for (int i = 0; i < frames; ++i) {
            const double t = double(i) / kRate;
            l[i] += n.gain * voice(v, n.freq, t - n.start, n.length);
            r[i] += n.gain * voice(v, n.freq * 1.0012, t - n.start - 0.006, n.length);  // léger écart : son plus large
        }
    if (noise > 0) {  // souffle (corbeille) : bruit filtré, toujours le même tirage
        uint32_t seed = 0x4e45424c;
        double lp = 0;
        for (int i = 0; i < frames; ++i) {
            seed = seed * 1664525u + 1013904223u;
            const double white = (seed >> 8) / double(1 << 24) * 2 - 1;
            const double t = double(i) / kRate;
            const double cutoff = 0.05 + 0.25 * std::exp(-t * 9);
            lp += cutoff * (white - lp);
            const double env = std::min(1.0, t / 0.02) * std::exp(-t * 11);
            l[i] += noise * lp * env;
            r[i] += noise * lp * env * 0.92;
        }
    }
    double peak = 1e-9;
    for (int i = 0; i < frames; ++i) peak = std::max({peak, std::abs(l[i]), std::abs(r[i])});
    const double scale = 0.5 / peak;  // -6 dB : doux, jamais saturé
    QByteArray pcm;
    pcm.reserve(frames * 4);
    for (int i = 0; i < frames; ++i) {
        putU16(pcm, uint16_t(int16_t(std::lround(l[i] * scale * 32767))));
        putU16(pcm, uint16_t(int16_t(std::lround(r[i] * scale * 32767))));
    }
    QByteArray b("RIFF", 4);
    putU32(b, uint32_t(36 + pcm.size()));
    b.append("WAVEfmt ", 8);
    putU32(b, 16);
    putU16(b, 1);  // PCM
    putU16(b, 2);  // stéréo
    putU32(b, kRate);
    putU32(b, kRate * 4);
    putU16(b, 4);
    putU16(b, 16);
    b.append("data", 4);
    putU32(b, uint32_t(pcm.size()));
    return b + pcm;
}

bool soundTheme(const QString& out, const QString& dir, const QString& name, const QString& comment, Voice v) {
    const QString base = out + "/sounds/" + dir;
    QDir(base).removeRecursively();
    bool ok = writeFile(base + "/index.theme",
                        QStringLiteral("[Sound Theme]\nName=%1\nComment=%2\nInherits=freedesktop\nDirectories=stereo\n\n"
                                       "[stereo]\nOutputProfile=stereo\n")
                            .arg(name, comment)
                            .toUtf8());
    // Cristal : une octave plus haut que Zen ; mêmes motifs (montée = arrivée, descente = départ)
    const int o = v == Voice::Cristal ? 12 : -5;
    const double len = v == Voice::Cristal ? 0.9 : 1.6;
    auto n = [&](double start, int semi, double gain = 1.0, double l = 0) { return Note{start, hz(semi + o), gain, l > 0 ? l : len}; };
    const std::vector<std::pair<const char*, std::vector<Note>>> events = {
        {"desktop-login", {n(0, 3), n(0.13, 7, 0.9), n(0.26, 10, 0.85), n(0.39, 15, 0.8, len * 1.6)}},
        {"desktop-logout", {n(0, 10), n(0.15, 7, 0.9), n(0.3, 3, 0.85, len * 1.4)}},
        {"message-new-instant", {n(0, 19, 0.9), n(0.09, 24, 0.8)}},
        {"message", {n(0, 10)}},
        {"dialog-information", {n(0, 12, 0.8)}},
        {"dialog-warning", {n(0, 5), n(0.18, 5, 0.85)}},
        {"dialog-error", {n(0, 8), n(0.16, 7, 0.9, len * 1.3)}},
        {"complete", {n(0, 15, 0.9), n(0.1, 22, 0.85)}},
        {"bell", {n(0, 27, 0.7, len * 0.6)}},
        {"device-added", {n(0, 10), n(0.11, 17, 0.9)}},
        {"device-removed", {n(0, 17), n(0.11, 10, 0.9)}},
        {"power-plug", {n(0, 3, 0.85), n(0.1, 7, 0.85)}},
        {"power-unplug", {n(0, 7, 0.85), n(0.1, 3, 0.85)}},
        {"screen-capture", {n(0, 22, 0.6, 0.25), n(0.05, 29, 0.5, 0.25)}},
        {"camera-shutter", {n(0, 22, 0.6, 0.25), n(0.05, 29, 0.5, 0.25)}},
    };
    for (const auto& [event, notes] : events) ok &= writeFile(base + "/stereo/" + event + ".wav", wav(v, notes));
    ok &= writeFile(base + "/stereo/trash-empty.wav", wav(v, {n(0.05, -2, 0.35, len * 0.7)}, 1.4));
    std::printf("  ✓ sounds/%s\n", qPrintable(dir));
    return ok;
}

}  // namespace

int main(int argc, char** argv) {
#ifndef Q_OS_WIN
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM")) qputenv("QT_QPA_PLATFORM", "offscreen");  // sans écran
#endif
    QGuiApplication app(argc, argv);
    if (argc != 2) {
        std::fprintf(stderr, "usage : nebula-theme-gen <dossier de sortie>\n");
        return 2;
    }
    const QString out = QDir(QString::fromLocal8Bit(argv[1])).absolutePath();
    bool ok = cursorTheme(out, "Nebula-cursors", QStringLiteral("Nébula"),
                          QStringLiteral("Curseurs Nébula : dégradé violet → cyan, contour blanc"), false);
    ok &= cursorTheme(out, "Nebula-cursors-light", QStringLiteral("Nébula clair"),
                      QStringLiteral("Curseurs Nébula clairs : blancs, contour violet"), true);
    ok &= soundTheme(out, "nebula-cristal", QStringLiteral("Nébula Cristal"),
                     QStringLiteral("Sons Nébula « Cristal » : clochettes de verre, claires et brèves"), Voice::Cristal);
    ok &= soundTheme(out, "nebula-zen", QStringLiteral("Nébula Zen"),
                     QStringLiteral("Sons Nébula « Zen » : bols chantants, graves et doux"), Voice::Zen);
    return ok ? 0 : 1;
}
