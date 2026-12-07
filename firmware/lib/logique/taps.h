// Comptage des tapotements. L'accéléromètre détecte chaque tapotement isolé en matériel ;
// ce compteur reconnaît le double (réveil de l'affichage) et le triple (grasse matinée).
// Logique pure, sans Arduino : testée sur PC (test/test_logique).
#pragma once
#include <stdint.h>

namespace wb {

class CompteurTaps {
public:
    // Écart maximal entre deux tapotements d'un même geste, en millisecondes.
    explicit CompteurTaps(uint32_t fenetreMs = 600) : fenetre_(fenetreMs) {}

    // À appeler à chaque tapotement détecté. Renvoie 2 au deuxième tapotement d'un geste,
    // 3 au troisième, 0 sinon (premier tapotement, ou quatrième et suivants).
    int tap(uint32_t ms) {
        if (nb_ == 0 || (uint32_t)(ms - dernier_) > fenetre_) nb_ = 0;
        nb_++;
        dernier_ = ms;
        return (nb_ == 2 || nb_ == 3) ? nb_ : 0;
    }

private:
    uint32_t fenetre_;
    uint32_t dernier_ = 0;
    int nb_ = 0;
};

}  // namespace wb
