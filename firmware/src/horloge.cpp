#include "horloge.h"

#include <Preferences.h>
#include <string.h>
#include <sys/time.h>

#include "calendrier.h"
#include "capteurs.h"
#include "config.h"
#include "esp_sntp.h"
#include "reglages.h"

static SourceHeure source = SourceHeure::Aucune;
static EtatRtc etatRtc = EtatRtc::Absent;

EtatRtc horloge_etatRtc() { return etatRtc; }
static EtatRtc etatRtcDemarrage = EtatRtc::Absent;
static uint8_t registresDemarrage[4] = {0, 0, 0, 0};
static bool registresDemarrageOk = false;
EtatRtc horloge_etatRtcDemarrage() { return etatRtcDemarrage; }
bool horloge_registresRtcDemarrage(uint8_t r[4]) {
    memcpy(r, registresDemarrage, 4);
    return registresDemarrageOk;
}
static volatile bool ntpRecu = false;
static uint32_t derniereSauvegardeMs = 0;
static const uint32_t PERIODE_SAUVEGARDE_MS = 5UL * 60UL * 1000UL;  // NVS toutes les 5 minutes
static const time_t UTC_MINIMAL = 1767225600;                       // 2026-01-01 : en dessous, heure invraisemblable

static bool simu = false;
static time_t simuDepart = 0, simuFin = 0;
static float simuVitesse = 1.0f;
static uint32_t simuT0 = 0;

static void surSynchroNtp(struct timeval*) { ntpRecu = true; }

static void poserHeureSysteme(time_t utc) {
    struct timeval tv = {utc, 0};
    settimeofday(&tv, nullptr);
}

static const char* fuseau() { return reglages.tz[0] ? reglages.tz : TZ_DEFAUT; }

void horloge_appliquerFuseau() {
    setenv("TZ", fuseau(), 1);
    tzset();
}

void horloge_init() {
    horloge_appliquerFuseau();

    time_t t = 0;
    registresDemarrageOk = rtc_registres(registresDemarrage);  // avant rtc_lire(), qui peut les réinitialiser
    etatRtc = rtc_lire(t);  // une seule lecture au démarrage
    etatRtcDemarrage = etatRtc;
    if (etatRtc == EtatRtc::Ok && t > UTC_MINIMAL) {
        poserHeureSysteme(t);
        source = SourceHeure::Rtc;
    } else {
        // Mode dégradé : repartir de la dernière heure sauvegardée. L'erreur vaut au plus
        // 5 minutes plus la durée de la coupure. Heure NON validée (digits en pulsation).
        Preferences p;
        if (p.begin("wb_heure", true)) {
            t = (time_t)p.getULong("utc", 0);
            p.end();
            if (t > UTC_MINIMAL) {
                poserHeureSysteme(t);
                source = SourceHeure::Nvs;
            }
        }
    }

    sntp_set_time_sync_notification_cb(surSynchroNtp);
    configTzTime(fuseau(), NTP_1, NTP_2);  // démarre SNTP ; il synchronise dès que le Wi-Fi est là
}

void horloge_boucle() {
    if (ntpRecu) {
        ntpRecu = false;
        source = SourceHeure::Ntp;
        if (rtc_ecrire(time(nullptr))) etatRtc = EtatRtc::Ok;  // le RTC suit le NTP (une écriture par synchronisation, soit par heure)
    }
    const uint32_t ms = millis();
    if (source != SourceHeure::Aucune && ms - derniereSauvegardeMs >= PERIODE_SAUVEGARDE_MS) {
        derniereSauvegardeMs = ms;
        Preferences p;
        if (p.begin("wb_heure", false)) {
            p.putULong("utc", (uint32_t)time(nullptr));
            p.end();
        }
    }
}

SourceHeure horloge_source() { return source; }

const char* horloge_nomSource() {
    if (simu) return "simulation";
    switch (source) {
        case SourceHeure::Nvs: return "sauvegarde";
        case SourceHeure::Rtc: return "RTC";
        case SourceHeure::Ntp: return "NTP";
        case SourceHeure::Manuel: return "manuel";
        default: return "aucune";
    }
}

bool horloge_connue() { return simu || source != SourceHeure::Aucune; }
bool horloge_validee() { return simu || source == SourceHeure::Rtc || source == SourceHeure::Ntp || source == SourceHeure::Manuel; }

bool horloge_regler(time_t utc) {
    if (utc <= UTC_MINIMAL) return false;  // heure invraisemblable : refusée
    simu = false;
    poserHeureSysteme(utc);
    source = SourceHeure::Manuel;
    if (rtc_ecrire(utc)) etatRtc = EtatRtc::Ok;
    // Sauvegarde immédiate en NVS : sans pile, une coupure juste après repart de cette heure.
    Preferences p;
    if (p.begin("wb_heure", false)) {
        p.putULong("utc", (uint32_t)utc);
        p.end();
    }
    derniereSauvegardeMs = millis();
    return true;
}

void horloge_simuler(time_t departUtc, float vitesse, time_t finUtc) {
    simuDepart = departUtc;
    simuFin = finUtc;
    simuVitesse = vitesse;
    simuT0 = millis();
    simu = true;
}

void horloge_finSimulation() { simu = false; }
bool horloge_simulee() { return simu; }

Instant horloge_instant() {
    Instant i;
    if (simu) {
        i.utc = simuDepart + (time_t)((double)(millis() - simuT0) * simuVitesse / 1000.0);
        if (i.utc >= simuFin) simu = false;
    }
    if (!simu) i.utc = time(nullptr);
    i.connue = horloge_connue();
    struct tm tm;
    localtime_r(&i.utc, &tm);
    i.annee = tm.tm_year + 1900;
    i.mois = tm.tm_mon + 1;
    i.quantieme = tm.tm_mday;
    i.heure = tm.tm_hour;
    i.minute = tm.tm_min;
    i.seconde = tm.tm_sec;
    i.jourSem = (tm.tm_wday + 6) % 7;
    i.jour = wb::joursDepuisCivil(i.annee, (unsigned)i.mois, (unsigned)i.quantieme);
    i.secondes = i.heure * 3600 + i.minute * 60 + i.seconde;
    return i;
}

time_t horloge_depuisLocal(int32_t jour, int32_t secondes) {
    int a;
    unsigned m, j;
    wb::civilDepuisJours(jour, a, m, j);
    struct tm tm = {};
    tm.tm_year = a - 1900;
    tm.tm_mon = (int)m - 1;
    tm.tm_mday = (int)j;
    tm.tm_sec = secondes;  // mktime normalise les secondes excédentaires
    tm.tm_isdst = -1;
    return mktime(&tm);
}

int32_t horloge_jourLocal(time_t utc) {
    struct tm tm;
    localtime_r(&utc, &tm);
    return wb::joursDepuisCivil(tm.tm_year + 1900, (unsigned)(tm.tm_mon + 1), (unsigned)tm.tm_mday);
}
