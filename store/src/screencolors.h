// Couleurs de l'écran : vibrance, température (froid ↔ chaud) et contraste, pour tout le bureau.
//
// KWin (Plasma 6, Wayland) sait corriger l'écran avec un profil ICC : on lui donne un profil « matrice + courbes »
// qui décrit un écran sRGB un peu différent du vrai, et KWin compense pour tout ce qui s'affiche :
//  - vibrance : primaires annoncées plus proches du blanc (plus vives à l'écran) ou plus loin (plus douces) ;
//    la luminance et le blanc ne bougent pas (matrice de saturation, qui laisse les gris intacts) ;
//  - température et contraste : table « vcgt » (une courbe par canal, appliquée en sortie).
// Le profil est écrit par nebula-system screen-colors et posé avec kscreen-doctor (output.X.iccprofile).
// Qt Core seulement (pas Qt GUI) : partagé par le store (aperçu, auto-tests) et nebula-system (application).
#pragma once
#include <QByteArray>
#include <array>
#include <cstdint>

namespace screencolors {

constexpr int kVibranceMin = 50, kVibranceMax = 170;     // %  (100 = d'origine)
constexpr int kTempMin = 4000, kTempMax = 10000;         // K  (6500 = neutre, plus bas = plus chaud)
constexpr int kContrastMin = 80, kContrastMax = 120;     // %  (100 = d'origine)

struct Look {
    int vibrance = 100;
    int temperature = 6500;
    int contrast = 100;
    bool neutral() const { return vibrance == 100 && temperature == 6500 && contrast == 100; }
    bool valid() const {
        return vibrance >= kVibranceMin && vibrance <= kVibranceMax && temperature >= kTempMin &&
               temperature <= kTempMax && contrast >= kContrastMin && contrast <= kContrastMax;
    }
    bool operator==(const Look&) const = default;
};

// Gains linéaires (R, V, B) du blanc à cette température, le plus fort à 1 ; 6500 K → (1, 1, 1).
std::array<double, 3> whiteGains(int kelvin);
// Courbe de contraste (valeur encodée 0..1 → 0..1), croissante, 0 et 1 fixes.
double contrastCurve(double x, int contrast);

// Profil ICC v4 complet (classe « mntr », matrice + courbes gamma 2,2, vcgt 256 entrées).
QByteArray iccProfile(const Look& look);

// Gamut annoncé à KWin, tel qu'il le vérifie (Colorimetry::isValid) : aire du triangle xy et blanc à l'intérieur.
struct Gamut {
    std::array<double, 2> r, g, b, white;
    double area = 0;
    bool whiteInside = false;
};
Gamut declaredGamut(const Look& look);

// Aperçu dans le store : la couleur telle qu'elle apparaîtra à l'écran avec ce réglage.
class Simulator {
public:
    explicit Simulator(const Look& look);
    std::uint32_t map(std::uint32_t argb) const;  // couleur 0xAARRGGBB (QRgb)

private:
    double m_sat;
    std::array<double, 3> m_gain;  // gains encodés
    std::array<float, 256> m_lin;  // encodé → linéaire
    std::array<double, 1024> m_out;  // linéaire (×1023) → encodé, contraste compris
};

}  // namespace screencolors
