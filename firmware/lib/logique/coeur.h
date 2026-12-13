// Cœur de l'application : tout le comportement de l'appareil, sans aucun matériel.
// Le firmware (src/main.cpp) et le simulateur PC (simulateur/simu.cpp) font tourner
// EXACTEMENT ce code : ce que montre l'aperçu web est ce que fera la carte.
//
// L'appelant fournit l'heure, les mesures des capteurs et les événements ; le cœur rend
// les consignes des 77 LED.
#pragma once
#include <stdint.h>

#include "courant.h"
#include "disposition.h"
#include "planning.h"
#include "scene.h"
#include "taps.h"

namespace wb {

constexpr uint32_t DUREE_TAP_MS = 10000;     // affichage réveillé pendant 10 s
constexpr uint32_t FENETRE_TAPS_MS = 600;    // écart maximal entre deux tapotements d'un geste
constexpr uint32_t DUREE_ANNONCE_MS = 3500;  // retour visuel de la grasse matinée
constexpr uint32_t DUREE_APERCU_MS = 15000;  // aperçu d'une luminosité depuis la page web
constexpr int DECALAGE_GRASSE_MATINEE_MIN = 60;
constexpr int32_t AVANCE_GESTE_S = 3 * 3600; // triple tapotement accepté dès 3 h avant le coucher
constexpr uint32_t TEMPO_LUX_MS = 3000;      // confirmation avant bascule jour/nuit (choix de conception, v0.7.6)
constexpr float LUX_BLANC = 300.0f;          // au-delà, les digits sont entièrement blancs
constexpr int NB_ETAPES_TUTO = 12;           // tutoriel parent / enfant (docs/technique/firmware.md) ; 12 depuis la v0.8.0 (la journée)
constexpr uint32_t DELAI_MAJ_MS = 10000;     // mise à jour sans nouvelle depuis 10 s : abandonnée
constexpr uint32_t DUREE_FIN_MAJ_MS = 4000;  // « donE » ou « Err » montré 4 s
constexpr uint32_t DELAI_TUTO_MS = 15u * 60u * 1000u;  // arrêt seul, 15 min après la dernière commande

// L'heure, telle que la voit le cœur. « jour » = date locale en jours depuis le 1970-01-01.
struct Temps {
    bool connue = false;   // faux : tirets
    bool validee = false;  // faux : pulsation, jamais de passage au vert
    int32_t jour = 0;
    int32_t secondes = 0;  // depuis minuit, heure locale
    int heure = 0, minute = 0;
    int jourSem = 0;       // 0 = lundi
    int64_t absolu() const { return (int64_t)jour * 86400 + secondes; }
};

struct ConfigCoeur {
    Profil semaine = {20 * 60, 6 * 60 + 45, 7 * 60 + 15};
    Profil weekend = {20 * 60 + 30, 7 * 60 + 30, 8 * 60};
    ParamScene scene;
    uint16_t dureeVertMin = 60;
    float seuilLux = 5.0f;
    float hystLux = 2.0f;
    bool vacancesAuto = false;
    uint8_t joursEcole = JOURS_ECOLE_DEFAUT;  // jours suivant le profil « semaine » (planning.h)
    // Frise de jour (v0.8.0, choix de conception du 2026-12-07) : ACTIVÉE par défaut, désactivable.
    bool friseJour = true;
    // Sieste (v0.8.0) : option, par type de journée (bit 0 école, bit 1 sans école, bit 2
    // vacances), un seul horaire. Aucune par défaut.
    uint8_t siesteJours = 0;
    uint16_t siesteDebutMin = 13 * 60 + 30;  // 13:30
    uint16_t siesteDureeMin = 90;
};

// Une journée concrète : de la fin du vert du matin au coucher suivant.
struct Journee {
    int64_t debut = 0, fin = 0;
    int64_t siesteDebut = 0, siesteFin = 0;  // siesteFin <= siesteDebut : pas de sieste
    bool valide() const { return fin - debut >= 600; }
    bool sieste() const { return siesteFin > siesteDebut; }
};

class Coeur {
public:
    Coeur() : compteur_(FENETRE_TAPS_MS) {}

    ConfigCoeur config;
    int32_t grasseMatineeJour = 0;               // jour du matin décalé, 0 = aucune. À conserver par l'appelant.
    // Forçages ponctuels (v0.10.0, choix de conception du 2026-12-13), à conserver par l'appelant ;
    // ils s'effacent seuls une fois leur jour passé (expirerForcages). 0 = aucun.
    //   typeForceJour / typeForce : type imposé à la journée du matin « typeForceJour »
    //   (0 école, 1 sans école) : profil de la nuit qui s'y termine (coucher de la veille
    //   compris), lettre du jour, sieste de ce jour-là.
    //   siesteForceJour / siesteForce : sieste imposée (1) ou supprimée (0) ce jour-là,
    //   à l'horaire réglé, quel que soit le type de journée.
    int32_t typeForceJour = 0;
    int typeForce = -1;
    int32_t siesteForceJour = 0;
    int siesteForce = -1;
    bool (*enVacances)(int32_t jour) = nullptr;  // calendrier scolaire, fourni par l'appelant

    // --- Planning ---
    // type : 0 = semaine (jour d'école), 1 = week-end (jour sans école), 2 = vacances.
    Profil profilPour(int32_t jour, int* type = nullptr) const;
    Nuit nuitPour(int32_t jour) const;
    // Type de la date « jour » : 0 école, 1 sans école, 2 vacances (calendrier lu, même si les
    // vacances ne changent pas les horaires).
    int typeJournee(int32_t jour) const;
    // Journée qui suit le matin du jour « jourMatin » (fin du vert de cette nuit-là → coucher
    // de la nuit suivante), avec sa sieste si elle est prévue ce jour-là.
    Journee journeePour(int32_t jourMatin) const;

    // --- Événements ---
    // Un tapotement détecté par l'accéléromètre. Renvoie 2 (double : l'affichage est
    // réveillé), 3 (triple : à l'appelant de basculer la grasse matinée) ou 0.
    int tapotement(uint32_t ms);
    void reveiller(uint32_t ms);
    // jeu : jeu de couleurs à montrer pendant l'aperçu (0 ou 1), -1 = celui du jour.
    void apercu(Apercu a, uint32_t ms, int jeu = -1);
    // geste = vrai : triple tapotement, accepté seulement de 3 h avant le coucher jusqu'à
    // « peut se réveiller ». Renvoie vrai si grasseMatineeJour a changé.
    // annonce = faux : sans retour visuel (commandes de Home Assistant, v0.10.0).
    bool basculerGrasseMatinee(bool geste, const Temps& t, uint32_t ms, bool annonce = true);
    // La grasse matinée s'efface une fois son matin passé. Renvoie vrai si elle a changé.
    bool expirerGrasseMatinee(const Temps& t);

    // --- Forçages ponctuels (v0.10.0) ---
    // Prochain matin : celui de la nuit en cours ou à venir (le premier dont « peut se lever »
    // n'est pas passé), comme la grasse matinée de la page. 0 si l'heure est inconnue.
    int32_t prochainMatin(const Temps& t) const;
    bool grasseMatineeProchainMatin(const Temps& t) const;
    // Grasse matinée du prochain matin, sans annonce. Renvoie vrai si quelque chose a changé.
    bool reglerGrasseMatinee(bool active, const Temps& t, uint32_t ms);
    // type : -1 automatique, 0 école, 1 sans école. Renvoie vrai si quelque chose a changé.
    bool forcerTypeProchainMatin(int type, const Temps& t);
    int typeForceProchainMatin(const Temps& t) const;  // -1 si automatique
    // force : -1 selon le planning, 0 pas de sieste, 1 sieste. Aujourd'hui = date du jour.
    bool forcerSiesteAujourdhui(int force, const Temps& t);
    int siesteForceAujourdhui(const Temps& t) const;   // -1 si selon le planning
    bool siesteAujourdhui(const Temps& t) const;       // une sieste a lieu aujourd'hui
    // Interrupteur « sieste aujourd'hui » : force la valeur voulue, ou revient au planning
    // si le planning donne déjà cette valeur. Renvoie vrai si quelque chose a changé.
    bool reglerSiesteAujourdhui(bool voulue, const Temps& t);
    bool expirerForcages(const Temps& t);              // vrai si un forçage a été effacé

    // --- Tutoriel parent / enfant (docs/technique/firmware.md, « Tutoriel parent / enfant ») ---
    // etape 1 à NB_ETAPES_TUTO : démarre ou relance cette étape ; 0 : quitte. Renvoie faux
    // si l'heure est inconnue ou l'étape invalide. Rien n'est modifié dans les réglages.
    bool tutoriel(int etape, uint32_t ms);
    int etapeTuto() const { return tuto_; }
    uint32_t gestesTuto = 0;  // doubles tapotements reçus depuis le début de l'étape

    // --- Mise à jour du logiciel (v0.9.0) ---
    // avance de 0 à 1, à chaque morceau reçu. Sans nouvelle pendant DELAI_MAJ_MS, l'affichage
    // habituel revient (envoi interrompu). fin() : « donE » ou « Err » pendant DUREE_FIN_MAJ_MS.
    void miseAJour(uint32_t ms, float avance);
    void finMiseAJour(uint32_t ms, bool reussie);
    bool majEnCours() const { return maj_ && majFin_ == 0; }

    // --- Mesures ---
    void lumiere(uint32_t ms, bool capteurOk, float lux);  // deux fois par seconde
    float alimentation(float vbus);                        // une fois par seconde ; renvoie le plafond en mA

    // --- Rendu, 50 fois par seconde ---
    // Consignes linéaires AVANT écrêtage de courant (voir ecreter() dans courant.h).
    void rendre(uint32_t ms, float dt, const Temps& t, uint16_t consignes[NB_CANAUX]);

    // --- État, en lecture ---
    Phase phase = Phase::Jour;
    Nuit nuit{0, 0, 0};          // nuit en cours, ou prochaine nuit si c'est la journée
    int profil = 0;
    bool sansEcole = false;      // aujourd'hui (date du jour) n'est pas un jour d'école
    bool vacances = false;       // aujourd'hui est dans les vacances scolaires (calendrier lu)
    bool grasseMatinee = false;  // la nuit ci-dessus est décalée
    bool enSieste = false;       // pendant la sieste (v0.8.0)
    Journee journee;             // journée en cours (phase Jour), sinon invalide
    bool sombre = false;
    float teinte = 1.0f;
    float lux = 0.0f;
    float vbus = 5.0f;
    int indicePlafond = 1;
    float plafond = 400.0f;
    uint32_t nbTaps = 0;
    Scene scene;
    // Messages sur les chiffres (v0.7.3, choix de conception) :
    //   « HELLO » qui défile une fois au démarrage (helloAuDemarrage, vrai par défaut) ;
    //   « ConF » 2 s toutes les 5 s tant que attenteConfig est vrai (fourni par l'appelant :
    //   point d'accès de configuration ouvert, et aucun Wi-Fi mémorisé ou heure non confirmée).
    bool helloAuDemarrage = true;
    bool attenteConfig = false;
    // Point d'accès protégé (v0.8.0, choix de conception) : code « 0000xxxx », seuls les 4 derniers
    // chiffres sont montrés. Pendant attenteConfig : « ConF » 2 s, le code 2 s, l'heure 2 s, en
    // boucle. Point d'accès ouvert hors attenteConfig (secours) : la même boucle pendant
    // l'affichage réveillé par un double tapotement. codeAp < 0 : pas de code à montrer.
    bool pointAcces = false;
    int codeAp = -1;
    // Message de démarrage à la place de « HELLO » (remises à zéro par débranchements, v0.8.0) :
    // 0 aucun, 1 « PASS » (mot de passe effacé), 2 « rSEt » (retour usine).
    int messageDemarrage = 0;

private:
    CompteurTaps compteur_;
    bool tapActif_ = false;
    uint32_t tapDebut_ = 0;
    Apercu apercu_ = Apercu::Aucun;
    int apercuJeu_ = -1;
    uint32_t apercuDebut_ = 0;
    Annonce annonce_ = Annonce::Aucune;
    uint32_t annonceDebut_ = 0;
    int annonceHeure_ = 0, annonceMinute_ = 0;
    bool luxPremiere_ = true, luxAttente_ = false;
    uint32_t luxDepuis_ = 0;
    int tuto_ = 0;
    uint32_t tutoDebut_ = 0;
    bool heureConnue_ = false;
    bool helloFait_ = false, helloEnCours_ = false;
    uint32_t helloDebut_ = 0;
    int32_t jourMatin_ = 0;  // matin de la nuit « nuit »
    bool maj_ = false;
    float majAvance_ = 0.0f;
    int majFin_ = 0;
    uint32_t majDernier_ = 0;
    bool message(uint32_t ms, uint8_t masques[4]);
    void appliquerTuto(EntreeScene& e, const Temps& t, float s) const;
};

}  // namespace wb
