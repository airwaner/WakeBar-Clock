// Frise de progression : deux décomptes linéaires, zones, curseur sous-pixel.
// Logique pure, sans Arduino : testée sur PC (test/test_logique).
//
// Principe (v0.7.0, choix de conception du 2026-11-29, après un essai réel) :
//   - décompte 1, du coucher à « peut se réveiller » : le rouge occupe la frise sauf les
//     nbJaune + nbVert LED de droite (jaune et vert en annonce) ; le curseur traverse le rouge
//     à vitesse constante ;
//   - bascule : le rouge glisse hors de la frise par la gauche et le jaune s'étire jusqu'à la
//     remplir (« zoom », quelques secondes, animé par la scène) ;
//   - décompte 2, de « peut se réveiller » à « peut se lever » : le jaune occupe la frise sauf
//     les nbVert LED vertes ; le curseur le traverse à vitesse constante, donc bien plus vite.
// Chaque décompte est linéaire : une moitié de barre = une moitié du temps restant.
#pragma once
#include <stdint.h>
#include "planning.h"

namespace wb {

// Positions en « unités LED » : la LED i (0 à 39) occupe l'intervalle [i ; i+1[, son centre
// est en i + 0,5.
struct ParamFrise {
    int nbLeds = 40;  // LED de la frise
    int nbVert = 2;   // LED de droite réservées au vert (l'arrivée), dans les deux décomptes
    int nbJaune = 3;  // LED jaunes en annonce au bout du rouge, pendant le décompte 1
};
// Avec ces valeurs : décompte 1 sur 35 LED rouges, décompte 2 sur 38 LED jaunes.

// Fin de la partie mobile de la frise (nbLeds - nbVert = 38).
float finFrise(const ParamFrise& p);

// Limite rouge / jaune dans l'échelle de nuit : nbLeds - nbVert - nbJaune (35) en temps
// normal ; finFrise si la nuit n'a pas de jaune (réveil >= lever) ; 0 si elle n'a pas de rouge.
float limiteJaune(const Nuit& n, const ParamFrise& p);

// Position à l'instant t dans l'« échelle de nuit » (vue du décompte 1) : 0 au coucher,
// limiteJaune à « peut se réveiller », finFrise au lever. Linéaire sur chaque décompte. Bornée.
float positionNuit(const Nuit& n, int64_t t, const ParamFrise& p);

// Vue affichée : zoom = 0 → décompte 1 (échelle de nuit telle quelle) ; zoom = 1 → décompte 2
// (le rouge sorti à gauche, le jaune étiré sur toute la partie mobile). Entre les deux : la
// bascule, la fenêtre visible allant continûment de [0 ; fin] à [limiteJaune ; fin].
float positionCurseur(const Nuit& n, int64_t t, const ParamFrise& p, float zoom);

enum class Zone : uint8_t { Dodo, Reveil, Lever };

// Zone de couleur de la LED i (0 = à gauche) dans la vue de ce zoom.
Zone zoneDeLed(const Nuit& n, int i, const ParamFrise& p, float zoom);

// Répartition du curseur entre les deux LED qui l'encadrent (w0 + w1 = 1).
// precis (v0.8.0, choix du parent) : une seule LED, celle qui contient x (i1 = -1, w1 = 0) ;
// sinon « diffus » (défaut) : réparti entre les deux LED voisines, glissement continu.
struct Curseur {
    int i0, i1;
    float w0, w1;
};
Curseur poidsCurseur(float x, int nbLeds, bool precis = false);

// ---- Frise de jour (v0.8.0, choix de conception du 2026-12-07) ----
// La journée va de la fin du vert du matin au coucher suivant. Vue de jour : le vert occupe
// la partie mobile (finFrise LED), le curseur la traverse à vitesse constante ; les nbVert LED
// de droite montrent le DÉBUT de la frise de nuit à venir (du rouge : le dodo au bout).
// Au coucher, la vue glisse vers la gauche de finFrise LED en quelques secondes : le vert sort
// par la gauche et la frise de nuit entre par la droite (même cinématique que le passage au jaune).
//
// Axe « virtuel » de la bascule : [0 ; finFrise[ = la journée, [finFrise ; finFrise + nbLeds[ =
// la frise de nuit. Décalage s : 0 = vue de jour, finFrise = vue de nuit. La LED i montre le
// point virtuel i + s.

// Position du curseur dans la journée [debut ; fin[, de 0 à finFrise. Bornée.
float positionJour(int64_t debut, int64_t fin, int64_t t, const ParamFrise& p);

}  // namespace wb
