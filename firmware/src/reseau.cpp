#include "reseau.h"

#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_wps.h>

#include "appli.h"
#include "icone.h"
#include "calendrier.h"
#include "config.h"
#include "console.h"
#include "horloge.h"
#include "leds.h"
#include "mqtt.h"
#include "page_web.h"
#include "reglages.h"
#include "vacances.h"

using namespace wb;

static WebServer serveur(80);
static DNSServer dns;
static String nomAp;
static bool apOuvert = false;
static bool apSecours = false;       // ouvert parce que le Wi-Fi enregistré est injoignable
static uint32_t apDebutMs = 0;
static bool dejaConnecte = false;    // au moins une connexion réussie depuis le démarrage
static uint32_t perteDepuisMs = 0;   // début de l'absence de Wi-Fi en cours, 0 = connecté
static bool fenetreOuverte = false;  // le point d'accès de secours a déjà été ouvert pour cette absence
static bool mdnsLance = false;
static uint32_t dernierEssaiMs = 0;
static uint32_t redemarrerMs = 0;    // ≠ 0 : redémarrage programmé
static bool majReussie = false;

static bool wifiConfigure() { return reglages_nbWifi() > 0; }
static int essai = -1;  // réseau mémorisé en cours d'essai (indice dans reglages.wifi)
bool reseau_connecte() { return WiFi.status() == WL_CONNECTED; }
bool reseau_pointAcces() { return apOuvert; }

String reseau_ip() {
    if (reseau_connecte()) return WiFi.localIP().toString();
    if (apOuvert) return WiFi.softAPIP().toString();
    return "-";
}

// ---------- Wi-Fi ----------

// Association WPS « bouton poussoir » (v0.5.5, choix de conception) : on appuie sur « Associer
// par WPS » dans la page, puis sur le bouton WPS de la box dans les 2 minutes. Le réveil
// reçoit le nom du réseau et le mot de passe, les enregistre À LA PLACE du Wi-Fi précédent
// (un seul Wi-Fi mémorisé) et redémarre dessus.
enum class EtatWps : uint8_t { Aucun, EnCours, Reussi, Echec };
static EtatWps etatWps = EtatWps::Aucun;
static volatile bool wpsFini = false, wpsSucces = false;  // écrits par la tâche Wi-Fi
static uint32_t wpsDebutMs = 0;
static const uint32_t DUREE_WPS_MS = 130000;  // 2 min de la norme, plus une marge

static void surEvenementWifi(arduino_event_id_t ev, arduino_event_info_t) {
    if (ev == ARDUINO_EVENT_WPS_ER_SUCCESS) {
        wpsSucces = true;
        wpsFini = true;
    } else if (ev == ARDUINO_EVENT_WPS_ER_FAILED || ev == ARDUINO_EVENT_WPS_ER_TIMEOUT || ev == ARDUINO_EVENT_WPS_ER_PBC_OVERLAP) {
        wpsSucces = false;
        wpsFini = true;
    }
}

static const char* nomEtatWps() {
    switch (etatWps) {
        case EtatWps::EnCours: return "en cours";
        case EtatWps::Reussi: return "reussi";
        case EtatWps::Echec: return "echec";
        default: return "aucun";
    }
}

static void ouvrirAp(bool secours) {
    WiFi.disconnect();  // arrête un essai de connexion en cours (il brouille le point d'accès)
    WiFi.mode(wifiConfigure() ? WIFI_AP_STA : WIFI_AP);
    // Protégé (v0.8.0, choix de conception) : « 0000 » + le code à 4 chiffres affiché sur le réveil.
    char cle[12];
    snprintf(cle, sizeof(cle), "0000%04d", reglages.codeAp >= 0 ? reglages.codeAp % 10000 : 0);
    WiFi.softAP(nomAp.c_str(), cle);
    dns.start(53, "*", WiFi.softAPIP());  // portail captif : tout nom mène à l'appareil
    apOuvert = true;
    apSecours = secours;
    apDebutMs = millis();
}

static void fermerAp() {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    apOuvert = false;
    apSecours = false;
}

// Essaie le réseau mémorisé suivant (le premier essai prend wifi[0], le dernier qui a marché).
static void connecter() {
    dernierEssaiMs = millis();
    const int n = reglages_nbWifi();
    if (n == 0) return;
    essai = (essai + 1) % n;
    WiFi.disconnect();
    WiFi.begin(reglages.wifi[essai].ssid, reglages.wifi[essai].mdp);
}

static bool lancerWps() {
    if (etatWps == EtatWps::EnCours) return true;
    WiFi.disconnect();
    WiFi.mode(apOuvert ? WIFI_AP_STA : WIFI_STA);  // le point d'accès reste ouvert pour suivre l'avancement
    esp_wps_config_t c = {};
    c.wps_type = WPS_TYPE_PBC;
    strlcpy(c.factory_info.manufacturer, "WakeBar", sizeof(c.factory_info.manufacturer));
    strlcpy(c.factory_info.model_number, "1", sizeof(c.factory_info.model_number));
    strlcpy(c.factory_info.model_name, "WakeBar Clock", sizeof(c.factory_info.model_name));
    strlcpy(c.factory_info.device_name, nomAp.c_str(), sizeof(c.factory_info.device_name));
    if (esp_wifi_wps_enable(&c) != ESP_OK) return false;
    if (esp_wifi_wps_start(0) != ESP_OK) {
        esp_wifi_wps_disable();
        return false;
    }
    wpsFini = wpsSucces = false;
    etatWps = EtatWps::EnCours;
    wpsDebutMs = millis();
    return true;
}

// Fin du WPS : identifiants reçus → enregistrés, redémarrage dans 3 s ; sinon échec.
static void suivreWps(uint32_t ms) {
    if (etatWps != EtatWps::EnCours) return;
    const bool delai = (int32_t)(ms - wpsDebutMs) >= (int32_t)DUREE_WPS_MS;
    if (!wpsFini && !delai) return;
    esp_wifi_wps_disable();
    wifi_config_t conf;
    if (wpsFini && wpsSucces && esp_wifi_get_config(WIFI_IF_STA, &conf) == ESP_OK && conf.sta.ssid[0]) {
        char ssid[33] = {0}, mdp[65] = {0};
        memcpy(ssid, conf.sta.ssid, 32);      // champs non terminés par zéro quand ils sont pleins
        memcpy(mdp, conf.sta.password, 64);
        reglages_ajouterWifi(ssid, mdp);  // ajouté en tête ; liste pleine : le plus ancien est oublié
        reglages_enregistrer();
        etatWps = EtatWps::Reussi;
        redemarrerMs = ms + 3000;  // laisse à la page le temps de lire « réussi »
        return;
    }
    etatWps = EtatWps::Echec;
    dernierEssaiMs = ms;  // la reconnexion habituelle reprend au prochain essai
}

static void gererWifi() {
    const uint32_t ms = millis();
    if (redemarrerMs && (int32_t)(ms - redemarrerMs) >= 0) ESP.restart();
    suivreWps(ms);
    if (etatWps == EtatWps::EnCours || etatWps == EtatWps::Reussi) return;  // pas d'essai de connexion pendant le WPS
    if (!wifiConfigure()) return;

    if (reseau_connecte()) {
        if (!dejaConnecte && essai > 0) {  // ce réseau sera essayé en premier au prochain démarrage
            reglages_wifiEnTete(essai);
            reglages_enregistrer();
            essai = 0;
        }
        dejaConnecte = true;
        if (!mdnsLance && MDNS.begin(reglages.nom)) {
            MDNS.addService("http", "tcp", 80);
            mdnsLance = true;
        }
        if (apSecours) fermerAp();
        perteDepuisMs = 0;      // Wi-Fi présent : la prochaine perte rouvrira une fenêtre
        fenetreOuverte = false;
        return;
    }
    if (perteDepuisMs == 0) perteDepuisMs = ms ? ms : 1;  // début de l'absence (au démarrage : maintenant)
    // Les essais de connexion perturbent le point d'accès : on les suspend tant que
    // quelqu'un y est connecté, et on les espace à 2 min quand il est ouvert.
    const uint32_t periodeEssai = apOuvert ? 120000 : 15000;
    if (ms - dernierEssaiMs >= periodeEssai && !(apOuvert && WiFi.softAPgetStationNum() > 0)) connecter();

    // Point d'accès de secours (v0.6.1, choix de conception) : à chaque absence de Wi-Fi de plus
    // de 60 s — au démarrage OU en cours de route (box en panne, déménagement) —, une fenêtre
    // de 10 min. Et tant que l'heure n'est pas confirmée (coupure sans pile, pas de NTP), il
    // reste ouvert sans limite : c'est le seul moyen de remettre le réveil à l'heure.
    // Différences SIGNÉES : apDebutMs est noté par ouvrirAp() avec un millis() postérieur à
    // « ms » ; en non signé, le point d'accès se refermait aussitôt (bug corrigé en v0.5.3).
    const bool heureDouteuse = !horloge_validee();
    const bool absenceLongue = (int32_t)(ms - perteDepuisMs) >= (int32_t)DELAI_AP_SECOURS_MS;
    if (!apOuvert && absenceLongue && (!fenetreOuverte || heureDouteuse)) {
        ouvrirAp(true);
        fenetreOuverte = true;
    }
    if (apSecours && !heureDouteuse && (int32_t)(ms - apDebutMs) >= (int32_t)DUREE_AP_SECOURS_MS && WiFi.softAPgetStationNum() == 0) fermerAp();
}

// ---------- JSON ----------

static String jsonChaine(const char* s) {
    String r = "\"";
    for (; *s; s++) {
        const unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') {
            r += '\\';
            r += (char)c;
        } else if (c < 0x20) {
            r += ' ';
        } else {
            r += (char)c;
        }
    }
    return r + "\"";
}

static String hhmmMinutes(int minutes) {
    char b[8];
    snprintf(b, sizeof(b), "%02d:%02d", (minutes / 60) % 24, minutes % 60);
    return b;
}

static String hhmmAbsolu(int64_t absolu) {
    return hhmmMinutes((int)((((absolu % 86400) + 86400) % 86400) / 60));
}

static String dateDeJour(int32_t jour) {
    int a;
    unsigned m, j;
    civilDepuisJours(jour, a, m, j);
    char b[12];
    snprintf(b, sizeof(b), "%02u/%02u/%04d", j, m, a);
    return b;
}

static const char* cleBool(bool b) { return b ? "true" : "false"; }

static String jsonEtat() {
    const Instant i = horloge_instant();
    char b[48];
    String j = "{\"version\":\"" VERSION_FIRMWARE "\"";
    snprintf(b, sizeof(b), "%02d:%02d:%02d", i.heure, i.minute, i.seconde);
    j += String(",\"heure\":\"") + b + "\"";
    snprintf(b, sizeof(b), "%04d-%02d-%02d", i.annee, i.mois, i.quantieme);
    j += String(",\"date\":\"") + b + "\"";
    j += String(",\"jour_semaine\":") + i.jourSem;
    j += String(",\"connue\":") + cleBool(i.connue);
    j += String(",\"validee\":") + cleBool(horloge_validee());
    j += String(",\"source\":\"") + horloge_nomSource() + "\"";
    j += String(",\"simu\":") + cleBool(horloge_simulee());
    const char* phase = etat.phase == Phase::Dodo ? "dodo" : etat.phase == Phase::Reveil ? "reveil" : etat.phase == Phase::Lever ? "lever" : "jour";
    j += String(",\"phase\":\"") + phase + "\"";
    j += String(",\"profil\":") + etat.profil;
    j += ",\"nuit\":{\"coucher\":\"" + hhmmAbsolu(etat.nuit.coucher) + "\",\"reveil\":\"" + hhmmAbsolu(etat.nuit.reveil) +
         "\",\"lever\":\"" + hhmmAbsolu(etat.nuit.lever) + "\"}";
    j += String(",\"grasse_matinee\":") + cleBool(etat.grasseMatinee);
    j += String(",\"sieste\":") + cleBool(etat.enSieste);
    {  // forçages ponctuels (v0.10.0)
        static const char* const TYPES[3] = {"ecole", "sans", "vacances"};
        j += String(",\"prochain\":{\"force\":\"") + (etat.typeForce < 0 ? "auto" : TYPES[etat.typeForce]) + "\",\"type\":\"" +
             TYPES[etat.typeProchain % 3] + "\",\"grasse_matinee\":" + cleBool(etat.grasseMatineeProchain) + "}";
        j += String(",\"sieste_auj\":{\"force\":\"") + (etat.siesteForce < 0 ? "auto" : etat.siesteForce ? "oui" : "non") +
             "\",\"prevue\":" + cleBool(etat.siesteAujourdhui) + "}";
    }
    j += String(",\"tuto\":{\"etape\":") + etat.tutoEtape + ",\"gestes\":" + etat.tutoGestes + "}";
    j += String(",\"lux\":") + String(etat.lux, 1);
    j += String(",\"lux_ok\":") + cleBool(etat.luxOk);
    j += String(",\"sombre\":") + cleBool(etat.sombre);
    j += String(",\"vbus\":") + String(etat.vbus, 2);
    j += String(",\"plafond\":") + String(etat.plafond, 0);
    j += String(",\"courant\":") + String(leds_courantLumiere_mA(), 0);
    j += String(",\"echelle\":") + String(leds_echelle(), 3);
    j += String(",\"acc_ok\":") + cleBool(etat.accOk);
    j += String(",\"taps\":") + etat.nbTaps;
    const EtatRtc rtc = horloge_etatRtc();
    j += String(",\"rtc\":\"") + (rtc == EtatRtc::Ok ? "ok" : rtc == EtatRtc::Perdue ? "heure perdue" : "absent") + "\"";
    {  // diagnostic de la pile : état et drapeaux du RTC au démarrage, avant la resynchronisation NTP
        const EtatRtc d = horloge_etatRtcDemarrage();
        uint8_t r[4];
        const bool brut = horloge_registresRtcDemarrage(r);
        char hex[24] = "";
        if (brut) snprintf(hex, sizeof hex, "%02X %02X %02X %02X", r[0], r[1], r[2], r[3]);
        j += String(",\"rtc_demarrage\":{\"etat\":\"") +
             (d == EtatRtc::Ok ? "ok" : d == EtatRtc::Perdue ? "heure perdue" : "absent") + "\",\"reg_0D_0E_0F_18\":\"" +
             hex + "\"}";
    }
    j += String(",\"wifi\":{\"connecte\":") + cleBool(reseau_connecte());
    j += String(",\"configure\":") + cleBool(wifiConfigure());
    j += ",\"ssid\":" + jsonChaine(reseau_connecte() ? WiFi.SSID().c_str() : reglages.wifi[0].ssid);
    j += ",\"memorises\":[";
    for (int i = 0; i < reglages_nbWifi(); i++) j += String(i ? "," : "") + jsonChaine(reglages.wifi[i].ssid);
    j += "]";
    j += ",\"ip\":\"" + reseau_ip() + "\"";
    j += String(",\"rssi\":") + (reseau_connecte() ? WiFi.RSSI() : 0);
    j += String(",\"ap\":") + cleBool(apOuvert);
    j += ",\"ap_nom\":" + jsonChaine(nomAp.c_str());
    j += ",\"ap_ip\":\"" + WiFi.softAPIP().toString() + "\"";
    j += String(",\"wps\":\"") + nomEtatWps() + "\"}";
    j += String(",\"vacances\":{\"etat\":\"") + vacances_etat() + "\",\"nb\":" + vacances_nombre();
    for (int k = 0; k < vacances_nombre(); k++) {
        int32_t debut, fin;
        if (vacances_periode(k, debut, fin) && fin > i.jour) {
            j += ",\"prochaine\":\"" + dateDeJour(debut) + "\",\"reprise\":\"" + dateDeJour(fin) + "\"";
            break;
        }
    }
    j += "}";
    j += String(",\"pilote\":\"") + leds_pilote() + "\"";
    j += String(",\"trames\":") + leds_trames();
    j += String(",\"tas\":") + ESP.getFreeHeap();
    j += String(",\"depuis_s\":") + (millis() / 1000) + ",\"demarrage\":\"" + appli_causeDemarrage() + "\"";
    j += String(",\"blocage\":\"") + appli_traceBlocage() + "\"";
    j += String(",\"mqtt\":\"") + mqtt_etat() + "\"";
    {  // garde rapide sur VBUS (v0.7.11)
        const EtatGarde g = leds_garde();
        char b[160];
        snprintf(b, sizeof b,
                 ",\"garde\":{\"facteur\":%.2f,\"pente\":%.2f,\"limite\":%.2f,\"coupes\":%u,\"vbus\":%.2f,\"vbus_min\":%.2f,\"adc_us\":%u}",
                 g.facteur, g.pente, g.limite, (unsigned)g.coupes, g.vbus, g.vbusMin, (unsigned)g.adcMaxUs);
        j += b;
    }  // étape où la boucle était restée (v0.7.10)
    return j + "}";
}

static const char GROUPES_COUL[4] = {'h', 'm', 'p', 'l'};

static String hexCouleur(uint32_t c) {
    char b[8];
    snprintf(b, sizeof(b), "#%06X", (unsigned)(c & 0xFFFFFF));
    return String(b);
}

static String jsonReglages() {
    const Reglages& r = reglages;
    String j = "{";
    // Options d'affichage (v0.2.0). Couleur : « c<jeu><groupe> » (perso), suffixes j / n.
    for (int k = 0; k < 3; k++) {
        for (int g = 0; g < 4; g++) {
            const String c = String("\"c") + k + GROUPES_COUL[g];
            const Reglages::Coul& x = r.couleurs[k][g];
            j += c + "\":" + cleBool(x.perso) + ",";
            j += c + "j\":\"" + hexCouleur(x.jour) + "\",";
            j += c + "n\":\"" + hexCouleur(x.nuit) + "\",";
        }
    }
    j += String("\"jours_ecole\":") + r.joursEcole;
    j += String(",\"clign_jour\":") + cleBool(r.clignoteJour);
    for (int a = 0; a < 2; a++) {
        const char* n = a ? "_n" : "";
        j += String(",\"degrade") + n + "\":" + r.degrade[a].forme;
        j += String(",\"deg_debut") + n + "\":\"" + hexCouleur(r.degrade[a].debut) + "\"";
        j += String(",\"deg_fin") + n + "\":\"" + hexCouleur(r.degrade[a].fin) + "\"";
    }
    j += String(",\"clign_nuit\":") + cleBool(r.clignoteNuit);
    j += String(",\"frise_resp\":") + cleBool(r.curseurRespire);
    j += String(",\"pts_franc\":") + cleBool(r.pointsFrancs);
    j += String(",\"frise_franc\":") + cleBool(r.curseurFranc);
    j += String(",\"frise_jour\":") + cleBool(r.friseJour);
    j += String(",\"sieste\":") + r.siesteJours;
    j += ",\"sieste_debut\":\"" + hhmmMinutes(r.siesteDebut) + "\"";
    j += String(",\"sieste_duree\":") + r.siesteDuree;
    j += String(",\"cur_precis\":") + cleBool(r.curseurPrecis);
    j += ",\"cur_jour\":\"" + hexCouleur(r.curseurJour) + "\"";
    j += ",\"cur_nuit\":\"" + hexCouleur(r.curseurNuit) + "\"";
    j += ",\"c_sieste\":\"" + hexCouleur(r.couleurSieste) + "\"";
    j += String(",\"mdp\":") + cleBool(r.mdpAdmin[0] != 0);
    j += ",";
    j += "\"s_coucher\":\"" + hhmmMinutes(r.semaine.coucher) + "\"";
    j += ",\"s_reveil\":\"" + hhmmMinutes(r.semaine.reveil) + "\"";
    j += ",\"s_lever\":\"" + hhmmMinutes(r.semaine.lever) + "\"";
    j += ",\"w_coucher\":\"" + hhmmMinutes(r.weekend.coucher) + "\"";
    j += ",\"w_reveil\":\"" + hhmmMinutes(r.weekend.reveil) + "\"";
    j += ",\"w_lever\":\"" + hhmmMinutes(r.weekend.lever) + "\"";
    j += String(",\"lum_jour\":") + r.lumJour;
    j += String(",\"lum_nuit\":") + r.lumNuit;
    j += String(",\"lum_tap\":") + r.lumTap;
    j += String(",\"gain_frise\":") + r.gainFrise;
    j += String(",\"gain_jours\":") + r.gainJours;
    j += String(",\"nuit_digits\":") + cleBool(r.nuitDigits);
    j += String(",\"nuit_frise\":") + cleBool(r.nuitFrise);
    j += String(",\"duree_vert\":") + r.dureeVertMin;
    j += String(",\"seuil_lux\":") + String(r.seuilLuxDix / 10.0f, 1);
    j += String(",\"hyst_lux\":") + String(r.hystLuxDix / 10.0f, 1);
    j += String(",\"seuil_tap\":") + r.seuilTap;
    j += String(",\"vacances\":") + cleBool(r.vacancesAuto);
    j += String(",\"zone\":\"") + r.zone + "\"";
    j += ",\"tz\":" + jsonChaine(r.tz);
    j += ",\"nom\":" + jsonChaine(r.nom);
    j += String(",\"mqtt\":") + cleBool(r.mqttActif);
    j += ",\"mqtt_hote\":" + jsonChaine(r.mqttHote);
    j += String(",\"mqtt_port\":") + r.mqttPort;
    j += ",\"mqtt_util\":" + jsonChaine(r.mqttUtil);
    j += String(",\"mqtt_mdp\":") + cleBool(r.mqttMdp[0] != 0);
    return j + "}";  // les mots de passe ne sont jamais renvoyés
}

// ---------- Requêtes ----------

// Les modifications sont protégées par le mot de passe, s'il y en a un ; la lecture (état,
// réglages, page) reste libre. v0.8.0, choix de conception : un MOT DE PASSE SEUL, sans
// identifiant (pas de fenêtre « utilisateur / mot de passe » du navigateur) : la page l'envoie
// dans l'en-tête « X-Mdp ». Oubli : 3 débranchements rapides (main.cpp).
static bool mdpOk() { return reglages.mdpAdmin[0] == 0 || serveur.header("X-Mdp") == reglages.mdpAdmin; }

static bool autorise() {
    if (mdpOk()) return true;
    serveur.send(401, "application/json", "{\"ok\":false,\"mdp\":true}");
    return false;
}

static void repondreJson(const String& j) { serveur.send(200, "application/json", j); }

static bool argHeure(const char* nom, uint16_t& dest) {
    if (!serveur.hasArg(nom)) return false;
    int h, m;
    if (sscanf(serveur.arg(nom).c_str(), "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return false;
    dest = (uint16_t)(h * 60 + m);
    return true;
}

template <typename T>
static bool argEntier(const char* nom, T& dest, long mini, long maxi) {
    if (!serveur.hasArg(nom)) return false;
    dest = (T)constrain(serveur.arg(nom).toInt(), mini, maxi);
    return true;
}

static bool argBool(const char* nom, bool& dest) {
    if (!serveur.hasArg(nom)) return false;
    dest = serveur.arg(nom) == "1";
    return true;
}

static bool argDixiemes(const char* nom, uint16_t& dest, float mini, float maxi) {
    if (!serveur.hasArg(nom)) return false;
    dest = (uint16_t)lroundf(constrain(serveur.arg(nom).toFloat(), mini, maxi) * 10.0f);
    return true;
}

// Couleur au format « #RRGGBB » (celui du sélecteur de couleur des navigateurs).
static bool argCouleur(const String& nom, uint32_t& dest) {
    if (!serveur.hasArg(nom)) return false;
    String v = serveur.arg(nom);
    v.trim();
    if (v.startsWith("#")) v.remove(0, 1);
    if (v.length() != 6) return false;
    char* fin = nullptr;
    const unsigned long c = strtoul(v.c_str(), &fin, 16);
    if (!fin || *fin) return false;
    dest = (uint32_t)c;
    return true;
}

static bool argChaine(const char* nom, char* dest, size_t taille) {
    if (!serveur.hasArg(nom)) return false;
    String v = serveur.arg(nom);
    v.trim();
    strlcpy(dest, v.c_str(), taille);
    return true;
}

static void surReglages() {
    if (!autorise()) return;
    Reglages& r = reglages;
    bool change = false, vacances = false;
    change |= argHeure("s_coucher", r.semaine.coucher);
    change |= argHeure("s_reveil", r.semaine.reveil);
    change |= argHeure("s_lever", r.semaine.lever);
    change |= argHeure("w_coucher", r.weekend.coucher);
    change |= argHeure("w_reveil", r.weekend.reveil);
    change |= argHeure("w_lever", r.weekend.lever);
    change |= argEntier("lum_jour", r.lumJour, 1, 100);
    change |= argEntier("lum_nuit", r.lumNuit, 0, 100);
    change |= argEntier("lum_tap", r.lumTap, 1, 100);
    change |= argEntier("gain_frise", r.gainFrise, 10, 200);
    change |= argEntier("gain_jours", r.gainJours, 10, 100);
    change |= argBool("nuit_digits", r.nuitDigits);
    change |= argBool("nuit_frise", r.nuitFrise);
    for (int k = 0; k < 3; k++) {
        for (int g = 0; g < 4; g++) {
            const String c = String("c") + k + GROUPES_COUL[g];
            Reglages::Coul& x = r.couleurs[k][g];
            if (argBool(c.c_str(), x.perso)) {
                change = true;
                if (k == 0 && g == 3 && x.perso) vacances = true;  // la lettre a besoin du calendrier
            }
            change |= argCouleur(c + "j", x.jour);
            change |= argCouleur(c + "n", x.nuit);
        }
    }
    change |= argEntier("jours_ecole", r.joursEcole, 0, 127);
    change |= argBool("clign_jour", r.clignoteJour);
    for (int a = 0; a < 2; a++) {
        const String n = a ? "_n" : "";
        change |= argEntier((String("degrade") + n).c_str(), r.degrade[a].forme, 0, 5);
        change |= argCouleur(String("deg_debut") + n, r.degrade[a].debut);
        change |= argCouleur(String("deg_fin") + n, r.degrade[a].fin);
    }
    change |= argBool("clign_nuit", r.clignoteNuit);
    change |= argBool("frise_resp", r.curseurRespire);
    change |= argBool("pts_franc", r.pointsFrancs);
    change |= argBool("frise_franc", r.curseurFranc);
    change |= argBool("frise_jour", r.friseJour);
    if (argEntier("sieste", r.siesteJours, 0, 7)) {
        change = true;
        if (r.siesteJours & 4) vacances = true;  // la sieste des vacances a besoin du calendrier
    }
    change |= argHeure("sieste_debut", r.siesteDebut);
    change |= argEntier("sieste_duree", r.siesteDuree, 10, 300);
    change |= argBool("cur_precis", r.curseurPrecis);
    change |= argCouleur("cur_jour", r.curseurJour);
    change |= argCouleur("cur_nuit", r.curseurNuit);
    change |= argCouleur("c_sieste", r.couleurSieste);
    change |= argEntier("duree_vert", r.dureeVertMin, 0, 600);
    change |= argDixiemes("seuil_lux", r.seuilLuxDix, 0.1f, 500.0f);
    change |= argDixiemes("hyst_lux", r.hystLuxDix, 0.0f, 500.0f);
    change |= argEntier("seuil_tap", r.seuilTap, 5, 127);
    vacances |= argBool("vacances", r.vacancesAuto);
    if (serveur.hasArg("zone")) {
        const String z = serveur.arg("zone");
        if (z.length() == 1 && z[0] >= 'A' && z[0] <= 'C' && z[0] != r.zone) {
            r.zone = z[0];
            vacances = true;
        }
    }
    change |= argChaine("tz", r.tz, sizeof(r.tz));
    change |= argChaine("nom", r.nom, sizeof(r.nom));
    change |= argChaine("mdp_admin", r.mdpAdmin, sizeof(r.mdpAdmin));
    change |= argBool("mqtt", r.mqttActif);
    change |= argChaine("mqtt_hote", r.mqttHote, sizeof(r.mqttHote));
    change |= argEntier("mqtt_port", r.mqttPort, 1, 65535);
    change |= argChaine("mqtt_util", r.mqttUtil, sizeof(r.mqttUtil));
    change |= argChaine("mqtt_mdp", r.mqttMdp, sizeof(r.mqttMdp));  // mqtt_util et mqtt_mdp : relance par mqtt_boucle()
    if (change || vacances) {
        reglages_enregistrer();
        appli_reglagesModifies();
    }
    if (vacances) vacances_forcer();
    repondreJson("{\"ok\":true}");
}

static void surWifi() {
    if (!autorise()) return;
    if (!serveur.hasArg("ssid") || serveur.arg("ssid").length() == 0) {
        serveur.send(400, "text/plain", "ssid manquant");
        return;
    }
    reglages_ajouterWifi(serveur.arg("ssid").c_str(), serveur.arg("mdp").c_str());
    reglages_enregistrer();
    repondreJson("{\"ok\":true}");
    redemarrerMs = millis() + 1500;
}

// Oublie un Wi-Fi mémorisé (sans redémarrer).
static void surOublierWifi() {
    if (!autorise()) return;
    const bool ok = reglages_oublierWifi(serveur.arg("ssid").c_str());
    if (ok) reglages_enregistrer();
    essai = -1;
    repondreJson(String("{\"ok\":") + cleBool(ok) + "}");
}

// Étalonnage des seuils de visibilité (v0.6.3) : groupe = chiffres | frise | lettres | fin,
// u = consigne brute, couleur = rouge | jaune | vert | blanc ; seuils à chaud : sc, sf, sj.
// Rien n'est enregistré.
static void surEtalonnage() {
    if (!autorise()) return;
    static const char* const GROUPES[3] = {"chiffres", "frise", "lettres"};
    static const char* const COULEURS[4] = {"rouge", "jaune", "vert", "blanc"};
    if (serveur.hasArg("groupe")) {
        int g = -1, c = 0;
        for (int k = 0; k < 3; k++) if (serveur.arg("groupe") == GROUPES[k]) g = k;
        for (int k = 0; k < 4; k++) if (serveur.arg("couleur") == COULEURS[k]) c = k;
        appli_etalonner(g, serveur.arg("u").toInt(), c);
    }
    if (serveur.hasArg("sc") || serveur.hasArg("sf") || serveur.hasArg("sj")) {
        auto lire = [](const char* n) { return serveur.hasArg(n) ? (int)serveur.arg(n).toInt() : -1; };
        appli_seuils(lire("sc"), lire("sf"), lire("sj"));
    }
    uint16_t ch, fr, le;
    appli_lireSeuils(ch, fr, le);
    repondreJson(String("{\"actif\":") + cleBool(appli_etalonnageActif()) + ",\"seuils\":[" + ch + "," + fr + "," + le + "]}");
}

static void surWps() {
    if (!autorise()) return;
    repondreJson(String("{\"ok\":") + cleBool(lancerWps()) + "}");
}

static void surScan() {
    const int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_RUNNING) {
        repondreJson("{\"fini\":false}");
        return;
    }
    if (n < 0) {
        if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);  // le balayage a besoin de l'interface station
        WiFi.scanNetworks(true);
        repondreJson("{\"fini\":false}");
        return;
    }
    String j = "{\"fini\":true,\"reseaux\":[";
    for (int i = 0; i < n; i++) {
        bool doublon = false;
        for (int k = 0; k < i; k++) doublon |= WiFi.SSID(k) == WiFi.SSID(i);
        if (doublon || WiFi.SSID(i).length() == 0) continue;
        if (j[j.length() - 1] != '[') j += ',';
        j += "{\"ssid\":" + jsonChaine(WiFi.SSID(i).c_str()) + ",\"rssi\":" + WiFi.RSSI(i) + "}";
    }
    WiFi.scanDelete();
    repondreJson(j + "]}");
}

static void surGrasseMatinee() {
    if (!autorise()) return;
    repondreJson(String("{\"ok\":") + cleBool(appli_basculerGrasseMatinee(false)) + "}");
}

// Forçages ponctuels (v0.10.0) : prochain=auto|ecole|sans (type du prochain matin),
// sieste=auto|oui|non (sieste d'aujourd'hui). Sans retour visuel sur le réveil.
static void surForcer() {
    if (!autorise()) return;
    bool ok = true;
    if (serveur.hasArg("prochain")) {
        const String v = serveur.arg("prochain");
        appli_typeProchainMatin(v == "ecole" ? 0 : v == "sans" ? 1 : -1);
    }
    if (serveur.hasArg("sieste")) {
        const String v = serveur.arg("sieste");
        appli_siesteAujourdhui(v == "oui" ? 1 : v == "non" ? 0 : -1);
    }
    if (!horloge_instant().connue) ok = false;
    repondreJson(String("{\"ok\":") + cleBool(ok) + "}");
}

static void surApercu() {
    if (!autorise()) return;
    const String m = serveur.arg("mode");
    const int jeu = serveur.hasArg("jeu") ? (int)serveur.arg("jeu").toInt() : -1;
    appli_apercu(m == "jour" ? Apercu::Jour : m == "nuit" ? Apercu::Nuit : m == "tap" ? Apercu::Tap : Apercu::Aucun, jeu);
    repondreJson("{\"ok\":true}");
}

// Réglage manuel de la date et de l'heure, pour se passer du NTP (pas d'Internet, pas de
// pile dans le RTC). Deux formes : utc=<secondes> (l'heure du téléphone, fuseau compris),
// ou date=AAAA-MM-JJ et heure=HH:MM (heure locale de l'appareil).
static void surHeure() {
    if (!autorise()) return;
    time_t utc = 0;
    if (serveur.hasArg("utc")) {
        utc = (time_t)strtoll(serveur.arg("utc").c_str(), nullptr, 10);
    } else {
        int a = 0, mo = 0, j = 0, h = -1, mi = -1;
        if (sscanf(serveur.arg("date").c_str(), "%d-%d-%d", &a, &mo, &j) != 3 || sscanf(serveur.arg("heure").c_str(), "%d:%d", &h, &mi) != 2 ||
            mo < 1 || mo > 12 || j < 1 || j > 31 || h < 0 || h > 23 || mi < 0 || mi > 59) {
            serveur.send(400, "text/plain", "date ou heure invalide");
            return;
        }
        utc = horloge_depuisLocal(joursDepuisCivil(a, (unsigned)mo, (unsigned)j), h * 3600 + mi * 60);
    }
    repondreJson(String("{\"ok\":") + cleBool(horloge_regler(utc)) + "}");
}

static void surTuto() {
    if (!autorise()) return;
    const int etape = (int)serveur.arg("etape").toInt();
    const bool ok = appli_tuto(etape);
    repondreJson(String("{\"ok\":") + cleBool(ok) + ",\"etape\":" + etat.tutoEtape + "}");
}

static void surAction() {
    if (!autorise()) return;
    const String nom = serveur.arg("nom");
    if (nom == "tap") {
        appli_tap();
    } else if (nom == "demo") {
        appli_demo(serveur.arg("vitesse").toFloat(), serveur.arg("jour") == "1");
    } else if (nom == "redemarrer") {
        redemarrerMs = millis() + 1000;
    } else if (nom == "usine") {
        reglages_effacer();
        redemarrerMs = millis() + 1000;
    } else if (nom == "bloquer") {  // essai du chien de garde (v0.7.10) : la boucle ne revient plus
        repondreJson("{\"ok\":true}");
        for (;;) delay(100);           // redémarrage par le chien de garde au bout de DELAI_CHIEN_S
    } else if (nom == "tout") {  // essai d'écrêtage sans console : réponse après 5 s, avec les mesures
        repondreJson(console_essaiPleinFeu((int)serveur.arg("niveau").toInt(), serveur.arg("fige") != "1"));
        return;
    } else {
        serveur.send(400, "text/plain", "action inconnue");
        return;
    }
    repondreJson("{\"ok\":true}");
}

// Mise à jour OTA : le fichier arrive par morceaux, écrit directement dans l'emplacement
// d'application inactif. Le démarrage ne bascule dessus que si l'écriture est complète.
// v0.9.0 : « UPdt » et l'animation de la frise pendant l'envoi (appli_majProgres), l'avancement
// étant rapporté à la taille de la requête (le fichier en fait l'essentiel).
static void surMajMorceau() {
    HTTPUpload& u = serveur.upload();
    if (u.status == UPLOAD_FILE_START) {
        majReussie = false;
        if (!mdpOk()) return;
        Update.begin(UPDATE_SIZE_UNKNOWN);
        if (Update.isRunning()) appli_majProgres(0.0f);
    } else if (u.status == UPLOAD_FILE_WRITE) {
        if (Update.isRunning()) {
            Update.write(u.buf, u.currentSize);
            const int total = serveur.clientContentLength();
            appli_majProgres(total > 0 ? (float)u.totalSize / (float)total : 0.0f);
        }
    } else if (u.status == UPLOAD_FILE_END) {
        if (Update.isRunning()) {
            majReussie = Update.end(true);
            if (!majReussie) appli_majFin(false);
        }
    } else if (u.status == UPLOAD_FILE_ABORTED) {
        if (Update.isRunning()) appli_majFin(false);
        Update.abort();
    }
}

static void surMajFin() {
    if (!autorise()) return;
    if (majReussie) {
        serveur.send(200, "text/plain", "ok");
        appli_majFin(true);
        redemarrerMs = millis() + 2500;  // « donE » visible avant le redémarrage
    } else {
        serveur.send(500, "text/plain", Update.errorString());
    }
}

static void surInconnu() {
    if (apOuvert) {
        // Portail captif : toute adresse inconnue renvoie vers la page de réglage.
        serveur.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
        serveur.send(302, "text/plain", "");
    } else {
        serveur.send(404, "text/plain", "introuvable");
    }
}

// ---------- Interface ----------

void reseau_init() {
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char b[20];
    snprintf(b, sizeof(b), "WakeBar-%02X%02X", mac[4], mac[5]);
    nomAp = b;

    WiFi.onEvent(surEvenementWifi);
    WiFi.persistent(false);  // les identifiants sont dans nos réglages, pas dans ceux du pilote Wi-Fi
    WiFi.setAutoReconnect(false);
    WiFi.setHostname(reglages.nom);
    if (wifiConfigure()) {
        WiFi.mode(WIFI_STA);
        connecter();
    } else {
        ouvrirAp(false);  // premier démarrage : point d'accès permanent jusqu'à la saisie du Wi-Fi
    }

    serveur.on("/", HTTP_GET, []() { serveur.send_P(200, "text/html; charset=utf-8", PAGE_WEB); });
    // Icône et manifeste : raccourci « écran d'accueil » du téléphone (v0.7.7).
    serveur.on("/icone.png", HTTP_GET, []() {
        serveur.sendHeader("Cache-Control", "max-age=604800");
        serveur.send_P(200, "image/png", (const char*)ICONE_PNG, TAILLE_ICONE_PNG);
    });
    serveur.on("/manifest.json", HTTP_GET, []() { serveur.send_P(200, "application/manifest+json", MANIFESTE); });
    serveur.on("/api/etat", HTTP_GET, []() { repondreJson(jsonEtat()); });
    serveur.on("/api/reglages", HTTP_GET, []() { repondreJson(jsonReglages()); });
    serveur.on("/api/reglages", HTTP_POST, surReglages);
    serveur.on("/api/wifi", HTTP_POST, surWifi);
    serveur.on("/api/wps", HTTP_POST, surWps);
    serveur.on("/api/etalonnage", HTTP_POST, surEtalonnage);
    serveur.on("/api/wifi-oublier", HTTP_POST, surOublierWifi);
    serveur.on("/api/scan", HTTP_GET, surScan);
    serveur.on("/api/grasse-matinee", HTTP_POST, surGrasseMatinee);
    serveur.on("/api/apercu", HTTP_POST, surApercu);
    serveur.on("/api/forcer", HTTP_POST, surForcer);
    serveur.on("/api/action", HTTP_POST, surAction);
    serveur.on("/api/tuto", HTTP_POST, surTuto);
    serveur.on("/api/heure", HTTP_POST, surHeure);
    serveur.on("/maj", HTTP_POST, surMajFin, surMajMorceau);
    serveur.onNotFound(surInconnu);
    static const char* ENTETES[] = {"X-Mdp"};
    serveur.collectHeaders(ENTETES, 1);
    serveur.begin();
}

void reseau_boucle() {
    gererWifi();
    if (apOuvert) dns.processNextRequest();
    serveur.handleClient();
}
