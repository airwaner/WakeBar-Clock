// Planning des nuits : quel profil, quelle nuit, quelle phase.
// Logique pure, sans Arduino : testée sur PC (test/test_logique).
#pragma once
#include <stdint.h>

namespace wb {

// Les trois horaires d'un profil, en minutes depuis minuit (0 à 1439).
struct Profil {
    uint16_t coucher;
    uint16_t reveil;  // « peut se réveiller » (début de la zone jaune)
    uint16_t lever;   // « peut se lever » (passage au vert)
};

// Une nuit concrète. Instants en secondes locales absolues : jour * 86400 + secondes
// depuis minuit, « jour » étant le nombre de jours depuis le 1970-01-01 en date locale.
struct Nuit {
    int64_t coucher;
    int64_t reveil;
    int64_t lever;
};

enum class Phase : uint8_t {
    Jour,    // hors nuit : frise éteinte
    Dodo,    // du coucher à « peut se réveiller »
    Reveil,  // de « peut se réveiller » à « peut se lever »
    Lever,   // de « peut se lever » à la fin de la durée de vert
};

// Jours d'école : masque de 7 bits, bit 0 = lundi … bit 6 = dimanche.
// Par défaut lundi, mardi, jeudi, vendredi (choix de conception, 2026-11-27 : pas d'école le mercredi).
constexpr uint8_t JOURS_ECOLE_DEFAUT = 0x1B;
inline bool estJourEcole(int jourSem, uint8_t masque) { return jourSem >= 0 && jourSem <= 6 && ((masque >> jourSem) & 1); }

// Nuit qui se termine le matin du jour « jourMatin ».
// Le profil est celui du MATIN : la nuit du vendredi au samedi suit le profil week-end,
// coucher du vendredi soir compris.
// decalageMin décale réveil et lever (override « grasse matinée »), pas le coucher.
Nuit nuitDuMatin(int32_t jourMatin, const Profil& p, int decalageMin);

// Phase de la nuit n à l'instant t. dureeVertS : durée du vert après le lever.
Phase phaseDe(const Nuit& n, int64_t t, int32_t dureeVertS);

// n0 = nuit du matin d'aujourd'hui, n1 = nuit du matin de demain.
// Renvoie 0 ou 1 (nuit en cours) ou -1 (aucune : c'est la journée).
int choisirNuit(const Nuit& n0, const Nuit& n1, int64_t t, int32_t dureeVertS);

}  // namespace wb
