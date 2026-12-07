// Budget de courant : plafond adaptatif selon VBUS, écrêtage, dithering temporel.
// Logique pure, sans Arduino : testée sur PC (test/test_logique).
#pragma once
#include <stdint.h>
#include "disposition.h"

namespace wb {

// Les consignes des LED sont des valeurs LINÉAIRES (après gamma) en « unités » :
// 1 unité = 1/8 de pas PWM de la LED. Pleine échelle = 255 * 8 = 2040.
constexpr int BITS_DITHER = 3;
constexpr int UNITES_MAX = 255 << BITS_DITHER;  // 2040

struct ParamCourant {
    float mA5050 = 12.0f;    // par canal à pleine échelle (5050 : 36 mA en blanc plein)
    float mA2020 = 5.0f;     // par canal à pleine échelle (2020 : 15 mA en blanc plein)
    float fixe_mA = 180.0f;  // hors lumière : ESP32 en Wi-Fi (~120 mA moyens) + repos des 77 LED (~60 mA)
    float min_mA = 30.0f;    // budget lumière minimal, pour ne jamais éteindre complètement l'affichage
};
// ⚠️ mA5050 et mA2020 sont des valeurs de fiche technique, à mesurer sur la carte réelle.

// Table de docs/technique/firmware.md : < 4,60 V → 250 mA ; 4,60 à 4,75 → 400 ; 4,75 à 4,90 → 600 ; > 4,90 → 800.
constexpr int NB_PLAFONDS = 4;
int plafond_mA(int indice);

// Nouvel indice de plafond (0 à 3) d'après la tension VBUS et l'indice actuel.
// Descente immédiate ; montée seulement si VBUS dépasse le seuil de 50 mV (hystérésis).
int indicePlafond(float vbus, int indiceActuel);

// Courant de lumière (mA) pour des sommes de consignes données (en unités).
float courantLumiere_mA(uint32_t somme5050, uint32_t somme2020, const ParamCourant& p);

// Facteur d'échelle (0 à 1) à appliquer à toutes les consignes pour tenir le plafond total.
float echelleEcretage(float courantLumiere, float plafondTotal_mA, const ParamCourant& p);

// Écrêtage complet : somme les 231 consignes, et si le courant dépasse le budget, les
// multiplie toutes par le même facteur. Renvoie ce facteur (1 = aucun écrêtage) ;
// courantApres reçoit le courant de lumière résultant, en mA. entree et sortie peuvent
// être le même tableau.
float ecreter(const uint16_t entree[NB_CANAUX], uint16_t sortie[NB_CANAUX], float plafondTotal_mA,
              const ParamCourant& p, float* courantApres);

// Dithering temporel (delta-sigma du premier ordre) : renvoie le niveau 8 bits à envoyer
// pour cette trame. La moyenne sur 8 trames vaut exactement consigne / 8.
// Garde rapide sur VBUS (v0.7.11) : filet de sécurité pour les alimentations faibles.
// Appelée à chaque mesure de VBUS (toutes les 10 ms environ) dans la tâche des LED, donc
// indépendante de la boucle principale. Renvoie le facteur (plancher à 1) à appliquer à la
// trame. Le plafond par paliers de VBUS (une fois par seconde) reste le réglage de fond.
//   VBUS < seuilCoupe   : facteur × coupe à chaque mesure, tant que VBUS reste bas.
//                         Au premier passage sous le seuil, la limite apprise devient
//                         memoire × facteur (ce que l'alim n'a pas tenu, moins une marge).
//   VBUS > seuilRemonte : facteur remonte de « remontee » par seconde, jusqu'à la limite ;
//                         la limite se relâche de « relache » par seconde, jusqu'à 1.
//   entre les deux      : rien ne bouge (hystérésis).
struct GardeVbus {
    float seuilCoupe = 4.50f;    // V
    float seuilRemonte = 4.60f;  // V
    float coupe = 0.5f;          // facteur multiplié à chaque mesure basse
    float plancher = 0.03f;      // jamais plus bas : l'affichage ne s'éteint pas
    float memoire = 0.8f;        // limite apprise = 0,8 × facteur au début de la coupe
    float remontee = 0.05f;      // par seconde (5 % de la pleine échelle)
    float relache = 0.002f;      // par seconde (la limite revient à 1 en quelques minutes)

    float facteur = 1.0f;
    float limite = 1.0f;
    bool enCoupe = false;
    uint32_t nbCoupes = 0;       // épisodes de coupe depuis le démarrage

    float pas(float vbus, float dt_s);
};

// Limiteur de montée du courant des LED (v0.7.13). Une WS2812 garde sa dernière trame tant
// qu'elle n'en reçoit pas d'autre : si un échelon de courant effondre une alimentation faible,
// l'ESP32 tombe avec elle, les LED restent allumées et l'alimentation ne se relève jamais
// (verrou constaté le 2026-12-02 sur une alim de 400 mA). Le courant autorisé ne monte donc
// que de « pente » mA par seconde ; il descend sans délai. La garde rapide sur VBUS a ainsi
// le temps de voir la tension baisser. Appelé à chaque trame, dans la tâche des LED.
struct LimiteurPente {
    float pente_mA_s = 500.0f;  // 0 → 620 mA (blanc plein écrêté à 800 mA) en 1,2 s
    float autorise = 0.0f;      // mA ; part de zéro au démarrage
    // demande : courant de lumière de la trame (mA). Renvoie le facteur (0 à 1) à lui appliquer.
    float pas(float demande_mA, float dt_s);
};

inline uint8_t pasDither(uint16_t consigne, uint8_t& accu) {
    if (consigne >= UNITES_MAX) return 255;
    uint16_t base = consigne >> BITS_DITHER;
    accu = (uint8_t)(accu + (consigne & ((1 << BITS_DITHER) - 1)));
    if (accu >= (1 << BITS_DITHER)) {
        accu = (uint8_t)(accu - (1 << BITS_DITHER));
        base++;
    }
    return (uint8_t)base;
}

}  // namespace wb
