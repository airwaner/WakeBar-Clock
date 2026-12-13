// Composition de l'image : digits, deux-points, jour, frise, fondus, gamma.
// Logique pure, sans Arduino : testée sur PC (test/test_logique).
//
// Chaîne de calcul, 50 fois par seconde :
//   entrées (heure, phase, ambiance) → couleurs « perçues » 0..1 par LED
//   → fondus (rien ne change jamais brutalement) → gamma 2,2 → consignes linéaires
//   en unités de 1/8 de pas PWM (voir courant.h), prêtes pour l'écrêtage et le dithering.
#pragma once
#include <stdint.h>
#include "disposition.h"
#include "frise.h"
#include "planning.h"

namespace wb {

// Couleur « perçue », chaque canal de 0 à 1 (avant gamma).
struct Couleur {
    float r, v, b;
};

// Plafond du niveau de jour : le curseur « Jour » à 100 % donne ce niveau perçu.
// Choix de conception (2026-11-27) : au-delà de 50 %, derrière son
// pochoir, les chiffres sont trop éclatants et les segments voisins se confondent.
constexpr float PLAFOND_JOUR = 0.50f;

// Groupes de LED dont la couleur peut être choisie par le parent.
enum GroupeCouleur : uint8_t { G_HEURES = 0, G_MINUTES = 1, G_POINTS = 2, G_LETTRE = 3, NB_GROUPES = 4 };

// Couleur d'un groupe. perso = faux : comportement par défaut (ambre la nuit, blanc chaud
// le jour). perso = vrai : couleurs choisies, avec le même glissement jour / nuit.
struct CouleurGroupe {
    bool perso = false;
    Couleur jour = {1.00f, 0.85f, 0.62f};
    Couleur nuit = {1.00f, 0.30f, 0.00f};
};

// Dégradé sur les chiffres et les deux-points (option, 2026-11-27).
enum class Degrade : uint8_t { Aucun = 0, GaucheDroite, HautBas, DiagBas, DiagHaut, Circulaire };

struct ParamDegrade {
    Degrade forme = Degrade::Aucun;
    Couleur debut = {1.00f, 0.00f, 0.50f};
    Couleur fin = {0.00f, 0.63f, 1.00f};
};

// Réglages utilisateur utiles au rendu. Luminosités et gains de 0 à 1.
struct ParamScene {
    float lumJour = 1.00f;    // multiplié par PLAFOND_JOUR
    float lumNuit = 0.15f;
    float lumTap = 0.30f;
    float gainFrise = 1.65f;  // frise par rapport aux digits. Plus de 1 : les 2020 sortent ~3 fois moins de lumière que les 5050
    float gainJours = 0.70f;  // lettres des jours par rapport aux digits
    // Seuils de visibilité (étalonnage, v0.6.3, choix de conception) : consigne linéaire (unités de
    // 1/8 de pas PWM, 0 à UNITES_MAX) du canal le plus fort à laquelle une LED du groupe devient
    // tout juste visible dans le noir, mesurée en rouge (couleur de la zone « dodo »). Pour la
    // frise : une LED de ZONE (le curseur est 2,5 fois plus fort). Le niveau n d'un groupe devient
    // seuil + (1 - seuil) × n, en perçu : 1 % de luminosité = tout juste visible pour chaque
    // groupe, d'où un rendu homogène entre chiffres, frise et lettres. 0 = pas de seuil.
    uint16_t seuilChiffres = 0, seuilFrise = 0, seuilJours = 0;
    bool nuitDigits = true;   // digits et jour visibles en veille de nuit
    bool nuitFrise = true;    // frise visible en veille de nuit
    // Options indépendantes (2026-11-27). Toutes désactivées par défaut.
    // Couleurs. couleurs[0][g] : heures, minutes, deux-points. Seule la couleur « jour » sert
    // (v0.5.0, choix de conception) : tant que la frise est allumée, ces chiffres prennent la
    // couleur de la zone en cours (rouge, jaune, vert) ; le reste du temps, la couleur de jour,
    // même dans le noir (la luminosité « Nuit » les assombrit).
    // Lettre du jour (choix de conception, 2026-11-27) : une couleur par TYPE DE JOURNÉE, et
    // pour chacun une couleur de jour et une de nuit : couleurs[0][G_LETTRE] = école,
    // couleurs[1][G_LETTRE] = sans école, couleurs[2][G_LETTRE] = vacances.
    // couleurs[0][G_LETTRE].perso active les trois. Les autres cases de couleurs[1] et [2]
    // ne servent pas.
    CouleurGroupe couleurs[3][NB_GROUPES];
    // Dégradé : remplace la couleur de jour des heures, des minutes et des deux-points.
    // Interpolation dans l'espace OKLab (transitions régulières à l'œil). Pas de dégradé
    // pendant la frise (couleur de zone), depuis la v0.5.0.
    ParamDegrade degrade;
    // Deux-points clignotant à la seconde, choix séparé pièce claire / pièce sombre.
    bool clignoteJour = false;
    bool clignoteNuit = false;
    // Curseur de la frise qui « respire » à la seconde (v0.7.1, choix de conception) : intensité
    // de 40 à 100 %, calée sur la vraie seconde, indépendante des deux-points. ACTIVÉ par
    // défaut (choix de conception), décochable.
    bool curseurRespire = true;
    // Style de clignotement, un choix par élément (v0.7.2, choix de conception). Faux (défaut) :
    // « doux », comme avant. Vrai : « franc ».
    //   pointsFrancs : les deux-points s'allument et s'éteignent net (sans le fondu de 0,12 s).
    //   curseurFranc : la respiration du curseur devient un créneau 100 % / 40 % (jamais éteint),
    //                  sans fondu sur les LED de la frise.
    bool pointsFrancs = false;
    bool curseurFranc = false;
    // Curseur (v0.8.0, choix de conception) : largeur « précis » (une LED) ou « diffus » (défaut :
    // réparti entre deux LED voisines), et couleur réglable, une pour la frise de jour et une
    // pour la frise de nuit (blanc chaud par défaut, comme avant).
    bool curseurPrecis = false;
    Couleur curseurJour = {1.00f, 0.92f, 0.75f};
    Couleur curseurNuit = {1.00f, 0.92f, 0.75f};
    // Couleur de la sieste sur la frise de jour, et des chiffres pendant la sieste (orange par
    // défaut, choix de conception du 2026-12-07).
    Couleur sieste = {1.00f, 0.40f, 0.00f};
};

enum class Apercu : uint8_t { Aucun, Jour, Nuit, Tap };
enum class Annonce : uint8_t { Aucune, Active, Annule };  // retour visuel de la grasse matinée

struct EntreeScene {
    // Heure
    bool heureConnue = false;   // faux : tirets
    bool heureValidee = false;  // faux : pulsation lente
    int heure = 0, minute = 0;
    int seconde = 0;            // cadence le clignotement des deux-points
    int jourSem = 0;            // 0 = lundi
    // Nuit
    Phase phase = Phase::Jour;
    Nuit nuit{0, 0, 0};
    int64_t maintenant = 0;     // secondes locales absolues, même repère que Nuit
    // Ambiance
    bool sombre = false;        // pièce sombre (capteur de lumière)
    float teinte = 1.0f;        // 0 = ambre profond, 1 = blanc
    bool tapActif = false;      // affichage réveillé par un double tapotement
    Apercu apercu = Apercu::Aucun;
    int apercuJeu = -1;         // aperçu d'un type de journée pour la lettre (0 école, 1 sans école, 2 vacances), -1 = aucun
    bool sansEcole = false;     // aujourd'hui n'est pas un jour d'école (jour non coché ou vacances)
    bool vacances = false;      // aujourd'hui est dans les vacances scolaires
    // Annonce de la grasse matinée : les digits montrent l'heure de lever en vert
    Annonce annonce = Annonce::Aucune;
    float annonceAvance = 0.0f; // 0 à 1
    int annonceHeure = 0, annonceMinute = 0;
    // Tutoriel parent / enfant (coeur.cpp, docs/technique/firmware.md). Valeurs par défaut : affichage normal.
    float voile = 1.0f;          // multiplie toute l'image (fondu d'ouverture)
    bool montrerDigits = true;   // chiffres et deux-points
    bool montrerJour = true;     // lettre du jour habituelle
    bool montrerFrise = true;
    uint8_t masqueJours = 0;     // lettres allumées en plus (bit 0 = lundi), chacune de la couleur de son type
    uint8_t jeuJours[7] = {0, 0, 0, 0, 0, 0, 0};  // type de journée de chaque lettre (0 école, 1 sans école, 2 vacances)
    uint8_t masqueZones = 7;     // zones de frise montrées : bit 0 rouge, 1 jaune, 2 vert
    float curseur = 1.0f;        // intensité du curseur de la frise (0 = caché)
    // Frise de jour et sieste (v0.8.0). Instants dans le même repère que Nuit.
    bool friseJour = false;      // option « frise pendant la journée » (pour la bascule du coucher aussi)
    bool journeeValide = false;  // [jourDebut ; jourFin[ renseignés (journée en cours, phase Jour)
    int64_t jourDebut = 0;       // fin du vert du matin
    int64_t jourFin = 0;         // coucher suivant
    int64_t siesteDebut = 0, siesteFin = 0;  // siesteFin <= siesteDebut : pas de sieste ce jour-là
    bool enSieste = false;       // l'instant « maintenant » est dans la sieste
    // Message sur les chiffres (v0.7.3) : remplace l'heure, deux-points éteints.
    bool message = false;
    uint8_t masquesMessage[4] = {0, 0, 0, 0};  // segments de chaque chiffre, bit 0 = A
    // Mise à jour du logiciel (v0.9.0, choix de conception) : remplace tout l'affichage, au moins à la
    // luminosité « tapotement », de jour comme de nuit. majAvance de 0 à 1 ; majFin : 0 en cours,
    // 1 réussie (« donE », frise verte), 2 échec (« Err », frise rouge clignotante).
    bool maj = false;
    float majAvance = 0.0f;
    int majFin = 0;
};

class Scene {
public:
    Scene();

    // Avance d'un pas de dt secondes.
    void pas(const EntreeScene& e, const ParamScene& p, float dt);

    // Consignes linéaires (0 à UNITES_MAX), 3 par LED dans l'ordre R, V, B.
    void consignes(uint16_t out[NB_CANAUX]) const;

    // Couleur perçue (0..1) d'une LED après fondus, pour les tests.
    float percu(int idx, int canal) const { return sortie_[idx][canal]; }

    // Passe tous les fondus à leur valeur finale (tests, premier affichage).
    void figer(const EntreeScene& e, const ParamScene& p);

    static uint16_t gamma(float percu);

    ParamFrise frise;

private:
    void composer(const EntreeScene& e, const ParamScene& p, float cible[NB_LEDS][3]);
    void composerMaj(const EntreeScene& e, float cible[NB_LEDS][3], float nd, float nf, float nj) const;

    float sortie_[NB_LEDS][3];
    float contenuFrise_[NB_FRISE][3];  // dernier contenu de la frise, gardé pendant son extinction
    float niveau_ = 0.0f;
    int jeu_ = 0;                  // type de journée en cours pour la lettre (0, 1, 2)
    int seconde_ = -1;
    double debutSeconde_ = 0.0;    // tAnim_ au dernier changement de seconde
    float visDigits_ = 0.0f, visFrise_ = 0.0f, friseOn_ = 0.0f;
    float teinte_ = 1.0f;
    Couleur zone_ = {1.00f, 0.10f, 0.00f};  // couleur de zone visée par les chiffres, lissée
    float poidsZone_ = 0.0f;                // 0 : couleur de jour ; 1 : couleur de zone (frise allumée)
    float zoom_ = 0.0f;  // bascule de la frise : 0 = décompte 1 (rouge), 1 = décompte 2 (jaune) ; rampe linéaire
    float coucher_ = 1.0f;  // bascule du coucher (v0.8.0) : 0 = vue de jour, 1 = vue de nuit ; rampe linéaire
    double tAnim_ = 0.0;
};

}  // namespace wb
