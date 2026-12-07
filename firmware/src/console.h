// Console sur le port série USB (115200 bauds) : banc de test de réception et commandes
// de mise au point. Taper « aide ».
#pragma once
#include <Arduino.h>

void console_init();
void console_boucle();

// Essai d'écrêtage : toutes les LED en blanc à ce niveau (0 à 100 %) pendant 5 s, dix mesures
// (VBUS, courant de lumière, facteur d'écrêtage, plafond). Écrit sur la console et renvoie les
// mesures en JSON, pour l'API web (essai sur un chargeur, sans câble vers le PC). Bloquant 5 s.
// adapte = faux : plafond figé à sa valeur de départ, comme avant la v0.7.10 (essai du chien de garde).
String console_essaiPleinFeu(int pourcent, bool adapte = true);
