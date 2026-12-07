#include "frise.h"

namespace wb {

float finFrise(const ParamFrise& p) { return (float)(p.nbLeds - p.nbVert); }

float limiteJaune(const Nuit& n, const ParamFrise& p) {
    if (n.reveil >= n.lever) return finFrise(p);  // pas de jaune : tout est rouge
    if (n.reveil <= n.coucher) return 0.0f;       // pas de rouge : tout est jaune
    const float a = finFrise(p) - (float)p.nbJaune;
    return a > 0.0f ? a : 0.0f;
}

float positionNuit(const Nuit& n, int64_t t, const ParamFrise& p) {
    const float fin = finFrise(p);
    if (t <= n.coucher) return 0.0f;
    if (t >= n.lever) return fin;
    const float a = limiteJaune(n, p);
    int64_t r = n.reveil;
    if (r < n.coucher) r = n.coucher;
    if (r > n.lever) r = n.lever;
    if (t < r) return a * (float)((double)(t - n.coucher) / (double)(r - n.coucher));
    return a + (fin - a) * (float)((double)(t - r) / (double)(n.lever - r));
}

// Fenêtre visible [g ; fin] de l'échelle de nuit, étirée sur [0 ; fin] à l'écran.
static float gaucheVue(const Nuit& n, const ParamFrise& p, float zoom) {
    if (zoom < 0.0f) zoom = 0.0f;
    if (zoom > 1.0f) zoom = 1.0f;
    float g = limiteJaune(n, p) * zoom;
    const float fin = finFrise(p);
    if (g > fin - 1.0f) g = fin - 1.0f;  // jamais une fenêtre de moins d'une LED
    if (g < 0.0f) g = 0.0f;
    return g;
}

float positionCurseur(const Nuit& n, int64_t t, const ParamFrise& p, float zoom) {
    const float fin = finFrise(p), g = gaucheVue(n, p, zoom);
    const float x = (positionNuit(n, t, p) - g) * fin / (fin - g);
    return x < 0.0f ? 0.0f : x;  // pendant la bascule vers le décompte 2 seulement
}

Zone zoneDeLed(const Nuit& n, int i, const ParamFrise& p, float zoom) {
    if (i >= p.nbLeds - p.nbVert) return Zone::Lever;
    const float fin = finFrise(p), g = gaucheVue(n, p, zoom);
    const float u = g + ((float)i + 0.5f) * (fin - g) / fin;  // centre de la LED, en échelle de nuit
    return u < limiteJaune(n, p) ? Zone::Dodo : Zone::Reveil;
}

float positionJour(int64_t debut, int64_t fin, int64_t t, const ParamFrise& p) {
    if (fin <= debut || t <= debut) return 0.0f;
    if (t >= fin) return finFrise(p);
    return finFrise(p) * (float)((double)(t - debut) / (double)(fin - debut));
}

Curseur poidsCurseur(float x, int nbLeds, bool precis) {
    if (precis) {
        Curseur k;
        k.i0 = x < 0.0f ? 0 : (int)x;
        if (k.i0 > nbLeds - 1) k.i0 = nbLeds - 1;
        k.i1 = -1;
        k.w0 = 1.0f;
        k.w1 = 0.0f;
        return k;
    }
    float c = x - 0.5f;  // coordonnée en « centres de LED »
    if (c < 0.0f) c = 0.0f;
    if (c > (float)(nbLeds - 1)) c = (float)(nbLeds - 1);
    Curseur k;
    k.i0 = (int)c;
    if (k.i0 > nbLeds - 2) k.i0 = nbLeds - 2;
    k.i1 = k.i0 + 1;
    k.w1 = c - (float)k.i0;
    k.w0 = 1.0f - k.w1;
    return k;
}

}  // namespace wb
