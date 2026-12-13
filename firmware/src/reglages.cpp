#include "reglages.h"

#include <Preferences.h>

Reglages reglages;

static const char* ESPACE = "wakebar";

static const char GROUPES[4] = {'h', 'm', 'p', 'l'};

// Clés NVS d'une couleur : « c0h » (perso), « c0hj » (jour), « c0hn » (nuit). 15 caractères au plus.
static void cle(char* dest, int jeu, int g, const char* suffixe) { snprintf(dest, 8, "c%d%c%s", jeu, GROUPES[g], suffixe); }

static void lireChaine(Preferences& p, const char* cle, char* dest, size_t taille) {
    if (p.isKey(cle)) p.getString(cle, dest, taille);
}

void reglages_charger() {
    Preferences p;
    if (!p.begin(ESPACE, true)) return;  // premier démarrage : valeurs par défaut
    Reglages& r = reglages;
    r.semaine.coucher = p.getUShort("s_coucher", r.semaine.coucher);
    r.semaine.reveil = p.getUShort("s_reveil", r.semaine.reveil);
    r.semaine.lever = p.getUShort("s_lever", r.semaine.lever);
    r.weekend.coucher = p.getUShort("w_coucher", r.weekend.coucher);
    r.weekend.reveil = p.getUShort("w_reveil", r.weekend.reveil);
    r.weekend.lever = p.getUShort("w_lever", r.weekend.lever);
    if (p.isKey("lum_jour2")) {
        r.lumJour = p.getUChar("lum_jour2", r.lumJour);
    } else if (p.isKey("lum_jour")) {
        // Réglage enregistré par la v0.1.0, sans plafond : 50 % d'alors = 100 % d'aujourd'hui.
        r.lumJour = (uint8_t)min(100, 2 * (int)p.getUChar("lum_jour", 50));
    }
    r.lumNuit = p.getUChar("lum_nuit", r.lumNuit);
    r.lumTap = p.getUChar("lum_tap", r.lumTap);
    r.gainFrise = p.getUChar("gain_frise", r.gainFrise);
    r.gainJours = p.getUChar("gain_jours", r.gainJours);
    r.nuitDigits = p.getBool("nuit_digits", r.nuitDigits);
    r.nuitFrise = p.getBool("nuit_frise", r.nuitFrise);
    r.dureeVertMin = p.getUShort("duree_vert", r.dureeVertMin);
    char k[8];
    for (int j = 0; j < 3; j++) {
        for (int g = 0; g < 4; g++) {
            Reglages::Coul& c = r.couleurs[j][g];
            cle(k, j, g, ""), c.perso = p.getBool(k, c.perso);
            cle(k, j, g, "j"), c.jour = p.getUInt(k, c.jour);
            cle(k, j, g, "n"), c.nuit = p.getUInt(k, c.nuit);
        }
    }
    r.joursEcole = p.getUChar("jours_ecole", r.joursEcole);
    r.clignoteJour = p.getBool("clign_jour", r.clignoteJour);
    r.degrade[0].forme = p.getUChar("degrade", r.degrade[0].forme);
    r.degrade[0].debut = p.getUInt("deg_debut", r.degrade[0].debut);
    r.degrade[0].fin = p.getUInt("deg_fin", r.degrade[0].fin);
    if (p.isKey("degrade_n")) {
        r.degrade[1].forme = p.getUChar("degrade_n", r.degrade[1].forme);
        r.degrade[1].debut = p.getUInt("deg_debut_n", r.degrade[1].debut);
        r.degrade[1].fin = p.getUInt("deg_fin_n", r.degrade[1].fin);
    } else if (p.getBool("deg_nuit", false)) {
        r.degrade[1] = r.degrade[0];  // v0.3.x : « aussi dans le noir » = même dégradé la nuit
    }
    r.clignoteNuit = p.getBool("clign_nuit", r.clignoteNuit);
    r.curseurRespire = p.getBool("frise_resp", r.curseurRespire);
    r.pointsFrancs = p.getBool("pts_franc", r.pointsFrancs);
    r.curseurFranc = p.getBool("frise_franc", r.curseurFranc);
    r.friseJour = p.getBool("frise_jour", r.friseJour);
    r.siesteJours = p.getUChar("sieste", r.siesteJours);
    r.siesteDebut = p.getUShort("sieste_deb", r.siesteDebut);
    r.siesteDuree = p.getUShort("sieste_dur", r.siesteDuree);
    r.curseurPrecis = p.getBool("cur_precis", r.curseurPrecis);
    r.curseurJour = p.getUInt("cur_jour", r.curseurJour);
    r.curseurNuit = p.getUInt("cur_nuit", r.curseurNuit);
    r.couleurSieste = p.getUInt("c_sieste", r.couleurSieste);
    r.codeAp = p.getShort("code_ap", r.codeAp);
    r.seuilLuxDix = p.getUShort("seuil_lux", r.seuilLuxDix);
    r.hystLuxDix = p.getUShort("hyst_lux", r.hystLuxDix);
    r.seuilTap = p.getUChar("seuil_tap", r.seuilTap);
    r.vacancesAuto = p.getBool("vacances", r.vacancesAuto);
    if (p.isKey("zone")) {
        const char z = (char)p.getUChar("zone", (uint8_t)r.zone);
        if (z >= 'A' && z <= 'C') r.zone = z;
    } else if (p.isKey("academie")) {
        // Avant la v0.6.2 : académie saisie à la main → sa zone (calendrier officiel 2026).
        char a[32] = "";
        p.getString("academie", a, sizeof(a));
        static const char* const ZONE_A[] = {"Besançon", "Bordeaux", "Clermont-Ferrand", "Dijon", "Grenoble", "Limoges", "Lyon", "Poitiers"};
        static const char* const ZONE_C[] = {"Créteil", "Montpellier", "Paris", "Toulouse", "Versailles"};
        for (const char* x : ZONE_A) if (!strcasecmp(a, x)) r.zone = 'A';
        for (const char* x : ZONE_C) if (!strcasecmp(a, x)) r.zone = 'C';
    }
    lireChaine(p, "tz", r.tz, sizeof(r.tz));
    lireChaine(p, "nom", r.nom, sizeof(r.nom));
    lireChaine(p, "mdp_admin", r.mdpAdmin, sizeof(r.mdpAdmin));
    r.mqttActif = p.getBool("mqtt", r.mqttActif);
    lireChaine(p, "mqtt_hote", r.mqttHote, sizeof(r.mqttHote));
    r.mqttPort = p.getUShort("mqtt_port", r.mqttPort);
    lireChaine(p, "mqtt_util", r.mqttUtil, sizeof(r.mqttUtil));
    lireChaine(p, "mqtt_mdp", r.mqttMdp, sizeof(r.mqttMdp));
    // Wi-Fi : clés « wifi_ssid » / « wifi_mdp » pour le premier (comme avant la v0.6.0),
    // « wifi_ssid1 » … « wifi_ssid3 » pour les suivants.
    for (int i = 0; i < Reglages::NB_WIFI; i++) {
        char ks[16], km[16];
        snprintf(ks, sizeof(ks), i ? "wifi_ssid%d" : "wifi_ssid", i);
        snprintf(km, sizeof(km), i ? "wifi_mdp%d" : "wifi_mdp", i);
        lireChaine(p, ks, r.wifi[i].ssid, sizeof(r.wifi[i].ssid));
        lireChaine(p, km, r.wifi[i].mdp, sizeof(r.wifi[i].mdp));
    }
    r.overrideJour = p.getInt("override", 0);
    r.typeForceJour = p.getInt("type_fj", 0);
    r.typeForce = p.getChar("type_f", -1);
    r.siesteForceJour = p.getInt("sieste_fj", 0);
    r.siesteForce = p.getChar("sieste_f", -1);
    p.end();
}

void reglages_enregistrer() {
    Preferences p;
    if (!p.begin(ESPACE, false)) return;
    const Reglages& r = reglages;
    p.putUShort("s_coucher", r.semaine.coucher);
    p.putUShort("s_reveil", r.semaine.reveil);
    p.putUShort("s_lever", r.semaine.lever);
    p.putUShort("w_coucher", r.weekend.coucher);
    p.putUShort("w_reveil", r.weekend.reveil);
    p.putUShort("w_lever", r.weekend.lever);
    p.putUChar("lum_jour2", r.lumJour);
    p.putUChar("lum_nuit", r.lumNuit);
    p.putUChar("lum_tap", r.lumTap);
    p.putUChar("gain_frise", r.gainFrise);
    p.putUChar("gain_jours", r.gainJours);
    p.putBool("nuit_digits", r.nuitDigits);
    p.putBool("nuit_frise", r.nuitFrise);
    p.putUShort("duree_vert", r.dureeVertMin);
    char k[8];
    for (int j = 0; j < 3; j++) {
        for (int g = 0; g < 4; g++) {
            const Reglages::Coul& c = r.couleurs[j][g];
            cle(k, j, g, ""), p.putBool(k, c.perso);
            cle(k, j, g, "j"), p.putUInt(k, c.jour);
            cle(k, j, g, "n"), p.putUInt(k, c.nuit);
        }
    }
    p.putUChar("jours_ecole", r.joursEcole);
    p.putBool("clign_jour", r.clignoteJour);
    p.putUChar("degrade", r.degrade[0].forme);
    p.putUInt("deg_debut", r.degrade[0].debut);
    p.putUInt("deg_fin", r.degrade[0].fin);
    p.putUChar("degrade_n", r.degrade[1].forme);
    p.putUInt("deg_debut_n", r.degrade[1].debut);
    p.putUInt("deg_fin_n", r.degrade[1].fin);
    p.putBool("clign_nuit", r.clignoteNuit);
    p.putBool("frise_resp", r.curseurRespire);
    p.putBool("pts_franc", r.pointsFrancs);
    p.putBool("frise_franc", r.curseurFranc);
    p.putBool("frise_jour", r.friseJour);
    p.putUChar("sieste", r.siesteJours);
    p.putUShort("sieste_deb", r.siesteDebut);
    p.putUShort("sieste_dur", r.siesteDuree);
    p.putBool("cur_precis", r.curseurPrecis);
    p.putUInt("cur_jour", r.curseurJour);
    p.putUInt("cur_nuit", r.curseurNuit);
    p.putUInt("c_sieste", r.couleurSieste);
    p.putShort("code_ap", r.codeAp);
    p.putUShort("seuil_lux", r.seuilLuxDix);
    p.putUShort("hyst_lux", r.hystLuxDix);
    p.putUChar("seuil_tap", r.seuilTap);
    p.putBool("vacances", r.vacancesAuto);
    p.putUChar("zone", (uint8_t)r.zone);
    p.putString("tz", r.tz);
    p.putString("nom", r.nom);
    p.putString("mdp_admin", r.mdpAdmin);
    p.putBool("mqtt", r.mqttActif);
    p.putString("mqtt_hote", r.mqttHote);
    p.putUShort("mqtt_port", r.mqttPort);
    p.putString("mqtt_util", r.mqttUtil);
    p.putString("mqtt_mdp", r.mqttMdp);
    for (int i = 0; i < Reglages::NB_WIFI; i++) {
        char ks[16], km[16];
        snprintf(ks, sizeof(ks), i ? "wifi_ssid%d" : "wifi_ssid", i);
        snprintf(km, sizeof(km), i ? "wifi_mdp%d" : "wifi_mdp", i);
        p.putString(ks, r.wifi[i].ssid);
        p.putString(km, r.wifi[i].mdp);
    }
    p.putInt("override", r.overrideJour);
    p.putInt("type_fj", r.typeForceJour);
    p.putChar("type_f", r.typeForce);
    p.putInt("sieste_fj", r.siesteForceJour);
    p.putChar("sieste_f", r.siesteForce);
    p.end();
}

void reglages_enregistrerOverride() {
    Preferences p;
    if (!p.begin(ESPACE, false)) return;
    p.putInt("override", reglages.overrideJour);
    p.putInt("type_fj", reglages.typeForceJour);
    p.putChar("type_f", reglages.typeForce);
    p.putInt("sieste_fj", reglages.siesteForceJour);
    p.putChar("sieste_f", reglages.siesteForce);
    p.end();
}

void reglages_effacer() {
    Preferences p;
    if (p.begin(ESPACE, false)) {
        p.clear();
        p.end();
    }
    reglages = Reglages();
}

int reglages_compterCoupure() {
    Preferences p;
    if (!p.begin(ESPACE, false)) return 0;
    const int n = p.getUChar("coupures", 0) + 1;
    p.putUChar("coupures", (uint8_t)min(n, 255));
    p.end();
    return n;
}

void reglages_razCoupures() {
    Preferences p;
    if (!p.begin(ESPACE, false)) return;
    p.putUChar("coupures", 0);
    p.end();
}

// ---------- Wi-Fi mémorisés ----------

int reglages_nbWifi() {
    int n = 0;
    for (int i = 0; i < Reglages::NB_WIFI; i++) if (reglages.wifi[i].ssid[0]) n++;
    return n;
}

// Tasse la liste : les réseaux renseignés d'abord, dans leur ordre.
static void tasser() {
    Reglages::Wifi t[Reglages::NB_WIFI];
    int k = 0;
    for (int i = 0; i < Reglages::NB_WIFI; i++) if (reglages.wifi[i].ssid[0]) t[k++] = reglages.wifi[i];
    for (int i = 0; i < Reglages::NB_WIFI; i++) reglages.wifi[i] = i < k ? t[i] : Reglages::Wifi();
}

void reglages_wifiEnTete(int i) {
    if (i <= 0 || i >= Reglages::NB_WIFI) return;
    const Reglages::Wifi w = reglages.wifi[i];
    for (int k = i; k > 0; k--) reglages.wifi[k] = reglages.wifi[k - 1];
    reglages.wifi[0] = w;
}

void reglages_ajouterWifi(const char* ssid, const char* mdp) {
    if (!ssid || !ssid[0]) return;
    tasser();
    int i = 0;
    while (i < Reglages::NB_WIFI && strcmp(reglages.wifi[i].ssid, ssid) != 0) i++;
    if (i == Reglages::NB_WIFI) i = Reglages::NB_WIFI - 1;  // absent : prend la place du plus ancien (ou d'une case vide)
    strlcpy(reglages.wifi[i].ssid, ssid, sizeof(reglages.wifi[i].ssid));
    strlcpy(reglages.wifi[i].mdp, mdp ? mdp : "", sizeof(reglages.wifi[i].mdp));
    reglages_wifiEnTete(i);
    tasser();
}

bool reglages_oublierWifi(const char* ssid) {
    for (int i = 0; i < Reglages::NB_WIFI; i++) {
        if (reglages.wifi[i].ssid[0] && strcmp(reglages.wifi[i].ssid, ssid) == 0) {
            reglages.wifi[i] = Reglages::Wifi();
            tasser();
            return true;
        }
    }
    return false;
}
