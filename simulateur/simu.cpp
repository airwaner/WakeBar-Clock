// Simulateur PC du WakeBar Clock : aperçu web du firmware, sans carte.
//
// Ce programme fait tourner le VRAI cœur du firmware (lib/logique/coeur.h) et sert :
//   /            la façade simulée (77 LED) et un panneau de commande (heure, lumière,
//                alimentation, tapotements)
//   /page        la VRAIE page de réglage du firmware (src/page_web.h)
//   /api/...     la même API que le firmware (src/reseau.cpp), pour que cette page marche
//   /sim/...     l'état des LED et les commandes propres au simulateur
//
// Ce qui n'est PAS simulé : le pilote des LED, l'I²C, le Wi-Fi, le RTC, le NTP, les
// vacances scolaires, la mise à jour OTA. Les réglages ne sont pas conservés à l'arrêt.
//
// Deux constructions du même fichier :
//   - PC (Windows) : un petit serveur HTTP local, voir docs/technique/firmware.md, « Aperçu web » ;
//   - navigateur (Emscripten, __EMSCRIPTEN__) : pas de serveur, la page appelle sim_requete()
//     à la place de fetch() (simulateur/web/pont.js). C'est le simulateur en ligne.
// ⚠️ Si l'API de firmware/src/reseau.cpp change (noms des champs), la reporter ici.
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#else
#include <winsock2.h>
#include <ws2tcpip.h>
#endif

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <map>
#include <string>

#include "calendrier.h"
#include "coeur.h"
#include "page_simu.h"
#include "page_web.h"
#include "icone.h"

using namespace wb;
using std::string;

// ---------- État du simulateur ----------

static Coeur coeur;
static const ParamCourant paramCourant;

// Réglages que le cœur ne connaît pas mais que la page de réglage affiche.
static int seuilTap = 48;
static string zone = "B", fuseau = "", nomAppareil = "wakebar";
// Réglages MQTT (v0.9.0) : seulement gardés, le simulateur n'a pas de client MQTT.
static bool mqttActif = false;
static string mqttHote, mqttUtil;
static int mqttPort = 1883;
// Mise à jour simulée (v0.9.0) : l'animation « UPdt » sur DUREE_MAJ_SIMU_MS, puis « donE ».
static const uint32_t DUREE_MAJ_SIMU_MS = 8000;
static uint32_t majDebut = 0;
static bool majSimulee = false;

// Horloge simulée : secondes locales absolues (jour * 86400 + secondes depuis minuit).
static double tLocal = 0.0;
static double vitesse = 1.0;
static bool demo = false;
static double demoFin = 0.0;
static bool heureConnue = true, heureValidee = true;

// Capteurs simulés.
static float lux = 150.0f;
static bool luxOk = true;
static float vbus = 5.0f;

// Temps du firmware (millis) : avance toujours en temps réel, comme sur la carte.
static uint32_t ms = 0;
static uint32_t tLux = 0, tSeconde = 0;
static double dernierReel = 0.0;

static uint16_t consignes[NB_CANAUX];  // après écrêtage
static float courant = 0.0f, echelle = 1.0f;

static double horlogeReelle() {  // secondes, monotone
#ifdef __EMSCRIPTEN__
    return emscripten_get_now() / 1000.0;
#else
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart / (double)f.QuadPart;
#endif
}

static double heureLocaleReelle() {
    const time_t t = time(nullptr);
    struct tm* tm = localtime(&t);
    return (double)joursDepuisCivil(tm->tm_year + 1900, (unsigned)(tm->tm_mon + 1), (unsigned)tm->tm_mday) * 86400.0 +
           tm->tm_hour * 3600 + tm->tm_min * 60 + tm->tm_sec;
}

static Temps tempsCourant() {
    Temps t;
    t.connue = heureConnue;
    t.validee = heureConnue && heureValidee;
    t.jour = (int32_t)floor(tLocal / 86400.0);
    t.secondes = (int32_t)(tLocal - (double)t.jour * 86400.0);
    t.heure = t.secondes / 3600;
    t.minute = (t.secondes / 60) % 60;
    t.jourSem = jourSemaine(t.jour);
    return t;
}

static void revenirAuTempsReel() {
    tLocal = heureLocaleReelle();
    vitesse = 1.0;
    demo = false;
}

// Un pas de 20 ms : la même séquence que loop() dans src/main.cpp.
static void pas() {
    ms += 20;
    tLocal += 0.020 * vitesse;
    if (demo && tLocal >= demoFin) revenirAuTempsReel();
    if (ms - tLux >= 500) {
        tLux = ms;
        coeur.lumiere(ms, luxOk, lux);
    }
    if (ms - tSeconde >= 1000) {
        tSeconde = ms;
        coeur.alimentation(vbus);
        if (!demo) coeur.expirerGrasseMatinee(tempsCourant()), coeur.expirerForcages(tempsCourant());
    }
    if (majSimulee) {
        const uint32_t e = ms - majDebut;
        if (e < DUREE_MAJ_SIMU_MS) coeur.miseAJour(ms, (float)e / (float)DUREE_MAJ_SIMU_MS);
        else coeur.finMiseAJour(ms, true), majSimulee = false;
    }
    uint16_t brut[NB_CANAUX];
    coeur.rendre(ms, 0.020f, tempsCourant(), brut);
    echelle = ecreter(brut, consignes, coeur.plafond, paramCourant, &courant);
}

static void avancer() {
    const double maintenant = horlogeReelle();
    double retard = maintenant - dernierReel;
    if (retard > 2.0) retard = 2.0;  // page restée fermée : on ne rattrape pas tout
    int n = (int)(retard / 0.020);
    dernierReel += n * 0.020;
    if (maintenant - dernierReel > 2.0) dernierReel = maintenant;
    while (n-- > 0) pas();
}

static void lancerDemo(double v, bool journee) {
    revenirAuTempsReel();
    if (v <= 0.0) return;
    const Temps t = tempsCourant();
    const Nuit n = coeur.nuitPour(t.jour + 1);
    tLocal = (double)n.coucher - 600.0;
    demoFin = (double)n.lever + coeur.config.dureeVertMin * 60.0 + 600.0;
    if (journee) {  // v0.8.0 : la journée de demain
        const Journee j = coeur.journeePour(t.jour + 1);
        tLocal = (double)j.debut - 600.0;
        demoFin = (double)j.fin + 600.0;
    }
    vitesse = v;
    demo = true;
}

static void tapoter(int nombre) {
    int geste = 0;
    for (int i = 0; i < nombre; i++) geste = coeur.tapotement(ms + (uint32_t)i * 200);
    if (geste == 3) coeur.basculerGrasseMatinee(true, tempsCourant(), ms);
}

// ---------- Outils texte ----------

static string fmt(const char* f, ...) {
    char b[512];
    va_list a;
    va_start(a, f);
    vsnprintf(b, sizeof(b), f, a);
    va_end(a);
    return b;
}

static string json(const string& s) {
    string r = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') r += '\\';
        r += (unsigned char)c < 0x20 ? ' ' : c;
    }
    return r + "\"";
}

static const char* vf(bool b) { return b ? "true" : "false"; }

static string hhmm(int minutes) { return fmt("%02d:%02d", (minutes / 60) % 24, minutes % 60); }
static string hhmmAbsolu(int64_t a) { return hhmm((int)((((a % 86400) + 86400) % 86400) / 60)); }

static string decoder(const string& s) {
    string r;
    for (size_t i = 0; i < s.size(); i++) {
        if (s[i] == '+') {
            r += ' ';
        } else if (s[i] == '%' && i + 2 < s.size()) {
            r += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
            i += 2;
        } else {
            r += s[i];
        }
    }
    return r;
}

typedef std::map<string, string> Args;

static Args lireArgs(const string& s) {
    Args a;
    size_t i = 0;
    while (i < s.size()) {
        size_t f = s.find('&', i);
        if (f == string::npos) f = s.size();
        const string paire = s.substr(i, f - i);
        const size_t e = paire.find('=');
        if (e != string::npos) a[decoder(paire.substr(0, e))] = decoder(paire.substr(e + 1));
        i = f + 1;
    }
    return a;
}

static bool a(const Args& args, const char* nom, string& v) {
    const Args::const_iterator it = args.find(nom);
    if (it == args.end()) return false;
    v = it->second;
    return true;
}

static double borner(double v, double mini, double maxi) { return v < mini ? mini : v > maxi ? maxi : v; }

// ---------- API identique à celle du firmware ----------

static const char* nomPhase() {
    switch (coeur.phase) {
        case Phase::Dodo: return "dodo";
        case Phase::Reveil: return "reveil";
        case Phase::Lever: return "lever";
        default: return "jour";
    }
}

static string dateIso(int32_t jour) {
    int an;
    unsigned mo, j;
    civilDepuisJours(jour, an, mo, j);
    return fmt("%04d-%02u-%02u", an, mo, j);
}

static string jsonEtat() {
    const Temps t = tempsCourant();
    string j = "{\"version\":\"simulateur\"";
    j += fmt(",\"heure\":\"%02d:%02d:%02d\"", t.heure, t.minute, t.secondes % 60);
    j += ",\"date\":\"" + dateIso(t.jour) + "\"";
    j += fmt(",\"jour_semaine\":%d,\"connue\":%s,\"validee\":%s", t.jourSem, vf(t.connue), vf(t.validee));
    j += fmt(",\"source\":\"simulateur\",\"simu\":%s", vf(demo || vitesse != 1.0));
    j += fmt(",\"phase\":\"%s\",\"profil\":%d", nomPhase(), coeur.profil);
    j += ",\"nuit\":{\"coucher\":\"" + hhmmAbsolu(coeur.nuit.coucher) + "\",\"reveil\":\"" + hhmmAbsolu(coeur.nuit.reveil) +
         "\",\"lever\":\"" + hhmmAbsolu(coeur.nuit.lever) + "\"}";
    j += fmt(",\"grasse_matinee\":%s,\"sieste\":%s", vf(coeur.grasseMatinee), vf(coeur.enSieste));
    {  // forçages ponctuels (v0.10.0), mêmes champs que firmware/src/reseau.cpp
        static const char* const TYPES[3] = {"ecole", "sans", "vacances"};
        const int f = coeur.typeForceProchainMatin(t), s = coeur.siesteForceAujourdhui(t);
        const int32_t pm = coeur.prochainMatin(t);
        j += string(",\"prochain\":{\"force\":\"") + (f < 0 ? "auto" : TYPES[f]) + "\",\"type\":\"" +
             TYPES[(pm ? coeur.typeJournee(pm) : 0) % 3] + "\",\"grasse_matinee\":" + vf(coeur.grasseMatineeProchainMatin(t)) + "}";
        j += string(",\"sieste_auj\":{\"force\":\"") + (s < 0 ? "auto" : s ? "oui" : "non") + "\",\"prevue\":" +
             vf(coeur.siesteAujourdhui(t)) + "}";
    }
    j += fmt(",\"tuto\":{\"etape\":%d,\"gestes\":%u}", coeur.etapeTuto(), (unsigned)coeur.gestesTuto);
    j += fmt(",\"lux\":%.1f,\"lux_ok\":%s,\"sombre\":%s", coeur.lux, vf(luxOk), vf(coeur.sombre));
    j += fmt(",\"vbus\":%.2f,\"plafond\":%.0f,\"courant\":%.0f,\"echelle\":%.3f", coeur.vbus, coeur.plafond, courant, echelle);
    j += fmt(",\"acc_ok\":true,\"taps\":%u,\"rtc\":\"simulateur\"", (unsigned)coeur.nbTaps);
    j += ",\"wifi\":{\"connecte\":true,\"configure\":true,\"ssid\":\"simulateur\",\"memorises\":[\"simulateur\"],\"ip\":\"127.0.0.1\",\"rssi\":-50,\"ap\":false,\"ap_nom\":\"\",\"wps\":\"aucun\"}";
    j += ",\"vacances\":{\"etat\":\"non simule\",\"nb\":0}";
    j += ",\"pilote\":\"simulateur\",\"trames\":0,\"tas\":0,\"mqtt\":\"";
    j += mqttActif ? "sans serveur" : "desactive";
    j += "\"}";
    return j;
}

static const char GROUPES_COUL[4] = {'h', 'm', 'p', 'l'};

static int canal(float x) { return (int)lround(borner(x, 0.0, 1.0) * 255.0); }

static string hexCouleur(const Couleur& c) {
    char b[8];
    snprintf(b, sizeof(b), "#%02X%02X%02X", canal(c.r), canal(c.v), canal(c.b));
    return b;
}

static void argCouleur(const Args& args, const string& nom, Couleur& dest) {
    string v;
    if (!a(args, nom.c_str(), v)) return;
    if (!v.empty() && v[0] == '#') v.erase(0, 1);
    unsigned c;
    if (v.size() != 6 || sscanf(v.c_str(), "%x", &c) != 1) return;
    dest = {((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f, (c & 0xFF) / 255.0f};
}

static string jsonReglages() {
    const ConfigCoeur& c = coeur.config;
    string j = "{";
    j += "\"s_coucher\":\"" + hhmm(c.semaine.coucher) + "\",\"s_reveil\":\"" + hhmm(c.semaine.reveil) + "\",\"s_lever\":\"" +
         hhmm(c.semaine.lever) + "\"";
    j += ",\"w_coucher\":\"" + hhmm(c.weekend.coucher) + "\",\"w_reveil\":\"" + hhmm(c.weekend.reveil) + "\",\"w_lever\":\"" +
         hhmm(c.weekend.lever) + "\"";
    j += fmt(",\"lum_jour\":%d,\"lum_nuit\":%d,\"lum_tap\":%d", (int)lround(c.scene.lumJour * 100), (int)lround(c.scene.lumNuit * 100),
             (int)lround(c.scene.lumTap * 100));
    j += fmt(",\"gain_frise\":%d,\"gain_jours\":%d", (int)lround(c.scene.gainFrise * 100), (int)lround(c.scene.gainJours * 100));
    j += fmt(",\"nuit_digits\":%s,\"nuit_frise\":%s", vf(c.scene.nuitDigits), vf(c.scene.nuitFrise));
    for (int k = 0; k < 3; k++) {
        for (int g = 0; g < NB_GROUPES; g++) {
            const CouleurGroupe& x = c.scene.couleurs[k][g];
            j += fmt(",\"c%d%c\":%s,\"c%d%cj\":\"%s\",\"c%d%cn\":\"%s\"", k, GROUPES_COUL[g], vf(x.perso), k, GROUPES_COUL[g],
                     hexCouleur(x.jour).c_str(), k, GROUPES_COUL[g], hexCouleur(x.nuit).c_str());
        }
    }
    j += fmt(",\"jours_ecole\":%d", (int)c.joursEcole);
    j += fmt(",\"degrade\":%d,\"deg_debut\":\"%s\",\"deg_fin\":\"%s\"", (int)c.scene.degrade.forme,
             hexCouleur(c.scene.degrade.debut).c_str(), hexCouleur(c.scene.degrade.fin).c_str());
    j += fmt(",\"clign_jour\":%s,\"clign_nuit\":%s,\"frise_resp\":%s,\"pts_franc\":%s,\"frise_franc\":%s",
             vf(c.scene.clignoteJour), vf(c.scene.clignoteNuit), vf(c.scene.curseurRespire), vf(c.scene.pointsFrancs),
             vf(c.scene.curseurFranc));
    j += fmt(",\"duree_vert\":%d,\"seuil_lux\":%.1f,\"hyst_lux\":%.1f,\"seuil_tap\":%d", (int)c.dureeVertMin, c.seuilLux, c.hystLux,
             seuilTap);
    j += fmt(",\"vacances\":%s", vf(c.vacancesAuto));
    j += fmt(",\"frise_jour\":%s,\"sieste\":%d,\"sieste_debut\":\"%s\",\"sieste_duree\":%d,\"cur_precis\":%s", vf(c.friseJour),
             (int)c.siesteJours, hhmm(c.siesteDebutMin).c_str(), (int)c.siesteDureeMin, vf(c.scene.curseurPrecis));
    j += ",\"cur_jour\":\"" + hexCouleur(c.scene.curseurJour) + "\",\"cur_nuit\":\"" + hexCouleur(c.scene.curseurNuit) +
         "\",\"c_sieste\":\"" + hexCouleur(c.scene.sieste) + "\",\"mdp\":false";
    j += ",\"zone\":" + json(zone) + ",\"tz\":" + json(fuseau) + ",\"nom\":" + json(nomAppareil);
    j += fmt(",\"mqtt\":%s,\"mqtt_port\":%d,\"mqtt_mdp\":false", vf(mqttActif), mqttPort);
    j += ",\"mqtt_hote\":" + json(mqttHote) + ",\"mqtt_util\":" + json(mqttUtil) + "}";
    return j;
}

static void argHeure(const Args& args, const char* nom, uint16_t& dest) {
    string v;
    int h, m;
    if (a(args, nom, v) && sscanf(v.c_str(), "%d:%d", &h, &m) == 2 && h >= 0 && h <= 23 && m >= 0 && m <= 59) {
        dest = (uint16_t)(h * 60 + m);
    }
}

static void argPourcent(const Args& args, const char* nom, float& dest, int mini, int maxi = 100) {
    string v;
    if (a(args, nom, v)) dest = (float)borner(atoi(v.c_str()), mini, maxi) / 100.0f;
}

static void posterReglages(const Args& args) {
    ConfigCoeur& c = coeur.config;
    string v;
    argHeure(args, "s_coucher", c.semaine.coucher);
    argHeure(args, "s_reveil", c.semaine.reveil);
    argHeure(args, "s_lever", c.semaine.lever);
    argHeure(args, "w_coucher", c.weekend.coucher);
    argHeure(args, "w_reveil", c.weekend.reveil);
    argHeure(args, "w_lever", c.weekend.lever);
    argPourcent(args, "lum_jour", c.scene.lumJour, 1);
    argPourcent(args, "lum_nuit", c.scene.lumNuit, 0);
    argPourcent(args, "lum_tap", c.scene.lumTap, 1);
    argPourcent(args, "gain_frise", c.scene.gainFrise, 10, 200);
    argPourcent(args, "gain_jours", c.scene.gainJours, 10);
    if (a(args, "nuit_digits", v)) c.scene.nuitDigits = v == "1";
    if (a(args, "nuit_frise", v)) c.scene.nuitFrise = v == "1";
    for (int k = 0; k < 3; k++) {
        for (int g = 0; g < NB_GROUPES; g++) {
            CouleurGroupe& x = c.scene.couleurs[k][g];
            const string n = string("c") + (char)('0' + k) + GROUPES_COUL[g];
            if (a(args, n.c_str(), v)) x.perso = v == "1";
            argCouleur(args, n + "j", x.jour);
            argCouleur(args, n + "n", x.nuit);
        }
    }
    if (a(args, "jours_ecole", v)) c.joursEcole = (uint8_t)borner(atoi(v.c_str()), 0, 127);
    if (a(args, "clign_jour", v)) c.scene.clignoteJour = v == "1";
    if (a(args, "degrade", v)) c.scene.degrade.forme = (Degrade)borner(atoi(v.c_str()), 0, 5);
    argCouleur(args, "deg_debut", c.scene.degrade.debut);
    argCouleur(args, "deg_fin", c.scene.degrade.fin);
    if (a(args, "clign_nuit", v)) c.scene.clignoteNuit = v == "1";
    if (a(args, "frise_resp", v)) c.scene.curseurRespire = v == "1";
    if (a(args, "pts_franc", v)) c.scene.pointsFrancs = v == "1";
    if (a(args, "frise_franc", v)) c.scene.curseurFranc = v == "1";
    if (a(args, "duree_vert", v)) c.dureeVertMin = (uint16_t)borner(atoi(v.c_str()), 0, 600);
    if (a(args, "seuil_lux", v)) c.seuilLux = (float)borner(atof(v.c_str()), 0.1, 500);
    if (a(args, "hyst_lux", v)) c.hystLux = (float)borner(atof(v.c_str()), 0, 500);
    if (a(args, "seuil_tap", v)) seuilTap = (int)borner(atoi(v.c_str()), 5, 127);
    if (a(args, "vacances", v)) c.vacancesAuto = v == "1";
    if (a(args, "frise_jour", v)) c.friseJour = v == "1";
    if (a(args, "sieste", v)) c.siesteJours = (uint8_t)borner(atoi(v.c_str()), 0, 7);
    argHeure(args, "sieste_debut", c.siesteDebutMin);
    if (a(args, "sieste_duree", v)) c.siesteDureeMin = (uint16_t)borner(atoi(v.c_str()), 10, 300);
    if (a(args, "cur_precis", v)) c.scene.curseurPrecis = v == "1";
    argCouleur(args, "cur_jour", c.scene.curseurJour);
    argCouleur(args, "cur_nuit", c.scene.curseurNuit);
    argCouleur(args, "c_sieste", c.scene.sieste);
    a(args, "zone", zone);
    a(args, "tz", fuseau);
    a(args, "nom", nomAppareil);
    if (a(args, "mqtt", v)) mqttActif = v == "1";
    a(args, "mqtt_hote", mqttHote);
    a(args, "mqtt_util", mqttUtil);
    if (a(args, "mqtt_port", v)) mqttPort = (int)borner(atoi(v.c_str()), 1, 65535);
}

// ---------- API propre au simulateur ----------

static const char* JOURS[7] = {"lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi", "dimanche"};

static string jsonTrame() {
    const Temps t = tempsCourant();
    string j = "{\"leds\":[";
    char b[8];
    for (int i = 0; i < NB_CANAUX; i++) {
        snprintf(b, sizeof(b), i ? ",%u" : "%u", (unsigned)consignes[i]);
        j += b;
    }
    j += fmt("],\"max\":%d", UNITES_MAX);
    j += fmt(",\"heure\":\"%02d:%02d:%02d\",\"date\":\"%s\",\"jour\":\"%s\"", t.heure, t.minute, t.secondes % 60,
             dateIso(t.jour).c_str(), JOURS[t.jourSem]);
    j += fmt(",\"vitesse\":%.0f,\"demo\":%s,\"connue\":%s,\"validee\":%s", vitesse, vf(demo), vf(heureConnue), vf(heureValidee));
    j += fmt(",\"phase\":\"%s\",\"profil\":%d,\"grasse_matinee\":%s", nomPhase(), coeur.profil, vf(coeur.grasseMatinee));
    j += ",\"nuit\":{\"coucher\":\"" + hhmmAbsolu(coeur.nuit.coucher) + "\",\"reveil\":\"" + hhmmAbsolu(coeur.nuit.reveil) +
         "\",\"lever\":\"" + hhmmAbsolu(coeur.nuit.lever) + "\"}";
    j += fmt(",\"lux\":%.1f,\"lux_ok\":%s,\"sombre\":%s,\"teinte\":%.2f", lux, vf(luxOk), vf(coeur.sombre), coeur.teinte);
    j += fmt(",\"vbus\":%.2f,\"plafond\":%.0f,\"courant\":%.0f,\"fixe\":%.0f,\"echelle\":%.3f}", vbus, coeur.plafond, courant,
             paramCourant.fixe_mA, echelle);
    return j;
}

static void commande(const Args& args) {
    string v;
    if (a(args, "lux", v)) lux = (float)borner(atof(v.c_str()), 0, 100000);
    if (a(args, "lux_ok", v)) luxOk = v == "1";
    if (a(args, "vbus", v)) vbus = (float)borner(atof(v.c_str()), 4.0, 5.5);
    if (a(args, "connue", v)) heureConnue = v == "1";
    if (a(args, "validee", v)) heureValidee = v == "1";
    if (a(args, "vitesse", v)) {
        vitesse = borner(atof(v.c_str()), 0, 3600);
        demo = false;
    }
    if (a(args, "saut", v)) tLocal += atof(v.c_str());
    if (a(args, "heure", v)) {
        int h, m;
        if (sscanf(v.c_str(), "%d:%d", &h, &m) == 2) {
            tLocal = floor(tLocal / 86400.0) * 86400.0 + h * 3600 + m * 60;
            demo = false;
        }
    }
    if (a(args, "date", v)) {
        int an, mo, j;
        if (sscanf(v.c_str(), "%d-%d-%d", &an, &mo, &j) == 3) {
            tLocal = (double)joursDepuisCivil(an, (unsigned)mo, (unsigned)j) * 86400.0 + fmod(tLocal, 86400.0);
            demo = false;
        }
    }
    if (a(args, "reel", v)) revenirAuTempsReel();
    if (a(args, "tap", v)) tapoter(atoi(v.c_str()));
    if (a(args, "maj", v)) majSimulee = true, majDebut = ms;
}

// ---------- Réponse à une requête (commune aux deux constructions) ----------

struct Reponse {
    int code;
    const char* type;
    string corps;
};

static Reponse repondre(const string& methode, const string& chemin, const string& requete, const string& corpsPost) {
    const bool post = methode == "POST";
    const Args args = lireArgs(post ? corpsPost : requete);
    const char* J = "application/json";
    const string ok = "{\"ok\":true}";
    string v;
    Reponse rep = {404, "text/plain", "introuvable"};
    auto R = [&rep](int code, const char* type, const string& texte) { rep = {code, type, texte}; };

    avancer();

    if (chemin == "/") R(200, "text/html; charset=utf-8", PAGE_SIMU);
    else if (chemin == "/page") R(200, "text/html; charset=utf-8", PAGE_WEB);
    else if (chemin == "/icone.png") R(200, "image/png", string((const char*)ICONE_PNG, TAILLE_ICONE_PNG));
    else if (chemin == "/manifest.json") R(200, "application/manifest+json", MANIFESTE);
    else if (chemin == "/sim/trame") R(200, J, jsonTrame());
    else if (chemin == "/sim/commande" && post) {
        commande(args);
        R(200, J, ok);
    } else if (chemin == "/api/etat") R(200, J, jsonEtat());
    else if (chemin == "/api/reglages") {
        if (post) posterReglages(args);
        R(200, J, post ? ok : jsonReglages());
    } else if (chemin == "/api/grasse-matinee" && post) {
        R(200, J, fmt("{\"ok\":%s}", vf(coeur.basculerGrasseMatinee(false, tempsCourant(), ms))));
    } else if (chemin == "/api/forcer" && post) {
        const Temps t = tempsCourant();
        if (a(args, "prochain", v)) coeur.forcerTypeProchainMatin(v == "ecole" ? 0 : v == "sans" ? 1 : -1, t);
        if (a(args, "sieste", v)) coeur.forcerSiesteAujourdhui(v == "oui" ? 1 : v == "non" ? 0 : -1, t);
        R(200, J, fmt("{\"ok\":%s}", vf(t.connue)));
    } else if (chemin == "/api/apercu" && post) {
        a(args, "mode", v);
        string jeu;
        const int k = a(args, "jeu", jeu) ? atoi(jeu.c_str()) : -1;
        coeur.apercu(v == "jour" ? Apercu::Jour : v == "nuit" ? Apercu::Nuit : v == "tap" ? Apercu::Tap : Apercu::Aucun, ms, k);
        R(200, J, ok);
    } else if (chemin == "/api/wps" && post) {
        R(200, J, "{\"ok\":false}");  // pas de WPS dans le simulateur
    } else if (chemin == "/api/heure" && post) {
        // Même API que le firmware : utc=<secondes>, ou date=AAAA-MM-JJ et heure=HH:MM (locale)
        string d, h;
        bool r = false;
        if (a(args, "utc", v)) {
            const time_t u = (time_t)atoll(v.c_str());
            struct tm* tm = localtime(&u);
            if (tm && u > 1767225600) {
                tLocal = (double)joursDepuisCivil(tm->tm_year + 1900, (unsigned)(tm->tm_mon + 1), (unsigned)tm->tm_mday) * 86400.0 +
                         tm->tm_hour * 3600 + tm->tm_min * 60 + tm->tm_sec;
                r = true;
            }
        } else if (a(args, "date", d) && a(args, "heure", h)) {
            int an = 0, mo = 0, j = 0, hh = -1, mi = -1;
            if (sscanf(d.c_str(), "%d-%d-%d", &an, &mo, &j) == 3 && sscanf(h.c_str(), "%d:%d", &hh, &mi) == 2 && an >= 2026 && mo >= 1 &&
                mo <= 12 && j >= 1 && j <= 31 && hh >= 0 && hh <= 23 && mi >= 0 && mi <= 59) {
                tLocal = (double)joursDepuisCivil(an, (unsigned)mo, (unsigned)j) * 86400.0 + hh * 3600 + mi * 60;
                r = true;
            }
        }
        if (r) vitesse = 1.0, demo = false, heureConnue = heureValidee = true;
        R(200, J, fmt("{\"ok\":%s}", vf(r)));
    } else if (chemin == "/api/tuto" && post) {
        a(args, "etape", v);
        const int etape = atoi(v.c_str());
        if (etape > 0) revenirAuTempsReel();  // le tutoriel part de la vraie heure
        const bool r = coeur.tutoriel(etape, ms);
        R(200, J, fmt("{\"ok\":%s,\"etape\":%d}", vf(r), coeur.etapeTuto()));
    } else if (chemin == "/api/action" && post) {
        a(args, "nom", v);
        if (v == "tap") coeur.reveiller(ms);
        else if (v == "demo") {
            string vit, jr;
            a(args, "vitesse", vit);
            a(args, "jour", jr);
            lancerDemo(atof(vit.c_str()), jr == "1");
        } else if (v == "usine") {
            coeur.config = ConfigCoeur();
            coeur.grasseMatineeJour = 0;
        }
        R(200, J, ok);
    } else if (chemin == "/api/scan") R(200, J, "{\"fini\":true,\"reseaux\":[{\"ssid\":\"simulateur\",\"rssi\":-50}]}");
    else if (chemin == "/api/wifi") R(200, J, ok);
    else if (chemin == "/maj") {
        majSimulee = true, majDebut = ms;  // on montre l'animation ; rien n'est installé
        R(500, "text/plain; charset=utf-8", "indisponible dans le simulateur (animation seulement)");
    }
    else R(404, "text/plain", "introuvable");
    return rep;
}

#ifdef __EMSCRIPTEN__

// ---------- Construction navigateur : appelée par simulateur/web/pont.js ----------
// Rend « code », « type » et le corps, séparés par des retours à la ligne. La chaîne reste
// valable jusqu'à l'appel suivant.
extern "C" EMSCRIPTEN_KEEPALIVE const char* sim_requete(const char* methode, const char* url, const char* corpsPost) {
    static string sortie;
    string chemin = url, requete;
    const size_t q = chemin.find('?');
    if (q != string::npos) {
        requete = chemin.substr(q + 1);
        chemin = chemin.substr(0, q);
    }
    const Reponse r = repondre(methode, chemin, requete, corpsPost);
    sortie = fmt("%d\n%s\n", r.code, r.type) + r.corps;
    return sortie.c_str();
}

int main() {
    revenirAuTempsReel();
    dernierReel = horlogeReelle();
    coeur.lumiere(0, luxOk, lux);
    return 0;
}

#else

// ---------- Construction PC : serveur HTTP minimal ----------

static void envoyer(SOCKET s, int code, const char* type, const string& corps) {
    const string entete = fmt("HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %u\r\nCache-Control: no-store\r\n"
                              "Connection: close\r\n\r\n",
                              code, code == 200 ? "OK" : "Erreur", type, (unsigned)corps.size());
    send(s, entete.data(), (int)entete.size(), 0);
    size_t fait = 0;
    while (fait < corps.size()) {
        const int n = send(s, corps.data() + fait, (int)(corps.size() - fait), 0);
        if (n <= 0) break;
        fait += (size_t)n;
    }
}

static void traiter(SOCKET s) {
    string req;
    char b[4096];
    size_t finEntete = string::npos, longueurCorps = 0;
    for (;;) {
        const int n = recv(s, b, sizeof(b), 0);
        if (n <= 0) break;
        req.append(b, (size_t)n);
        if (finEntete == string::npos) {
            finEntete = req.find("\r\n\r\n");
            if (finEntete != string::npos) {
                size_t p = req.find("Content-Length:");
                if (p == string::npos) p = req.find("content-length:");
                if (p != string::npos && p < finEntete) longueurCorps = (size_t)atoi(req.c_str() + p + 15);
            }
        }
        if (finEntete != string::npos && req.size() >= finEntete + 4 + longueurCorps) break;
        if (req.size() > 4000000) break;
    }
    if (finEntete == string::npos) return;

    const size_t e1 = req.find(' '), e2 = req.find(' ', e1 + 1);
    if (e1 == string::npos || e2 == string::npos) return;
    const string methode = req.substr(0, e1);
    string chemin = req.substr(e1 + 1, e2 - e1 - 1), requete;
    const size_t q = chemin.find('?');
    if (q != string::npos) {
        requete = chemin.substr(q + 1);
        chemin = chemin.substr(0, q);
    }
    const Reponse r = repondre(methode, chemin, requete, req.substr(finEntete + 4));
    envoyer(s, r.code, r.type, r.corps);
}

int main(int argc, char** argv) {
    const int port = argc > 1 ? atoi(argv[1]) : 8765;
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return 1;
    const SOCKET ecoute = socket(AF_INET, SOCK_STREAM, 0);
    const char un = 1;
    setsockopt(ecoute, SOL_SOCKET, SO_REUSEADDR, &un, sizeof(un));
    sockaddr_in adr;
    memset(&adr, 0, sizeof(adr));
    adr.sin_family = AF_INET;
    adr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // local seulement
    adr.sin_port = htons((u_short)port);
    if (bind(ecoute, (sockaddr*)&adr, sizeof(adr)) != 0 || listen(ecoute, 16) != 0) {
        fprintf(stderr, "Port %d indisponible\n", port);
        return 1;
    }
    revenirAuTempsReel();
    dernierReel = horlogeReelle();
    coeur.lumiere(0, luxOk, lux);
    printf("Simulateur WakeBar Clock : http://localhost:%d\n", port);
    fflush(stdout);
    for (;;) {
        const SOCKET s = accept(ecoute, nullptr, nullptr);
        if (s == INVALID_SOCKET) continue;
        const DWORD delai = 2000;
        setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (const char*)&delai, sizeof(delai));
        traiter(s);
        shutdown(s, SD_SEND);
        closesocket(s);
    }
}

#endif  // __EMSCRIPTEN__
