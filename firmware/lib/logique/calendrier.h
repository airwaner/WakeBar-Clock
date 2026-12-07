// Calendrier civil sans dépendance (algorithmes de Howard Hinnant).
// « jour » = nombre de jours depuis le 1970-01-01, en date locale ou UTC selon l'appelant.
#pragma once
#include <stdint.h>

namespace wb {

inline int32_t joursDepuisCivil(int annee, unsigned mois, unsigned jour) {
    annee -= mois <= 2;
    const int ere = (annee >= 0 ? annee : annee - 399) / 400;
    const unsigned ade = (unsigned)(annee - ere * 400);
    const unsigned jda = (153 * (mois + (mois > 2 ? -3 : 9)) + 2) / 5 + jour - 1;
    const unsigned jde = ade * 365 + ade / 4 - ade / 100 + jda;
    return ere * 146097 + (int32_t)jde - 719468;
}

inline void civilDepuisJours(int32_t z, int& annee, unsigned& mois, unsigned& jour) {
    z += 719468;
    const int ere = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned jde = (unsigned)(z - ere * 146097);
    const unsigned ade = (jde - jde / 1460 + jde / 36524 - jde / 146096) / 365;
    const unsigned jda = jde - (365 * ade + ade / 4 - ade / 100);
    const unsigned mp = (5 * jda + 2) / 153;
    jour = jda - (153 * mp + 2) / 5 + 1;
    mois = mp < 10 ? mp + 3 : mp - 9;
    annee = (int)ade + ere * 400 + (mois <= 2);
}

// 0 = lundi … 6 = dimanche. Le 1970-01-01 était un jeudi.
inline int jourSemaine(int32_t jours) {
    return (int)(((jours % 7) + 7 + 3) % 7);
}

}  // namespace wb
