// Wi-Fi, point d'accès de configuration, mDNS, serveur web (page de réglage, API JSON,
// mise à jour OTA).
#pragma once
#include <Arduino.h>

void reseau_init();
void reseau_boucle();

bool reseau_connecte();     // connecté au Wi-Fi de la maison
bool reseau_pointAcces();   // point d'accès de configuration ouvert
String reseau_ip();
