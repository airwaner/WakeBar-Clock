// Disposition logique des 77 LED. FIGÉE par le PCB (docs/technique/schema.md).
//
// Index unifié utilisé dans tout le firmware :
//    0 à 29  chaîne A (GPIO10) : D1 à D30
//   30 à 76  chaîne B (GPIO1)  : D31 à D77
#pragma once
#include <stdint.h>

namespace wb {

constexpr int NB_A = 30;               // chaîne A : digits et deux-points (5050)
constexpr int NB_B = 47;               // chaîne B : frise (2020) et jours (5050)
constexpr int NB_LEDS = NB_A + NB_B;   // 77
constexpr int NB_CANAUX = NB_LEDS * 3; // 231

constexpr int NB_FRISE = 40;
constexpr int IDX_FRISE = NB_A;        // 30 à 69 : D31 à D70, de gauche à droite
constexpr int IDX_JOURS = NB_A + 40;   // 70 à 76 : D71 (dimanche) à D77 (lundi)
constexpr int IDX_POINT_HAUT = 14;     // D15
constexpr int IDX_POINT_BAS = 15;      // D16

// Première LED (segment A) du digit d : 0 = dizaines d'heures, 1 = unités d'heures,
// 2 = dizaines de minutes, 3 = unités de minutes. Segments dans l'ordre A B C D E F G.
constexpr int idxDigit(int d) { return d < 2 ? d * 7 : 16 + (d - 2) * 7; }

// LED du jour, avec 0 = lundi … 6 = dimanche. Les jours sont inversés dans la chaîne :
// D71 = dimanche (index 70), D77 = lundi (index 76).
constexpr int idxJour(int jourSem) { return IDX_JOURS + 6 - jourSem; }

// Position sur la carte (mm, Y vers le HAUT) des 30 LED de la chaîne A : digits et
// deux-points. Source : docs/technique/implantation.md et scripts/place_leds.py (figées par le PCB).
// Sert au dégradé de couleurs. Renvoie faux pour un index hors chaîne A.
inline bool posChiffre(int idx, float& x, float& y) {
    static const float DIGIT_X[4] = {41.0f, 62.0f, 90.0f, 111.0f};
    static const float SEG_DX[7] = {0.0f, 6.5f, 6.5f, 0.0f, -6.5f, -6.5f, 0.0f};    // A B C D E F G
    static const float SEG_DY[7] = {11.5f, 5.75f, -5.75f, -11.5f, -5.75f, 5.75f, 0.0f};
    if (idx == IDX_POINT_HAUT) return x = 76.0f, y = 41.0f, true;
    if (idx == IDX_POINT_BAS) return x = 76.0f, y = 31.0f, true;
    if (idx < 0 || idx >= NB_A) return false;
    const int d = idx < 14 ? idx / 7 : 2 + (idx - 16) / 7;
    const int s = idx < 14 ? idx % 7 : (idx - 16) % 7;
    x = DIGIT_X[d] + SEG_DX[s];
    y = 36.0f + SEG_DY[s];
    return true;
}

// Les 40 LED de la frise sont des 2020, toutes les autres des 5050.
constexpr bool est2020(int idx) { return idx >= IDX_FRISE && idx < IDX_FRISE + NB_FRISE; }

// Masques 7 segments, bit 0 = A … bit 6 = G.
constexpr uint8_t SEGMENTS[10] = {
    0x3F,  // 0 : A B C D E F
    0x06,  // 1 : B C
    0x5B,  // 2 : A B D E G
    0x4F,  // 3 : A B C D G
    0x66,  // 4 : B C F G
    0x6D,  // 5 : A C D F G
    0x7D,  // 6 : A C D E F G
    0x07,  // 7 : A B C
    0x7F,  // 8 : tous
    0x6F,  // 9 : A B C D F G
};
constexpr uint8_t SEGMENT_TIRET = 0x40;  // G seul

// Lettres affichables pour les messages (v0.7.3). Pas de W ni de M en 7 segments.
constexpr uint8_t LETTRE_C = 0x39;  // A D E F
constexpr uint8_t LETTRE_E = 0x79;  // A D E F G
constexpr uint8_t LETTRE_F = 0x71;  // A E F G
constexpr uint8_t LETTRE_H = 0x76;  // B C E F G
constexpr uint8_t LETTRE_L = 0x38;  // D E F
constexpr uint8_t LETTRE_O = 0x3F;  // comme le 0
constexpr uint8_t LETTRE_n = 0x54;  // C E G
constexpr uint8_t LETTRE_o = 0x5C;  // C D E G
// v0.8.0 : « PASS » (mot de passe effacé) et « rSEt » (retour usine).
constexpr uint8_t LETTRE_P = 0x73;  // A B E F G
constexpr uint8_t LETTRE_A = 0x77;  // A B C E F G
constexpr uint8_t LETTRE_S = 0x6D;  // comme le 5
constexpr uint8_t LETTRE_r = 0x50;  // E G
constexpr uint8_t LETTRE_t = 0x78;  // D E F G
// v0.9.0 : « UPdt » (mise à jour en cours), « donE », « Err ».
constexpr uint8_t LETTRE_U = 0x3E;  // B C D E F
constexpr uint8_t LETTRE_d = 0x5E;  // B C D E G

}  // namespace wb
