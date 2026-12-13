// WakeBar Clock — firmware de la carte v1.0. Spécification : docs/technique/firmware.md.
//
// Ce fichier ne fait que relier le matériel au cœur de l'application (lib/logique/coeur.h),
// qui contient tout le comportement et tourne à l'identique dans le simulateur PC.
//
// Boucle principale coopérative. Seul le rafraîchissement des LED (400 Hz) et la lecture
// du calendrier scolaire tournent dans leurs propres tâches.
#include <Arduino.h>
#include <esp_attr.h>
#include <esp_task_wdt.h>

#include "appli.h"
#include "capteurs.h"
#include "coeur.h"
#include "config.h"
#include "console.h"
#include "horloge.h"
#include "journal.h"
#include "leds.h"
#include "mqtt.h"
#include "reglages.h"
#include "reseau.h"
#include "vacances.h"

using namespace wb;

EtatAppli etat;

static Coeur coeur;
static bool renduSuspendu = false;
static uint32_t tRendu = 0;  // dernier rendu des LED

static Temps tempsDe(const Instant& i) {
    Temps t;
    t.connue = i.connue;
    t.validee = horloge_validee();
    t.jour = i.jour;
    t.secondes = i.secondes;
    t.heure = i.heure;
    t.minute = i.minute;
    t.jourSem = i.jourSem;
    return t;
}

// Grasse matinée et forçages ponctuels (v0.10.0) : enregistrés ensemble, à part des réglages.
static void enregistrerGrasseMatinee() {
    reglages.overrideJour = coeur.grasseMatineeJour;
    reglages.typeForceJour = coeur.typeForceJour;
    reglages.typeForce = (int8_t)coeur.typeForce;
    reglages.siesteForceJour = coeur.siesteForceJour;
    reglages.siesteForce = (int8_t)coeur.siesteForce;
    reglages_enregistrerOverride();
}

// Recopie l'état du cœur pour la page web, la console et MQTT.
static void publierEtat(const Temps& t) {
    etat.grasseMatineeProchain = coeur.grasseMatineeProchainMatin(t);
    etat.typeForce = coeur.typeForceProchainMatin(t);
    {
        const int32_t j = coeur.prochainMatin(t);
        etat.typeProchain = j ? coeur.typeJournee(j) : 0;
    }
    etat.siesteForce = coeur.siesteForceAujourdhui(t);
    etat.siesteAujourdhui = coeur.siesteAujourdhui(t);
    etat.lux = coeur.lux;
    etat.sombre = coeur.sombre;
    etat.teinte = coeur.teinte;
    etat.nbTaps = coeur.nbTaps;
    etat.vbus = coeur.vbus;
    etat.indicePlafond = coeur.indicePlafond;
    etat.plafond = coeur.plafond;
    etat.phase = coeur.phase;
    etat.nuit = coeur.nuit;
    etat.profil = coeur.profil;
    etat.grasseMatinee = coeur.grasseMatinee;
    etat.enSieste = coeur.enSieste;
    etat.tutoEtape = coeur.etapeTuto();
    etat.tutoGestes = coeur.gestesTuto;
}

// ---------- Actions (appli.h) ----------

bool appli_basculerGrasseMatinee(bool geste) {
    if (!coeur.basculerGrasseMatinee(geste, tempsDe(horloge_instant()), millis())) return false;
    enregistrerGrasseMatinee();
    return true;
}

bool appli_grasseMatinee(bool active) {
    if (!coeur.reglerGrasseMatinee(active, tempsDe(horloge_instant()), millis())) return false;
    enregistrerGrasseMatinee();
    return true;
}

bool appli_typeProchainMatin(int type) {
    if (!coeur.forcerTypeProchainMatin(type, tempsDe(horloge_instant()))) return false;
    enregistrerGrasseMatinee();
    return true;
}

bool appli_siesteAujourdhui(int sieste) {
    if (!coeur.forcerSiesteAujourdhui(sieste, tempsDe(horloge_instant()))) return false;
    enregistrerGrasseMatinee();
    return true;
}

bool appli_siesteVoulue(bool sieste) {
    if (!coeur.reglerSiesteAujourdhui(sieste, tempsDe(horloge_instant()))) return false;
    enregistrerGrasseMatinee();
    return true;
}

void appli_tap() { coeur.reveiller(millis()); }
void appli_apercu(Apercu a, int jeu) { coeur.apercu(a, millis(), jeu); }
void appli_suspendreRendu(bool suspendu) { renduSuspendu = suspendu; }

// ---------- Étalonnage des seuils de visibilité (v0.6.3) ----------

static struct {
    bool actif = false;
    uint16_t unites[3] = {0, 0, 0};  // chiffres, frise, lettres
    uint8_t couleur[3] = {0, 0, 0};
    uint32_t debutMs = 0;
} etal;
static const uint32_t DUREE_ETAL_MS = 15UL * 60UL * 1000UL;
static uint16_t seuils[3] = {SEUIL_CHIFFRES, SEUIL_FRISE, SEUIL_JOURS};

void appli_etalonner(int groupe, int unites, int couleur) {
    if (groupe < 0 || groupe > 2) {
        etal = {};
        return;
    }
    if (!etal.actif) etal = {};
    etal.actif = true;
    etal.debutMs = millis();
    etal.unites[groupe] = (uint16_t)constrain(unites, 0, (int)UNITES_MAX);
    etal.couleur[groupe] = (uint8_t)constrain(couleur, 0, 3);
}

bool appli_etalonnageActif() { return etal.actif; }

void appli_seuils(int chiffres, int frise, int jours) {
    const int v[3] = {chiffres, frise, jours};
    for (int k = 0; k < 3; k++) {
        if (v[k] >= 0) seuils[k] = (uint16_t)constrain(v[k], 0, (int)UNITES_MAX);
    }
    appli_reglagesModifies();
}

void appli_lireSeuils(uint16_t& chiffres, uint16_t& frise, uint16_t& jours) {
    chiffres = seuils[0];
    frise = seuils[1];
    jours = seuils[2];
}

// Consignes de l'étalonnage : chaque groupe seul, à sa consigne brute, dans sa couleur
// (couleurs « perçues » de la scène : rouge = zone dodo, jaune = zone réveil, vert = zone lever).
static void consignesEtalonnage(uint16_t c[NB_CANAUX]) {
    static const float COUL[4][3] = {{1.00f, 0.10f, 0.00f}, {1.00f, 0.80f, 0.00f}, {0.00f, 1.00f, 0.12f}, {1.00f, 0.85f, 0.62f}};
    memset(c, 0, sizeof(uint16_t) * NB_CANAUX);
    const int debut[3] = {0, IDX_FRISE, IDX_JOURS}, fin[3] = {NB_A, IDX_FRISE + NB_FRISE, NB_LEDS};
    for (int g = 0; g < 3; g++) {
        for (int i = debut[g]; i < fin[g]; i++) {
            for (int k = 0; k < 3; k++) {
                c[i * 3 + k] = (uint16_t)lroundf((float)etal.unites[g] * powf(COUL[etal.couleur[g]][k], 2.2f));
            }
        }
    }
}

static Couleur couleurDe(uint32_t rgb) {
    return {(float)((rgb >> 16) & 0xFF) / 255.0f, (float)((rgb >> 8) & 0xFF) / 255.0f, (float)(rgb & 0xFF) / 255.0f};
}

void appli_reglagesModifies() {
    ConfigCoeur& c = coeur.config;
    c.semaine = reglages.semaine;
    c.weekend = reglages.weekend;
    c.scene.lumJour = reglages.lumJour / 100.0f;
    c.scene.lumNuit = reglages.lumNuit / 100.0f;
    c.scene.lumTap = reglages.lumTap / 100.0f;
    c.scene.gainFrise = reglages.gainFrise / 100.0f;
    c.scene.gainJours = reglages.gainJours / 100.0f;
    c.scene.seuilChiffres = seuils[0];
    c.scene.seuilFrise = seuils[1];
    c.scene.seuilJours = seuils[2];
    c.scene.nuitDigits = reglages.nuitDigits;
    c.scene.nuitFrise = reglages.nuitFrise;
    for (int j = 0; j < 3; j++) {
        for (int g = 0; g < NB_GROUPES; g++) {
            const Reglages::Coul& r = reglages.couleurs[j][g];
            CouleurGroupe& s = c.scene.couleurs[j][g];
            s.perso = r.perso;
            s.jour = couleurDe(r.jour);
            s.nuit = couleurDe(r.nuit);
        }
    }
    c.joursEcole = reglages.joursEcole;
    c.scene.clignoteJour = reglages.clignoteJour;
    {   // dégradé de jour seulement : reglages.degrade[1] (ancien dégradé de nuit) ne sert plus depuis la v0.5.0
        const Reglages::Deg& d = reglages.degrade[0];
        c.scene.degrade.forme = (Degrade)(d.forme <= 5 ? d.forme : 0);
        c.scene.degrade.debut = couleurDe(d.debut);
        c.scene.degrade.fin = couleurDe(d.fin);
    }
    c.scene.clignoteNuit = reglages.clignoteNuit;
    c.scene.curseurRespire = reglages.curseurRespire;
    c.scene.pointsFrancs = reglages.pointsFrancs;
    c.scene.curseurFranc = reglages.curseurFranc;
    c.friseJour = reglages.friseJour;
    c.siesteJours = reglages.siesteJours;
    c.siesteDebutMin = reglages.siesteDebut;
    c.siesteDureeMin = reglages.siesteDuree;
    c.scene.curseurPrecis = reglages.curseurPrecis;
    c.scene.curseurJour = couleurDe(reglages.curseurJour);
    c.scene.curseurNuit = couleurDe(reglages.curseurNuit);
    c.scene.sieste = couleurDe(reglages.couleurSieste);
    coeur.codeAp = reglages.codeAp;
    c.dureeVertMin = reglages.dureeVertMin;
    c.seuilLux = reglages.seuilLuxDix / 10.0f;
    c.hystLux = reglages.hystLuxDix / 10.0f;
    c.vacancesAuto = reglages.vacancesAuto;
    coeur.grasseMatineeJour = reglages.overrideJour;
    coeur.typeForceJour = reglages.typeForceJour;
    coeur.typeForce = reglages.typeForce;
    coeur.siesteForceJour = reglages.siesteForceJour;
    coeur.siesteForce = reglages.siesteForce;
    horloge_appliquerFuseau();
    if (etat.accOk) acc_init(reglages.seuilTap);
}

void appli_demo(float vitesse, bool journee) {
    horloge_finSimulation();
    if (vitesse <= 0.0f) return;
    // La prochaine nuit, de 10 minutes avant le coucher à 10 minutes après la fin du vert.
    // Journée (v0.8.0) : celle de demain, de 10 minutes avant sa frise jusqu'à 10 minutes après le coucher.
    const Nuit n = coeur.nuitPour(horloge_instant().jour + 1);
    int64_t debut = n.coucher - 600;
    int64_t fin = n.lever + (int64_t)reglages.dureeVertMin * 60 + 600;
    if (journee) {
        const Journee j = coeur.journeePour(horloge_instant().jour + 1);
        debut = j.debut - 600;
        fin = j.fin + 600;
    }
    const int32_t jd = (int32_t)(debut / 86400), jf = (int32_t)(fin / 86400);
    horloge_simuler(horloge_depuisLocal(jd, (int32_t)(debut - (int64_t)jd * 86400)), vitesse,
                    horloge_depuisLocal(jf, (int32_t)(fin - (int64_t)jf * 86400)));
}

bool appli_tuto(int etape) {
    if (etape > 0) horloge_finSimulation();  // le tutoriel part de la vraie heure
    const bool ok = coeur.tutoriel(etape, millis());
    etat.tutoEtape = coeur.etapeTuto();  // à jour tout de suite pour la réponse de l'API
    etat.tutoGestes = coeur.gestesTuto;
    return ok;
}

// ---------- Tâches périodiques ----------

static void lireTapotements(uint32_t ms) {
    if (!etat.accOk || !acc_tap()) return;
    if (coeur.tapotement(ms) == 3) appli_basculerGrasseMatinee(true);
}

static void lireLumiere(uint32_t ms) {
    float lux = 0.0f;
    const bool ok = etat.luxOk && lux_lire(lux);
    coeur.lumiere(ms, ok, lux);
}

float appli_majAlimentation() {
    appli_trace(Etape::Vbus);
    const float p = coeur.alimentation(vbus_lire());
    leds_plafond(p);
    etat.vbus = coeur.vbus;
    etat.indicePlafond = coeur.indicePlafond;
    etat.plafond = coeur.plafond;
    return p;
}

// ---------- Chien de garde et trace du blocage (v0.7.10) ----------
// RTC_NOINIT : ni effacée ni initialisée au redémarrage logiciel ou par chien de garde ;
// contenu quelconque après une mise sous tension, d'où le mot magique.
RTC_NOINIT_ATTR static uint32_t traceMagie;
RTC_NOINIT_ATTR static uint32_t traceEtape;
static const uint32_t MAGIE_TRACE = 0x57414B45;  // « WAKE »
static uint32_t etapeAvantDemarrage = 0;
static bool traceLue = false;

static volatile uint32_t toursBoucle = 0;
uint32_t appli_toursBoucle() { return toursBoucle; }
uint8_t appli_etapeCourante() { return (uint8_t)traceEtape; }

void appli_trace(Etape e) {
    traceEtape = (uint32_t)e;
    traceMagie = MAGIE_TRACE;
}

void appli_nourrirChien() { esp_task_wdt_reset(); }

static const char* nomEtape(uint32_t e) {
    static const char* const NOMS[] = {"aucune", "reseau et page web", "console", "accelerometre (I2C)",
                                       "capteur de lumiere (I2C)", "mesure VBUS", "horloge et RTC (I2C)",
                                       "calendrier scolaire", "rendu des LED", "pause", "essai d'ecretage", "MQTT"};
    return e < sizeof(NOMS) / sizeof(NOMS[0]) ? NOMS[e] : "inconnue";
}

const char* appli_traceBlocage() {
    if (!traceLue) return "";
    const esp_reset_reason_t r = esp_reset_reason();
    const bool panne = r == ESP_RST_TASK_WDT || r == ESP_RST_INT_WDT || r == ESP_RST_WDT || r == ESP_RST_PANIC;
    return panne ? nomEtape(etapeAvantDemarrage) : "";
}

static void chaqueSeconde() {
    appli_majAlimentation();
    appli_trace(Etape::Horloge);
    horloge_boucle();
    appli_trace(Etape::Vacances);
    vacances_boucle();
    if (!horloge_simulee()) {
        const Temps t = tempsDe(horloge_instant());
        const bool a = coeur.expirerGrasseMatinee(t);
        const bool b = coeur.expirerForcages(t);
        if (a || b) enregistrerGrasseMatinee();
    }
}

static void rendre(uint32_t ms, float dt) {
    uint16_t consignes[NB_CANAUX];
    // « ConF » sur les chiffres : le réveil attend sa configuration (v0.7.3).
    coeur.attenteConfig = reseau_pointAcces() && (reglages_nbWifi() == 0 || !horloge_validee());
    coeur.pointAcces = reseau_pointAcces();
    const Temps t = tempsDe(horloge_instant());
    coeur.rendre(ms, dt, t, consignes);
    publierEtat(t);
    if (etal.actif && (int32_t)(ms - etal.debutMs) >= (int32_t)DUREE_ETAL_MS) etal = {};
    if (etal.actif) consignesEtalonnage(consignes);
    if (!renduSuspendu) leds_ecrire(consignes);  // l'écrêtage de courant est appliqué là
}

// Rend si la période de rendu est écoulée (boucle principale, et réception OTA qui la bloque).
static void rendreSiDu(uint32_t ms) {
    if ((int32_t)(ms - tRendu) < (int32_t)PERIODE_RENDU_MS) return;
    const float dt = (float)(ms - tRendu) / 1000.0f;
    tRendu = ms;
    appli_trace(Etape::Rendu);
    rendre(ms, dt);
}

void appli_majProgres(float avance) {
    const uint32_t ms = millis();
    coeur.miseAJour(ms, avance);
    rendreSiDu(ms);
    appli_nourrirChien();
}

void appli_majFin(bool reussie) {
    const uint32_t ms = millis();
    coeur.finMiseAJour(ms, reussie);
    tRendu = ms - PERIODE_RENDU_MS;  // rendu immédiat
    rendreSiDu(ms);
}

// ---------- Arduino ----------

const char* appli_causeDemarrage() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON: return "mise sous tension";
        case ESP_RST_SW: return "redemarrage logiciel";
        case ESP_RST_PANIC: return "PLANTAGE";
        case ESP_RST_INT_WDT: case ESP_RST_TASK_WDT: case ESP_RST_WDT: return "CHIEN DE GARDE";
        case ESP_RST_BROWNOUT: return "BAISSE DE TENSION";
        case ESP_RST_EXT: return "broche reset";
        case ESP_RST_DEEPSLEEP: return "reveil";
        default: {  // sur l'ESP32-C3, 21 = réinitialisation par l'USB (flash, moniteur série)
            static char b[16];
            const int n = (int)esp_reset_reason();
            snprintf(b, sizeof(b), n == 21 ? "USB" : "code %d", n);
            return b;
        }
    }
}

// ---------- Remises à zéro par débranchements rapides (v0.8.0, choix de conception) ----------
// Chaque MISE SOUS TENSION ajoute 1 à un compteur en NVS ; il revient à 0 dès que la carte a
// tourné 15 s. 3 démarrages de suite de moins de 15 s : mot de passe et code du point d'accès
// effacés ; 5 : retour usine complet. Les autres redémarrages (chute de tension, chien de
// garde, logiciel, USB) ne comptent pas : une alimentation faible qui fait redémarrer la carte
// ne doit pas l'effacer.
static const uint32_t FENETRE_COUPURE_MS = 15000;
static int coupures = 0;

static void remisesAZero() {
    if (esp_reset_reason() == ESP_RST_POWERON) {
        coupures = reglages_compterCoupure();
        if (coupures >= 5) {
            reglages_effacer();  // efface aussi le compteur
            coeur.messageDemarrage = 2;
            coupures = 0;
        } else if (coupures == 3) {
            reglages.mdpAdmin[0] = 0;
            reglages.codeAp = -1;  // nouveau code tiré ci-dessous
            reglages_enregistrer();
            coeur.messageDemarrage = 1;
        }
    }
    // Code du point d'accès : tiré une fois (premier démarrage, retour usine, 3 débranchements).
    if (reglages.codeAp < 0) {
        reglages.codeAp = (int16_t)(esp_random() % 10000);
        reglages_enregistrer();
    }
}

void setup() {
    // Trace laissée par la vie précédente, lue avant toute écriture.
    traceLue = traceMagie == MAGIE_TRACE;
    etapeAvantDemarrage = traceLue ? traceEtape : 0;
    appli_trace(Etape::Aucune);

    Serial.begin(115200);

    reglages_charger();
    remisesAZero();
    leds_init();  // en premier : les LED sont éteintes proprement dès la mise sous tension
    capteurs_init();
    etat.accOk = acc_init(reglages.seuilTap);
    etat.luxOk = lux_init();
    horloge_init();
    vacances_init();
    coeur.enVacances = vacances_contient;
    appli_reglagesModifies();
    reseau_init();
    console_init();
    journal_init();

    // Chien de garde de la boucle principale : le chien de tâches de l'ESP-IDF (5 s par défaut,
    // tâches inactives seulement) est reconfiguré à DELAI_CHIEN_S, et loop() y est inscrite ;
    // le cœur Arduino le nourrit à chaque tour de loop().
    esp_task_wdt_init(DELAI_CHIEN_S, true);
    enableLoopWDT();
}

void loop() {
    static uint32_t tTaps = 0, tLux = 0, tSeconde = 0;
    const uint32_t ms = millis();

    toursBoucle++;
    appli_trace(Etape::Reseau);
    reseau_boucle();
    appli_trace(Etape::Mqtt);
    mqtt_boucle();
    appli_trace(Etape::Console);
    console_boucle();

    if (ms - tTaps >= 5) {
        tTaps = ms;
        appli_trace(Etape::Taps);
        lireTapotements(ms);
    }
    if (ms - tLux >= 500) {
        tLux = ms;
        appli_trace(Etape::Lux);
        lireLumiere(ms);
    }
    if (ms - tSeconde >= 1000) {
        tSeconde = ms;
        chaqueSeconde();
        if (coupures && ms >= FENETRE_COUPURE_MS) {
            reglages_razCoupures();
            coupures = 0;
        }
    }
    rendreSiDu(ms);
    appli_trace(Etape::Pause);
    delay(1);
}
