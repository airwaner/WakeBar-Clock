// Home Assistant par MQTT (v0.9.0, choix de conception) : option DÉSACTIVÉE par défaut, en lecture
// seule pour l'instant. Le réveil s'annonce par la découverte automatique (MQTT discovery) comme
// un appareil nommé d'après son nom réseau (reglages.nom) et publie luminosité, ambiance
// (sombre / éclairée), phase et signal Wi-Fi.
//
// Client esp-mqtt de l'ESP-IDF : il tourne dans sa propre tâche (connexion, reconnexion,
// envois), la boucle principale ne fait que déposer des messages. Un serveur absent ne
// ralentit donc jamais l'affichage, et le réveil fonctionne de la même façon sans lui.
#pragma once

void mqtt_boucle();          // appelée à chaque tour : démarre, arrête, publie
const char* mqtt_etat();     // « desactive », « sans serveur », « attente wifi », « connexion », « connecte »
