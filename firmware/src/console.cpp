#include "console.h"

#include <Arduino.h>
#include <WiFi.h>

#include "appli.h"
#include "calendrier.h"
#include "capteurs.h"
#include "config.h"
#include "courant.h"
#include "horloge.h"
#include "leds.h"
#include "mqtt.h"
#include "reglages.h"
#include "reseau.h"
#include "vacances.h"

using namespace wb;

static char ligne[96];
static size_t longueur = 0;

static const char* AIDE =
    "Commandes :\r\n"
    "  aide                       cette liste\r\n"
    "  etat                       heure, phase, capteurs, alimentation, reseau\r\n"
    "  test                       banc de reception complet (I2C, RTC, VBUS, lumiere, accelerometre, LED)\r\n"
    "  i2c                        scan du bus : 0x10, 0x18 et 0x32 attendus\r\n"
    "  leds a|b                   chaine A ou B : LED une par une, puis rouge, vert, bleu\r\n"
    "  tout <0-100>               toutes les LED en blanc a ce niveau pendant 5 s (essai d'ecretage)\r\n"
    "  vbus | lux | rtc           une mesure\r\n"
    "  acc                        accelerometre : tapotements pendant 15 s\r\n"
    "  tap                        simule un double tapotement\r\n"
    "  gm                         bascule la grasse matinee (+1 h)\r\n"
    "  heure AAAA-MM-JJ HH:MM     regle l'heure locale a la main\r\n"
    "  simu HH:MM [vitesse]       heure simulee (vitesse 1 par defaut) ; simu fin pour arreter\r\n"
    "  demo [vitesse]             prochaine nuit en accelere (300 par defaut) ; demo 0 pour arreter\r\n"
    "  wifi <ssid> <mot de passe> ajoute ce Wi-Fi (4 au plus) et redemarre\r\n"
    "  etal chiffres|frise|lettres <unites> [rouge|jaune|vert|blanc]\r\n"
    "                             etalonnage : ce groupe seul a cette consigne (8 unites = 1 pas PWM)\r\n"
    "  etal fin                   fin de l'etalonnage (sinon au bout de 15 min)\r\n"
    "  seuils [ch fr le]          seuils de visibilite (unites) ; essai jusqu'au redemarrage\r\n"
    "  usine                      efface tous les reglages et redemarre\r\n"
    "  reboot                     redemarre\r\n";

static const char* nomPhase(Phase p) {
    switch (p) {
        case Phase::Dodo: return "dodo";
        case Phase::Reveil: return "peut se reveiller";
        case Phase::Lever: return "peut se lever";
        default: return "jour";
    }
}

static void hhmm(int64_t absolu, char* dest, size_t taille) {
    const int32_t s = (int32_t)(((absolu % 86400) + 86400) % 86400);
    snprintf(dest, taille, "%02d:%02d", (int)(s / 3600), (int)((s / 60) % 60));
}

static void afficherEtat() {
    const Instant i = horloge_instant();
    char c[8], r[8], l[8];
    hhmm(etat.nuit.coucher, c, sizeof(c));
    hhmm(etat.nuit.reveil, r, sizeof(r));
    hhmm(etat.nuit.lever, l, sizeof(l));
    Serial.printf("WakeBar Clock %s, pilote LED %s\r\n", VERSION_FIRMWARE, leds_pilote());
    Serial.printf("Heure   : %04d-%02d-%02d %02d:%02d:%02d, source %s, %s\r\n", i.annee, i.mois, i.quantieme, i.heure,
                  i.minute, i.seconde, horloge_nomSource(), horloge_validee() ? "validee" : "NON validee");
    Serial.printf("Phase   : %s ; nuit %s / %s / %s%s\r\n", nomPhase(etat.phase), c, r, l,
                  etat.grasseMatinee ? " (grasse matinee)" : "");
    Serial.printf("Lumiere : %.1f lx, %s, capteur %s\r\n", etat.lux, etat.sombre ? "sombre" : "clair",
                  etat.luxOk ? "present" : "ABSENT");
    Serial.printf("MQTT    : %s\r\n", mqtt_etat());
    Serial.printf("Alim    : VBUS %.2f V, plafond %.0f mA, lumiere %.0f mA, ecretage x%.2f\r\n", etat.vbus, etat.plafond,
                  leds_courantLumiere_mA(), leds_echelle());
    {
        const EtatGarde g = leds_garde();
        Serial.printf("Garde   : facteur %.2f, limite %.2f, %u coupes, VBUS rapide %.2f V (min %.2f), ADC %u us\r\n",
                      g.facteur, g.limite, (unsigned)g.coupes, g.vbus, g.vbusMin, (unsigned)g.adcMaxUs);
    }
    Serial.printf("Capteurs: accelerometre %s (%u tapotements), RTC %s\r\n", etat.accOk ? "present" : "ABSENT",
                  (unsigned)etat.nbTaps,
                  horloge_etatRtc() == EtatRtc::Ok ? "ok" : horloge_etatRtc() == EtatRtc::Perdue ? "heure perdue" : "ABSENT");
    Serial.printf("Reseau  : %s, IP %s ; vacances : %s (%d periodes)\r\n", reseau_connecte() ? "connecte" : "non connecte",
                  reseau_ip().c_str(), vacances_etat(), vacances_nombre());
    Serial.printf("Trames  : %u ; tas libre %u octets\r\n", (unsigned)leds_trames(), (unsigned)ESP.getFreeHeap());
    Serial.printf("Demarre : il y a %lu s, cause : %s\r\n", (unsigned long)(millis() / 1000), appli_causeDemarrage());
    if (*appli_traceBlocage()) Serial.printf("Blocage : la boucle etait restee dans l'etape %s\r\n", appli_traceBlocage());
}

// ---------- Banc de test ----------

static bool scanI2c() {
    bool lux = false, acc = false, rtc = false;
    Serial.print("I2C :");
    for (uint8_t a = 0x08; a < 0x78; a++) {
        if (!i2c_present(a)) continue;
        Serial.printf(" 0x%02X", a);
        lux |= a == ADR_LUX;
        acc |= a == ADR_ACC;
        rtc |= a == ADR_RTC;
    }
    Serial.printf("\r\n  VEML7700 0x10 %s, LIS2DH12 0x18 %s, RX8900 0x32 %s\r\n", lux ? "OK" : "ABSENT", acc ? "OK" : "ABSENT",
                  rtc ? "OK" : "ABSENT");
    return lux && acc && rtc;
}

static void allumer(int premier, int dernier, uint16_t r, uint16_t v, uint16_t b) {
    uint16_t c[NB_CANAUX] = {0};
    for (int i = premier; i <= dernier; i++) {
        c[i * 3] = r;
        c[i * 3 + 1] = v;
        c[i * 3 + 2] = b;
    }
    leds_ecrire(c);
}

static void parcourirChaine(bool chaineA) {
    const int premier = chaineA ? 0 : NB_A, dernier = chaineA ? NB_A - 1 : NB_LEDS - 1;
    const uint16_t n = 120;  // 15 pas PWM sur 255 : faible
    Serial.printf("Chaine %c : D%d a D%d, une par une\r\n", chaineA ? 'A' : 'B', premier + 1, dernier + 1);
    appli_suspendreRendu(true);
    for (int i = premier; i <= dernier; i++) {
        allumer(i, i, n, n, n);
        delay(150);
        appli_nourrirChien();
    }
    Serial.println("  toute la chaine en ROUGE, puis VERT, puis BLEU");
    allumer(premier, dernier, n, 0, 0);
    delay(900);
    allumer(premier, dernier, 0, n, 0);
    delay(900);
    allumer(premier, dernier, 0, 0, n);
    delay(900);
    allumer(0, 0, 0, 0, 0);
    appli_suspendreRendu(false);
}

String console_essaiPleinFeu(int pourcent, bool adapte) {
    // Depuis la v0.7.10, le plafond adaptatif tourne pendant l'essai comme dans la boucle
    // principale (un pas par seconde), et le VBUS le plus bas est relevé. Avant, la boucle
    // étant bloquée, le plafond restait figé à sa valeur de départ.
    pourcent = constrain(pourcent, 0, 100);
    const uint16_t n = (uint16_t)((uint32_t)UNITES_MAX * pourcent / 100);
    Serial.printf("Toutes les LED en blanc a %d %% pendant 5 s\r\n", pourcent);
    String j = String("{\"niveau\":") + pourcent + ",\"mesures\":[";
    float vmin = 99.0f;
    leds_razVbusMin();
    appli_suspendreRendu(true);
    for (int k = 0; k < 10; k++) {
        appli_trace(Etape::Essai);
        appli_nourrirChien();
        if (adapte && k % 2 == 1) appli_majAlimentation();  // une fois par seconde, comme chaqueSeconde()
        allumer(0, NB_LEDS - 1, n, n, n);
        delay(500);
        const float v = vbus_lire(), mA = leds_courantLumiere_mA(), e = leds_echelle();
        if (v < vmin) vmin = v;
        Serial.printf("  VBUS %.2f V, lumiere %.0f mA, ecretage x%.2f, plafond %.0f mA\r\n", v, mA, e, etat.plafond);
        char m[128];
        const EtatGarde g = leds_garde();
        snprintf(m, sizeof m, "%s{\"vbus\":%.2f,\"lumiere_mA\":%.0f,\"echelle\":%.2f,\"plafond\":%.0f,\"garde\":%.2f}",
                 k ? "," : "", v, mA, e, etat.plafond, g.facteur);
        j += m;
    }
    allumer(0, 0, 0, 0, 0);
    appli_suspendreRendu(false);
    const EtatGarde g = leds_garde();
    Serial.printf("  VBUS le plus bas : %.2f V (mesure lente), %.2f V (garde rapide, toutes les 10 ms)\r\n", vmin, g.vbusMin);
    char fin[96];
    snprintf(fin, sizeof fin, "],\"vbus_min\":%.2f,\"vbus_min_rapide\":%.2f,\"coupes\":%u}", vmin, g.vbusMin,
             (unsigned)g.coupes);
    return j + fin;
}

static const char* nomEtatRtc(EtatRtc e) {
    return e == EtatRtc::Ok ? "ok" : e == EtatRtc::Perdue ? "heure perdue" : "ABSENT";
}

static bool testRtc() {
    // Diagnostic de la pile : ce que le RTC contenait au démarrage, avant la resynchronisation NTP.
    uint8_t r[4];
    const bool brut = horloge_registresRtcDemarrage(r);
    Serial.printf("RTC au demarrage : %s", nomEtatRtc(horloge_etatRtcDemarrage()));
    if (brut) {
        Serial.printf(" ; registres 0D=%02X 0E=%02X (VLF %u, VDET %u) 0F=%02X 18=%02X\r\n", r[0], r[1], (r[1] >> 1) & 1,
                      r[1] & 1, r[2], r[3]);
    } else {
        Serial.println(" ; registres illisibles");
    }
    if (rtc_registres(r)) {
        Serial.printf("RTC maintenant    : registres 0D=%02X 0E=%02X 0F=%02X 18=%02X\r\n", r[0], r[1], r[2], r[3]);
    }
    time_t t = 0;
    const EtatRtc e = rtc_lire(t);
    if (e == EtatRtc::Absent) {
        Serial.println("RTC : ABSENT");
        return false;
    }
    if (e == EtatRtc::Perdue) {
        Serial.println("RTC : present, heure perdue (VLF) : pile absente, ou premiere mise sous tension. "
                       "Elle sera ecrite a la premiere synchronisation NTP.");
        return true;
    }
    struct tm tm;
    gmtime_r(&t, &tm);
    Serial.printf("RTC : OK, %04d-%02d-%02d %02d:%02d:%02d UTC\r\n", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                  tm.tm_hour, tm.tm_min, tm.tm_sec);
    return true;
}

static bool testVbus() {
    const float v = vbus_lire();
    const bool ok = v > 4.4f && v < 5.6f;
    Serial.printf("VBUS : %.2f V %s\r\n", v, ok ? "OK" : "HORS PLAGE (4,4 a 5,6 V attendus)");
    return ok;
}

static bool testLux() {
    float lux;
    if (!lux_lire(lux)) {
        Serial.println("Lumiere : capteur ABSENT");
        return false;
    }
    Serial.printf("Lumiere : %.1f lx OK (couvrir le capteur doit faire chuter la valeur)\r\n", lux);
    return true;
}

static bool testAcc() {
    int16_t x, y, z;
    if (!acc_lire(x, y, z)) {
        Serial.println("Accelerometre : ABSENT");
        return false;
    }
    const float g = sqrtf((float)x * x + (float)y * y + (float)z * z);
    const bool ok = g > 800.0f && g < 1200.0f;
    Serial.printf("Accelerometre : X %d  Y %d  Z %d mg, norme %.0f mg %s\r\n", x, y, z, g,
                  ok ? "OK" : "ANORMALE (1000 mg attendus au repos)");
    return ok;
}

static void ecouterTaps() {
    Serial.println("Tapotez sur la carte ou le boitier (15 s)...");
    const uint32_t debut = millis();
    while (millis() - debut < 15000) {
        appli_nourrirChien();
        if (acc_tap()) Serial.printf("  tapotement a %u ms\r\n", (unsigned)(millis() - debut));
        delay(5);
    }
    Serial.printf("Fin. Seuil actuel : %u (x 15,6 mg), reglable sur la page web.\r\n", (unsigned)reglages.seuilTap);
}

static void bancComplet() {
    Serial.println("=== Banc de reception ===");
    int echecs = 0;
    echecs += !scanI2c();
    echecs += !testRtc();
    echecs += !testVbus();
    echecs += !testLux();
    echecs += !testAcc();
    parcourirChaine(true);
    parcourirChaine(false);
    Serial.printf("=== Fin : %d echec(s) sur les mesures. Les LED se controlent a l'oeil. ===\r\n", echecs);
}

// ---------- Commandes ----------

static void executer(char* s) {
    char* cmd = strtok(s, " ");
    if (!cmd) return;
    char* a1 = strtok(nullptr, " ");
    char* a2 = strtok(nullptr, "");

    if (!strcmp(cmd, "aide") || !strcmp(cmd, "?")) {
        Serial.print(AIDE);
    } else if (!strcmp(cmd, "etat")) {
        afficherEtat();
    } else if (!strcmp(cmd, "test")) {
        bancComplet();
    } else if (!strcmp(cmd, "i2c")) {
        scanI2c();
    } else if (!strcmp(cmd, "leds") && a1) {
        parcourirChaine(a1[0] == 'a' || a1[0] == 'A');
    } else if (!strcmp(cmd, "etal") && a1) {
        static const char* const GROUPES[3] = {"chiffres", "frise", "lettres"};
        static const char* const COULEURS[4] = {"rouge", "jaune", "vert", "blanc"};
        int g = -1, coul = 0, u = 0;
        for (int k = 0; k < 3; k++) if (!strcmp(a1, GROUPES[k])) g = k;
        if (g >= 0 && a2) {
            char* su = strtok(a2, " ");
            char* sc = strtok(nullptr, " ");
            u = su ? atoi(su) : 0;
            for (int k = 0; k < 4; k++) if (sc && !strcmp(sc, COULEURS[k])) coul = k;
            appli_etalonner(g, u, coul);
            Serial.printf("Etalonnage : %s a %d unites (%.2f pas PWM), %s\r\n", GROUPES[g], u, u / 8.0f, COULEURS[coul]);
        } else {
            appli_etalonner(-1, 0, 0);
            Serial.println("Etalonnage termine");
        }
    } else if (!strcmp(cmd, "seuils")) {
        if (a1) {
            char* sf = a2 ? strtok(a2, " ") : nullptr;
            char* sj = sf ? strtok(nullptr, " ") : nullptr;
            appli_seuils(atoi(a1), sf ? atoi(sf) : -1, sj ? atoi(sj) : -1);
        }
        uint16_t ch, fr, le;
        appli_lireSeuils(ch, fr, le);
        Serial.printf("Seuils de visibilite : chiffres %u, frise %u, lettres %u (unites de 1/8 de pas PWM)\r\n", ch, fr, le);
    } else if (!strcmp(cmd, "tout") && a1) {
        console_essaiPleinFeu(atoi(a1));
    } else if (!strcmp(cmd, "vbus")) {
        testVbus();
    } else if (!strcmp(cmd, "lux")) {
        testLux();
    } else if (!strcmp(cmd, "rtc")) {
        testRtc();
    } else if (!strcmp(cmd, "acc")) {
        if (testAcc()) ecouterTaps();
    } else if (!strcmp(cmd, "tap")) {
        appli_tap();
    } else if (!strcmp(cmd, "gm")) {
        Serial.println(appli_basculerGrasseMatinee(false) ? "Grasse matinee basculee" : "Impossible : heure inconnue");
    } else if (!strcmp(cmd, "heure") && a1 && a2) {
        int a, mo, j, h, mi;
        if (sscanf(a1, "%d-%d-%d", &a, &mo, &j) == 3 && sscanf(a2, "%d:%d", &h, &mi) == 2) {
            horloge_finSimulation();
            horloge_regler(horloge_depuisLocal(joursDepuisCivil(a, (unsigned)mo, (unsigned)j), h * 3600 + mi * 60));
            Serial.println("Heure reglee");
        } else {
            Serial.println("Format : heure AAAA-MM-JJ HH:MM");
        }
    } else if (!strcmp(cmd, "simu") && a1) {
        int h, mi;
        if (sscanf(a1, "%d:%d", &h, &mi) == 2) {
            horloge_finSimulation();
            const time_t depart = horloge_depuisLocal(horloge_instant().jour, h * 3600 + mi * 60);
            horloge_simuler(depart, a2 ? (float)atof(a2) : 1.0f, depart + 7 * 86400);
            Serial.println("Simulation lancee (simu fin pour arreter)");
        } else {
            horloge_finSimulation();
            Serial.println("Simulation arretee");
        }
    } else if (!strcmp(cmd, "demo")) {
        appli_demo(a1 ? (float)atof(a1) : 300.0f);
    } else if (!strcmp(cmd, "wifi") && a1) {
        reglages_ajouterWifi(a1, a2 ? a2 : "");
        reglages_enregistrer();
        Serial.println("Wi-Fi enregistre, redemarrage");
        delay(300);
        ESP.restart();
    } else if (!strcmp(cmd, "usine")) {
        reglages_effacer();
        Serial.println("Reglages effaces, redemarrage");
        delay(300);
        ESP.restart();
    } else if (!strcmp(cmd, "reboot")) {
        ESP.restart();
    } else {
        Serial.println("Commande inconnue. Taper : aide");
    }
}

void console_init() {}

void console_boucle() {
    while (Serial.available()) {
        const char c = (char)Serial.read();
        if (c == '\r' || c == '\n') {
            if (longueur > 0) {
                ligne[longueur] = 0;
                longueur = 0;
                Serial.println();
                executer(ligne);
            }
        } else if (c == 8 || c == 127) {
            if (longueur > 0) longueur--;
        } else if (longueur < sizeof(ligne) - 1) {
            ligne[longueur++] = c;
            Serial.write(c);  // écho
        }
    }
}
