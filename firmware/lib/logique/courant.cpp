#include "courant.h"

namespace wb {

static const float SEUILS[NB_PLAFONDS - 1] = {4.60f, 4.75f, 4.90f};
static const int PLAFONDS[NB_PLAFONDS] = {250, 400, 600, 800};
static const float HYSTERESIS = 0.05f;

int plafond_mA(int indice) {
    if (indice < 0) indice = 0;
    if (indice >= NB_PLAFONDS) indice = NB_PLAFONDS - 1;
    return PLAFONDS[indice];
}

int indicePlafond(float vbus, int indiceActuel) {
    int bas = 0, haut = 0;
    for (int i = 0; i < NB_PLAFONDS - 1; i++) {
        if (vbus > SEUILS[i]) bas++;
        if (vbus > SEUILS[i] + HYSTERESIS) haut++;
    }
    if (bas < indiceActuel) return bas;    // la tension s'affaisse : on descend tout de suite
    if (haut > indiceActuel) return haut;  // elle remonte franchement : on remonte
    return indiceActuel;
}

float courantLumiere_mA(uint32_t somme5050, uint32_t somme2020, const ParamCourant& p) {
    return ((float)somme5050 * p.mA5050 + (float)somme2020 * p.mA2020) / (float)UNITES_MAX;
}

float echelleEcretage(float courantLumiere, float plafondTotal_mA, const ParamCourant& p) {
    float budget = plafondTotal_mA - p.fixe_mA;
    if (budget < p.min_mA) budget = p.min_mA;
    if (courantLumiere <= budget) return 1.0f;
    return budget / courantLumiere;
}

float ecreter(const uint16_t entree[NB_CANAUX], uint16_t sortie[NB_CANAUX], float plafondTotal_mA,
              const ParamCourant& p, float* courantApres) {
    uint32_t s5050 = 0, s2020 = 0;
    for (int i = 0; i < NB_LEDS; i++) {
        const uint32_t s = (uint32_t)entree[i * 3] + entree[i * 3 + 1] + entree[i * 3 + 2];
        if (est2020(i)) s2020 += s; else s5050 += s;
    }
    const float brut = courantLumiere_mA(s5050, s2020, p);
    const float k = echelleEcretage(brut, plafondTotal_mA, p);
    if (k >= 1.0f) {
        for (int i = 0; i < NB_CANAUX; i++) sortie[i] = entree[i];
    } else {
        const uint32_t k16 = (uint32_t)(k * 65536.0f);
        for (int i = 0; i < NB_CANAUX; i++) sortie[i] = (uint16_t)(((uint32_t)entree[i] * k16) >> 16);
    }
    if (courantApres) *courantApres = brut * k;
    return k;
}

float LimiteurPente::pas(float demande_mA, float dt_s) {
    const float plafond = autorise + pente_mA_s * dt_s;
    autorise = demande_mA < plafond ? demande_mA : plafond;  // la descente suit sans délai
    if (demande_mA <= autorise || demande_mA <= 0.0f) return 1.0f;
    return autorise / demande_mA;
}

float GardeVbus::pas(float vbus, float dt_s) {
    if (vbus < seuilCoupe) {
        if (!enCoupe) {
            enCoupe = true;
            nbCoupes++;
            limite = facteur * memoire;
            if (limite < plancher) limite = plancher;
        }
        facteur *= coupe;
        if (facteur < plancher) facteur = plancher;
    } else if (vbus > seuilRemonte) {
        enCoupe = false;
        limite += relache * dt_s;
        if (limite > 1.0f) limite = 1.0f;
        if (facteur < limite) {
            facteur += remontee * dt_s;
            if (facteur > limite) facteur = limite;
        }
    }
    return facteur;
}

}  // namespace wb
