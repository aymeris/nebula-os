// Vérifie un profil de « Couleurs de l'écran » avec lcms2, la bibliothèque que KWin utilise pour le lire.
//   icc-check <profil.icc> <vibrance %> <température K> <contraste %>
// Le profil doit être un profil d'écran RGB/XYZ lisible, avec primaires, courbes et vcgt, et produire l'effet
// annoncé : couleurs plus ou moins vives (gris intacts), blanc plus chaud ou plus froid, contraste.
// Code de retour : 0 si tout est bon, 1 sinon (chaque problème est affiché).
#include <lcms2.h>

#include <cmath>
#include <initializer_list>
#include <cstdio>
#include <cstdlib>

namespace {

int g_failures = 0;
void check(bool ok, const char* what) {
    std::printf("%s  %s\n", ok ? "OK   " : "ÉCHEC", what);
    if (!ok) ++g_failures;
}

// écran sRGB « gamma 2,2 », comme KWin sans profil : la référence d'origine
cmsHPROFILE reference() {
    cmsCIExyY white;
    cmsWhitePointFromTemp(&white, 6504);
    const cmsCIExyYTRIPLE primaries = {{0.64, 0.33, 1.0}, {0.30, 0.60, 1.0}, {0.15, 0.06, 1.0}};
    cmsToneCurve* g = cmsBuildGamma(nullptr, 2.2);
    cmsToneCurve* curves[3] = {g, g, g};
    cmsHPROFILE p = cmsCreateRGBProfile(&white, &primaries, curves);
    cmsFreeToneCurve(g);
    return p;
}

double chroma(const double* rgb) {
    const double mx = std::fmax(rgb[0], std::fmax(rgb[1], rgb[2])), mn = std::fmin(rgb[0], std::fmin(rgb[1], rgb[2]));
    return mx - mn;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 5) {
        std::fprintf(stderr, "usage : icc-check <profil.icc> <vibrance> <température> <contraste>\n");
        return 2;
    }
    const int vibrance = std::atoi(argv[2]), temp = std::atoi(argv[3]), contrast = std::atoi(argv[4]);
    std::printf("── %s (vibrance %d %%, %d K, contraste %d %%)\n", argv[1], vibrance, temp, contrast);
    cmsHPROFILE p = cmsOpenProfileFromFile(argv[1], "r");
    check(p != nullptr, "profil lu par lcms2");
    if (!p) return 1;
    check(cmsGetDeviceClass(p) == cmsSigDisplayClass, "classe « écran » (sinon KWin le refuse)");
    check(cmsGetColorSpace(p) == cmsSigRgbData && cmsGetPCS(p) == cmsSigXYZData, "RGB vers XYZ");
    check(cmsIsMatrixShaper(p), "profil matrice + courbes");
    bool tags = true;
    for (cmsTagSignature t : {cmsSigMediaWhitePointTag, cmsSigChromaticAdaptationTag, cmsSigRedColorantTag, cmsSigGreenColorantTag,
                              cmsSigBlueColorantTag, cmsSigRedTRCTag, cmsSigGreenTRCTag, cmsSigBlueTRCTag})
        tags = tags && cmsReadTag(p, t) != nullptr;
    check(tags, "blanc, adaptation, primaires et courbes lisibles");
    for (cmsTagSignature t : {cmsSigRedTRCTag, cmsSigGreenTRCTag, cmsSigBlueTRCTag}) {
        const auto* c = static_cast<const cmsToneCurve*>(cmsReadTag(p, t));
        if (c) check(cmsIsToneCurveMonotonic(c) && cmsEvalToneCurveFloat(c, 1.0f) > 0.99f, "courbe croissante (exigé par KWin)");
    }

    const auto* vcgt = static_cast<cmsToneCurve* const*>(cmsReadTag(p, cmsSigVcgtTag));
    check(vcgt != nullptr, "table vcgt lisible (température et contraste)");
    if (vcgt) {
        const float r = cmsEvalToneCurveFloat(vcgt[0], 1.0f), b = cmsEvalToneCurveFloat(vcgt[2], 1.0f);
        if (temp < 6500) check(b < r - 0.02f, "plus chaud : moins de bleu que de rouge sur le blanc");
        else if (temp > 6500) check(r < b - 0.02f, "plus froid : moins de rouge que de bleu sur le blanc");
        else check(std::fabs(r - 1) < 0.002f && std::fabs(b - 1) < 0.002f, "6500 K : blanc intact");
        const float q = cmsEvalToneCurveFloat(vcgt[1], 0.25f) / cmsEvalToneCurveFloat(vcgt[1], 1.0f);
        if (contrast > 100) check(q < 0.245f, "plus de contraste : ombres plus sombres");
        else if (contrast < 100) check(q > 0.255f, "moins de contraste : ombres plus claires");
        else check(std::fabs(q - 0.25f) < 0.004f, "contraste d'origine : courbe droite");
    }

    // ce que KWin fait : une couleur sRGB convertie vers l'écran décrit par le profil
    cmsHPROFILE ref = reference();
    cmsHTRANSFORM tr = cmsCreateTransform(ref, TYPE_RGB_DBL, p, TYPE_RGB_DBL, INTENT_RELATIVE_COLORIMETRIC, cmsFLAGS_NOCACHE);
    check(tr != nullptr, "conversion sRGB → écran possible");
    if (tr) {
        const double gray[3] = {0.5, 0.5, 0.5}, color[3] = {0.7, 0.45, 0.35};
        double g[3], c[3];
        cmsDoTransform(tr, gray, g, 1);
        cmsDoTransform(tr, color, c, 1);
        check(chroma(g) < 0.01, "les gris restent gris");
        const double before = chroma(color), after = chroma(c);
        if (vibrance > 100) check(after > before * 1.05, "vibrance : couleurs plus vives");
        else if (vibrance < 100) check(after < before * 0.95, "vibrance : couleurs plus douces");
        else check(std::fabs(after - before) < 0.01, "vibrance d'origine : couleurs intactes");
        cmsDeleteTransform(tr);
    }
    cmsCloseProfile(ref);
    cmsCloseProfile(p);
    return g_failures ? 1 : 0;
}
