// Heure : horloge système de l'ESP32, mise à l'heure par NTP, secourue par le RTC puis
// par une sauvegarde en NVS. Fournit aussi une heure simulée (démonstration accélérée).
#pragma once
#include <Arduino.h>
#include <time.h>
#include "capteurs.h"

enum class SourceHeure : uint8_t {
    Aucune,  // heure inconnue : tirets
    Nvs,     // dernière heure sauvegardée en flash : approximative, NON validée
    Rtc,     // RTC sur pile : validée
    Ntp,     // serveur de temps : validée
    Manuel,  // réglée à la main (page web ou console) : validée
};

struct Instant {
    bool connue = false;
    time_t utc = 0;
    int32_t jour = 0;      // date locale, en jours depuis le 1970-01-01
    int32_t secondes = 0;  // depuis minuit, heure locale
    int heure = 0, minute = 0, seconde = 0;
    int jourSem = 0;       // 0 = lundi
    int annee = 0, mois = 0, quantieme = 0;
    int64_t absolu() const { return (int64_t)jour * 86400 + secondes; }
};

void horloge_init();    // après capteurs_init()
EtatRtc horloge_etatRtc();
// Diagnostic de la pile : état du RTC lu au démarrage (avant que le NTP le réécrive) et
// registres 0Dh, 0Eh, 0Fh, 18h relevés à ce moment-là. Faux si le RTC ne répondait pas.
EtatRtc horloge_etatRtcDemarrage();
bool horloge_registresRtcDemarrage(uint8_t r[4]);
void horloge_boucle();  // une fois par seconde

Instant horloge_instant();
SourceHeure horloge_source();
const char* horloge_nomSource();
bool horloge_connue();
bool horloge_validee();  // une heure non validée ne déclenche jamais le passage au vert

// Réglage manuel (console, page web) : heure validée, écrite dans le RTC et en NVS, arrête
// une démonstration. Renvoie faux si l'heure est invraisemblable (avant 2026).
bool horloge_regler(time_t utc);
void horloge_appliquerFuseau();   // après changement du réglage « tz »

// Conversion d'une date et d'une heure locales en temps UTC.
time_t horloge_depuisLocal(int32_t jour, int32_t secondes);
int32_t horloge_jourLocal(time_t utc);

// Simulation : l'heure part de departUtc et avance « vitesse » fois plus vite, jusqu'à finUtc.
void horloge_simuler(time_t departUtc, float vitesse, time_t finUtc);
void horloge_finSimulation();
bool horloge_simulee();
