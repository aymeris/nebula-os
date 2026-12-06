// Nébula OS — images du système, en C++ / Qt (remplace les anciens scripts Python) :
//   assets       icônes, fonds Nébula (et variantes de couleurs), connexion, démarrage, GRUB, installateur
//   liquidglass  pack « Liquid Glass » (jour et nuit) : formes de verre qui réfractent le fond
//   packs        packs Rétro, Lagon, Sylve, Dune et Encre
//
//   nebula-artwork [all|assets|liquidglass|packs]... [--root <dossier du dépôt>]
//
// Compilé avec le store (cible nebula-artwork, non installée). Les fichiers sont écrits dans l'arborescence
// live-build. Mêmes tirages aléatoires que les scripts d'origine (Mersenne Twister de Python, PCG64 de numpy) :
// mêmes étoiles, rubans et reliefs ; seul le grain diffère, invisible.
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QGuiApplication>
#include <QHash>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QSvgRenderer>

#include <algorithm>
#include <array>
#include <atomic>
#include <functional>
#include <thread>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <tuple>
#include <utility>
#include <vector>

namespace {

QString g_root;
constexpr double kTau = 6.283185307179586;
constexpr double kPi = 3.141592653589793;

void say(const QString& path) {
    std::printf("  ✓ %s\n", qPrintable(QDir(g_root).relativeFilePath(path)));
    std::fflush(stdout);
}
bool writeText(const QString& path, const QByteArray& text) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    return f.open(QIODevice::WriteOnly | QIODevice::Truncate) && f.write(text) == text.size();
}
bool saveImage(const QImage& img, const QString& path, int quality = -1) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    if (!img.save(path, nullptr, quality)) {
        std::fprintf(stderr, "✗ écriture impossible : %s\n", qPrintable(path));
        return false;
    }
    say(path);
    return true;
}
void copyFile(const QString& from, const QString& to) {
    QDir().mkpath(QFileInfo(to).absolutePath());
    QFile::remove(to);
    if (!QFile::copy(from, to)) std::fprintf(stderr, "✗ copie impossible : %s\n", qPrintable(to));
}
QByteArray metadata(const QString& id, const QString& name, bool indented) {
    if (!indented)  // fonds de generate-assets
        return QStringLiteral("{\n  \"KPlugin\": {\n    \"Authors\": [{\"Name\": \"Nébula OS\"}],\n    \"Id\": \"%1\",\n"
                              "    \"License\": \"CC-BY-SA-4.0\",\n    \"Name\": \"%2\"\n  }\n}\n").arg(id, name).toUtf8();
    return QStringLiteral("{\n  \"KPlugin\": {\n    \"Authors\": [\n      {\n        \"Name\": \"Nébula OS\"\n      }\n    ],\n"
                          "    \"Id\": \"%1\",\n    \"License\": \"CC-BY-SA-4.0\",\n    \"Name\": \"%2\"\n  }\n}\n").arg(id, name).toUtf8();
}

// ───────────────────────────────────────── tirages aléatoires identiques aux scripts d'origine
// random.Random(graine) de Python : Mersenne Twister initialisé par init_by_array([graine]).
class PyRandom {
public:
    explicit PyRandom(uint32_t seed) {
        m_mt[0] = 19650218u;
        for (uint32_t i = 1; i < N; ++i) m_mt[i] = 1812433253u * (m_mt[i - 1] ^ (m_mt[i - 1] >> 30)) + i;
        uint32_t i = 1;
        for (uint32_t k = N; k; --k) {
            m_mt[i] = (m_mt[i] ^ ((m_mt[i - 1] ^ (m_mt[i - 1] >> 30)) * 1664525u)) + seed;
            if (++i >= N) { m_mt[0] = m_mt[N - 1]; i = 1; }
        }
        for (uint32_t k = N - 1; k; --k) {
            m_mt[i] = (m_mt[i] ^ ((m_mt[i - 1] ^ (m_mt[i - 1] >> 30)) * 1566083941u)) - i;
            if (++i >= N) { m_mt[0] = m_mt[N - 1]; i = 1; }
        }
        m_mt[0] = 0x80000000u;
    }
    uint32_t next() {
        if (m_i >= N) twist();
        uint32_t y = m_mt[m_i++];
        y ^= y >> 11;
        y ^= (y << 7) & 0x9d2c5680u;
        y ^= (y << 15) & 0xefc60000u;
        return y ^ (y >> 18);
    }
    double random() {
        const uint32_t a = next() >> 5, b = next() >> 6;
        return (a * 67108864.0 + b) * (1.0 / 9007199254740992.0);
    }
    double uniform(double a, double b) { return a + (b - a) * random(); }
    uint32_t below(uint32_t n) {  // _randbelow : getrandbits(bit_length(n)) jusqu'à < n
        int k = 0;
        while ((n >> k) != 0) ++k;
        uint32_t r;
        do r = next() >> (32 - k);
        while (r >= n);
        return r;
    }
    int randint(int a, int b) { return a + int(below(uint32_t(b - a + 1))); }
    template <typename T, size_t S> const T& choice(const std::array<T, S>& v) { return v[below(uint32_t(S))]; }

private:
    static constexpr uint32_t N = 624, M = 397;
    void twist() {
        for (uint32_t k = 0; k < N; ++k) {
            const uint32_t y = (m_mt[k] & 0x80000000u) | (m_mt[(k + 1) % N] & 0x7fffffffu);
            m_mt[k] = m_mt[(k + M) % N] ^ (y >> 1) ^ ((y & 1u) ? 0x9908b0dfu : 0u);
        }
        m_i = 0;
    }
    std::array<uint32_t, N> m_mt{};
    uint32_t m_i = N;
};

// np.random.default_rng(graine) : SeedSequence puis PCG64 (XSL-RR 128 bits).
class NpRandom {
public:
    explicit NpRandom(uint32_t seed) {
        // SeedSequence : brassage de l'entropie dans un réservoir de 4 mots
        uint32_t pool[4], hashA = 0x43b0d7e5u;
        auto hashmix = [&hashA](uint32_t v) {
            v ^= hashA;
            hashA *= 0x931e8875u;
            v *= hashA;
            return v ^ (v >> 16);
        };
        auto mix = [](uint32_t x, uint32_t y) {
            const uint32_t r = 0xca01f9ddu * x - 0x4973f715u * y;
            return r ^ (r >> 16);
        };
        for (int i = 0; i < 4; ++i) pool[i] = hashmix(i == 0 ? seed : 0u);
        for (int s = 0; s < 4; ++s)
            for (int d = 0; d < 4; ++d)
                if (s != d) pool[d] = mix(pool[d], hashmix(pool[s]));
        uint32_t words[8], hashB = 0x8b51f9ddu;
        for (int i = 0; i < 8; ++i) {
            uint32_t v = pool[i % 4] ^ hashB;
            hashB *= 0x58f38dedu;
            v *= hashB;
            words[i] = v ^ (v >> 16);
        }
        uint64_t val[4];
        for (int i = 0; i < 4; ++i) val[i] = uint64_t(words[2 * i]) | (uint64_t(words[2 * i + 1]) << 32);
        // pcg_setseq_128_srandom_r(état = val[0]:val[1], séquence = val[2]:val[3])
        m_inc = shl1or1({val[2], val[3]});
        m_state = {0, 0};
        step();
        m_state = add(m_state, {val[0], val[1]});
        step();
    }
    uint64_t next64() {
        step();
        const uint64_t v = m_state.hi ^ m_state.lo;
        const unsigned rot = unsigned(m_state.hi >> 58);
        return (v >> rot) | (v << ((64 - rot) & 63));
    }
    double random() { return double(next64() >> 11) * (1.0 / 9007199254740992.0); }
    double uniform(double a, double b) { return a + (b - a) * random(); }
    double normal() {  // Box-Muller (numpy utilise une autre méthode : seul le grain diffère)
        if (m_hasSpare) {
            m_hasSpare = false;
            return m_spare;
        }
        double u, v, s;
        do {
            u = 2 * random() - 1;
            v = 2 * random() - 1;
            s = u * u + v * v;
        } while (s >= 1 || s == 0);
        const double f = std::sqrt(-2 * std::log(s) / s);
        m_spare = v * f;
        m_hasSpare = true;
        return u * f;
    }

private:
    struct U128 {
        uint64_t hi, lo;
    };
    static uint64_t mulhi(uint64_t a, uint64_t b) {
        const uint64_t a0 = uint32_t(a), a1 = a >> 32, b0 = uint32_t(b), b1 = b >> 32;
        const uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
        const uint64_t mid = (p00 >> 32) + uint32_t(p01) + uint32_t(p10);
        return p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
    }
    static U128 mul(U128 a, U128 b) { return {mulhi(a.lo, b.lo) + a.hi * b.lo + a.lo * b.hi, a.lo * b.lo}; }
    static U128 add(U128 a, U128 b) {
        const uint64_t lo = a.lo + b.lo;
        return {a.hi + b.hi + (lo < a.lo ? 1 : 0), lo};
    }
    static U128 shl1or1(U128 a) { return {(a.hi << 1) | (a.lo >> 63), (a.lo << 1) | 1}; }
    void step() { m_state = add(mul(m_state, {0x2360ED051FC65DA4ull, 0x4385DF649FCCF645ull}), m_inc); }
    U128 m_state{}, m_inc{};
    double m_spare = 0;
    bool m_hasSpare = false;
};

// ───────────────────────────────────────── assets : peinture Qt (comme generate-assets.py)
QColor col(const char* hex, int alpha = 255) {
    QColor c(QString::fromLatin1(hex));
    c.setAlpha(alpha);
    return c;
}
QImage newImage(int w, int h, bool transparent = false) {
    QImage img(w, h, QImage::Format_ARGB32_Premultiplied);
    img.fill(transparent ? QColor(Qt::transparent) : QColor("#070816"));
    return img;
}
void prepare(QPainter& p) {
    p.setRenderHint(QPainter::Antialiasing);
    p.setRenderHint(QPainter::SmoothPixmapTransform);
}
void glow(QPainter& p, double x, double y, double r, const char* c, int alpha) {
    QRadialGradient g(QPointF(x, y), r);
    g.setColorAt(0.0, col(c, alpha));
    g.setColorAt(0.45, col(c, int(alpha * 0.35)));
    g.setColorAt(1.0, col(c, 0));
    p.setPen(Qt::NoPen);
    p.setBrush(QBrush(g));
    p.drawEllipse(QPointF(x, y), r, r);
}
// Ruban soyeux : des centaines de fines courbes sinusoïdales décalées
void silk(QPainter& p, int w, int h, double base, double amp, int lines, const std::vector<const char*>& colors, int alpha,
          double width, uint32_t seed, double f1 = 1.15, double f2 = 2.3, double spread = 0.018) {
    PyRandom rnd(seed);
    const double ph1 = rnd.uniform(0, 6.28), ph2 = rnd.uniform(0, 6.28);
    QLinearGradient grad(0, 0, w, 0);
    for (size_t i = 0; i < colors.size(); ++i) grad.setColorAt(double(i) / double(colors.size() - 1), col(colors[i], alpha));
    QPen pen(QBrush(grad), width);
    pen.setCapStyle(Qt::RoundCap);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    constexpr int steps = 220;
    for (int i = 0; i < lines; ++i) {
        const double t = double(i) / lines;
        QPainterPath path;
        for (int s = 0; s <= steps; ++s) {
            const double x = -0.05 * w + (1.1 * w) * s / steps, u = x / w;
            const double env = 0.55 + 0.45 * std::sin(u * 3.1 + ph2 + t * 1.7);
            const double y = base * h + amp * h * std::sin(u * kTau * f1 + ph1 + t * spread * 60) * env +
                             amp * h * 0.35 * std::sin(u * kTau * f2 + ph2 - t * 2.2) + (t - 0.5) * h * 0.09;
            if (s == 0) path.moveTo(x, y);
            else path.lineTo(x, y);
        }
        p.drawPath(path);
    }
}
void stars(QPainter& p, int w, int h, uint32_t seed, double density = 1.0) {
    PyRandom rnd(seed);
    const int n = int(1500 * density * (double(w) * h) / (3840.0 * 2160.0));
    const double s = w / 3840.0;
    static const std::array<double, 6> radii = {0.6, 0.8, 1.0, 1.0, 1.3, 1.7};
    static const std::array<const char*, 5> tints = {"#ffffff", "#ffffff", "#e0e7ff", "#cffafe", "#fae8ff"};
    p.setPen(Qt::NoPen);
    for (int i = 0; i < n; ++i) {
        const double x = rnd.uniform(0, w), y = rnd.uniform(0, h);
        const double r = rnd.choice(radii) * s * 1.6;
        const int a = rnd.randint(40, 210);
        p.setBrush(col(rnd.choice(tints), a));
        p.drawEllipse(QPointF(x, y), r, r);
    }
    for (int i = 0; i < int(14 * density); ++i) {
        const double x = rnd.uniform(0, w), y = rnd.uniform(0, h * 0.7);
        glow(p, x, y, 22 * s * 1.6, "#e9d5ff", 90);
        p.setBrush(col("#ffffff", 240));
        p.drawEllipse(QPointF(x, y), 2.2 * s * 1.6, 2.2 * s * 1.6);
    }
}

struct Glow {
    double x, y, r;
    const char* color;
    int alpha;
};
struct Palette {
    QString name;
    bool light;
    std::array<const char*, 3> bg;
    std::array<Glow, 4> glows;
    std::vector<const char*> rib1, rib2;
};
// même ordre que le script d'origine (la graine des variantes dépend de la longueur de la clé)
const std::vector<std::pair<QString, Palette>>& palettes() {
    static const std::vector<std::pair<QString, Palette>> p = {
        {"Nebula", {QStringLiteral("Nébula"), false, {"#0b0b22", "#080919", "#04040c"},
                    {{{0.78, 0.18, 0.55, "#6d28d9", 105}, {0.12, 0.85, 0.50, "#0e7490", 90}, {0.52, 0.62, 0.32, "#be185d", 55}, {0.30, 0.25, 0.25, "#4338ca", 50}}},
                    {"#06b6d4", "#8b5cf6", "#d946ef", "#f472b6"}, {"#a78bfa", "#22d3ee", "#a78bfa"}}},
        {"Aurora", {QStringLiteral("Aurore"), false, {"#03141a", "#04101a", "#02070c"},
                    {{{0.70, 0.15, 0.55, "#0f766e", 110}, {0.15, 0.80, 0.45, "#15803d", 80}, {0.50, 0.55, 0.30, "#0891b2", 70}, {0.90, 0.70, 0.30, "#6d28d9", 45}}},
                    {"#22c55e", "#14b8a6", "#22d3ee", "#a78bfa"}, {"#86efac", "#22d3ee", "#86efac"}}},
        {"Sakura", {QStringLiteral("Sakura"), false, {"#1f0a1a", "#16081a", "#0b040c"},
                    {{{0.75, 0.20, 0.55, "#be185d", 110}, {0.15, 0.85, 0.45, "#9d174d", 80}, {0.50, 0.55, 0.30, "#f472b6", 55}, {0.30, 0.20, 0.25, "#7e22ce", 55}}},
                    {"#f9a8d4", "#f472b6", "#fb7185", "#fdba74"}, {"#fbcfe8", "#f0abfc", "#fbcfe8"}}},
        {"Emerald", {QStringLiteral("Émeraude"), false, {"#04150f", "#03110c", "#020806"},
                     {{{0.78, 0.20, 0.55, "#047857", 110}, {0.12, 0.85, 0.45, "#065f46", 90}, {0.52, 0.62, 0.30, "#65a30d", 50}, {0.30, 0.25, 0.25, "#0f766e", 60}}},
                     {"#a3e635", "#34d399", "#10b981", "#2dd4bf"}, {"#6ee7b7", "#bef264", "#6ee7b7"}}},
        {"Solar", {QStringLiteral("Solaire"), false, {"#1c0b05", "#140806", "#080303"},
                   {{{0.75, 0.25, 0.55, "#c2410c", 115}, {0.15, 0.85, 0.45, "#9f1239", 85}, {0.50, 0.60, 0.30, "#f59e0b", 60}, {0.30, 0.20, 0.25, "#7c2d12", 60}}},
                   {"#fde047", "#f59e0b", "#f97316", "#f43f5e"}, {"#fed7aa", "#fb923c", "#fed7aa"}}},
        {"Abyss", {QStringLiteral("Abysse"), false, {"#040b1f", "#030818", "#01030a"},
                   {{{0.78, 0.18, 0.55, "#1d4ed8", 110}, {0.12, 0.85, 0.50, "#0e7490", 95}, {0.52, 0.62, 0.32, "#3730a3", 60}, {0.30, 0.25, 0.25, "#0369a1", 60}}},
                   {"#22d3ee", "#38bdf8", "#3b82f6", "#818cf8"}, {"#93c5fd", "#67e8f9", "#93c5fd"}}},
        {"Graphite", {QStringLiteral("Graphite"), false, {"#0e0f12", "#0a0b0d", "#050506"},
                      {{{0.78, 0.18, 0.55, "#334155", 110}, {0.12, 0.85, 0.50, "#1e293b", 100}, {0.52, 0.62, 0.32, "#4c1d95", 40}, {0.30, 0.25, 0.25, "#475569", 60}}},
                      {"#94a3b8", "#cbd5e1", "#e2e8f0", "#a78bfa"}, {"#64748b", "#cbd5e1", "#64748b"}}},
        {"NebulaLight", {QStringLiteral("Nébula clair"), true, {"#f5f3ff", "#ede9fe", "#e0f2fe"},
                         {{{0.78, 0.18, 0.55, "#c4b5fd", 170}, {0.12, 0.85, 0.50, "#a5f3fc", 160}, {0.52, 0.62, 0.32, "#fbcfe8", 150}, {0.30, 0.25, 0.25, "#ddd6fe", 120}}},
                         {"#22d3ee", "#8b5cf6", "#d946ef", "#f472b6"}, {"#a78bfa", "#22d3ee", "#a78bfa"}}},
    };
    return p;
}

QImage nebulaBackground(int w, int h, uint32_t seed = 7, bool ribbons = true, int dim = 0, const QString& key = "Nebula") {
    const Palette* pal = nullptr;
    for (const auto& [k, v] : palettes())
        if (k == key) pal = &v;
    QImage img = newImage(w, h);
    QPainter p(&img);
    prepare(p);
    QLinearGradient bg(0, 0, w * 0.3, h);
    for (int i = 0; i < 3; ++i) bg.setColorAt(i * 0.5, QColor(pal->bg[size_t(i)]));
    p.fillRect(0, 0, w, h, bg);
    p.setCompositionMode(pal->light ? QPainter::CompositionMode_SourceOver : QPainter::CompositionMode_Plus);
    for (const Glow& g : pal->glows) glow(p, w * g.x, h * g.y, w * g.r, g.color, g.alpha);
    if (ribbons) {
        silk(p, w, h, 0.60, 0.11, 170, pal->rib1, pal->light ? 30 : 17, 1.3 * w / 3840 * 1.6, seed);
        silk(p, w, h, 0.66, 0.07, 90, pal->rib2, pal->light ? 22 : 12, 1.0 * w / 3840 * 1.6, seed + 3, 0.8, 1.9);
    }
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    if (!pal->light) stars(p, w, h, seed);
    QRadialGradient vig(QPointF(w / 2.0, h / 2.0), std::max(w, h) * 0.75);
    vig.setColorAt(0.55, col("#000000", 0));
    vig.setColorAt(1.0, col("#000000", pal->light ? 25 : 150));
    p.fillRect(0, 0, w, h, vig);
    if (dim) p.fillRect(0, 0, w, h, col("#05050d", dim));
    p.end();
    return img;
}

QImage renderSvg(const QString& svg, int size) {
    QImage img = newImage(size, size, true);
    QPainter p(&img);
    prepare(p);
    QSvgRenderer(svg).render(&p, QRectF(0, 0, size, size));
    p.end();
    return img;
}
QFont lightFont(int px, int spacing) {
    QFont f("Segoe UI");
    f.setWeight(QFont::Light);
    f.setPixelSize(px);
    f.setLetterSpacing(QFont::PercentageSpacing, spacing);
    return f;
}
QImage wordmarkLogo(const QString& art, int w, int h, int logoSize) {
    QImage img = newImage(w, h, true);
    QPainter p(&img);
    prepare(p);
    p.drawImage(int((w - logoSize) / 2.0), 0, renderSvg(art + "/logo.svg", logoSize));
    p.setFont(lightFont(int(logoSize * 0.30), 112));
    p.setPen(QColor("#ece9ff"));
    p.drawText(QRectF(0, logoSize + 6, w, h - logoSize - 6), Qt::AlignHCenter | Qt::AlignTop, QStringLiteral("nébula"));
    p.end();
    return img;
}
QImage roundedRect(int w, int h, double r, const QColor& fill, const QColor& border = QColor(), double bw = 2) {
    QImage img = newImage(w, h, true);
    QPainter p(&img);
    prepare(p);
    p.setBrush(fill);
    if (border.isValid()) p.setPen(QPen(border, bw));
    else p.setPen(Qt::NoPen);
    p.drawRoundedRect(QRectF(bw / 2, bw / 2, w - bw, h - bw), r, r);
    p.end();
    return img;
}
QImage smooth(const QImage& img, int w, int h) { return img.scaled(w, h, Qt::IgnoreAspectRatio, Qt::SmoothTransformation); }

void assets() {
    std::printf("Nébula OS — génération des images\n");
    const QString art = g_root + "/artwork", ic = g_root + "/livebuild/config/includes.chroot_after_packages",
                  ib = g_root + "/livebuild/config/includes.binary", store = g_root + "/store/assets";

    // Icônes
    for (const QString& name : {QStringLiteral("logo"), QStringLiteral("store")}) {
        const QString target = name == "logo" ? "nebula-logo" : "nebula-store";
        copyFile(art + "/" + name + ".svg", ic + "/usr/share/icons/hicolor/scalable/apps/" + target + ".svg");
        for (int s : {48, 128, 256})
            saveImage(renderSvg(art + "/" + name + ".svg", s), QStringLiteral("%1/usr/share/icons/hicolor/%2x%2/apps/%3.png").arg(ic).arg(s).arg(target));
    }
    copyFile(art + "/logo.svg", store + "/logo.svg");
    copyFile(art + "/store.svg", store + "/store.svg");
    saveImage(renderSvg(art + "/logo.svg", 512), ic + "/usr/share/nebula/logo.png");

    // Fonds d'écran
    const QString wp = ic + "/usr/share/wallpapers/Nebula/contents/images";
    const QImage big = nebulaBackground(3840, 2160);
    saveImage(big, wp + "/3840x2160.png");
    for (const auto& [w, h] : std::vector<std::pair<int, int>>{{2560, 1440}, {1920, 1080}, {1920, 1200}, {1366, 768}})
        saveImage(big.scaled(w, h, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation).copy(0, 0, w, h),
                  QStringLiteral("%1/%2x%3.png").arg(wp).arg(w).arg(h));
    saveImage(smooth(big, 400, 225), ic + "/usr/share/wallpapers/Nebula/contents/screenshot.png");
    writeText(ic + "/usr/share/wallpapers/Nebula/metadata.json", metadata("Nebula", QStringLiteral("Nébula"), false));
    // Variantes de couleurs (thèmes complets du centre de personnalisation)
    for (const auto& [key, pal] : palettes()) {
        if (key == "Nebula") continue;
        const QImage img = nebulaBackground(2560, 1440, 7 + uint32_t(key.size()), true, 0, key);
        saveImage(img, ic + "/usr/share/wallpapers/" + key + "/contents/images/2560x1440.png");
        saveImage(smooth(img, 400, 225), ic + "/usr/share/wallpapers/" + key + "/contents/screenshot.png");
        writeText(ic + "/usr/share/wallpapers/" + key + "/metadata.json", metadata(key, pal.name, false));
    }
    // Fond de secours du store (verre dépoli) si aucun fond d'écran n'est trouvé
    saveImage(smooth(big, 960, 540), store + "/wallpaper.jpg", 88);
    const QImage calm = nebulaBackground(3840, 2160, 21, false);
    saveImage(smooth(calm, 2560, 1440), ic + "/usr/share/wallpapers/NebulaCalm/contents/images/2560x1440.png");
    writeText(ic + "/usr/share/wallpapers/NebulaCalm/metadata.json", metadata("NebulaCalm", QStringLiteral("Nébula — Calme"), false));

    // Écran de connexion (SDDM)
    saveImage(smooth(big, 2560, 1440), ic + "/usr/share/sddm/themes/nebula/background.jpg", 92);
    saveImage(renderSvg(art + "/logo.svg", 160), ic + "/usr/share/sddm/themes/nebula/logo.png");

    // Look-and-feel Plasma
    const QString lnf = ic + "/usr/share/plasma/look-and-feel/org.nebula.desktop/contents";
    saveImage(smooth(big, 1920, 1080), lnf + "/previews/fullscreenpreview.jpg", 90);
    saveImage(smooth(big, 400, 225), lnf + "/previews/preview.png");
    saveImage(wordmarkLogo(art, 360, 330, 240), lnf + "/splash/images/logo.png");

    // Plymouth
    const QString ply = ic + "/usr/share/plymouth/themes/nebula";
    saveImage(wordmarkLogo(art, 360, 330, 240), ply + "/logo.png");
    saveImage(roundedRect(14, 14, 7, col("#c4b5fd")), ply + "/dot.png");
    saveImage(roundedRect(320, 48, 24, col("#ffffff", 26), col("#a78bfa", 160)), ply + "/entry.png");
    saveImage(roundedRect(10, 10, 5, col("#ffffff")), ply + "/bullet.png");

    // GRUB (système installé)
    const QString grub = ic + "/boot/grub/themes/nebula";
    saveImage(nebulaBackground(1920, 1080, 7, true, 70), grub + "/background.png");
    saveImage(renderSvg(art + "/logo.svg", 120), grub + "/logo.png");
    const std::vector<std::pair<const char*, QRect>> tiles = {
        {"nw", {0, 0, 16, 16}},  {"n", {16, 0, 16, 16}},  {"ne", {32, 0, 16, 16}}, {"w", {0, 16, 16, 16}}, {"c", {16, 16, 16, 16}},
        {"e", {32, 16, 16, 16}}, {"sw", {0, 32, 16, 16}}, {"s", {16, 32, 16, 16}}, {"se", {32, 32, 16, 16}}};
    const QImage sel = roundedRect(48, 48, 14, col("#8b5cf6", 90), col("#a78bfa", 200), 2);
    for (const auto& [k, r] : tiles) saveImage(sel.copy(r), grub + "/select_" + k + ".png");
    const QImage term = roundedRect(48, 48, 14, col("#0b0b22", 230), col("#8b5cf6", 120), 2);
    for (const auto& [k, r] : tiles) saveImage(term.copy(r), grub + "/terminal_box_" + k + ".png");

    // Menu de démarrage du live (ISO)
    for (const auto& [w, h, name] : std::vector<std::tuple<int, int, const char*>>{
             {1920, 1080, "splash-1920.png"}, {800, 600, "splash-800.png"}, {640, 480, "splash-640.png"}}) {
        QImage img = nebulaBackground(w, h, 7, true, 90);
        QPainter p(&img);
        prepare(p);
        const int size = int(h * 0.16);
        p.drawImage(int((w - size) / 2.0), int(h * 0.10), renderSvg(art + "/logo.svg", size));
        p.setFont(lightFont(int(h * 0.045), 115));
        p.setPen(QColor("#ece9ff"));
        p.drawText(QRectF(0, h * 0.10 + size + 6, w, h * 0.08), Qt::AlignHCenter, QStringLiteral("Nébula OS"));
        p.end();
        saveImage(img, ib + "/boot/nebula/" + name);
    }

    // Installateur (Calamares)
    const QString cal = ic + "/etc/calamares/branding/nebula";
    saveImage(renderSvg(art + "/logo.svg", 256), cal + "/logo.png");
    QImage welcome = nebulaBackground(1200, 520, 11);
    {
        QPainter p(&welcome);
        prepare(p);
        p.drawImage(600 - 110, 70, renderSvg(art + "/logo.svg", 220));
        p.setFont(lightFont(64, 112));
        p.setPen(QColor("#ffffff"));
        p.drawText(QRectF(0, 310, 1200, 90), Qt::AlignHCenter, QStringLiteral("Nébula OS"));
    }
    saveImage(welcome, cal + "/welcome.png");
    saveImage(nebulaBackground(1200, 700, 5, true, 40), cal + "/slide-bg.png");
}

// ───────────────────────────────────────── calcul en flottants (comme numpy) pour les packs
constexpr int W = 2560, H = 1440;
using Plane = std::vector<float>;  // H × W
struct Rgb {
    float r, g, b;
};
Rgb hexRgb(const char* hex) {
    const QColor c(QString::fromLatin1(hex));
    return {float(c.redF()), float(c.greenF()), float(c.blueF())};
}
struct Image {
    std::vector<float> px = std::vector<float>(size_t(W) * H * 3, 0.0f);
    float* at(int x, int y) { return &px[(size_t(y) * W + x) * 3]; }
    const float* at(int x, int y) const { return &px[(size_t(y) * W + x) * 3]; }
};
template <typename F> Plane plane(F f) {
    Plane p(size_t(W) * H);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) p[size_t(y) * W + x] = float(f(x, y));
    return p;
}

// Flou gaussien de Pillow : trois flous « boîte » de rayon fractionnaire, bords étendus.
// Chaque passe glisse une somme : coût indépendant du rayon. Les lignes et les colonnes sont parcourues
// rangée par rangée (mémoire contiguë), toutes les couches à la fois.
void gaussianBlur(float* data, int channels, double radius) {
    if (radius <= 0) return;
    const double sigma2 = radius * radius / 3, L = std::sqrt(12.0 * sigma2 + 1.0), l = std::floor((L - 1.0) / 2.0);
    const double a = (2 * l + 1) * (l * (l + 1) - 3 * sigma2) / (6 * (sigma2 - (l + 1) * (l + 1)));
    const double r = l + a;
    const int ri = int(r);
    const double frac = r - ri, norm = 1.0 / (2 * r + 1);
    const size_t ch = size_t(channels), rowLen = size_t(W) * ch;
    // horizontal : une rangée copiée, puis une somme glissante par couche
    std::vector<float> row(rowLen);
    for (int pass = 0; pass < 3; ++pass)
        for (int y = 0; y < H; ++y) {
            float* out = data + size_t(y) * rowLen;
            std::copy(out, out + rowLen, row.begin());
            for (size_t c = 0; c < ch; ++c) {
                auto px = [&](int i) { return double(row[size_t(std::clamp(i, 0, W - 1)) * ch + c]); };
                double sum = 0;
                for (int k = -ri; k <= ri; ++k) sum += px(k);
                for (int x = 0; x < W; ++x) {
                    out[size_t(x) * ch + c] = float((sum + frac * (px(x - ri - 1) + px(x + ri + 1))) * norm);
                    sum += px(x + ri + 1) - px(x - ri);
                }
            }
        }
    // vertical : une somme par colonne, mise à jour une rangée entière à la fois
    std::vector<float> src(rowLen * size_t(H));
    std::vector<double> sum(rowLen);
    for (int pass = 0; pass < 3; ++pass) {
        std::copy(data, data + src.size(), src.begin());
        auto rowAt = [&](int y) { return src.data() + size_t(std::clamp(y, 0, H - 1)) * rowLen; };
        std::fill(sum.begin(), sum.end(), 0.0);
        for (int k = -ri; k <= ri; ++k) {
            const float* s = rowAt(k);
            for (size_t i = 0; i < rowLen; ++i) sum[i] += s[i];
        }
        for (int y = 0; y < H; ++y) {
            const float *before = rowAt(y - ri - 1), *after = rowAt(y + ri + 1), *leaving = rowAt(y - ri);
            float* out = data + size_t(y) * rowLen;
            for (size_t i = 0; i < rowLen; ++i) {
                out[i] = float((sum[i] + frac * (double(before[i]) + after[i])) * norm);
                sum[i] += double(after[i]) - leaving[i];
            }
        }
    }
}
float q8(float v) { return float(int(std::clamp(v, 0.0f, 1.0f) * 255.0f)) / 255.0f; }  // passage par uint8 (astype)
Plane soft(const Plane& mask, double radius) {
    Plane p(mask.size());
    for (size_t i = 0; i < p.size(); ++i) p[i] = q8(mask[i]) * 255.0f;
    gaussianBlur(p.data(), 1, radius);
    for (float& v : p) v = float(int(std::lround(v))) / 255.0f;
    return p;
}
Image blurImage(const Image& img, double radius) {
    Image b;
    for (size_t i = 0; i < b.px.size(); ++i) b.px[i] = q8(img.px[i]) * 255.0f;
    gaussianBlur(b.px.data(), 3, radius);
    for (float& v : b.px) v = float(int(std::lround(v))) / 255.0f;
    return b;
}
void over(Image& img, const Plane& mask, Rgb c, float alpha = 1.0f) {
    for (size_t i = 0; i < mask.size(); ++i) {
        const float m = std::clamp(mask[i], 0.0f, 1.0f) * alpha;
        float* p = &img.px[i * 3];
        p[0] = p[0] * (1 - m) + c.r * m;
        p[1] = p[1] * (1 - m) + c.g * m;
        p[2] = p[2] * (1 - m) + c.b * m;
    }
}
void over(Image& img, const Plane& mask, const char* hex, float alpha = 1.0f) { over(img, mask, hexRgb(hex), alpha); }
Image vgrad(const std::vector<std::pair<double, const char*>>& stops) {
    Image img;
    for (size_t s = 0; s + 1 < stops.size(); ++s) {
        const double p0 = stops[s].first, p1 = stops[s + 1].first;
        const Rgb c0 = hexRgb(stops[s].second), c1 = hexRgb(stops[s + 1].second);
        for (int y = 0; y < H; ++y) {
            const double v = double(y) / H;
            if (v < p0 || v > p1) continue;
            const float t = float(std::clamp((v - p0) / std::max(p1 - p0, 1e-6), 0.0, 1.0));
            const Rgb c{c0.r * (1 - t) + c1.r * t, c0.g * (1 - t) + c1.g * t, c0.b * (1 - t) + c1.b * t};
            for (int x = 0; x < W; ++x) {
                float* p = img.at(x, y);
                p[0] = c.r, p[1] = c.g, p[2] = c.b;
            }
        }
    }
    return img;
}
std::vector<float> ridge(double base, double amp, const std::vector<double>& freqs, uint32_t seed) {
    NpRandom rng(seed);
    std::vector<float> y(W, float(base));
    for (double f : freqs) {
        const double phase = rng.uniform(0, 6.28);
        for (int x = 0; x < W; ++x) y[size_t(x)] += float(amp / f * std::sin(double(x) / W * 2 * kPi * f + phase));
    }
    return y;
}
Plane below(const std::vector<float>& line) {
    return plane([&](int x, int y) { return float(y) / H >= line[size_t(x)] ? 1.0f : 0.0f; });
}
void grain(Image& img, double amount, uint32_t seed) {
    NpRandom rng(seed);
    for (float& v : img.px) v = std::clamp(v + float(rng.normal() * amount), 0.0f, 1.0f);
}
float U(int x) { return float(x) / W; }
float V(int y) { return float(y) / H; }

void savePack(const Image& img, const QString& name, const QString& title) {
    QImage out(W, H, QImage::Format_RGB888);
    for (int y = 0; y < H; ++y) {
        uchar* line = out.scanLine(y);
        for (int x = 0; x < W; ++x)
            for (int c = 0; c < 3; ++c) line[x * 3 + c] = uchar(int(std::clamp(img.at(x, y)[c], 0.0f, 1.0f) * 255.0f));
    }
    const QString d = g_root + "/livebuild/config/includes.chroot_after_packages/usr/share/wallpapers/" + name;
    saveImage(out, d + "/contents/images/2560x1440.png", 0);  // compression maximale
    saveImage(smooth(out, 400, 225), d + "/contents/screenshot.png", 0);
    writeText(d + "/metadata.json", metadata(name, title, true));
}

// ── Liquid Glass : formes de verre qui réfractent le fond, reflet sur le bord, ombre douce
Image glassBackground(const char* base, const std::vector<std::tuple<double, double, double, const char*, double>>& blobs) {
    Image img;
    const Rgb b = hexRgb(base);
    for (size_t i = 0; i < img.px.size(); i += 3) img.px[i] = b.r, img.px[i + 1] = b.g, img.px[i + 2] = b.b;
    for (const auto& [cx, cy, r, color, a] : blobs) {
        const Rgb c = hexRgb(color);
        const double rr = (r * W) * (r * W);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x) {
                const double d2 = ((x - cx * W) * (x - cx * W) + (y - cy * H) * (y - cy * H)) / rr;
                const float w = float(std::exp(-d2) * a);
                float* p = img.at(x, y);
                p[0] = p[0] * (1 - w) + c.r * w, p[1] = p[1] * (1 - w) + c.g * w, p[2] = p[2] * (1 - w) + c.b * w;
            }
    }
    return img;
}
Plane superellipse(double cx, double cy, double rx, double ry, double n) {
    return plane([=](int x, int y) {
        return std::pow(std::pow(std::abs(x - cx) / rx, n) + std::pow(std::abs(y - cy) / ry, n), 1.0 / n) - 1.0;
    });
}
void glass(Image& img, const Plane& sdf, const char* tintHex, bool light, double strength) {
    // np.gradient : différences centrées, d'un seul côté au bord
    auto at = [&](int x, int y) { return double(sdf[size_t(y) * W + x]); };
    auto gx = [&](int x, int y) { return x == 0 ? at(1, y) - at(0, y) : x == W - 1 ? at(x, y) - at(x - 1, y) : (at(x + 1, y) - at(x - 1, y)) / 2; };
    auto gy = [&](int x, int y) { return y == 0 ? at(x, 1) - at(x, 0) : y == H - 1 ? at(x, y) - at(x, y - 1) : (at(x, y + 1) - at(x, y - 1)) / 2; };
    const Image blurred = blurImage(img, 28);
    Plane shadow(sdf.size());
    for (size_t i = 0; i < sdf.size(); ++i) {
        const double mask = std::clamp(-sdf[i] / 0.004, 0.0, 1.0);
        const double s = std::clamp(1 - std::max(double(sdf[i]), 0.0) / 0.25, 0.0, 1.0);
        shadow[i] = float(s * s * (1 - mask));
    }
    shadow = soft(shadow, 40);
    const Rgb tint = hexRgb(tintHex);
    const double k = light ? 0.06 : 0.18, lift = light ? 0.015 : 0.03, rimK = light ? 0.55 : 0.75, shadowK = light ? 0.10 : 0.25;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x) {
            const size_t i = size_t(y) * W + x;
            const double d = sdf[i];
            const double inside = std::clamp(-d * 2.5, 0.0, 1.0), mask = std::clamp(-d / 0.004, 0.0, 1.0);
            const double softRing = std::clamp(1 - std::abs(d) / 0.07, 0.0, 1.0);
            const double dx = gx(x, y), dy = gy(x, y), norm = std::hypot(dx, dy) + 1e-6;
            const double push = (1 - inside) * (1 - inside) * 90 * strength;
            const int sx = int(std::clamp(x + dx / norm * push, 0.0, double(W - 1)));
            const int sy = int(std::clamp(y + dy / norm * push, 0.0, double(H - 1)));
            const float* refr = blurred.at(sx, sy);
            const double rim = softRing * softRing * softRing * (0.55 + 0.45 * (-dx - dy) / norm) * rimK;
            float* p = img.at(x, y);
            const float tintC[3] = {tint.r, tint.g, tint.b};
            for (int c = 0; c < 3; ++c) {
                const double out = refr[c] * (1 - k) + tintC[c] * k + lift + rim;
                const double base = p[c] * (1 - shadow[i] * shadowK);
                p[c] = float(std::clamp(base * (1 - mask) + out * mask, 0.0, 1.0));
            }
        }
}
Image liquidGlass(bool light) {
    Image img = light ? glassBackground("#eef3ff", {{0.15, 0.20, 0.45, "#a5c8ff", 0.95}, {0.85, 0.15, 0.40, "#ffc6e5", 0.85},
                                                    {0.70, 0.85, 0.50, "#9ff0e6", 0.80}, {0.25, 0.90, 0.35, "#c9b6ff", 0.85},
                                                    {0.52, 0.48, 0.22, "#f4f0ff", 0.45}})
                      : glassBackground("#05060f", {{0.18, 0.25, 0.40, "#1a4dff", 0.95}, {0.85, 0.20, 0.38, "#9b30ff", 0.85},
                                                    {0.72, 0.88, 0.45, "#00c2c7", 0.70}, {0.25, 0.92, 0.30, "#ff2d75", 0.55},
                                                    {0.50, 0.50, 0.30, "#0a0d24", 0.80}});
    const std::array<const char*, 3> tints = light ? std::array<const char*, 3>{"#ffffff", "#e6f0ff", "#fff0f8"}
                                                   : std::array<const char*, 3>{"#9fb6ff", "#c79bff", "#7fe8e3"};
    // trois formes de verre : une grande capsule, un squircle, une bulle
    glass(img, superellipse(W * 0.38, H * 0.52, W * 0.20, H * 0.16, 2.6), tints[0], light, 1.0);
    glass(img, superellipse(W * 0.70, H * 0.34, W * 0.11, W * 0.11, 4.5), tints[1], light, 0.9);
    glass(img, plane([](int x, int y) { return std::hypot(x - W * 0.63, y - H * 0.75) / (W * 0.06) - 1.0; }), tints[2], light, 0.8);
    grain(img, 0.008, 27);
    return img;
}

// ── packs Rétro, Lagon, Sylve, Dune, Encre
Image retro() {
    Image img = vgrad({{0, "#0b0221"}, {0.35, "#2b0b4f"}, {0.58, "#a4277a"}, {0.62, "#1a0533"}, {1, "#05010f"}});
    const double cx = 0.5, cy = 0.50, r = 0.17;
    auto d = [&](int x, int y) { return std::hypot((U(x) - cx) * W / H, V(y) - cy); };
    over(img, soft(plane([&](int x, int y) { return d(x, y) < r + 0.04 && V(y) < 0.6 ? 1.0f : 0.0f; }), 60), "#ff3d9a", 0.45f);
    const Rgb top = hexRgb("#ffd166"), bottom = hexRgb("#ff2e88");
    for (int y = 0; y < H; ++y) {  // soleil à bandes
        const bool stripe = std::sin((V(y) - 0.40) * 140) > -0.2 || V(y) < 0.46;
        if (!stripe || V(y) >= 0.6) continue;
        const float sg = float(std::clamp((V(y) - (cy - r)) / (2 * r), 0.0, 1.0));
        for (int x = 0; x < W; ++x)
            if (d(x, y) < r) {
                float* p = img.at(x, y);
                p[0] = top.r * (1 - sg) + bottom.r * sg, p[1] = top.g * (1 - sg) + bottom.g * sg, p[2] = top.b * (1 - sg) + bottom.b * sg;
            }
    }
    const Plane grid = plane([](int x, int y) {  // sol en grille perspective
        if (V(y) <= 0.6) return 0.0f;
        const double z = 1.0 / std::max(V(y) - 0.6, 1e-3);
        auto mod1 = [](double v) { return v - std::floor(v); };
        const double gx = std::abs(mod1((U(x) - 0.5) * z * 0.9) - 0.5), gz = std::abs(mod1(z * 0.12) - 0.5);
        return gx > 0.47 || gz > 0.46 ? 1.0f : 0.0f;
    });
    over(img, soft(grid, 1.2), "#ff4fd8", 0.9f);
    over(img, soft(grid, 8), "#ff4fd8", 0.35f);
    const std::vector<float> mountains = ridge(0.585, 0.05, {3, 7, 13}, 4);
    over(img, plane([&](int x, int y) { return V(y) >= mountains[size_t(x)] && V(y) < 0.6 ? 1.0f : 0.0f; }), "#14052b", 0.95f);
    grain(img, 0.012, 2);
    return img;
}
Image lagon() {
    Image img = vgrad({{0, "#03121f"}, {0.45, "#063d55"}, {1, "#0aa5a0"}});
    const std::vector<std::tuple<double, const char*, float>> waves = {
        {0.42, "#0b5d73", .55f}, {0.55, "#0e7c86", .6f}, {0.68, "#13a39b", .65f}, {0.80, "#2cc5b2", .7f}, {0.90, "#7ee8d6", .55f}};
    for (size_t i = 0; i < waves.size(); ++i) {
        const auto& [base, color, a] = waves[i];
        const std::vector<float> y = ridge(base, 0.03, {2, 5, 11}, 10 + uint32_t(i));
        over(img, soft(below(y), 6), color, a);
        over(img, soft(plane([&](int x, int yy) { const double t = (V(yy) - y[size_t(x)]) * H / 3; return float(std::exp(-t * t)); }), 2),
             "#d9fff7", 0.25f);
    }
    over(img, plane([](int x, int y) { return float(std::exp(-(std::pow((U(x) - 0.7) / 0.25, 2) + std::pow((V(y) - 0.15) / 0.2, 2)))); }),
         "#bdfcff", 0.25f);
    grain(img, 0.008, 3);
    return img;
}
Image sylve() {
    Image img = vgrad({{0, "#0d1f17"}, {0.5, "#2f5b43"}, {0.75, "#a9c7a0"}, {1, "#e7efe0"}});
    over(img, plane([](int x, int y) { return float(std::exp(-(std::pow((U(x) - 0.32) / 0.18, 2) + std::pow((V(y) - 0.38) / 0.16, 2)))); }),
         "#f6f2d4", 0.55f);
    const std::vector<std::tuple<double, const char*, double>> layers = {
        {0.48, "#5d8a6c", 0.04}, {0.58, "#3f6b50", 0.05}, {0.68, "#284d39", 0.05}, {0.80, "#163325", 0.06}, {0.92, "#0a1d14", 0.05}};
    for (size_t i = 0; i < layers.size(); ++i) {
        const auto& [base, color, amp] = layers[i];
        const std::vector<float> y = ridge(base, amp, {2, 6, 17, 41}, 20 + uint32_t(i));
        over(img, soft(below(y), 1.5), color, 1.0f);
        over(img, soft(plane([&](int x, int yy) { return std::clamp(1 - std::abs(V(yy) - y[size_t(x)] - 0.02f) / 0.05f, 0.0f, 1.0f); }), 20),
             "#dfeadb", 0.18f);
    }
    grain(img, 0.01, 4);
    return img;
}
Image dune() {
    Image img = vgrad({{0, "#f7d9b0"}, {0.45, "#f3b98a"}, {1, "#c96f4a"}});
    over(img, plane([](int x, int y) { return float(std::exp(-(std::pow((U(x) - 0.75) / 0.12, 2) + std::pow((V(y) - 0.22) / 0.12, 2)))); }),
         "#fff6e2", 0.8f);
    const std::vector<std::pair<double, const char*>> layers = {{0.52, "#e9a273"}, {0.64, "#d98a5c"}, {0.76, "#c27148"}, {0.88, "#9e5536"}};
    for (size_t i = 0; i < layers.size(); ++i) {
        const auto& [base, color] = layers[i];
        const std::vector<float> y = ridge(base, 0.06, {1.5, 3, 7}, 30 + uint32_t(i));
        const Rgb c = hexRgb(color);
        for (int yy = 0; yy < H; ++yy)
            for (int x = 0; x < W; ++x) {
                if (V(yy) < y[size_t(x)]) continue;
                const float shade = std::clamp((V(yy) - y[size_t(x)]) * 6, 0.0f, 1.0f), k = 1 - 0.25f * shade;
                float* p = img.at(x, yy);
                p[0] = c.r * k, p[1] = c.g * k, p[2] = c.b * k;
            }
        over(img, soft(plane([&](int x, int yy) { const double t = (V(yy) - y[size_t(x)]) * H / 2.5; return float(std::exp(-t * t)); }), 1),
             "#ffe3c4", 0.45f);
    }
    grain(img, 0.012, 5);
    return img;
}
Image encre() {
    Image img = vgrad({{0, "#0b0b0d"}, {1, "#18181c"}});
    Plane lines(size_t(W) * H, 0.0f);
    for (int k = 0; k < 46; ++k) {
        const double weight = 0.35 + 0.65 * std::sin(k / 46.0 * kPi);
        for (int x = 0; x < W; ++x) {
            const double u = U(x);
            const double yc = 0.18 + k * 0.014 + 0.08 * std::sin(u * 5.0 + k * 0.17) * std::exp(-std::pow((u - 0.55) / 0.35, 2));
            const int center = int(yc * H);
            for (int y = std::max(0, center - 8); y <= std::min(H - 1, center + 8); ++y) {  // au-delà : exp(-…) ≈ 0
                const double t = (V(y) - yc) * H / 1.3;
                float& v = lines[size_t(y) * W + x];
                v = std::max(v, float(std::exp(-t * t) * weight));
            }
        }
    }
    over(img, soft(lines, 0.6), "#e9e9ee", 0.85f);
    grain(img, 0.01, 6);
    return img;
}

}  // namespace

int main(int argc, char** argv) {
#ifndef Q_OS_WIN
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && qEnvironmentVariableIsEmpty("DISPLAY") &&
        qEnvironmentVariableIsEmpty("WAYLAND_DISPLAY"))
        qputenv("QT_QPA_PLATFORM", "offscreen");  // sans écran (CI, SSH)
#endif
    QGuiApplication app(argc, argv);  // polices et rendu SVG
    QStringList what;
    g_root = QStringLiteral(NEBULA_DEV_DIR);
    const QStringList args = app.arguments().mid(1);
    for (int i = 0; i < args.size(); ++i) {
        if (args[i] == "--root" && i + 1 < args.size()) g_root = args[++i];
        else if (QStringList{"all", "assets", "liquidglass", "packs"}.contains(args[i])) what << args[i];
        else {
            std::fprintf(stderr, "usage : nebula-artwork [all|assets|liquidglass|packs]... [--root <dossier du dépôt>]\n");
            return 2;
        }
    }
    g_root = QDir(g_root).absolutePath();
    if (!QFileInfo::exists(g_root + "/artwork/logo.svg")) {
        std::fprintf(stderr, "✗ %s n'est pas le dossier du dépôt Nébula OS (artwork/logo.svg absent)\n", qPrintable(g_root));
        return 1;
    }
    if (what.isEmpty() || what.contains("all")) what = {"assets", "liquidglass", "packs"};
    // fonds calculés (indépendants) en parallèle, pendant que le fil principal peint les images Qt ;
    // 4 à la fois au plus : chacun occupe environ 150 Mo pendant le calcul
    std::vector<std::function<void()>> jobs;
    if (what.contains("liquidglass")) {
        jobs.push_back([] { savePack(liquidGlass(true), "LiquidGlass", "Liquid Glass"); });
        jobs.push_back([] { savePack(liquidGlass(false), "LiquidGlassDark", "Liquid Glass Nuit"); });
    }
    if (what.contains("packs")) {
        jobs.push_back([] { savePack(retro(), "Retro", QStringLiteral("Rétro")); });
        jobs.push_back([] { savePack(lagon(), "Lagon", "Lagon"); });
        jobs.push_back([] { savePack(sylve(), "Sylve", "Sylve"); });
        jobs.push_back([] { savePack(dune(), "Dune", "Dune"); });
        jobs.push_back([] { savePack(encre(), "Encre", "Encre"); });
    }
    std::atomic<size_t> next{0};
    std::vector<std::thread> workers;
    const size_t threads = std::min<size_t>(jobs.size(), std::clamp(std::thread::hardware_concurrency(), 1u, 4u));
    for (size_t i = 0; i < threads; ++i)
        workers.emplace_back([&jobs, &next] {
            for (size_t j; (j = next++) < jobs.size();) jobs[j]();
        });
    if (what.contains("assets")) assets();
    for (std::thread& t : workers) t.join();
    std::printf("Terminé.\n");
    return 0;
}
