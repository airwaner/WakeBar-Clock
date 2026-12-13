// État et actions de l'application, partagés entre la boucle principale (main.cpp),
// la page web (reseau.cpp) et la console (console.cpp).
#pragma once
#include <Arduino.h>

#include "capteurs.h"
#include "planning.h"
#include "scene.h"

struct EtatAppli {
    // Capteurs
    bool accOk = false, luxOk = false;
    float lux = 0.0f;
    bool sombre = false;
    float teinte = 1.0f;
    uint32_t nbTaps = 0;
    // Alimentation
    float vbus = 5.0f;
    int indicePlafond = 1;
    float plafond = 400.0f;  // mA, après lissage
    // Nuit en cours, ou prochaine nuit si c'est la journée
    wb::Phase phase = wb::Phase::Jour;
    wb::Nuit nuit{0, 0, 0};
    int profil = 0;  // 0 = semaine, 1 = week-end, 2 = vacances
    bool grasseMatinee = false;  // la nuit ci-dessus est décalée d'une heure
    bool enSieste = false;       // pendant la sieste (v0.8.0)
    // Forçages ponctuels (v0.10.0)
    bool grasseMatineeProchain = false;  // grasse matinée prévue au prochain matin
    int typeForce = -1;          // type imposé au prochain matin : -1 auto, 0 école, 1 sans école
    int typeProchain = 0;        // type effectif du prochain matin : 0 école, 1 sans école, 2 vacances
    int siesteForce = -1;        // sieste d'aujourd'hui : -1 selon le planning, 0 non, 1 oui
    bool siesteAujourdhui = false;  // une sieste a lieu aujourd'hui
    // Tutoriel parent / enfant
    int tutoEtape = 0;           // 0 = inactif
    uint32_t tutoGestes = 0;     // doubles tapotements depuis le début de l'étape
};

extern EtatAppli etat;

// Grasse matinée (+1 h au lever). geste = vrai : triple tapotement, accepté seulement de
// 3 h avant le coucher jusqu'à « peut se réveiller ». Renvoie faux si rien n'a changé.
bool appli_basculerGrasseMatinee(bool geste);

// Forçages ponctuels (v0.10.0) : sans retour visuel sur le réveil. Renvoient faux si l'heure
// est inconnue ou si rien n'a changé. type : -1 auto, 0 école, 1 sans école ;
// sieste : -1 selon le planning, 0 non, 1 oui.
bool appli_grasseMatinee(bool active);
bool appli_typeProchainMatin(int type);
bool appli_siesteAujourdhui(int sieste);
bool appli_siesteVoulue(bool sieste);  // interrupteur : revient au planning s'il donne déjà cette valeur
void appli_tap();                 // comme un double tapotement : réveille l'affichage
void appli_apercu(wb::Apercu a, int jeu = -1);  // force une luminosité quelques secondes (page web)
void appli_reglagesModifies();    // à appeler après toute modification de « reglages »
void appli_demo(float vitesse, bool journee = false);  // nuit (ou journée, v0.8.0) accélérée
bool appli_tuto(int etape);
const char* appli_causeDemarrage();  // cause du dernier démarrage (diagnostic des redémarrages)
// bool appli_tuto(int etape) ci-dessus : tutoriel parent / enfant, étape 1 à 12, 0 = quitter
// Étalonnage des seuils de visibilité (v0.6.3). Allume un groupe seul (0 chiffres et deux-points,
// 1 frise, 2 lettres) à une consigne brute (unités de 1/8 de pas PWM) du canal le plus fort, dans
// une couleur (0 rouge, 1 jaune, 2 vert, 3 blanc) ; les autres groupes gardent leur dernière
// consigne d'étalonnage. groupe < 0 : fin. Arrêt automatique au bout de 15 min. Rien n'est enregistré.
void appli_etalonner(int groupe, int unites, int couleur);
bool appli_etalonnageActif();
// Seuils essayés à chaud, jusqu'au prochain redémarrage (non enregistrés). < 0 : inchangé.
void appli_seuils(int chiffres, int frise, int jours);
void appli_lireSeuils(uint16_t& chiffres, uint16_t& frise, uint16_t& jours);
void appli_suspendreRendu(bool suspendu);
// Mise à jour du logiciel (v0.9.0) : appelées par la réception OTA (reseau.cpp), qui bloque la
// boucle principale pendant tout l'envoi. majProgres() met l'affichage « UPdt » à jour, le rend
// (au plus 50 fois par seconde) et nourrit le chien de garde ; majFin() : « donE » ou « Err ».
void appli_majProgres(float avance);
void appli_majFin(bool reussie);  // le banc de test prend la main sur les LED

// Plafond de courant : mesure VBUS et fait avancer le plafond adaptatif d'un pas (une fois par
// seconde). Appelée par la boucle principale, et par l'essai d'écrêtage qui la bloque (v0.7.10).
// Renvoie le plafond en mA ; etat.vbus et etat.plafond sont mis à jour.
float appli_majAlimentation();

// Chien de garde de la boucle principale (v0.7.10) : si loop() ne tourne plus pendant
// DELAI_CHIEN_S secondes, l'ESP32 redémarre (cause « CHIEN DE GARDE »). Les traitements longs
// et volontaires (banc de test de la console, essai d'écrêtage) appellent appli_nourrirChien().
constexpr int DELAI_CHIEN_S = 15;
void appli_nourrirChien();

// Trace du blocage (v0.7.10) : la boucle note l'étape en cours dans une mémoire qui survit au
// redémarrage (pas à une coupure). Après un redémarrage par chien de garde ou plantage,
// appli_traceBlocage() nomme l'étape où la boucle était restée ; sinon chaîne vide.
enum class Etape : uint8_t { Aucune = 0, Reseau, Console, Taps, Lux, Vbus, Horloge, Vacances, Rendu, Pause, Essai, Mqtt };
void appli_trace(Etape e);
const char* appli_traceBlocage();
uint32_t appli_toursBoucle();   // tours de loop() depuis le démarrage (journal UDP, v0.7.12)
uint8_t appli_etapeCourante();  // dernière étape notée par appli_trace()
