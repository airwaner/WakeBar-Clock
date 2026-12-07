#include "planning.h"

namespace wb {

Nuit nuitDuMatin(int32_t jourMatin, const Profil& p, int decalageMin) {
    const int64_t base = (int64_t)jourMatin * 86400;
    const int64_t dec = (int64_t)decalageMin * 60;
    Nuit n;
    n.lever = base + (int64_t)p.lever * 60 + dec;
    // Un réveil réglé après le lever n'a pas de sens : il est ramené au lever.
    const uint16_t reveil = p.reveil < p.lever ? p.reveil : p.lever;
    n.reveil = base + (int64_t)reveil * 60 + dec;
    // Coucher à une heure supérieure ou égale au lever : c'est la veille au soir.
    // Sinon (coucher après minuit, par exemple 00:30) : c'est le jour même.
    n.coucher = base + (int64_t)p.coucher * 60 - (p.coucher >= p.lever ? 86400 : 0);
    if (n.reveil < n.coucher) n.reveil = n.coucher;
    return n;
}

Phase phaseDe(const Nuit& n, int64_t t, int32_t dureeVertS) {
    if (t < n.coucher) return Phase::Jour;
    if (t < n.reveil) return Phase::Dodo;
    if (t < n.lever) return Phase::Reveil;
    if (t < n.lever + dureeVertS) return Phase::Lever;
    return Phase::Jour;
}

int choisirNuit(const Nuit& n0, const Nuit& n1, int64_t t, int32_t dureeVertS) {
    if (phaseDe(n0, t, dureeVertS) != Phase::Jour) return 0;
    if (phaseDe(n1, t, dureeVertS) != Phase::Jour) return 1;
    return -1;
}

}  // namespace wb
