#include "vacances.h"

#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "calendrier.h"
#include "horloge.h"
#include "reglages.h"

struct Periode {
    int32_t debut;  // premier jour de vacances (date locale)
    int32_t fin;    // jour de la reprise, exclu
};

static const int MAX_PERIODES = 12;
static Periode periodes[MAX_PERIODES];
static int nb = 0;
static portMUX_TYPE verrou = portMUX_INITIALIZER_UNLOCKED;

static const char* etat = "jamais lu";
static volatile bool enCours = false;
static bool aLire = true;
static uint32_t prochainEssaiMs = 0;
static const uint32_t PERIODE_OK_MS = 24UL * 3600UL * 1000UL;  // une lecture par jour
static const uint32_t PERIODE_ECHEC_MS = 3600UL * 1000UL;      // nouvel essai au bout d'une heure

void vacances_init() {
    Preferences p;
    if (!p.begin("wb_vacances", true)) return;
    const int n = p.getInt("nb", 0);
    if (n > 0 && n <= MAX_PERIODES && p.getBytes("periodes", periodes, sizeof(Periode) * n) == sizeof(Periode) * n) {
        nb = n;
        etat = "en mémoire";
    }
    p.end();
}

bool vacances_contient(int32_t jour) {
    bool dedans = false;
    portENTER_CRITICAL(&verrou);
    for (int i = 0; i < nb; i++) {
        if (jour >= periodes[i].debut && jour < periodes[i].fin) dedans = true;
    }
    portEXIT_CRITICAL(&verrou);
    return dedans;
}

int vacances_nombre() { return nb; }

bool vacances_periode(int i, int32_t& debut, int32_t& fin) {
    if (i < 0 || i >= nb) return false;
    portENTER_CRITICAL(&verrou);
    debut = periodes[i].debut;
    fin = periodes[i].fin;
    portEXIT_CRITICAL(&verrou);
    return true;
}

const char* vacances_etat() { return enCours ? "lecture en cours" : etat; }

void vacances_forcer() {
    aLire = true;
    prochainEssaiMs = 0;
}

// « 2026-12-18T23:00:00+00:00 » → temps UTC. Renvoie 0 si la chaîne est illisible.
static time_t lireIso(const char* s) {
    int a, mo, j, h, mi, sec, dh = 0, dm = 0;
    char signe = '+';
    const int n = sscanf(s, "%d-%d-%dT%d:%d:%d%c%d:%d", &a, &mo, &j, &h, &mi, &sec, &signe, &dh, &dm);
    if (n < 6) return 0;
    time_t t = (time_t)wb::joursDepuisCivil(a, (unsigned)mo, (unsigned)j) * 86400 + h * 3600 + mi * 60 + sec;
    const int decalage = dh * 3600 + dm * 60;
    if (n >= 8) t -= (signe == '-') ? -decalage : decalage;
    return t;
}

// Valeur de la première clé « "cle": "valeur" » trouvée à partir de pos. Avance pos.
static bool champ(const String& json, const char* cle, int& pos, String& valeur) {
    const String motif = String("\"") + cle + "\"";
    int i = json.indexOf(motif, pos);
    if (i < 0) return false;
    i = json.indexOf('"', json.indexOf(':', i + (int)motif.length()));
    if (i < 0) return false;
    const int f = json.indexOf('"', i + 1);
    if (f < 0) return false;
    valeur = json.substring(i + 1, f);
    pos = f + 1;
    return true;
}

static int analyser(const String& json, Periode* sortie) {
    int n = 0, pos = 0;
    String debut, fin;
    while (n < MAX_PERIODES && champ(json, "start_date", pos, debut) && champ(json, "end_date", pos, fin)) {
        const time_t td = lireIso(debut.c_str()), tf = lireIso(fin.c_str());
        if (td == 0 || tf == 0) continue;
        Periode p;
        // Les dates de l'API sont à minuit, heure de Paris : début = premier jour sans
        // école (le samedi), fin = jour de la reprise (le lundi).
        p.debut = horloge_jourLocal(td);
        p.fin = horloge_jourLocal(tf);
        if (p.fin <= p.debut) {
            // Durée nulle dans le jeu de données : « Début des vacances d'été » (la rentrée
            // n'y figure pas : on retient le 1er septembre) ou pont d'un seul jour.
            int a;
            unsigned mo, j;
            wb::civilDepuisJours(p.debut, a, mo, j);
            p.fin = (mo == 6 || mo == 7) ? wb::joursDepuisCivil(a, 9, 1) : p.debut + 1;
        }
        sortie[n++] = p;
    }
    return n;
}

static String encoderUrl(const String& s) {
    String r;
    char hex[4];
    for (size_t i = 0; i < s.length(); i++) {
        const unsigned char c = (unsigned char)s[i];
        if (isalnum(c) || c == '-' || c == '_' || c == '.') {
            r += (char)c;
        } else {
            snprintf(hex, sizeof(hex), "%%%02X", c);
            r += hex;
        }
    }
    return r;
}

// Tâche à usage unique : la négociation TLS prend 1 à 3 s, elle ne doit pas figer l'affichage.
static void tacheLecture(void* arg) {
    String* url = (String*)arg;
    bool ok = false;
    {
        WiFiClientSecure client;
        client.setInsecure();  // données publiques, non sensibles : pas de vérification du certificat
        HTTPClient http;
        http.setTimeout(8000);
        if (http.begin(client, *url)) {
            if (http.GET() == HTTP_CODE_OK) {
                const String corps = http.getString();
                static Periode lues[MAX_PERIODES];
                const int n = analyser(corps, lues);
                if (n > 0) {
                    portENTER_CRITICAL(&verrou);
                    memcpy(periodes, lues, sizeof(Periode) * n);
                    nb = n;
                    portEXIT_CRITICAL(&verrou);
                    Preferences p;
                    if (p.begin("wb_vacances", false)) {
                        p.putInt("nb", n);
                        p.putBytes("periodes", lues, sizeof(Periode) * n);
                        p.end();
                    }
                    ok = true;
                }
            }
            http.end();
        }
    }
    delete url;
    etat = ok ? "à jour" : "échec de lecture";
    prochainEssaiMs = millis() + (ok ? PERIODE_OK_MS : PERIODE_ECHEC_MS);
    enCours = false;
    vTaskDelete(nullptr);
}

void vacances_boucle() {
    // Calendrier utile aux horaires de vacances comme à la couleur de lettre des vacances, indépendamment.
    if (!(reglages.vacancesAuto || reglages.couleurs[0][3].perso) || enCours) return;
    const uint32_t ms = millis();
    if (!aLire && (int32_t)(ms - prochainEssaiMs) < 0) return;
    if (WiFi.status() != WL_CONNECTED || !horloge_validee() || horloge_simulee()) return;

    const Instant i = horloge_instant();
    char date[16];
    snprintf(date, sizeof(date), "%04d-%02d-%02d", i.annee, i.mois, i.quantieme);
    // Par zone (v0.6.2) : chaque période y figure une fois par académie, d'où le regroupement
    // sur les dates (group_by) pour n'en garder qu'une.
    const String filtre = String("zones=\"Zone ") + reglages.zone + "\" and end_date>=\"" + date +
                          "\" and (population=\"-\" or population=\"Élèves\")";
    String* url = new String(
        "https://data.education.gouv.fr/api/explore/v2.1/catalog/datasets/fr-en-calendrier-scolaire/records"
        "?select=start_date,end_date&group_by=start_date,end_date&order_by=start_date&limit=12&where=");
    *url += encoderUrl(filtre);

    aLire = false;
    enCours = true;
    if (xTaskCreate(tacheLecture, "vacances", 12288, url, 1, nullptr) != pdPASS) {
        delete url;
        enCours = false;
        etat = "mémoire insuffisante";
        prochainEssaiMs = ms + PERIODE_ECHEC_MS;
    }
}
