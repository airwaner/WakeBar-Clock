// Pilote des deux chaînes de LED WS2812B : écrêtage de courant, dithering temporel,
// rafraîchissement à 400 Hz dans une tâche dédiée.
#pragma once
#include <stdint.h>
#include "disposition.h"

void leds_init();

// Nouvelles consignes linéaires (0 à wb::UNITES_MAX), 3 par LED dans l'ordre R, V, B,
// index unifié de disposition.h. L'écrêtage de courant est appliqué ICI, donc rien
// ne peut le contourner, pas même le banc de test.
void leds_ecrire(const uint16_t consignes[wb::NB_CANAUX]);

// Plafond de courant total de l'appareil, en mA (voir courant.h).
void leds_plafond(float mA);

float leds_courantLumiere_mA();  // courant de lumière estimé, après écrêtage
float leds_echelle();            // facteur d'écrêtage appliqué (1 = aucun)
uint32_t leds_trames();          // nombre de trames envoyées depuis le démarrage
const char* leds_pilote();       // « SPI » ou « RMT »

// Garde rapide sur VBUS (v0.7.11, wb::GardeVbus) : VBUS mesuré toutes les 10 ms dans la tâche
// des LED, facteur appliqué à chaque trame, indépendamment de la boucle principale.
struct EtatGarde {
    float facteur;     // appliqué aux trames (1 = rien)
    float limite;      // limite apprise
    uint32_t coupes;   // épisodes de coupe depuis le démarrage
    float vbus;        // dernière mesure rapide
    float vbusMin;     // plus bas relevé depuis le démarrage (ou la dernière remise à zéro)
    uint32_t adcMaxUs; // durée maximale d'une mesure, en µs
    float pente;       // facteur du limiteur de montée (v0.7.13), 1 = rien
};
EtatGarde leds_garde();
void leds_razVbusMin();
