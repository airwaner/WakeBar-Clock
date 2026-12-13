// Constantes matérielles de la carte v1.0. Brochage FIGÉ par docs/technique/schema.md
// : ne rien changer ici sans changer la carte.
#pragma once
#include <stdint.h>

#define VERSION_FIRMWARE "0.10.0"

// --- Broches de l'ESP32-C3 ---
constexpr int PIN_ACC_INT = 0;     // LIS2DH12 INT1, actif haut
constexpr int PIN_LED_B = 1;       // chaîne B (frise + jours), via U4 porte 2
constexpr int PIN_VBUS_SENSE = 3;  // ADC1_CH3, diviseur 0,3154
constexpr int PIN_LED_A = 10;      // chaîne A (digits), via U4 porte 1
constexpr int PIN_SDA = 20;
constexpr int PIN_SCL = 21;
// GPIO4 à 7 : réserve sur pastilles de test. GPIO2, 8, 9 : strapping, ne pas utiliser.

// --- Bus I²C ---
constexpr uint32_t I2C_HZ = 400000;
constexpr uint8_t ADR_LUX = 0x10;  // VEML7700
constexpr uint8_t ADR_ACC = 0x18;  // LIS2DH12
constexpr uint8_t ADR_RTC = 0x32;  // RX8900CE

// --- Mesure d'alimentation ---
constexpr float RAPPORT_VBUS = 0.3154f;  // 4,7 k / (5,1 k + 5,1 k + 4,7 k)

// --- LED ---
constexpr uint32_t PERIODE_TRAME_US = 2500;  // 400 Hz
constexpr uint32_t PERIODE_RENDU_MS = 20;    // 50 Hz


// --- Réseau ---
constexpr uint32_t DELAI_AP_SECOURS_MS = 60000;   // Wi-Fi injoignable au démarrage : point d'accès de secours
constexpr uint32_t DUREE_AP_SECOURS_MS = 600000;  // fermé au bout de 10 min
#define NTP_1 "fr.pool.ntp.org"
#define NTP_2 "pool.ntp.org"
#define TZ_DEFAUT "CET-1CEST,M3.5.0,M10.5.0/3"  // Europe/Paris

// Seuils de visibilité par groupe (voir ParamScene::seuilChiffres), en unités de 1/8 de pas
// PWM, mesurés en rouge dans le noir. 0 = pas de seuil (comportement d'avant la v0.6.3).
// Mesurés le 2026-11-29 (carte n° 1 dans son boîtier, chambre noire, en rouge) :
// chiffres et lettres visibles dès 1 (le minimum), frise vue à 11, rien à 8.
constexpr uint16_t SEUIL_CHIFFRES = 1;
constexpr uint16_t SEUIL_FRISE = 11;
constexpr uint16_t SEUIL_JOURS = 1;
