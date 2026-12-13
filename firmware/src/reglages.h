// Réglages utilisateur, conservés en NVS (espace « wakebar »).
#pragma once
#include <Arduino.h>
#include "planning.h"

struct Reglages {
    // Les six horaires
    wb::Profil semaine = {20 * 60, 6 * 60 + 45, 7 * 60 + 15};       // 20:00 / 06:45 / 07:15
    wb::Profil weekend = {20 * 60 + 30, 7 * 60 + 30, 8 * 60};       // 20:30 / 07:30 / 08:00
    // Luminosités, en %
    // Jour : 100 % = PLAFOND_JOUR (scene.h). Avant la v0.2.0, la clé « lum_jour » était sans plafond.
    uint8_t lumJour = 100, lumNuit = 15, lumTap = 30;
    uint8_t gainFrise = 165, gainJours = 70;  // % par rapport aux digits (frise > 100 : LED 2020 moins lumineuses)
    // Veille de nuit
    bool nuitDigits = true, nuitFrise = true;
    uint16_t dureeVertMin = 60;   // frise verte après « peut se lever »
    // Options d'affichage, indépendantes, toutes désactivées par défaut (v0.2.0).
    // couleurs[jeu][groupe] : jeu 0 pour heures, minutes, deux-points (jour, nuit). Lettre du
    // jour : couleurs[0][3].perso l'active ; couleurs[k][3].jour = école (0), sans école (1), vacances (2) ;
    // groupe : 0 heures, 1 minutes, 2 deux-points, 3 lettre du jour. Couleurs en 0xRRGGBB.
    struct Coul {
        bool perso = false;
        uint32_t jour = 0xFFD99E;  // blanc chaud par défaut
        uint32_t nuit = 0xFF4D00;  // ambre par défaut
    } couleurs[3][4];
    uint8_t joursEcole = wb::JOURS_ECOLE_DEFAUT;  // bit 0 = lundi ; jours suivant les horaires « semaine »
    bool clignoteJour = false, clignoteNuit = false;  // deux-points à la seconde
    bool curseurRespire = true;                       // curseur de la frise qui respire (v0.7.1)
    bool pointsFrancs = false, curseurFranc = false;  // clignotement franc plutôt que doux (v0.7.2)
    // Frise de jour et sieste (v0.8.0, choix de conception du 2026-12-07)
    bool friseJour = true;                // frise pendant la journée : ACTIVÉE par défaut
    uint8_t siesteJours = 0;              // bit 0 école, 1 sans école, 2 vacances ; 0 = pas de sieste
    uint16_t siesteDebut = 13 * 60 + 30;  // minutes depuis minuit
    uint16_t siesteDuree = 90;            // minutes
    bool curseurPrecis = false;           // curseur sur une seule LED ; faux = « diffus » (défaut)
    uint32_t curseurJour = 0xFFEBBF;      // couleur du curseur, frise de jour (blanc chaud)
    uint32_t curseurNuit = 0xFFEBBF;      // couleur du curseur, frise de nuit
    uint32_t couleurSieste = 0xFF6600;    // orange
    // Dégradé sur chiffres et deux-points, [0] jour, [1] nuit, indépendants. Forme : 0 aucun,
    // 1 gauche-droite, 2 haut-bas, 3 diagonale ↘, 4 diagonale ↗, 5 circulaire (wb::Degrade).
    struct Deg {
        uint8_t forme = 0;
        uint32_t debut = 0xFF0080, fin = 0x00A0FF;
    } degrade[2];
    // Capteurs
    uint16_t seuilLuxDix = 50;    // seuil jour/nuit en dixièmes de lux (5,0 lx)
    uint16_t hystLuxDix = 20;     // hystérésis (2,0 lx)
    uint8_t seuilTap = 48;        // CLICK_THS du LIS2DH12, 1 pas = 15,6 mg
    // Vacances scolaires
    bool vacancesAuto = false;
    // Zone de vacances scolaires (v0.6.2) : 'A', 'B' ou 'C'. Remplace l'académie saisie à la
    // main (certaines, comme Caen, n'existent plus dans le calendrier depuis la fusion en Normandie).
    char zone = 'B';
    // Système
    char tz[48] = "";             // vide = Europe/Paris
    char nom[24] = "wakebar";     // nom mDNS : http://<nom>.local
    char mdpAdmin[32] = "";       // vide = modifications sans mot de passe (v0.8.0 : mot de passe seul, sans identifiant)
    // Code du point d'accès (v0.8.0) : mot de passe Wi-Fi « 0000xxxx », xxxx = codeAp (0 à 9999),
    // tiré au hasard au premier démarrage, gardé, retiré par 3 débranchements rapides. -1 = à tirer.
    int16_t codeAp = -1;
    // Home Assistant par MQTT (v0.9.0, choix de conception) : DÉSACTIVÉ par défaut. Le mot de passe
    // n'est jamais renvoyé par l'API.
    bool mqttActif = false;
    char mqttHote[64] = "";       // adresse ou nom du serveur MQTT
    uint16_t mqttPort = 1883;
    char mqttUtil[32] = "";       // identifiant, vide = sans
    char mqttMdp[64] = "";
    // Wi-Fi mémorisés (v0.6.0) : jusqu'à NB_WIFI, wifi[0] = le dernier qui a marché (ou le
    // dernier ajouté). Essayés à tour de rôle à partir de wifi[0].
    static constexpr int NB_WIFI = 4;
    struct Wifi {
        char ssid[33] = "";
        char mdp[65] = "";
    } wifi[NB_WIFI];
    // Grasse matinée : jour (date locale, jours depuis 1970) du matin décalé, 0 = aucune
    int32_t overrideJour = 0;
    // Forçages ponctuels (v0.10.0) : type imposé au prochain matin (0 école, 1 sans école) et
    // sieste imposée ou supprimée aujourd'hui (1 / 0). Jour 0 = aucun ; effacés le lendemain.
    int32_t typeForceJour = 0;
    int8_t typeForce = -1;
    int32_t siesteForceJour = 0;
    int8_t siesteForce = -1;
};

extern Reglages reglages;

void reglages_charger();
void reglages_enregistrer();
void reglages_enregistrerOverride();  // n'écrit que overrideJour et les forçages ponctuels
void reglages_effacer();              // retour aux valeurs d'usine, Wi-Fi compris

// Remises à zéro par débranchements rapides (v0.8.0) : compteur en NVS des mises sous tension
// successives de moins de 15 s. compterCoupure() l'incrémente et renvoie la nouvelle valeur.
int reglages_compterCoupure();
void reglages_razCoupures();

// Wi-Fi mémorisés. Ces fonctions modifient « reglages » sans enregistrer : appeler
// reglages_enregistrer() ensuite.
int reglages_nbWifi();
// Ajoute (ou met à jour le mot de passe de) ce réseau et le place en tête. Liste pleine :
// le plus ancien est oublié.
void reglages_ajouterWifi(const char* ssid, const char* mdp);
bool reglages_oublierWifi(const char* ssid);  // faux s'il n'était pas mémorisé
void reglages_wifiEnTete(int i);              // le réseau i passe en tête (dernier qui a marché)
