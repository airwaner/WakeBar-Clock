#include "capteurs.h"

#include <Wire.h>

#include "calendrier.h"
#include "config.h"

// ---------- I²C ----------

static bool ecrire8(uint8_t adr, uint8_t reg, uint8_t val) {
    Wire.beginTransmission(adr);
    Wire.write(reg);
    Wire.write(val);
    return Wire.endTransmission() == 0;
}

static bool ecrireBloc(uint8_t adr, uint8_t reg, const uint8_t* buf, size_t n) {
    Wire.beginTransmission(adr);
    Wire.write(reg);
    Wire.write(buf, n);
    return Wire.endTransmission() == 0;
}

static bool lireBloc(uint8_t adr, uint8_t reg, uint8_t* buf, size_t n) {
    Wire.beginTransmission(adr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)adr, (int)n) != (int)n) return false;
    for (size_t i = 0; i < n; i++) buf[i] = (uint8_t)Wire.read();
    return true;
}

bool i2c_present(uint8_t adresse) {
    Wire.beginTransmission(adresse);
    return Wire.endTransmission() == 0;
}

void capteurs_init() {
    Wire.begin(PIN_SDA, PIN_SCL, I2C_HZ);
    Wire.setTimeOut(50);
    pinMode(PIN_ACC_INT, INPUT);
    analogSetPinAttenuation(PIN_VBUS_SENSE, ADC_11db);
    delay(40);  // RX8900 : 30 ms au moins après VDD stable avant tout accès
}

// ---------- RX8900CE ----------
// Registres : 00 s, 01 min, 02 h, 03 jour de semaine (1 bit par jour, bit 0 = dimanche),
// 04 jour, 05 mois, 06 année, 0D extension, 0E drapeaux, 0F contrôle. Temps en BCD.

static const uint8_t RTC_EXT = 0x0D, RTC_FLAG = 0x0E, RTC_CTRL = 0x0F;
static const uint8_t RTC_VLF = 0x02;
static const uint8_t RTC_CTRL_NORMAL = 0x40;  // compensation en température toutes les 2 s, aucune interruption
static const uint8_t RTC_CTRL_RESET = 0x01;

static uint8_t bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static uint8_t debcd(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 15)); }

// Initialisation logicielle complète, à faire chaque fois que VLF est levé (fiche RX8900).
static void rtc_reinitialiser() {
    ecrire8(ADR_RTC, RTC_EXT, 0x02);   // TEST = 0, minuterie arrêtée
    // VLF n'est PAS effacé ici : il ne l'est que par rtc_ecrire(), quand une heure juste est écrite.
    // Sinon un redémarrage avant la première synchronisation NTP ferait passer une heure fausse pour bonne.
    ecrire8(ADR_RTC, RTC_CTRL, RTC_CTRL_NORMAL);
}

EtatRtc rtc_lire(time_t& utc) {
    uint8_t drapeaux;
    if (!lireBloc(ADR_RTC, RTC_FLAG, &drapeaux, 1)) return EtatRtc::Absent;
    if (drapeaux & RTC_VLF) {
        rtc_reinitialiser();
        return EtatRtc::Perdue;
    }
    uint8_t t[7];
    if (!lireBloc(ADR_RTC, 0x00, t, 7)) return EtatRtc::Absent;
    const int s = debcd(t[0] & 0x7F), mi = debcd(t[1] & 0x7F), h = debcd(t[2] & 0x3F);
    const int j = debcd(t[4] & 0x3F), mo = debcd(t[5] & 0x1F), a = 2000 + debcd(t[6]);
    if (a < 2026 || mo < 1 || mo > 12 || j < 1 || j > 31 || h > 23 || mi > 59 || s > 59) {
        return EtatRtc::Perdue;
    }
    utc = (time_t)wb::joursDepuisCivil(a, (unsigned)mo, (unsigned)j) * 86400 + h * 3600 + mi * 60 + s;
    return EtatRtc::Ok;
}

bool rtc_ecrire(time_t utc) {
    struct tm tm;
    gmtime_r(&utc, &tm);
    const uint8_t t[7] = {
        bcd((uint8_t)tm.tm_sec),  bcd((uint8_t)tm.tm_min),       bcd((uint8_t)tm.tm_hour),
        (uint8_t)(1 << tm.tm_wday), bcd((uint8_t)tm.tm_mday),    bcd((uint8_t)(tm.tm_mon + 1)),
        bcd((uint8_t)(tm.tm_year % 100)),
    };
    // RESET arrête le comptage sous la seconde le temps de l'écriture.
    if (!ecrire8(ADR_RTC, RTC_CTRL, RTC_CTRL_NORMAL | RTC_CTRL_RESET)) return false;
    if (!ecrireBloc(ADR_RTC, 0x00, t, 7)) return false;
    ecrire8(ADR_RTC, RTC_EXT, 0x02);
    ecrire8(ADR_RTC, RTC_FLAG, 0x00);
    return ecrire8(ADR_RTC, RTC_CTRL, RTC_CTRL_NORMAL);
}

bool rtc_registres(uint8_t r[4]) {
    if (!lireBloc(ADR_RTC, RTC_EXT, r, 3)) return false;
    return lireBloc(ADR_RTC, 0x18, r + 3, 1);
}

// ---------- LIS2DH12 ----------
// Détection de tapotement en matériel (« click »). Le double et le triple tapotement
// sont comptés par le firmware (lib/logique/taps.h) à partir des tapotements isolés.

bool acc_init(uint8_t seuil) {
    uint8_t id;
    if (!lireBloc(ADR_ACC, 0x0F, &id, 1) || id != 0x33) return false;  // WHO_AM_I
    bool ok = true;
    ok &= ecrire8(ADR_ACC, 0x20, 0x77);  // CTRL_REG1 : 400 Hz, X Y Z actifs
    ok &= ecrire8(ADR_ACC, 0x21, 0x04);  // CTRL_REG2 : filtre passe-haut sur la détection de tapotement
    ok &= ecrire8(ADR_ACC, 0x22, 0x80);  // CTRL_REG3 : tapotement → INT1
    ok &= ecrire8(ADR_ACC, 0x23, 0x88);  // CTRL_REG4 : BDU, ±2 g, haute résolution
    ok &= ecrire8(ADR_ACC, 0x24, 0x00);  // CTRL_REG5
    ok &= ecrire8(ADR_ACC, 0x25, 0x00);  // CTRL_REG6 : INT1 actif haut
    ok &= ecrire8(ADR_ACC, 0x38, 0x15);  // CLICK_CFG : tapotement simple sur X, Y et Z
    ok &= ecrire8(ADR_ACC, 0x3A, (uint8_t)(0x80 | (seuil & 0x7F)));  // CLICK_THS, INT1 maintenue jusqu'à lecture
    ok &= ecrire8(ADR_ACC, 0x3B, 8);     // TIME_LIMIT : choc de 20 ms au plus (1 pas = 2,5 ms)
    ok &= ecrire8(ADR_ACC, 0x3C, 20);    // TIME_LATENCY : 50 ms d'anti-rebond
    ok &= ecrire8(ADR_ACC, 0x3D, 0);     // TIME_WINDOW : inutilisé en tapotement simple
    uint8_t vide;
    lireBloc(ADR_ACC, 0x26, &vide, 1);   // REFERENCE : remet le filtre passe-haut à zéro
    lireBloc(ADR_ACC, 0x39, &vide, 1);   // CLICK_SRC : libère une interruption en attente
    return ok;
}

bool acc_tap() {
    if (!digitalRead(PIN_ACC_INT)) return false;
    uint8_t src;
    if (!lireBloc(ADR_ACC, 0x39, &src, 1)) return false;  // la lecture relâche INT1
    return src & 0x40;
}

bool acc_lire(int16_t& x, int16_t& y, int16_t& z) {
    uint8_t b[6];
    if (!lireBloc(ADR_ACC, 0x28 | 0x80, b, 6)) return false;  // bit 7 : auto-incrément
    // Haute résolution : 12 bits cadrés à gauche, 1 mg par pas en ±2 g.
    x = (int16_t)((int16_t)(b[1] << 8 | b[0]) >> 4);
    y = (int16_t)((int16_t)(b[3] << 8 | b[2]) >> 4);
    z = (int16_t)((int16_t)(b[5] << 8 | b[4]) >> 4);
    return true;
}

// ---------- VEML7700 ----------
// Gain ×2, intégration 100 ms : 0,0336 lx par pas, plein à 2 200 lx. Le seuil jour/nuit
// (5 lx) est à 150 pas : la précision est là où elle sert, dans le noir.

static const float LUX_PAR_PAS = 0.0336f;

static bool lux_ecrire16(uint8_t reg, uint16_t val) {
    const uint8_t b[2] = {(uint8_t)val, (uint8_t)(val >> 8)};
    return ecrireBloc(ADR_LUX, reg, b, 2);
}

bool lux_init() {
    if (!lux_ecrire16(0x00, 0x0800)) return false;  // ALS_CONF : gain ×2, 100 ms, sans interruption, actif
    lux_ecrire16(0x03, 0x0000);                     // pas de mode économie
    return true;
}

bool lux_lire(float& lux) {
    uint8_t b[2];
    if (!lireBloc(ADR_LUX, 0x04, b, 2)) return false;
    lux = (float)(b[1] << 8 | b[0]) * LUX_PAR_PAS;
    return true;
}

// ---------- VBUS ----------

float vbus_lire() {
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_VBUS_SENSE);
    return (float)mv / 8.0f / 1000.0f / RAPPORT_VBUS;
}
