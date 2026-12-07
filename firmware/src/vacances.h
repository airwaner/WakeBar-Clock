// Vacances scolaires : calendrier de l'académie, lu sur l'API ouverte de l'Éducation
// nationale (data.education.gouv.fr), gardé en NVS. Pendant les vacances, les matins
// suivent le profil « week-end ». Option désactivée par défaut.
#pragma once
#include <Arduino.h>

void vacances_init();
void vacances_boucle();  // une fois par seconde
void vacances_forcer();  // relance une lecture dès que possible

bool vacances_contient(int32_t jour);  // jour = date locale, jours depuis 1970
int vacances_nombre();
bool vacances_periode(int i, int32_t& debut, int32_t& fin);  // fin exclue (jour de la reprise)
const char* vacances_etat();
