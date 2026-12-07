// Journal UDP de diagnostic (v0.7.12). Une tâche dédiée, indépendante de la boucle principale
// et de la tâche des LED, diffuse toutes les 100 ms une ligne d'état sur le réseau local
// (diffusion UDP, port JOURNAL_PORT). Sert à voir ce que fait la carte quand la page web ne
// répond plus : la boucle tourne-t-elle, la tâche des LED envoie-t-elle des trames, que vaut VBUS.
// Écoute sur le PC : scripts/journal_udp.py.
#pragma once
#include <stdint.h>

constexpr uint16_t JOURNAL_PORT = 4210;

void journal_init();  // après reseau_init()
