// Périphériques : RTC RX8900 (0x32), accéléromètre LIS2DH12 (0x18), capteur de lumière
// VEML7700 (0x10), mesure de VBUS. Tout le bus I²C est utilisé depuis la boucle principale
// uniquement (pas de verrou).
#pragma once
#include <Arduino.h>
#include <time.h>

void capteurs_init();
bool i2c_present(uint8_t adresse);

// --- RTC ---
enum class EtatRtc : uint8_t {
    Absent,  // pas de réponse sur le bus
    Perdue,  // drapeau VLF levé (pile absente ou vide) ou date incohérente : heure à refaire
    Ok,
};
EtatRtc rtc_lire(time_t& utc);  // le RTC est tenu en UTC
bool rtc_ecrire(time_t utc);
// Diagnostic : registres 0Dh (extension), 0Eh (drapeaux), 0Fh (contrôle) et 18h (sauvegarde),
// lus tels quels, sans rien modifier. Faux si le RTC ne répond pas.
bool rtc_registres(uint8_t r[4]);

// --- Accéléromètre ---
bool acc_init(uint8_t seuil);            // seuil = CLICK_THS, 1 pas = 15,6 mg
bool acc_tap();                          // vrai si un tapotement a eu lieu depuis le dernier appel
bool acc_lire(int16_t& x, int16_t& y, int16_t& z);  // accélération en mg

// --- Lumière ---
bool lux_init();
bool lux_lire(float& lux);

// --- Alimentation ---
float vbus_lire();  // volts
