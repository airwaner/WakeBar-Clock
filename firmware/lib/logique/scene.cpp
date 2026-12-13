#include "scene.h"

#include <math.h>
#include <string.h>

#include "courant.h"

namespace wb {

namespace {

typedef Couleur Rvb;

// Couleurs « perçues » (avant gamma). À ajuster derrière le diffuseur réel.
const Rvb AMBRE = {1.00f, 0.30f, 0.00f};      // digits la nuit
const Rvb BLANC = {1.00f, 0.85f, 0.62f};      // digits le jour (blanc chaud)
const Rvb C_DODO = {1.00f, 0.10f, 0.00f};     // frise : zone « dodo »
const Rvb C_REVEIL = {1.00f, 0.80f, 0.00f};   // frise : zone « peut se réveiller »
const Rvb C_LEVER = {0.00f, 1.00f, 0.12f};    // frise : zone « peut se lever »
const Rvb C_ANNONCE = {0.00f, 0.55f, 1.00f};  // balayage de la grasse matinée

const float FOND_FRISE = 0.40f;       // intensité des zones par rapport au curseur
const float FRISE_VERTE = 0.60f;      // intensité de la frise entièrement verte
const float PERIODE_PULSATION = 4.0f; // secondes, heure non validée
const float RESPIRATION_MIN = 0.40f;  // curseur qui respire : intensité au creux (jamais éteint)

// Constantes de temps des fondus, en secondes.
const float TAU_NIVEAU = 0.8f;        // ~2,5 s pour redescendre après un tapotement
const float TAU_NIVEAU_MONTEE = 0.25f;
const float TAU_VISIBILITE = 0.5f;
const float TAU_FRISE = 0.8f;
const float TAU_TEINTE = 3.0f;
const float TAU_TEINTE_APERCU = 0.3f; // aperçu d'une couleur depuis la page web
const float TAU_LED = 0.12f;          // fondu propre à chaque LED (changement de minute)
const float DUREE_BASCULE = 3.0f;     // secondes : le rouge sort de la frise, le jaune s'étire (frise.h) ;
                                      // même durée pour le vert qui sort au coucher (v0.8.0)
const float TAU_ZONE = 0.8f;          // ~2,5 s : chiffres qui passent d'une couleur de zone à l'autre

// Seuil de visibilité (ParamScene) → niveau perçu minimal d'un groupe.
inline float plancher(uint16_t unites) {
    if (unites == 0) return 0.0f;
    if (unites >= UNITES_MAX) return 1.0f;
    return powf((float)unites / (float)UNITES_MAX, 1.0f / 2.2f);
}

// Niveau n d'un groupe relevé par son plancher p : 0 reste éteint, tout le reste part de p.
// Avec p = 0, n inchangé.
inline float etage(float n, float p) { return n > 0.0f ? p + (1.0f - p) * n : 0.0f; }

// Cible de la bascule : décompte 2 dès « peut se réveiller ». Le jour, la frise garde sa
// dernière image (elle s'éteint en fondu) : -1 = ne pas bouger.
inline float cibleZoom(const EntreeScene& e) {
    if (e.phase == Phase::Jour) return -1.0f;
    return e.phase == Phase::Dodo ? 0.0f : 1.0f;
}

// Frise de jour à montrer (v0.8.0) : journée en cours, et option cochée, ou pendant la sieste
// (la sieste allume la frise le temps de la sieste même sans l'option : les deux restent
// indépendantes).
inline bool vueJour(const EntreeScene& e) {
    return e.phase == Phase::Jour && e.journeeValide && (e.friseJour || e.enSieste);
}

// Courbe douce (départ et arrivée sans à-coup) appliquée à la rampe de la bascule.
inline float adoucir(float z) { return z * z * (3.0f - 2.0f * z); }

inline Rvb melange(const Rvb& a, const Rvb& b, float t) {
    return {a.r + (b.r - a.r) * t, a.v + (b.v - a.v) * t, a.b + (b.b - a.b) * t};
}

// ---- OKLab (Björn Ottosson, 2020) ----
// Les couleurs « perçues » sont traitées comme du sRGB (gamma 2,2, comme l'affichage).
struct Lab {
    float L, a, b;
};

inline float lin(float c) { return c <= 0.0f ? 0.0f : powf(c, 2.2f); }
inline float nonLin(float c) { return c <= 0.0f ? 0.0f : c >= 1.0f ? 1.0f : powf(c, 1.0f / 2.2f); }

Lab versLab(const Rvb& c) {
    const float r = lin(c.r), g = lin(c.v), b = lin(c.b);
    const float l = cbrtf(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
    const float m = cbrtf(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
    const float s = cbrtf(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
    return {0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s,
            1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s,
            0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s};
}

Rvb depuisLab(const Lab& k) {
    float l = k.L + 0.3963377774f * k.a + 0.2158037573f * k.b;
    float m = k.L - 0.1055613458f * k.a - 0.0638541728f * k.b;
    float s = k.L - 0.0894841775f * k.a - 1.2914855480f * k.b;
    l = l * l * l, m = m * m * m, s = s * s * s;
    return {nonLin(4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s),
            nonLin(-1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s),
            nonLin(-0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s)};
}

// Position (0 à 1) d'une LED des chiffres dans le dégradé.
float positionDegrade(int idx, Degrade d) {
    // Boîte englobante des 30 LED : x 34,5 → 117,5 ; y 24,5 → 47,5 ; centre (76 ; 36).
    const float X0 = 34.5f, X1 = 117.5f, Y0 = 24.5f, Y1 = 47.5f;
    float x, y;
    if (!posChiffre(idx, x, y)) return 0.0f;
    const float u = (x - X0) / (X1 - X0), w = (Y1 - y) / (Y1 - Y0);  // w : 0 en haut
    switch (d) {
        case Degrade::GaucheDroite: return u;
        case Degrade::HautBas: return w;
        case Degrade::DiagBas: return 0.5f * (u + w);           // haut gauche → bas droite
        case Degrade::DiagHaut: return 0.5f * (u + 1.0f - w);   // bas gauche → haut droite
        case Degrade::Circulaire: {
            // Elliptique (2026-11-27) : distances rapportées aux demi-dimensions de
            // l'afficheur, pour que le dégradé se voie aussi de haut en bas.
            const float DX = 41.5f, DY = 11.5f;
            static float rMax = 0.0f;
            if (rMax == 0.0f) {
                for (int i = 0; i < NB_A; i++) {
                    float xi, yi;
                    if (!posChiffre(i, xi, yi)) continue;
                    const float ex = (xi - 76.0f) / DX, ey = (yi - 36.0f) / DY;
                    const float ri = sqrtf(ex * ex + ey * ey);
                    if (ri > rMax) rMax = ri;
                }
            }
            const float ex = (x - 76.0f) / DX, ey = (y - 36.0f) / DY;
            const float r = sqrtf(ex * ex + ey * ey) / rMax;
            return r > 1.0f ? 1.0f : r;
        }
        default: return 0.0f;
    }
}

// Couleur des chiffres pendant la frise : celle de la zone en cours (v0.5.0) ; pendant la
// sieste, celle de la sieste (v0.8.0, choix de conception).
Rvb couleurZone(Phase ph) { return ph == Phase::Lever ? C_LEVER : ph == Phase::Reveil ? C_REVEIL : C_DODO; }
inline bool zoneActive(const EntreeScene& e) { return e.phase != Phase::Jour || e.enSieste; }
Rvb couleurZone(const EntreeScene& e, const ParamScene& p) { return e.phase == Phase::Jour ? p.sieste : couleurZone(e.phase); }

Rvb couleurNuit(Zone z) { return z == Zone::Dodo ? C_DODO : z == Zone::Reveil ? C_REVEIL : C_LEVER; }

inline void lisser(float& x, float cible, float dt, float tau) {
    x += (cible - x) * (1.0f - expf(-dt / tau));
}

inline void poser(float led[3], const Rvb& c, float k) {
    led[0] = c.r * k;
    led[1] = c.v * k;
    led[2] = c.b * k;
}

uint16_t tableGamma[1024];
bool tableGammaPrete = false;

void preparerGamma() {
    for (int i = 0; i < 1024; i++) {
        tableGamma[i] = (uint16_t)lroundf((float)UNITES_MAX * powf((float)i / 1023.0f, 2.2f));
    }
    tableGammaPrete = true;
}

}  // namespace

Scene::Scene() {
    memset(sortie_, 0, sizeof(sortie_));
    memset(contenuFrise_, 0, sizeof(contenuFrise_));
    if (!tableGammaPrete) preparerGamma();
}

uint16_t Scene::gamma(float percu) {
    if (!tableGammaPrete) preparerGamma();
    if (!(percu > 0.0f)) return 0;
    if (percu >= 1.0f) return UNITES_MAX;
    return tableGamma[(int)(percu * 1023.0f + 0.5f)];
}

void Scene::composer(const EntreeScene& e, const ParamScene& p, float cible[NB_LEDS][3]) {
    memset(cible, 0, sizeof(float) * NB_LEDS * 3);
    const bool annonce = e.annonce != Annonce::Aucune;

    // --- Digits, deux-points, jour ---
    // Heures, minutes, deux-points : couleur de jour, ou couleur de la zone de la frise tant
    // qu'elle est allumée (v0.5.0). Lettre du jour : couleur de son type de journée, avec le
    // glissement jour / nuit selon la teinte.
    Rvb couleur[NB_GROUPES], cJour[NB_GROUPES];
    for (int g = 0; g < NB_GROUPES; g++) {
        const CouleurGroupe& c = p.couleurs[0][g];
        const CouleurGroupe& k = (g == G_LETTRE) ? p.couleurs[jeu_][G_LETTRE] : c;  // lettre : type de journée
        cJour[g] = c.perso ? k.jour : BLANC;
        if (g == G_LETTRE) couleur[g] = melange(c.perso ? k.nuit : AMBRE, cJour[g], teinte_);
        else couleur[g] = annonce ? C_LEVER : melange(cJour[g], zone_, poidsZone_);
    }
    float pulsation = 1.0f;
    if (!e.heureValidee && !annonce) {
        pulsation = 0.55f + 0.45f * sinf(2.0f * (float)M_PI * (float)(tAnim_ / PERIODE_PULSATION));
    }
    // Niveaux de chaque groupe, relevés par leur seuil de visibilité (étalonnage).
    const float pD = plancher(p.seuilChiffres), pJ = plancher(p.seuilJours);
    float pF = plancher(p.seuilFrise) / FOND_FRISE;  // le seuil est celui d'une LED de zone
    if (pF > 1.0f) pF = 1.0f;
    const float niveauD = etage(niveau_, pD);
    const float niveauJ = etage(niveau_ * p.gainJours, pJ);
    const float niveauF = etage(niveau_ * p.gainFrise, pF);
    const float nd = annonce ? niveauD : niveauD * visDigits_ * pulsation;
    if (e.maj) {
        composerMaj(e, cible, niveauD, niveauF, niveauJ);
        return;
    }

    uint8_t masques[4];
    if (annonce) {
        masques[0] = SEGMENTS[(e.annonceHeure / 10) % 10];
        masques[1] = SEGMENTS[e.annonceHeure % 10];
        masques[2] = SEGMENTS[(e.annonceMinute / 10) % 10];
        masques[3] = SEGMENTS[e.annonceMinute % 10];
    } else if (e.message) {
        for (int d = 0; d < 4; d++) masques[d] = e.masquesMessage[d];
    } else if (!e.heureConnue) {
        masques[0] = masques[1] = masques[2] = masques[3] = SEGMENT_TIRET;
    } else {
        masques[0] = e.heure >= 10 ? SEGMENTS[(e.heure / 10) % 10] : 0;  // pas de zéro de tête
        masques[1] = SEGMENTS[e.heure % 10];
        masques[2] = SEGMENTS[(e.minute / 10) % 10];
        masques[3] = SEGMENTS[e.minute % 10];
    }
    for (int d = 0; d < 4; d++) {
        for (int s = 0; s < 7; s++) {
            if (masques[d] & (1 << s)) poser(cible[idxDigit(d) + s], couleur[d < 2 ? G_HEURES : G_MINUTES], nd);
        }
    }
    // Dégradé : recolore les LED allumées des chiffres et des deux-points (pas pendant
    // l'annonce). Il cède la place à la couleur de zone quand la frise s'allume.
    const bool degrade = !annonce && p.degrade.forme != Degrade::Aucun;
    Lab lab[2] = {};  // début, fin
    if (degrade) {
        lab[0] = versLab(p.degrade.debut);
        lab[1] = versLab(p.degrade.fin);
    }
    auto couleurDegrade = [&](int i, int) -> Rvb {
        const float t = positionDegrade(i, p.degrade.forme);
        const Lab& d = lab[0];
        const Lab& f = lab[1];
        const Rvb c = depuisLab({d.L + (f.L - d.L) * t, d.a + (f.a - d.a) * t, d.b + (f.b - d.b) * t});
        return melange(c, zone_, poidsZone_);
    };
    if (degrade) {
        for (int d = 0; d < 4; d++) {
            for (int s = 0; s < 7; s++) {
                const int i = idxDigit(d) + s;
                if (masques[d] & (1 << s)) poser(cible[i], couleurDegrade(i, d < 2 ? G_HEURES : G_MINUTES), nd);
            }
        }
    }
    // Deux-points : allumés la première moitié de chaque seconde si l'option est choisie
    // pour l'ambiance en cours (le fondu propre à chaque LED adoucit le clignotement).
    const bool sombre = e.apercu == Apercu::Nuit || (e.apercu != Apercu::Jour && e.sombre);
    const bool clignote = e.heureConnue && !annonce && (sombre ? p.clignoteNuit : p.clignoteJour);
    float np = (clignote && tAnim_ - debutSeconde_ >= 0.5) ? 0.0f : nd;
    if (e.message && !annonce) np = 0.0f;  // message : pas de deux-points
    for (int i = IDX_POINT_HAUT; i <= IDX_POINT_BAS; i++) {
        poser(cible[i], degrade ? couleurDegrade(i, G_POINTS) : couleur[G_POINTS], np);
    }
    if (e.heureConnue && e.jourSem >= 0 && e.jourSem <= 6) {
        poser(cible[idxJour(e.jourSem)], couleur[G_LETTRE], niveauJ * visDigits_ * pulsation);
    }
    // Tutoriel : parties masquées, et lettres choisies, chacune de la couleur de son type de journée.
    if (!e.montrerDigits) memset(cible, 0, sizeof(float) * NB_A * 3);
    if (!e.montrerJour) {
        for (int j = 0; j < 7; j++) poser(cible[idxJour(j)], BLANC, 0.0f);
    }
    if (e.masqueJours) {
        const bool perso = p.couleurs[0][G_LETTRE].perso;
        for (int j = 0; j < 7; j++) {
            if (!((e.masqueJours >> j) & 1)) continue;
            const CouleurGroupe& c = p.couleurs[e.jeuJours[j] <= 2 ? e.jeuJours[j] : 0][G_LETTRE];
            const Rvb cj = perso ? c.jour : BLANC, cn = perso ? c.nuit : AMBRE;
            poser(cible[idxJour(j)], melange(cn, cj, teinte_), niveauJ * visDigits_);
        }
    }

    // --- Frise ---
    if (annonce) {
        // Balayage bleu : de gauche à droite à l'activation, de droite à gauche à l'annulation.
        float a = e.annonceAvance * 2.0f;  // balayage sur la première moitié, puis maintien
        if (a > 1.0f) a = 1.0f;
        const float front = a * (float)NB_FRISE;
        for (int i = 0; i < NB_FRISE; i++) {
            const int rang = e.annonce == Annonce::Active ? i : NB_FRISE - 1 - i;
            float k = front - (float)rang;
            if (k < 0.0f) k = 0.0f;
            if (k > 1.0f) k = 1.0f;
            poser(cible[IDX_FRISE + i], C_ANNONCE, k * niveauF);
        }
        return;
    }
    // Respiration du curseur : maximum au début de chaque seconde, creux à la demi-seconde.
    float respiration = 1.0f;
    if (p.curseurRespire) {
        const float f = fmodf((float)(tAnim_ - debutSeconde_), 1.0f);
        respiration = p.curseurFranc ? (f < 0.5f ? 1.0f : RESPIRATION_MIN)
                                     : RESPIRATION_MIN + (1.0f - RESPIRATION_MIN) * (0.5f + 0.5f * cosf(2.0f * (float)M_PI * f));
    }
    const float fin = finFrise(frise);
    // Fond (zone, déjà à son intensité) + curseur de la couleur donnée.
    auto dessiner = [&](int i, Rvb fond, float kf, const Curseur& k, const Rvb& cCurseur) {
        fond = {fond.r * kf, fond.v * kf, fond.b * kf};
        float w = 0.0f;
        if (i == k.i0) w = k.w0;
        if (i == k.i1) w = k.w1;
        w *= e.curseur * respiration;
        poser(contenuFrise_[i], melange(fond, cCurseur, w), 1.0f);
    };
    if (e.phase == Phase::Lever) {
        for (int i = 0; i < NB_FRISE; i++) poser(contenuFrise_[i], C_LEVER, FRISE_VERTE);
    } else if (vueJour(e)) {
        // Frise de jour (v0.8.0) : vert, sieste à sa place, début de la nuit (rouge) au bout.
        const bool sieste = e.siesteFin > e.siesteDebut;
        float a = -1.0f, b = -1.0f;
        int milieu = -1;
        if (sieste) {
            a = positionJour(e.jourDebut, e.jourFin, e.siesteDebut, frise);
            b = positionJour(e.jourDebut, e.jourFin, e.siesteFin, frise);
            milieu = (int)(0.5f * (a + b));  // une sieste courte occupe au moins une LED
        }
        const Curseur k = poidsCurseur(positionJour(e.jourDebut, e.jourFin, e.maintenant, frise), frise.nbLeds, p.curseurPrecis);
        for (int i = 0; i < NB_FRISE; i++) {
            const float u = (float)i + 0.5f;
            if (u < fin) {
                const bool s = sieste && ((u >= a && u < b) || i == milieu);
                dessiner(i, s ? p.sieste : C_LEVER, FOND_FRISE, k, p.curseurJour);
            } else {
                dessiner(i, couleurNuit(zoneDeLed(e.nuit, (int)(u - fin), frise, 0.0f)), FOND_FRISE, k, p.curseurJour);
            }
        }
    } else if (e.phase != Phase::Jour) {
        const float z = adoucir(zoom_);
        // Bascule du coucher (v0.8.0) : la vue glisse de s = 0 (jour) à s = fin (nuit) ; la LED i
        // montre le point virtuel i + s (frise.h). Hors bascule, s = fin : la frise de nuit seule.
        const float s = fin * adoucir(coucher_);
        const Curseur k = poidsCurseur(positionCurseur(e.nuit, e.maintenant, frise, z) + fin - s, frise.nbLeds, p.curseurPrecis);
        for (int i = 0; i < NB_FRISE; i++) {
            const float v = (float)i + 0.5f + s;
            Zone zl = Zone::Lever;  // partie « journée » : verte
            Rvb fond = C_LEVER;
            if (v >= fin) {
                zl = zoneDeLed(e.nuit, (int)(v - fin), frise, z);
                fond = couleurNuit(zl);
            }
            const float kf = ((e.masqueZones >> (int)zl) & 1) ? FOND_FRISE : 0.0f;  // tutoriel : zones montrées une à une
            dessiner(i, fond, kf, k, p.curseurNuit);
        }
    }
    // En journée, contenuFrise_ garde sa dernière image : elle s'éteint en fondu par friseOn_.
    const float nf = e.montrerFrise ? niveauF * visFrise_ * friseOn_ : 0.0f;
    for (int i = 0; i < NB_FRISE; i++) {
        for (int c = 0; c < 3; c++) cible[IDX_FRISE + i][c] = contenuFrise_[i][c] * nf;
    }
}

// Mise à jour du logiciel (v0.9.0, choix de conception : « qu'on ne puisse pas la louper »).
// Couleurs et mouvement qui n'existent dans aucun état normal : « UPdt » en magenta ; frise
// remplie de magenta au fil de l'avancement, le reste en violet sombre, une comète blanche qui
// fait l'aller-retour (1,6 s) ; un chenillard blanc sur les lettres des jours. Fin : « donE » et
// frise verte, ou « Err » et frise rouge clignotante.
void Scene::composerMaj(const EntreeScene& e, float cible[NB_LEDS][3], float nd, float nf, float nj) const {
    static const Rvb MAGENTA = {1.00f, 0.00f, 0.55f};
    static const Rvb VIOLET = {0.35f * 0.30f, 0.00f, 1.00f * 0.30f};
    static const Rvb ROUGE = {1.00f, 0.05f, 0.00f};
    static const Rvb BLANC_PUR = {1.00f, 1.00f, 1.00f};
    const float t = (float)tAnim_;
    uint8_t m[4] = {LETTRE_U, LETTRE_P, LETTRE_d, LETTRE_t};
    Rvb cd = MAGENTA;
    if (e.majFin == 1) {
        const uint8_t f[4] = {LETTRE_d, LETTRE_o, LETTRE_n, LETTRE_E};
        memcpy(m, f, 4);
        cd = C_LEVER;
    } else if (e.majFin == 2) {
        const uint8_t f[4] = {LETTRE_E, LETTRE_r, LETTRE_r, 0};
        memcpy(m, f, 4);
        cd = ROUGE;
    }
    for (int d = 0; d < 4; d++) {
        for (int s = 0; s < 7; s++) {
            if (m[d] & (1 << s)) poser(cible[idxDigit(d) + s], cd, nd);
        }
    }
    if (e.majFin == 1) {
        for (int i = 0; i < NB_FRISE; i++) poser(cible[IDX_FRISE + i], C_LEVER, nf * FRISE_VERTE);
        return;
    }
    if (e.majFin == 2) {
        const float k = fmodf(t, 0.5f) < 0.25f ? 1.0f : 0.15f;
        for (int i = 0; i < NB_FRISE; i++) poser(cible[IDX_FRISE + i], ROUGE, nf * FOND_FRISE * k);
        return;
    }
    poser(cible[idxJour((int)(t * 8.0f) % 7)], BLANC_PUR, nj);
    float a = e.majAvance;
    if (!(a > 0.0f)) a = 0.0f;
    if (a > 1.0f) a = 1.0f;
    const float plein = a * (float)NB_FRISE;
    const float ph = fmodf(t / 1.6f, 1.0f);
    const float x = (ph < 0.5f ? ph * 2.0f : 2.0f - ph * 2.0f) * (float)(NB_FRISE - 1);
    for (int i = 0; i < NB_FRISE; i++) {
        float k = plein - (float)i;
        if (k < 0.0f) k = 0.0f;
        if (k > 1.0f) k = 1.0f;
        const Rvb fond = melange(VIOLET, MAGENTA, k);
        float w = 1.0f - fabsf((float)i - x) / 2.5f;
        if (w < 0.0f) w = 0.0f;
        const Rvb f = {fond.r * FOND_FRISE, fond.v * FOND_FRISE, fond.b * FOND_FRISE};
        poser(cible[IDX_FRISE + i], melange(f, BLANC_PUR, w), nf);
    }
}

// Jeu de couleurs et teinte visés : l'aperçu depuis la page web force le jeu et la teinte
// (jour ou nuit) en cours de réglage, pour que le parent voie la couleur qu'il choisit.
static void couleurs(const EntreeScene& e, const ParamScene&, int& jeu, float& teinte, bool& vite) {
    jeu = 0;
    if (e.sansEcole) jeu = 1;
    if (e.vacances) jeu = 2;
    if (e.apercuJeu >= 0 && e.apercuJeu <= 2) jeu = e.apercuJeu;
    teinte = e.teinte;
    vite = false;
    if (e.apercu == Apercu::Jour) teinte = 1.0f, vite = true;
    if (e.apercu == Apercu::Nuit) teinte = 0.0f, vite = true;
}

static void ambiance(const EntreeScene& e, const ParamScene& p, float& niveau, float& visD, float& visF) {
    const float jour = p.lumJour * PLAFOND_JOUR;
    niveau = e.sombre ? p.lumNuit : jour;
    visD = (e.sombre && !p.nuitDigits) ? 0.0f : 1.0f;
    visF = (e.sombre && !p.nuitFrise) ? 0.0f : 1.0f;
    if (e.tapActif || e.annonce != Annonce::Aucune || e.maj) {
        if (p.lumTap > niveau) niveau = p.lumTap;
        visD = visF = 1.0f;
    }
    switch (e.apercu) {
        case Apercu::Jour: niveau = jour; visD = visF = 1.0f; break;
        case Apercu::Nuit: niveau = p.lumNuit; visD = visF = 1.0f; break;
        case Apercu::Tap: niveau = p.lumTap; visD = visF = 1.0f; break;
        default: break;
    }
}

void Scene::pas(const EntreeScene& e, const ParamScene& p, float dt) {
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.5f) dt = 0.5f;
    tAnim_ += dt;
    if (e.seconde != seconde_) {
        seconde_ = e.seconde;
        debutSeconde_ = tAnim_;
    }

    float niveau, visD, visF;
    ambiance(e, p, niveau, visD, visF);
    lisser(niveau_, niveau, dt, niveau > niveau_ ? TAU_NIVEAU_MONTEE : TAU_NIVEAU);
    lisser(visDigits_, visD, dt, TAU_VISIBILITE);
    lisser(visFrise_, visF, dt, TAU_VISIBILITE);
    lisser(friseOn_, (e.phase != Phase::Jour || vueJour(e)) ? 1.0f : 0.0f, dt, TAU_FRISE);
    {   // bascule de la frise : rampe linéaire de DUREE_BASCULE, dans un sens ou dans l'autre
        const float c = cibleZoom(e), pasZoom = dt / DUREE_BASCULE;
        if (c >= 0.0f) zoom_ = c > zoom_ ? (zoom_ + pasZoom < c ? zoom_ + pasZoom : c) : (zoom_ - pasZoom > c ? zoom_ - pasZoom : c);
    }
    // Bascule du coucher (v0.8.0) : la journée repart toujours de la vue de jour ; au coucher, le
    // vert glisse hors de la frise en DUREE_BASCULE ; sans frise de jour, la nuit s'affiche directement.
    if (e.phase == Phase::Jour) {
        coucher_ = vueJour(e) ? 0.0f : 1.0f;
        if (vueJour(e)) zoom_ = 0.0f;  // la nuit qui entrera au coucher commence au décompte 1
    }
    else if (e.phase == Phase::Dodo) coucher_ = coucher_ + dt / DUREE_BASCULE < 1.0f ? coucher_ + dt / DUREE_BASCULE : 1.0f;
    else coucher_ = 1.0f;
    float teinte;
    bool vite;
    couleurs(e, p, jeu_, teinte, vite);
    lisser(teinte_, teinte, dt, vite ? TAU_TEINTE_APERCU : TAU_TEINTE);
    // Chiffres : vers la couleur de la zone en cours tant que la frise de nuit est allumée, ou
    // de la sieste pendant la sieste.
    lisser(poidsZone_, zoneActive(e) ? 1.0f : 0.0f, dt, TAU_ZONE);
    if (zoneActive(e)) {
        const Rvb z = couleurZone(e, p);
        lisser(zone_.r, z.r, dt, TAU_ZONE);
        lisser(zone_.v, z.v, dt, TAU_ZONE);
        lisser(zone_.b, z.b, dt, TAU_ZONE);
    }

    float cible[NB_LEDS][3];
    composer(e, p, cible);
    if (e.voile < 1.0f) {
        const float v = e.voile > 0.0f ? e.voile : 0.0f;
        for (int i = 0; i < NB_LEDS; i++) {
            for (int c = 0; c < 3; c++) cible[i][c] *= v;
        }
    }
    const float k = 1.0f - expf(-dt / TAU_LED);
    for (int i = 0; i < NB_LEDS; i++) {
        // Clignotement « franc » : pas de fondu propre à la LED (deux-points, ou frise).
        const bool franc = (p.pointsFrancs && (i == IDX_POINT_HAUT || i == IDX_POINT_BAS)) || (p.curseurFranc && est2020(i));
        const float ki = franc ? 1.0f : k;
        for (int c = 0; c < 3; c++) sortie_[i][c] += (cible[i][c] - sortie_[i][c]) * ki;
    }
}

void Scene::figer(const EntreeScene& e, const ParamScene& p) {
    ambiance(e, p, niveau_, visDigits_, visFrise_);
    friseOn_ = (e.phase != Phase::Jour || vueJour(e)) ? 1.0f : 0.0f;
    if (cibleZoom(e) >= 0.0f) zoom_ = cibleZoom(e);
    coucher_ = vueJour(e) ? 0.0f : 1.0f;
    if (vueJour(e)) zoom_ = 0.0f;
    bool vite;
    couleurs(e, p, jeu_, teinte_, vite);
    poidsZone_ = zoneActive(e) ? 1.0f : 0.0f;
    if (zoneActive(e)) zone_ = couleurZone(e, p);
    seconde_ = e.seconde;
    debutSeconde_ = tAnim_;
    composer(e, p, sortie_);
}

void Scene::consignes(uint16_t out[NB_CANAUX]) const {
    for (int i = 0; i < NB_LEDS; i++) {
        for (int c = 0; c < 3; c++) out[i * 3 + c] = gamma(sortie_[i][c]);
    }
}

}  // namespace wb
