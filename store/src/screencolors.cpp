#include "screencolors.h"

#include <QList>
#include <QString>
#include <utility>
#include <algorithm>
#include <cmath>

namespace screencolors {
namespace {

using Vec = std::array<double, 3>;
struct Mat {
    double m[3][3] = {};
    Vec operator*(const Vec& v) const {
        return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2],
                m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
    }
    Mat operator*(const Mat& o) const {
        Mat r;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 3; ++k) r.m[i][j] += m[i][k] * o.m[k][j];
        return r;
    }
    Vec column(int j) const { return {m[0][j], m[1][j], m[2][j]}; }
    Mat inverse() const {
        const double a = m[0][0], b = m[0][1], c = m[0][2], d = m[1][0], e = m[1][1], f = m[1][2], g = m[2][0],
                     h = m[2][1], i = m[2][2];
        const double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
        Mat r;
        const double v[3][3] = {{e * i - f * h, c * h - b * i, b * f - c * e},
                                {f * g - d * i, a * i - c * g, c * d - a * f},
                                {d * h - e * g, b * g - a * h, a * e - b * d}};
        for (int r0 = 0; r0 < 3; ++r0)
            for (int c0 = 0; c0 < 3; ++c0) r.m[r0][c0] = v[r0][c0] / det;
        return r;
    }
};
Mat diag(const Vec& v) {
    Mat r;
    for (int i = 0; i < 3; ++i) r.m[i][i] = v[i];
    return r;
}
Vec xyToXYZ(double x, double y) { return {x / y, 1.0, (1.0 - x - y) / y}; }
std::array<double, 2> XYZtoxy(const Vec& v) {
    const double s = v[0] + v[1] + v[2];
    return {v[0] / s, v[1] / s};
}

constexpr double kGamma = 2.2;  // courbe de sortie de KWin pour un écran SDR sans profil
const Vec kD65 = xyToXYZ(0.3127, 0.3290);
const Vec kD50 = {0.9642, 1.0, 0.8249};  // illuminant de l'espace de connexion ICC

// RGB linéaire sRGB → XYZ (blanc D65), calculée depuis les primaires
const Mat& srgb() {
    static const Mat m = [] {
        Mat p;
        const Vec r = xyToXYZ(0.64, 0.33), g = xyToXYZ(0.30, 0.60), b = xyToXYZ(0.15, 0.06);
        for (int i = 0; i < 3; ++i) {
            p.m[i][0] = r[i];
            p.m[i][1] = g[i];
            p.m[i][2] = b[i];
        }
        return p * diag(p.inverse() * kD65);
    }();
    return m;
}
// Saturation autour de la luminance : 1 = identité ; les gris (R = V = B) ne bougent pas.
Mat saturation(double s) {
    Mat r;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r.m[i][j] = (1.0 - s) * srgb().m[1][j] + (i == j ? s : 0.0);
    return r;
}
// Adaptation chromatique de Bradford D65 → D50 (balise « chad »)
const Mat& chad() {
    static const Mat m = [] {
        Mat b;
        const double v[3][3] = {{0.8951, 0.2664, -0.1614}, {-0.7502, 1.7135, 0.0367}, {0.0389, -0.0685, 1.0296}};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) b.m[i][j] = v[i][j];
        const Vec src = b * kD65, dst = b * kD50;
        return b.inverse() * diag({dst[0] / src[0], dst[1] / src[1], dst[2] / src[2]}) * b;
    }();
    return m;
}
// Écran annoncé : RGB → XYZ (D65). KWin affiche alors x par M_annoncé⁻¹ · M_sRGB · x = S(vibrance) · x.
Mat declared(const Look& look) { return srgb() * saturation(100.0 / look.vibrance); }

// Point du lieu de Planck (Kim et al., 1667–25 000 K)
std::array<double, 2> planck(double t) {
    const double x = t <= 4000 ? -0.2661239e9 / (t * t * t) - 0.2343589e6 / (t * t) + 0.8776956e3 / t + 0.179910
                               : -3.0258469e9 / (t * t * t) + 2.1070379e6 / (t * t) + 0.2226347e3 / t + 0.240390;
    const double y = t <= 2222   ? -1.1063814 * x * x * x - 1.34811020 * x * x + 2.18555832 * x - 0.20219683
                     : t <= 4000 ? -0.9549476 * x * x * x - 1.37418593 * x * x + 2.09137015 * x - 0.16748867
                                 : 3.0817580 * x * x * x - 5.87338670 * x * x + 3.75112997 * x - 0.37001483;
    return {x, y};
}

// ── écriture ICC (gros-boutiste) ──
void u16(QByteArray& b, quint32 v) {
    b.append(char((v >> 8) & 0xff));
    b.append(char(v & 0xff));
}
void u32(QByteArray& b, quint32 v) {
    u16(b, v >> 16);
    u16(b, v & 0xffff);
}
void sig(QByteArray& b, const char* s) { b.append(s, 4); }
void s15(QByteArray& b, double v) { u32(b, quint32(qint32(std::lround(v * 65536.0)))); }
QByteArray xyzTag(const Vec& v) {
    QByteArray t;
    sig(t, "XYZ ");
    u32(t, 0);
    for (double c : v) s15(t, c);
    return t;
}
QByteArray mluc(const QString& text) {
    QByteArray t;
    sig(t, "mluc");
    u32(t, 0);
    u32(t, 1);   // un enregistrement
    u32(t, 12);  // taille d'un enregistrement
    u16(t, ('e' << 8) | 'n');
    u16(t, ('U' << 8) | 'S');
    u32(t, quint32(text.size() * 2));
    u32(t, 28);
    for (const QChar c : text) u16(t, c.unicode());
    return t;
}

}  // namespace

std::array<double, 3> whiteGains(int kelvin) {
    auto rgb = [](double t) {
        const auto [x, y] = planck(t);
        return srgb().inverse() * xyToXYZ(x, y);
    };
    const Vec ref = rgb(6500), v = rgb(std::clamp(kelvin, 1667, 25000));
    Vec g{v[0] / ref[0], v[1] / ref[1], v[2] / ref[2]};
    const double top = std::max({g[0], g[1], g[2]});
    for (double& c : g) c = std::clamp(c / top, 0.0, 1.0);
    return g;
}

double contrastCurve(double x, int contrast) {
    x = std::clamp(x, 0.0, 1.0);
    const double a = (contrast - 100) / 100.0 * 3.0;  // ±0,6 au plus : la pente reste > 0
    const double smooth = x * x * (3.0 - 2.0 * x);
    return std::clamp(x + a * (smooth - x), 0.0, 1.0);
}

QByteArray iccProfile(const Look& look) {
    const Mat m = chad() * declared(look);  // primaires adaptées à D50, comme l'exige l'ICC
    const Mat& c = chad();

    QByteArray curve;  // gamma 2,2 (u8Fixed8), partagée par les trois canaux
    sig(curve, "curv");
    u32(curve, 0);
    u32(curve, 1);
    u16(curve, quint32(std::lround(kGamma * 256)));
    u16(curve, 0);

    QByteArray vcgt;  // table : 3 canaux × 256 entrées × 16 bits
    sig(vcgt, "vcgt");
    u32(vcgt, 0);
    u32(vcgt, 0);  // type « table »
    u16(vcgt, 3);
    u16(vcgt, 256);
    u16(vcgt, 2);
    const std::array<double, 3> gain = whiteGains(look.temperature);
    for (int ch = 0; ch < 3; ++ch) {
        const double g = std::pow(gain[ch], 1.0 / kGamma);
        for (int i = 0; i < 256; ++i)
            u16(vcgt, quint32(std::lround(std::clamp(g * contrastCurve(i / 255.0, look.contrast), 0.0, 1.0) * 65535)));
    }

    QByteArray chadTag;
    sig(chadTag, "sf32");
    u32(chadTag, 0);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) s15(chadTag, c.m[i][j]);

    const QList<std::pair<const char*, QByteArray>> tags = {
        {"desc", mluc(QStringLiteral("Nébula — vibrance %1 %, %2 K, contraste %3 %")
                          .arg(look.vibrance).arg(look.temperature).arg(look.contrast))},
        {"cprt", mluc(QStringLiteral("CC0 — Nébula OS"))},
        {"wtpt", xyzTag(kD50)},
        {"chad", chadTag},
        {"rXYZ", xyzTag(m.column(0))},
        {"gXYZ", xyzTag(m.column(1))},
        {"bXYZ", xyzTag(m.column(2))},
        {"rTRC", curve},
        {"gTRC", curve},
        {"bTRC", curve},
        {"vcgt", vcgt},
    };
    QByteArray table, data;
    const quint32 start = 128 + 4 + 12 * quint32(tags.size());
    u32(table, quint32(tags.size()));
    for (const auto& [name, body] : tags) {
        sig(table, name);
        u32(table, start + quint32(data.size()));
        u32(table, quint32(body.size()));
        data += body;
        while (data.size() % 4) data.append('\0');
    }

    QByteArray h;
    u32(h, 128 + quint32(table.size() + data.size()));
    u32(h, 0);              // CMM
    u32(h, 0x04300000);     // version 4.3
    sig(h, "mntr");         // écran
    sig(h, "RGB ");
    sig(h, "XYZ ");
    for (int v : {2026, 1, 1, 0, 0, 0}) u16(h, quint32(v));  // date fixe : même réglage → mêmes octets
    sig(h, "acsp");
    for (int i = 0; i < 6; ++i) u32(h, 0);  // plateforme, drapeaux, fabricant, modèle, attributs (8 octets)
    u32(h, 0);              // intention : perceptuelle
    for (double v : kD50) s15(h, v);
    u32(h, 0);              // créateur
    h.append(QByteArray(16 + 28, '\0'));  // identifiant MD5 (facultatif) et réservé
    return h + table + data;
}

Gamut declaredGamut(const Look& look) {
    // comme KWin : primaires lues dans le profil (D50), ramenées au blanc natif par l'inverse de « chad »
    const Mat back = chad().inverse() * (chad() * declared(look));
    Gamut g;
    g.r = XYZtoxy(back.column(0));
    g.g = XYZtoxy(back.column(1));
    g.b = XYZtoxy(back.column(2));
    g.white = XYZtoxy(chad().inverse() * kD50);
    auto area = [](const std::array<double, 2>& p, const std::array<double, 2>& q, const std::array<double, 2>& r) {
        return std::abs((q[0] - p[0]) * (r[1] - p[1]) - (r[0] - p[0]) * (q[1] - p[1])) / 2.0;
    };
    g.area = area(g.r, g.g, g.b);
    g.whiteInside = std::abs(area(g.white, g.g, g.b) + area(g.r, g.white, g.b) + area(g.r, g.g, g.white) - g.area) <= 0.001;
    return g;
}

Simulator::Simulator(const Look& look) : m_sat(look.vibrance / 100.0) {
    const std::array<double, 3> lin = whiteGains(look.temperature);
    for (int c = 0; c < 3; ++c) m_gain[c] = std::pow(lin[c], 1.0 / kGamma);
    for (int i = 0; i < 256; ++i) m_lin[i] = float(std::pow(i / 255.0, kGamma));
    for (int i = 0; i < 1024; ++i) m_out[i] = contrastCurve(std::pow(i / 1023.0, 1.0 / kGamma), look.contrast);
}

std::uint32_t Simulator::map(std::uint32_t c) const {
    const double r = m_lin[(c >> 16) & 0xff], g = m_lin[(c >> 8) & 0xff], b = m_lin[c & 0xff];
    const Mat& m = srgb();
    const double y = m.m[1][0] * r + m.m[1][1] * g + m.m[1][2] * b;
    auto out = [&](double v, int ch) {
        const double lin = std::clamp(y + (v - y) * m_sat, 0.0, 1.0);
        return std::uint32_t(std::lround(m_out[size_t(std::lround(lin * 1023))] * m_gain[size_t(ch)] * 255));
    };
    return (c & 0xff000000u) | (out(r, 0) << 16) | (out(g, 1) << 8) | out(b, 2);
}

}  // namespace screencolors
