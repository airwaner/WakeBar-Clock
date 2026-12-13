// Tests unitaires de lib/logique, sur PC :  pio test -e native
#include <math.h>
#include <unity.h>

#include "calendrier.h"
#include "coeur.h"
#include "courant.h"
#include "disposition.h"
#include "frise.h"
#include "planning.h"
#include "scene.h"
#include "taps.h"

using namespace wb;

void setUp() {}
void tearDown() {}

static const Profil SEMAINE = {20 * 60, 6 * 60 + 45, 7 * 60 + 15};
static const int32_t VERT = 3600;

// ---------- calendrier ----------

static void test_calendrier() {
    TEST_ASSERT_EQUAL(0, joursDepuisCivil(1970, 1, 1));
    TEST_ASSERT_EQUAL(3, jourSemaine(0));  // jeudi
    const int32_t j = joursDepuisCivil(2026, 11, 15);  // un dimanche
    TEST_ASSERT_EQUAL(6, jourSemaine(j));
    TEST_ASSERT_EQUAL(0, jourSemaine(j + 1));
    int a;
    unsigned m, d;
    civilDepuisJours(j, a, m, d);
    TEST_ASSERT_EQUAL(2026, a);
    TEST_ASSERT_EQUAL(11, m);
    TEST_ASSERT_EQUAL(15, d);
    civilDepuisJours(joursDepuisCivil(2028, 2, 29), a, m, d);
    TEST_ASSERT_EQUAL(29, d);
}

// ---------- planning ----------

static void test_nuit_du_matin() {
    const int32_t j = 20000;
    const Nuit n = nuitDuMatin(j, SEMAINE, 0);
    TEST_ASSERT_EQUAL_INT64((int64_t)j * 86400 + 7 * 3600 + 15 * 60, n.lever);
    TEST_ASSERT_EQUAL_INT64((int64_t)j * 86400 + 6 * 3600 + 45 * 60, n.reveil);
    TEST_ASSERT_EQUAL_INT64((int64_t)(j - 1) * 86400 + 20 * 3600, n.coucher);  // la veille au soir
}

static void test_nuit_coucher_apres_minuit() {
    const Profil p = {30, 7 * 60, 8 * 60};  // coucher 00:30
    const Nuit n = nuitDuMatin(100, p, 0);
    TEST_ASSERT_EQUAL_INT64((int64_t)100 * 86400 + 30 * 60, n.coucher);  // le jour même
}

static void test_nuit_decalage() {
    const Nuit a = nuitDuMatin(100, SEMAINE, 0);
    const Nuit b = nuitDuMatin(100, SEMAINE, 60);
    TEST_ASSERT_EQUAL_INT64(a.coucher, b.coucher);
    TEST_ASSERT_EQUAL_INT64(a.reveil + 3600, b.reveil);
    TEST_ASSERT_EQUAL_INT64(a.lever + 3600, b.lever);
}

static void test_nuit_reveil_incoherent() {
    const Profil p = {20 * 60, 9 * 60, 7 * 60};  // réveil après le lever
    const Nuit n = nuitDuMatin(100, p, 0);
    TEST_ASSERT_EQUAL_INT64(n.lever, n.reveil);
}

static void test_phases() {
    const Nuit n = nuitDuMatin(100, SEMAINE, 0);
    TEST_ASSERT_TRUE(Phase::Jour == phaseDe(n, n.coucher - 1, VERT));
    TEST_ASSERT_TRUE(Phase::Dodo == phaseDe(n, n.coucher, VERT));
    TEST_ASSERT_TRUE(Phase::Dodo == phaseDe(n, n.reveil - 1, VERT));
    TEST_ASSERT_TRUE(Phase::Reveil == phaseDe(n, n.reveil, VERT));
    TEST_ASSERT_TRUE(Phase::Lever == phaseDe(n, n.lever, VERT));
    TEST_ASSERT_TRUE(Phase::Lever == phaseDe(n, n.lever + VERT - 1, VERT));
    TEST_ASSERT_TRUE(Phase::Jour == phaseDe(n, n.lever + VERT, VERT));
}

static void test_choisir_nuit() {
    const Nuit n0 = nuitDuMatin(100, SEMAINE, 0);
    const Nuit n1 = nuitDuMatin(101, SEMAINE, 0);
    const int64_t base = (int64_t)100 * 86400;
    TEST_ASSERT_EQUAL(0, choisirNuit(n0, n1, base + 3 * 3600, VERT));    // 03:00
    TEST_ASSERT_EQUAL(0, choisirNuit(n0, n1, base + 8 * 3600, VERT));    // 08:00, encore vert
    TEST_ASSERT_EQUAL(-1, choisirNuit(n0, n1, base + 12 * 3600, VERT));  // midi
    TEST_ASSERT_EQUAL(1, choisirNuit(n0, n1, base + 21 * 3600, VERT));   // 21:00
}

// ---------- frise ----------

// Deux décomptes linéaires (v0.7.0) : 35 LED de rouge du coucher à « peut se réveiller »,
// puis 38 LED de jaune jusqu'au lever, 2 LED vertes fixes.
static void test_frise_echelle() {
    const ParamFrise p;
    const Nuit n = nuitDuMatin(100, SEMAINE, 0);  // 20:00 → 06:45 → 07:15
    TEST_ASSERT_EQUAL_FLOAT(38.0f, finFrise(p));
    TEST_ASSERT_EQUAL_FLOAT(35.0f, limiteJaune(n, p));
    // Décompte 1 (zoom 0)
    TEST_ASSERT_EQUAL_FLOAT(0.0f, positionCurseur(n, n.coucher - 100, p, 0.0f));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, positionCurseur(n, n.coucher, p, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 17.5f, positionCurseur(n, (n.coucher + n.reveil) / 2, p, 0.0f));  // linéaire
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 35.0f, positionCurseur(n, n.reveil, p, 0.0f));
    // Décompte 2 (zoom 1) : repart de 0 à « peut se réveiller », linéaire jusqu'à 38 au lever
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.0f, positionCurseur(n, n.reveil, p, 1.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 19.0f, positionCurseur(n, (n.reveil + n.lever) / 2, p, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(38.0f, positionCurseur(n, n.lever, p, 1.0f));
    TEST_ASSERT_EQUAL_FLOAT(38.0f, positionCurseur(n, n.lever + 100, p, 1.0f));
    // Vitesse constante dans chaque décompte : rouge 10 h 45 / 35 LED, jaune 30 min / 38 LED
    const float v1 = positionCurseur(n, n.coucher + 7200, p, 0.0f) - positionCurseur(n, n.coucher + 3600, p, 0.0f);
    const float v1b = positionCurseur(n, n.reveil - 3600, p, 0.0f) - positionCurseur(n, n.reveil - 7200, p, 0.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 35.0f * 3600.0f / 38700.0f, v1);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, v1, v1b);
    const float v2 = positionCurseur(n, n.reveil + 600, p, 1.0f) - positionCurseur(n, n.reveil + 300, p, 1.0f);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 38.0f * 300.0f / 1800.0f, v2);
    // Monotone dans chaque décompte
    float prec = -1.0f;
    for (int64_t t = n.coucher; t <= n.reveil; t += 60) {
        const float x = positionCurseur(n, t, p, 0.0f);
        TEST_ASSERT_TRUE(x >= prec);
        prec = x;
    }
}

// Bascule : la vue passe continûment du décompte 1 au décompte 2.
static void test_frise_bascule() {
    const ParamFrise p;
    const Nuit n = nuitDuMatin(100, SEMAINE, 0);
    float prec = 100.0f;
    for (int k = 0; k <= 20; k++) {  // à « peut se réveiller », le curseur glisse de 35 à 0
        const float x = positionCurseur(n, n.reveil, p, k / 20.0f);
        TEST_ASSERT_TRUE(x <= prec);
        prec = x;
    }
    // Nombre de LED rouges : 35 → 0, sans retour en arrière ; zones toujours ordonnées
    int rougesPrec = 100;
    for (int k = 0; k <= 20; k++) {
        const float z = k / 20.0f;
        int rouges = 0, zone = 0;
        for (int i = 0; i < 40; i++) {
            const int zi = (int)zoneDeLed(n, i, p, z);
            TEST_ASSERT_TRUE(zi >= zone);
            zone = zi;
            rouges += zi == (int)Zone::Dodo;
        }
        TEST_ASSERT_TRUE(rouges <= rougesPrec);
        rougesPrec = rouges;
    }
    TEST_ASSERT_EQUAL(0, rougesPrec);
}

static void test_frise_nuit_courte() {
    const ParamFrise p;
    const Profil sieste = {13 * 60, 13 * 60 + 50, 14 * 60};  // 50 min de rouge, 10 de jaune
    const Nuit n = nuitDuMatin(100, sieste, 0);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 21.0f, positionCurseur(n, n.coucher + 1800, p, 0.0f));
    // Sans jaune (réveil = lever) : le rouge occupe les 38 LED
    const Profil sansJaune = {13 * 60, 14 * 60, 14 * 60};
    const Nuit m = nuitDuMatin(100, sansJaune, 0);
    TEST_ASSERT_EQUAL_FLOAT(38.0f, limiteJaune(m, p));
    TEST_ASSERT_TRUE(Zone::Dodo == zoneDeLed(m, 37, p, 0.0f));
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 19.0f, positionCurseur(m, m.coucher + 1800, p, 0.0f));
}

static void test_frise_zones() {
    const ParamFrise p;
    const Nuit n = nuitDuMatin(100, SEMAINE, 0);
    int compte[3] = {0, 0, 0};
    for (int i = 0; i < 40; i++) compte[(int)zoneDeLed(n, i, p, 0.0f)]++;
    TEST_ASSERT_EQUAL(35, compte[0]);  // décompte 1 : 35 rouges, 3 jaunes, 2 vertes
    TEST_ASSERT_EQUAL(3, compte[1]);
    TEST_ASSERT_EQUAL(2, compte[2]);
    TEST_ASSERT_TRUE(Zone::Dodo == zoneDeLed(n, 34, p, 0.0f));
    TEST_ASSERT_TRUE(Zone::Reveil == zoneDeLed(n, 35, p, 0.0f));
    TEST_ASSERT_TRUE(Zone::Lever == zoneDeLed(n, 38, p, 0.0f));
    compte[0] = compte[1] = compte[2] = 0;
    for (int i = 0; i < 40; i++) compte[(int)zoneDeLed(n, i, p, 1.0f)]++;
    TEST_ASSERT_EQUAL(0, compte[0]);  // décompte 2 : 38 jaunes, 2 vertes
    TEST_ASSERT_EQUAL(38, compte[1]);
    TEST_ASSERT_EQUAL(2, compte[2]);
}

static void test_curseur_poids() {
    Curseur k = poidsCurseur(0.0f, 40);
    TEST_ASSERT_EQUAL(0, k.i0);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, k.w0);
    k = poidsCurseur(10.5f, 40);  // exactement au centre de la LED 10
    TEST_ASSERT_EQUAL(10, k.i0);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, k.w0);
    k = poidsCurseur(11.0f, 40);  // à cheval sur 10 et 11
    TEST_ASSERT_EQUAL(10, k.i0);
    TEST_ASSERT_EQUAL(11, k.i1);
    TEST_ASSERT_EQUAL_FLOAT(0.5f, k.w0);
    TEST_ASSERT_EQUAL_FLOAT(0.5f, k.w1);
    k = poidsCurseur(40.0f, 40);
    TEST_ASSERT_EQUAL(39, k.i1);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, k.w1);
}

// ---------- courant ----------

static void test_plafond_table() {
    TEST_ASSERT_EQUAL(800, plafond_mA(indicePlafond(5.00f, 3)));
    TEST_ASSERT_EQUAL(600, plafond_mA(indicePlafond(4.80f, 3)));
    TEST_ASSERT_EQUAL(400, plafond_mA(indicePlafond(4.70f, 3)));
    TEST_ASSERT_EQUAL(250, plafond_mA(indicePlafond(4.50f, 3)));
}

static void test_plafond_hysteresis() {
    TEST_ASSERT_EQUAL(1, indicePlafond(4.77f, 1));  // 4,75 dépassé de 20 mV : on ne remonte pas
    TEST_ASSERT_EQUAL(2, indicePlafond(4.81f, 1));  // dépassé de 60 mV : on remonte
    TEST_ASSERT_EQUAL(2, indicePlafond(4.77f, 2));  // et on y reste
    TEST_ASSERT_EQUAL(1, indicePlafond(4.74f, 2));  // descente immédiate
    TEST_ASSERT_EQUAL(3, indicePlafond(5.10f, 0));  // montée de plusieurs crans
}

static void test_ecretage() {
    const ParamCourant p;
    // 77 LED en blanc plein : 37 × 36 mA + 40 × 15 mA = 1932 mA
    const float i = courantLumiere_mA(37u * 3 * UNITES_MAX, 40u * 3 * UNITES_MAX, p);
    TEST_ASSERT_FLOAT_WITHIN(1.0f, 1932.0f, i);
    const float k = echelleEcretage(i, 600.0f, p);
    TEST_ASSERT_FLOAT_WITHIN(0.5f, 600.0f - p.fixe_mA, i * k);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, echelleEcretage(100.0f, 600.0f, p));
    // Plafond inférieur à la consommation fixe : il reste le budget minimal
    TEST_ASSERT_FLOAT_WITHIN(0.01f, p.min_mA, 500.0f * echelleEcretage(500.0f, 100.0f, p));
}

// Alimentation simulée : 5,2 V à vide, 0,5 Ω, et effondrement au-delà de 400 mA.
static float alimFaible(float courant_mA) {
    if (courant_mA > 400.0f) return 3.9f;
    return 5.2f - 0.0005f * courant_mA;
}

static void test_garde_vbus() {
    GardeVbus g;
    const float dt = 0.01f;  // une mesure toutes les 10 ms
    const float fixe = 180.0f, demande = 620.0f;  // blanc plein après écrêtage à 800 mA
    // Bonne tension : rien ne bouge
    TEST_ASSERT_EQUAL_FLOAT(1.0f, g.pas(5.0f, dt));
    TEST_ASSERT_EQUAL(0, (int)g.nbCoupes);
    // Effondrement : coupe en moins de 50 ms, sous ce que l'alim tient
    int n = 0;
    while (alimFaible(fixe + demande * g.facteur) < g.seuilCoupe && n < 100) {
        g.pas(alimFaible(fixe + demande * g.facteur), dt);
        n++;
    }
    TEST_ASSERT_TRUE(n <= 5);
    TEST_ASSERT_TRUE(fixe + demande * g.facteur <= 400.0f);
    TEST_ASSERT_EQUAL(1, (int)g.nbCoupes);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 0.8f, g.limite);
    // Une minute de fonctionnement : jamais au-delà de la limite apprise, peu de coupes
    bool depasse = false;
    for (int k = 0; k < 6000; k++) {
        g.pas(alimFaible(fixe + demande * g.facteur), dt);
        if (g.facteur > g.limite + 1e-4f) depasse = true;
    }
    TEST_ASSERT_FALSE(depasse);
    TEST_ASSERT_TRUE(g.nbCoupes <= 3);
    // Hystérésis : entre les deux seuils, rien ne bouge
    const float f = g.facteur;
    g.pas(4.55f, dt);
    TEST_ASSERT_EQUAL_FLOAT(f, g.facteur);
    // Plancher : jamais sous 3 %
    for (int k = 0; k < 50; k++) g.pas(3.0f, dt);
    TEST_ASSERT_FLOAT_WITHIN(1e-6f, g.plancher, g.facteur);
    // Retour d'une bonne alimentation : pleine échelle en moins de 10 minutes
    for (int k = 0; k < 60000; k++) g.pas(5.0f, dt);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, g.facteur);
}

static void test_limiteur_pente() {
    LimiteurPente l;
    const float dt = 0.0025f;  // une trame à 400 Hz
    // Échelon de 0 à 620 mA : 1,24 s pour l'atteindre, jamais plus vite que 500 mA/s
    float courant = 0.0f;
    int n = 0;
    for (; n < 1000; n++) {
        const float k = l.pas(620.0f, dt);
        const float nouveau = 620.0f * k;
        TEST_ASSERT_TRUE(nouveau - courant <= 500.0f * dt + 0.01f);
        courant = nouveau;
        if (k >= 1.0f) break;
    }
    TEST_ASSERT_INT_WITHIN(2, 496, n);  // 620 / (500 × 0,0025) = 496 trames
    // Descente : immédiate
    TEST_ASSERT_EQUAL_FLOAT(1.0f, l.pas(50.0f, dt));
    TEST_ASSERT_EQUAL_FLOAT(50.0f, l.autorise);
    // Remontée depuis 50 mA : limitée à nouveau
    TEST_ASSERT_FLOAT_WITHIN(1e-4f, (50.0f + 1.25f) / 620.0f, l.pas(620.0f, dt));
    // Petites variations (fondus) : aucune limitation
    LimiteurPente m;
    m.autorise = 100.0f;
    TEST_ASSERT_EQUAL_FLOAT(1.0f, m.pas(101.0f, dt));
    // Rien à afficher
    TEST_ASSERT_EQUAL_FLOAT(1.0f, m.pas(0.0f, dt));
}

static void test_dither() {
    const uint16_t essais[] = {0, 1, 5, 8, 13, 2039, 2040};
    for (uint16_t consigne : essais) {
        uint8_t accu = 3;
        uint32_t somme = 0;
        for (int i = 0; i < 8; i++) somme += pasDither(consigne, accu);
        TEST_ASSERT_EQUAL_UINT32(consigne, somme);  // moyenne exacte sur 8 trames
    }
    uint8_t accu = 0;
    TEST_ASSERT_EQUAL_UINT8(255, pasDither(5000, accu));
}

// ---------- tapotements ----------

static void test_taps() {
    CompteurTaps c(600);
    TEST_ASSERT_EQUAL(0, c.tap(1000));
    TEST_ASSERT_EQUAL(2, c.tap(1300));
    TEST_ASSERT_EQUAL(3, c.tap(1600));
    TEST_ASSERT_EQUAL(0, c.tap(1900));  // quatrième : ignoré
    TEST_ASSERT_EQUAL(0, c.tap(5000));  // nouveau geste
    TEST_ASSERT_EQUAL(0, c.tap(6000));  // trop tard : encore un premier tapotement
    TEST_ASSERT_EQUAL(2, c.tap(6400));
}

// ---------- scène ----------

static bool allumee(const Scene& s, int idx) {
    return s.percu(idx, 0) + s.percu(idx, 1) + s.percu(idx, 2) > 0.001f;
}

static EntreeScene entreeJour() {
    EntreeScene e;
    e.heureConnue = e.heureValidee = true;
    e.heure = 7;
    e.minute = 42;
    e.jourSem = 0;
    return e;
}

static void test_scene_digits() {
    Scene s;
    const ParamScene p;
    s.figer(entreeJour(), p);
    for (int i = 0; i < 7; i++) TEST_ASSERT_FALSE(allumee(s, idxDigit(0) + i));  // pas de zéro de tête
    const uint8_t attendu[4] = {0, SEGMENTS[7], SEGMENTS[4], SEGMENTS[2]};
    for (int d = 1; d < 4; d++) {
        for (int i = 0; i < 7; i++) {
            TEST_ASSERT_EQUAL((attendu[d] >> i) & 1, allumee(s, idxDigit(d) + i));
        }
    }
    TEST_ASSERT_TRUE(allumee(s, IDX_POINT_HAUT));
    TEST_ASSERT_TRUE(allumee(s, IDX_POINT_BAS));
    // Lundi = D77 = dernier index ; les autres jours éteints
    TEST_ASSERT_TRUE(allumee(s, 76));
    for (int i = 70; i < 76; i++) TEST_ASSERT_FALSE(allumee(s, i));
    // En journée, frise éteinte
    for (int i = 0; i < NB_FRISE; i++) TEST_ASSERT_FALSE(allumee(s, IDX_FRISE + i));
}

static void test_scene_dimanche() {
    Scene s;
    EntreeScene e = entreeJour();
    e.jourSem = 6;
    s.figer(e, ParamScene());
    TEST_ASSERT_TRUE(allumee(s, 70));  // D71
    TEST_ASSERT_FALSE(allumee(s, 76));
}

static void test_scene_heure_inconnue() {
    Scene s;
    EntreeScene e;
    s.figer(e, ParamScene());
    for (int d = 0; d < 4; d++) {
        for (int i = 0; i < 7; i++) TEST_ASSERT_EQUAL(i == 6, allumee(s, idxDigit(d) + i));  // tirets
    }
    for (int i = 70; i < 77; i++) TEST_ASSERT_FALSE(allumee(s, i));
}

static void test_scene_frise_nuit() {
    Scene s;
    const ParamScene p;
    EntreeScene e = entreeJour();
    e.sombre = true;
    e.teinte = 0.0f;
    e.nuit = nuitDuMatin(100, SEMAINE, 0);
    e.maintenant = e.nuit.coucher + (e.nuit.reveil - e.nuit.coucher) * 5 / 7;  // curseur en 25,0 (35 LED de rouge), entre les LED 24 et 25
    e.phase = phaseDe(e.nuit, e.maintenant, VERT);
    s.figer(e, p);
    for (int i = 0; i < NB_FRISE; i++) TEST_ASSERT_TRUE(allumee(s, IDX_FRISE + i));
    // Les deux LED du curseur sont les plus lumineuses et de même intensité
    const float c24 = s.percu(IDX_FRISE + 24, 2), c25 = s.percu(IDX_FRISE + 25, 2);
    TEST_ASSERT_FLOAT_WITHIN(0.002f, c24, c25);
    TEST_ASSERT_TRUE(c24 > s.percu(IDX_FRISE + 10, 2));
    // Zone dodo : rouge dominant, pas de bleu ; zone verte à droite
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s.percu(IDX_FRISE + 3, 2));
    TEST_ASSERT_TRUE(s.percu(IDX_FRISE + 39, 1) > s.percu(IDX_FRISE + 39, 0));
    // Digits ambre la nuit : pas de bleu
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s.percu(idxDigit(1), 2));
    // Niveau de nuit respecté
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, p.lumNuit, s.percu(idxDigit(1), 0));
}

// Curseur qui respire (v0.7.1, par défaut) : plus faible à la demi-seconde qu'en début de
// seconde ; constant si l'option est décochée.
static void test_scene_respiration() {
    EntreeScene e = entreeJour();
    e.sombre = true;
    e.nuit = nuitDuMatin(100, SEMAINE, 0);
    e.maintenant = e.nuit.coucher + (e.nuit.reveil - e.nuit.coucher) * 5 / 7;  // curseur en 25,0
    e.phase = phaseDe(e.nuit, e.maintenant, VERT);
    for (int option = 0; option < 2; option++) {
        Scene s;
        ParamScene p;
        p.curseurRespire = option == 1;
        e.seconde = 10;
        s.figer(e, p);
        for (int k = 0; k < 25; k++) s.pas(e, p, 0.02f);  // 0,5 s après le début de la seconde
        const float creux = s.percu(IDX_FRISE + 24, 2);
        for (int k = 0; k < 25; k++) s.pas(e, p, 0.02f);
        e.seconde = 11;
        for (int k = 0; k < 10; k++) s.pas(e, p, 0.02f);  // 0,2 s après la seconde suivante
        const float haut = s.percu(IDX_FRISE + 24, 2);
        if (option) TEST_ASSERT_TRUE(creux < 0.75f * haut);
        else TEST_ASSERT_FLOAT_WITHIN(0.001f, haut, creux);
    }
}

// Clignotements francs (v0.7.2) : deux-points éteints net à la demi-seconde ; curseur en
// créneau 100 % / 40 %.
static void test_scene_francs() {
    EntreeScene e = entreeJour();
    e.sombre = true;
    e.nuit = nuitDuMatin(100, SEMAINE, 0);
    e.maintenant = e.nuit.coucher + (e.nuit.reveil - e.nuit.coucher) * 5 / 7;  // curseur en 25,0
    e.phase = phaseDe(e.nuit, e.maintenant, VERT);
    for (int franc = 0; franc < 2; franc++) {
        Scene s;
        ParamScene p;
        p.clignoteNuit = true;
        p.pointsFrancs = p.curseurFranc = franc == 1;
        e.seconde = 10;
        s.figer(e, p);
        for (int k = 0; k < 20; k++) s.pas(e, p, 0.02f);  // 0,4 s
        const float haut = s.percu(IDX_FRISE + 24, 2);
        for (int k = 0; k < 6; k++) s.pas(e, p, 0.02f);   // 0,52 s : juste après la demi-seconde
        const float pt = s.percu(IDX_POINT_HAUT, 0), bas = s.percu(IDX_FRISE + 24, 2);
        if (franc) {
            TEST_ASSERT_EQUAL_FLOAT(0.0f, pt);                    // éteints net
            TEST_ASSERT_FLOAT_WITHIN(0.02f, 0.40f, bas / haut);   // créneau à 40 %
        } else {
            TEST_ASSERT_TRUE(pt > 0.0f);                          // encore en fondu
        }
    }
}

// Bascule de la frise dans la scène (v0.7.0) : à « peut se réveiller », le rouge sort en 3 s.
static void test_scene_bascule() {
    Scene s;
    const ParamScene p;
    EntreeScene e = entreeJour();
    e.sombre = true;
    e.nuit = nuitDuMatin(100, SEMAINE, 0);
    e.maintenant = e.nuit.reveil - 1;
    e.phase = phaseDe(e.nuit, e.maintenant, VERT);
    s.figer(e, p);
    auto rouges = [&]() {
        int r = 0;
        for (int i = 0; i < 38; i++) {
            const float R = s.percu(IDX_FRISE + i, 0), V = s.percu(IDX_FRISE + i, 1);
            if (R > 0.0f && V < 0.4f * R) r++;  // rouge « dodo » (vert à 10 %), pas jaune (80 %)
        }
        return r;
    };
    TEST_ASSERT_INT_WITHIN(1, 35, rouges());  // le curseur (blanc chaud) peut masquer une LED
    e.maintenant = e.nuit.reveil;
    e.phase = phaseDe(e.nuit, e.maintenant, VERT);
    TEST_ASSERT_TRUE(e.phase == Phase::Reveil);
    for (int k = 0; k < 75; k++) s.pas(e, p, 0.02f);  // 1,5 s : à mi-bascule
    const int mi = rouges();
    TEST_ASSERT_TRUE(mi > 3 && mi < 34);  // calcul : 32 (le rouge sort en accélérant)
    for (int k = 0; k < 125; k++) s.pas(e, p, 0.02f);  // 4 s au total
    TEST_ASSERT_EQUAL(0, rouges());
}

// Seuils de visibilité (v0.6.3) : à 1 % de nuit, chaque groupe sort à peu près son seuil ;
// à 0 %, tout reste éteint ; sans seuil, rien ne change (test_scene_frise_nuit).
static void test_scene_seuils() {
    Scene s;
    ParamScene p;
    p.seuilChiffres = 16;
    p.seuilFrise = 24;
    p.seuilJours = 12;
    p.lumNuit = 0.01f;
    EntreeScene e = entreeJour();  // lundi
    e.sombre = true;
    e.teinte = 0.0f;
    e.nuit = nuitDuMatin(100, SEMAINE, 0);
    e.maintenant = e.nuit.lever - 2700;
    e.phase = phaseDe(e.nuit, e.maintenant, VERT);
    s.figer(e, p);
    uint16_t c[NB_CANAUX];
    s.consignes(c);
    const int d = idxDigit(1) * 3, f = (IDX_FRISE + 3) * 3, j = 76 * 3;  // canal rouge
    TEST_ASSERT_INT_WITHIN(4, 16, c[d]);
    TEST_ASSERT_INT_WITHIN(5, 24, c[f]);  // LED de zone, pas le curseur
    TEST_ASSERT_INT_WITHIN(4, 12, c[j]);
    p.lumNuit = 0.0f;
    s.figer(e, p);
    s.consignes(c);
    TEST_ASSERT_EQUAL(0, c[d]);
    TEST_ASSERT_EQUAL(0, c[f]);
    TEST_ASSERT_EQUAL(0, c[j]);
}

static void test_scene_plafond_jour() {
    Scene s;
    const ParamScene p;  // lumJour = 100 %
    s.figer(entreeJour(), p);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, PLAFOND_JOUR, s.percu(idxDigit(1), 0));
}

static void test_scene_couleurs() {
    Scene s;
    ParamScene p;
    p.couleurs[0][G_HEURES].perso = true;
    p.couleurs[0][G_HEURES].jour = {1, 0, 0};
    p.couleurs[0][G_MINUTES].perso = true;
    p.couleurs[0][G_MINUTES].jour = {0, 0, 1};
    p.couleurs[1][G_HEURES].perso = true;  // ignoré : seuls les jeux de la lettre comptent
    p.couleurs[1][G_HEURES].jour = {0, 1, 0};
    EntreeScene e = entreeJour();  // 7:42, clair, lundi
    s.figer(e, p);
    const int h = idxDigit(1), m = idxDigit(3);  // segment A : allumé pour 7 et pour 2
    TEST_ASSERT_TRUE(s.percu(h, 0) > 0.0f && s.percu(h, 2) == 0.0f);   // heures rouges
    TEST_ASSERT_TRUE(s.percu(m, 2) > 0.0f && s.percu(m, 0) == 0.0f);   // minutes bleues
    TEST_ASSERT_TRUE(s.percu(IDX_POINT_HAUT, 2) > 0.0f);               // deux-points : blanc chaud par défaut
    // Lettre : école rouge, sans école verte, vacances bleue, de jour comme de nuit
    p.couleurs[0][G_LETTRE].perso = true;
    p.couleurs[0][G_LETTRE].jour = {1, 0, 0};
    p.couleurs[1][G_LETTRE].jour = {0, 1, 0};
    p.couleurs[2][G_LETTRE].jour = {0, 0, 1};
    const int l = idxJour(0);
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(l, 0) > 0.0f && s.percu(l, 1) == 0.0f);
    e.sansEcole = true;
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(l, 1) > 0.0f && s.percu(l, 0) == 0.0f);
    TEST_ASSERT_TRUE(s.percu(h, 0) > 0.0f && s.percu(h, 1) == 0.0f);  // heures inchangées
    e.vacances = true;
    e.sombre = true;
    e.teinte = 0.0f;
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(l, 0) > 0.0f && s.percu(l, 2) == 0.0f);  // la nuit : couleur de nuit des vacances (ambre par défaut)
    p.couleurs[2][G_LETTRE].nuit = {0, 0, 1};
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(l, 2) > 0.0f && s.percu(l, 0) == 0.0f);
    // Lettre non personnalisée : couleur d'origine (ambre la nuit), quel que soit le jour
    p.couleurs[0][G_LETTRE].perso = false;
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(l, 0) > 0.0f && s.percu(l, 2) == 0.0f);
}

// Bug du 2026-11-27 : une grasse matinée demandée par la page web note son début avec un
// millis() postérieur à celui du rendu du même tour. L'annonce ne doit pas être annulée.
static void test_annonce_depuis_page_web() {
    Coeur c;
    Temps t;
    t.connue = t.validee = true;
    t.jour = 20425;          // un mercredi
    t.secondes = 18 * 3600;  // 18:00
    t.heure = 18;
    t.jourSem = 2;
    uint16_t cons[NB_CANAUX];
    c.rendre(1000, 0.02f, t, cons);
    TEST_ASSERT_TRUE(c.basculerGrasseMatinee(false, t, 1005));  // requête traitée à 1005 ms
    c.rendre(1000, 0.02f, t, cons);                              // rendu du même tour : ms = 1000
    c.rendre(1020, 0.02f, t, cons);
    // L'annonce est en cours : les digits montrent l'heure de lever en vert
    TEST_ASSERT_TRUE(c.scene.percu(idxDigit(1), 1) > 0.0f);
    TEST_ASSERT_TRUE(c.scene.percu(idxDigit(1), 1) > c.scene.percu(idxDigit(1), 0));
}

// Jours d'école : le mercredi non coché suit le profil « sans école », nuit du mardi comprise.
static void test_jours_ecole() {
    Coeur c;
    TEST_ASSERT_EQUAL_HEX8(0x1B, c.config.joursEcole);
    // Jour 20425 = 2025-12-03, un mercredi (le 1970-01-01 était un jeudi).
    const int32_t mercredi = 20425;
    TEST_ASSERT_EQUAL(2, jourSemaine(mercredi));
    int type = -1;
    c.profilPour(mercredi, &type);
    TEST_ASSERT_EQUAL(1, type);
    c.profilPour(mercredi - 1, &type);  // mardi
    TEST_ASSERT_EQUAL(0, type);
    const Nuit n = c.nuitPour(mercredi);  // nuit du mardi au mercredi : coucher 20:30 du mardi
    TEST_ASSERT_EQUAL((int64_t)(mercredi - 1) * 86400 + 20 * 3600 + 30 * 60, n.coucher);
    c.config.joursEcole = 0x1F;  // mercredi coché
    c.profilPour(mercredi, &type);
    TEST_ASSERT_EQUAL(0, type);
    c.profilPour(mercredi + 3, &type);  // samedi
    TEST_ASSERT_EQUAL(1, type);
}

static void test_scene_degrade() {
    Scene s;
    ParamScene p;
    p.degrade.forme = Degrade::GaucheDroite;
    p.degrade.debut = {1, 0, 0};
    p.degrade.fin = {0, 0, 1};
    EntreeScene e = entreeJour();
    e.heure = 18, e.minute = 8;  // « 18:08 » : segments B du digit 1 et B du digit 4 allumés
    s.figer(e, p);
    const int gauche = idxDigit(0) + 1, droite = idxDigit(3) + 1;
    TEST_ASSERT_TRUE(s.percu(gauche, 0) > s.percu(gauche, 2));
    TEST_ASSERT_TRUE(s.percu(droite, 2) > s.percu(droite, 0));
    // Deux-points au milieu : ni rouge pur ni bleu pur
    TEST_ASSERT_TRUE(s.percu(IDX_POINT_HAUT, 0) > 0.0f && s.percu(IDX_POINT_HAUT, 2) > 0.0f);
    // v0.5.0 : dans le noir hors frise, toujours le dégradé de jour (assombri)
    e.sombre = true;
    e.teinte = 0.0f;
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(droite, 2) > s.percu(droite, 0));
    // Frise allumée : les chiffres prennent la couleur de la zone, dégradé ou pas, lumière ou pas
    e.nuit = nuitDuMatin(100, SEMAINE, 0);
    e.maintenant = e.nuit.coucher + 3600;
    e.phase = Phase::Dodo;
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(droite, 0) > 0.0f && s.percu(droite, 2) == 0.0f && s.percu(droite, 1) < 0.2f * s.percu(droite, 0));
    e.sombre = false;
    e.teinte = 1.0f;
    e.phase = Phase::Reveil;
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(gauche, 1) > 0.5f * s.percu(gauche, 0) && s.percu(gauche, 2) == 0.0f);  // jaune
    e.phase = Phase::Lever;
    s.figer(e, p);
    TEST_ASSERT_TRUE(s.percu(gauche, 1) > 3.0f * s.percu(gauche, 0));                              // vert
    // Passage d'une zone à l'autre en fondu : juste après, encore surtout jaune
    e.phase = Phase::Reveil;
    s.figer(e, p);
    e.phase = Phase::Lever;
    s.pas(e, p, 0.2f);
    TEST_ASSERT_TRUE(s.percu(gauche, 0) > 0.3f * s.percu(gauche, 1));
    for (int k = 0; k < 250; k++) s.pas(e, p, 0.02f);
    TEST_ASSERT_TRUE(s.percu(gauche, 1) > 3.0f * s.percu(gauche, 0));
    e.phase = Phase::Jour;
    e.sombre = true;
    e.teinte = 0.0f;
    // Lettre du jour : couleur de nuit du type de journée
    p.couleurs[0][G_LETTRE].perso = true;
    p.couleurs[1][G_LETTRE].jour = {1, 0, 0};
    p.couleurs[1][G_LETTRE].nuit = {0, 1, 0};
    e.sansEcole = true;
    s.figer(e, p);
    const int l = idxJour(0);
    TEST_ASSERT_TRUE(s.percu(l, 1) > 0.0f && s.percu(l, 0) == 0.0f);
}

static void test_scene_clignotement() {
    Scene s;
    ParamScene p;
    p.clignoteNuit = true;  // jour : fixes
    EntreeScene e = entreeJour();
    s.figer(e, p);
    for (int k = 0; k < 40; k++) s.pas(e, p, 0.02f);  // 0,8 s sans changer de seconde
    TEST_ASSERT_TRUE(allumee(s, IDX_POINT_HAUT));
    e.sombre = true;
    e.seconde = 1;
    s.figer(e, p);
    for (int k = 0; k < 10; k++) s.pas(e, p, 0.02f);  // 0,2 s : allumés
    TEST_ASSERT_TRUE(s.percu(IDX_POINT_HAUT, 0) > 0.5f * p.lumNuit);
    for (int k = 0; k < 30; k++) s.pas(e, p, 0.02f);  // 0,8 s : éteints
    TEST_ASSERT_TRUE(s.percu(IDX_POINT_HAUT, 0) < 0.1f * p.lumNuit);
    TEST_ASSERT_TRUE(allumee(s, idxDigit(1)));        // les chiffres, eux, restent
}

static void test_scene_veille_noire_et_tap() {
    Scene s;
    ParamScene p;
    p.nuitDigits = false;
    p.nuitFrise = false;
    EntreeScene e = entreeJour();
    e.sombre = true;
    e.nuit = nuitDuMatin(100, SEMAINE, 0);
    e.maintenant = e.nuit.coucher + 3600;
    e.phase = Phase::Dodo;
    s.figer(e, p);
    for (int i = 0; i < NB_LEDS; i++) TEST_ASSERT_FALSE(allumee(s, i));
    e.tapActif = true;
    s.figer(e, p);
    TEST_ASSERT_FLOAT_WITHIN(0.0001f, p.lumTap, s.percu(idxDigit(1), 0));
    TEST_ASSERT_TRUE(allumee(s, IDX_FRISE));
}

static void test_scene_fondu() {
    Scene s;
    const ParamScene p;
    const EntreeScene e = entreeJour();
    s.pas(e, p, 0.02f);
    const float debut = s.percu(idxDigit(1), 0);
    TEST_ASSERT_TRUE(debut < 0.1f * p.lumJour * PLAFOND_JOUR);  // part du noir, sans à-coup
    for (int i = 0; i < 500; i++) s.pas(e, p, 0.02f);  // 10 s
    TEST_ASSERT_FLOAT_WITHIN(0.01f, p.lumJour * PLAFOND_JOUR, s.percu(idxDigit(1), 0));
}

static void test_scene_annonce() {
    Scene s;
    EntreeScene e = entreeJour();
    e.annonce = Annonce::Active;
    e.annonceAvance = 1.0f;
    e.annonceHeure = 8;
    e.annonceMinute = 15;
    s.figer(e, ParamScene());
    TEST_ASSERT_TRUE(allumee(s, idxDigit(0)));               // « 08:15 » : zéro de tête affiché
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s.percu(idxDigit(1), 0));  // vert : pas de rouge
    TEST_ASSERT_TRUE(allumee(s, IDX_FRISE + 39));
}

static void test_scene_maj() {
    Scene s;
    EntreeScene e = entreeJour();
    e.sombre = true;  // de nuit aussi : au moins la luminosité « tapotement »
    e.maj = true;
    e.majAvance = 0.5f;
    s.figer(e, ParamScene());
    // « UPdt » : U = B C D E F, pas de A sur le premier chiffre
    TEST_ASSERT_FALSE(allumee(s, idxDigit(0) + 0));
    TEST_ASSERT_TRUE(allumee(s, idxDigit(0) + 1));
    TEST_ASSERT_TRUE(s.percu(idxDigit(0) + 1, 2) > 0.0f);           // magenta : du bleu
    TEST_ASSERT_EQUAL_FLOAT(0.0f, s.percu(idxDigit(0) + 1, 1));     // et pas de vert
    TEST_ASSERT_TRUE(s.percu(IDX_FRISE + 5, 0) > s.percu(IDX_FRISE + NB_FRISE - 5, 0));  // première moitié remplie
    e.majFin = 1;
    s.figer(e, ParamScene());
    TEST_ASSERT_TRUE(s.percu(IDX_FRISE + NB_FRISE - 1, 1) > 0.0f);  // « donE » : frise verte
}

static void test_coeur_maj() {
    Coeur c;
    Temps t;
    t.connue = t.validee = true;
    t.jour = 20000;
    t.secondes = 12 * 3600;
    t.heure = 12;
    uint16_t out[NB_CANAUX];
    c.miseAJour(1000, 0.3f);
    TEST_ASSERT_TRUE(c.majEnCours());
    c.rendre(1000 + DELAI_MAJ_MS - 1, 0.02f, t, out);
    TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE, 2) > 0.0f);  // magenta en tête de frise
    c.miseAJour(5000, 0.6f);
    c.rendre(4990, 0.02f, t, out);  // instant de rendu antérieur à la dernière nouvelle : pas d'abandon
    TEST_ASSERT_TRUE(c.majEnCours());
    c.rendre(5000 + DELAI_MAJ_MS, 0.02f, t, out);  // plus de nouvelle : abandonnée
    TEST_ASSERT_FALSE(c.majEnCours());
    c.finMiseAJour(30000, false);
    TEST_ASSERT_FALSE(c.majEnCours());
}

static void test_gamma() {
    TEST_ASSERT_EQUAL_UINT16(0, Scene::gamma(0.0f));
    TEST_ASSERT_EQUAL_UINT16(0, Scene::gamma(-1.0f));
    TEST_ASSERT_EQUAL_UINT16(UNITES_MAX, Scene::gamma(1.0f));
    TEST_ASSERT_EQUAL_UINT16(UNITES_MAX, Scene::gamma(2.0f));
    TEST_ASSERT_INT_WITHIN(3, (int)lroundf(2040.0f * powf(0.5f, 2.2f)), Scene::gamma(0.5f));
    uint16_t precedent = 0;
    for (int i = 0; i <= 1000; i++) {
        const uint16_t g = Scene::gamma((float)i / 1000.0f);
        TEST_ASSERT_TRUE(g >= precedent);
        precedent = g;
    }
}

static void test_scene_courant_plein_jour() {
    // « 88:88 » en plein jour à la luminosité par défaut : le courant doit rester raisonnable
    Scene s;
    EntreeScene e = entreeJour();
    e.heure = 18;
    e.minute = 8;
    s.figer(e, ParamScene());
    uint16_t c[NB_CANAUX];
    s.consignes(c);
    uint32_t s5050 = 0, s2020 = 0;
    for (int i = 0; i < NB_LEDS; i++) {
        for (int k = 0; k < 3; k++) (est2020(i) ? s2020 : s5050) += c[i * 3 + k];
    }
    const float mA = courantLumiere_mA(s5050, s2020, ParamCourant());
    TEST_ASSERT_TRUE(mA > 50.0f);
    TEST_ASSERT_TRUE(mA < 420.0f);  // sous le budget lumière du plafond 600 mA
}

// Tutoriel parent / enfant (docs/technique/firmware.md) : étapes, gestes, aucune modification réelle.
static void rendrePendant(Coeur& c, uint32_t& ms, const Temps& t, float secondes) {
    uint16_t cons[NB_CANAUX];
    for (int i = 0; i < (int)(secondes / 0.02f); i++) {
        ms += 20;
        c.rendre(ms, 0.02f, t, cons);
    }
}

// Messages (v0.7.3) : « HELLO » défile au démarrage, « ConF » en attente de configuration.
static void test_messages() {
    Coeur c;
    Temps t;
    t.connue = t.validee = true;
    t.jour = 20425;
    t.secondes = 18 * 3600;  // 18:00
    t.heure = 18;
    t.jourSem = 2;
    uint32_t ms = 10000;
    auto chiffres = [&](uint8_t attendu[4]) {
        for (int d = 0; d < 4; d++)
            for (int s = 0; s < 7; s++)
                if (((attendu[d] >> s) & 1) != (c.scene.percu(idxDigit(d) + s, 0) > 0.2f)) return false;
        return true;
    };
    uint8_t ello[4] = {LETTRE_E, LETTRE_L, LETTRE_L, LETTRE_O};
    uint8_t heure[4] = {SEGMENTS[1], SEGMENTS[8], SEGMENTS[0], SEGMENTS[0]};
    uint8_t conf[4] = {LETTRE_C, LETTRE_o, LETTRE_n, LETTRE_F};
    rendrePendant(c, ms, t, 1.4f);  // cran 5 (1,2 à 1,5 s) : « ELLO »
    TEST_ASSERT_TRUE(chiffres(ello));
    TEST_ASSERT_EQUAL_FLOAT(0.0f, c.scene.percu(IDX_POINT_HAUT, 0) > 0.01f ? 1.0f : 0.0f);
    rendrePendant(c, ms, t, 3.0f);  // fini : l'heure
    TEST_ASSERT_TRUE(chiffres(heure));
    c.attenteConfig = true;
    while (ms % 5000 != 0) ms += 20;
    rendrePendant(c, ms, t, 1.0f);  // dans les 2 s de « ConF »
    TEST_ASSERT_TRUE(chiffres(conf));
    rendrePendant(c, ms, t, 2.0f);  // 3 s : l'heure revient
    TEST_ASSERT_TRUE(chiffres(heure));
}

static void test_tutoriel() {
    Coeur c;
    uint32_t ms = 1000;
    // Lettre personnalisée : école en rouge, sans école en bleu (jour comme nuit)
    c.config.scene.couleurs[0][G_LETTRE].perso = true;
    c.config.scene.couleurs[0][G_LETTRE].jour = c.config.scene.couleurs[0][G_LETTRE].nuit = {1, 0, 0};
    c.config.scene.couleurs[1][G_LETTRE].jour = c.config.scene.couleurs[1][G_LETTRE].nuit = {0, 0, 1};
    TEST_ASSERT_FALSE(c.tutoriel(1, ms));  // heure encore jamais vue : refusé
    Temps t;
    t.connue = t.validee = true;
    t.jour = 20425;          // un mercredi
    t.secondes = 15 * 3600;  // 15:00, en journée
    t.heure = 15;
    t.jourSem = 2;
    rendrePendant(c, ms, t, 0.1f);

    // Étape 2 : les 7 lettres, chacune de sa couleur ; chiffres éteints
    TEST_ASSERT_TRUE(c.tutoriel(2, ms));
    rendrePendant(c, ms, t, 2.0f);
    for (int j = 0; j < 7; j++) TEST_ASSERT_TRUE(c.scene.percu(idxJour(j), 0) + c.scene.percu(idxJour(j), 2) > 0.01f);
    TEST_ASSERT_TRUE(c.scene.percu(idxJour(0), 0) > 0.01f && c.scene.percu(idxJour(0), 2) < 0.001f);  // lundi : école
    TEST_ASSERT_TRUE(c.scene.percu(idxJour(2), 2) > 0.01f && c.scene.percu(idxJour(2), 0) < 0.001f);  // mercredi : sans école
    TEST_ASSERT_TRUE(c.scene.percu(idxJour(5), 2) > 0.01f);                                           // samedi : sans école
    for (int i = 0; i < NB_A; i++) TEST_ASSERT_TRUE(c.scene.percu(i, 0) < 0.001f);

    // Étape 3 : une lettre à la fois ; à 2,5 s, c'est le mercredi
    TEST_ASSERT_TRUE(c.tutoriel(3, ms));
    rendrePendant(c, ms, t, 2.5f);
    TEST_ASSERT_TRUE(c.scene.percu(idxJour(2), 2) > 0.01f);
    TEST_ASSERT_TRUE(c.scene.percu(idxJour(0), 0) < 0.01f);
    TEST_ASSERT_TRUE(c.scene.percu(idxJour(5), 2) < 0.01f);

    // Étape 8 : triple tapotement = affichage réveillé, PAS de grasse matinée
    TEST_ASSERT_TRUE(c.tutoriel(8, ms));
    rendrePendant(c, ms, t, 0.5f);
    TEST_ASSERT_EQUAL_INT(0, c.tapotement(ms));
    TEST_ASSERT_EQUAL_INT(2, c.tapotement(ms + 200));
    TEST_ASSERT_EQUAL_INT(2, c.tapotement(ms + 400));
    TEST_ASSERT_EQUAL_INT(0, c.grasseMatineeJour);
    TEST_ASSERT_TRUE(c.gestesTuto > 0);

    // Étape 10 : après le défilement, la frise est entièrement verte
    TEST_ASSERT_TRUE(c.tutoriel(10, ms));
    rendrePendant(c, ms, t, 12.0f);
    TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE, 1) > 0.05f);
    TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE, 1) > 3.0f * c.scene.percu(IDX_FRISE, 0));
    TEST_ASSERT_TRUE(c.phase == Phase::Jour);  // l'état réel, lui, n'a pas bougé

    // Arrêt seul 15 min après la dernière commande, puis retour à l'affichage normal
    rendrePendant(c, ms, t, 15.0f * 60.0f);
    TEST_ASSERT_EQUAL_INT(0, c.etapeTuto());
    rendrePendant(c, ms, t, 3.0f);
    TEST_ASSERT_TRUE(c.scene.percu(idxDigit(0), 0) > 0.01f || c.scene.percu(idxDigit(1), 0) > 0.01f);
    // Journée : frise de jour (v0.8.0, active par défaut), verte au début
    TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE, 1) > 0.05f);
    TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE, 1) > 3.0f * c.scene.percu(IDX_FRISE, 0));

    // Quitter
    TEST_ASSERT_TRUE(c.tutoriel(5, ms));
    TEST_ASSERT_TRUE(c.tutoriel(0, ms));
    TEST_ASSERT_EQUAL_INT(0, c.etapeTuto());
    TEST_ASSERT_TRUE(c.tutoriel(12, ms));
    TEST_ASSERT_FALSE(c.tutoriel(13, ms));
}

// ---------- Frise de jour et sieste (v0.8.0) ----------

static Temps tempsA(int32_t jour, int h, int m, int sec = 0) {
    Temps t;
    t.connue = t.validee = true;
    t.jour = jour;
    t.secondes = h * 3600 + m * 60 + sec;
    t.heure = h;
    t.minute = m;
    t.jourSem = jourSemaine(jour);
    return t;
}

// v0.10.0 : type de journée imposé au prochain matin.
static void test_forcer_type() {
    Coeur c;
    const int32_t dim = joursDepuisCivil(2026, 11, 15), lun = dim + 1;
    const Temps soir = tempsA(dim, 21, 0);
    TEST_ASSERT_EQUAL(lun, c.prochainMatin(soir));
    TEST_ASSERT_EQUAL(6 * 3600 + 45 * 60, (int)(c.nuitPour(lun).reveil - (int64_t)lun * 86400));
    TEST_ASSERT_TRUE(c.forcerTypeProchainMatin(1, soir));
    TEST_ASSERT_FALSE(c.forcerTypeProchainMatin(1, soir));  // déjà fait
    TEST_ASSERT_EQUAL(1, c.typeForceProchainMatin(soir));
    TEST_ASSERT_EQUAL(1, c.typeJournee(lun));
    TEST_ASSERT_EQUAL(7 * 3600 + 30 * 60, (int)(c.nuitPour(lun).reveil - (int64_t)lun * 86400));  // horaires « sans école »
    // le lundi à 7:00, c'est toujours la nuit (dodo) au lieu du jaune
    uint16_t out[NB_CANAUX];
    c.rendre(1000, 0.02f, tempsA(lun, 7, 0), out);
    TEST_ASSERT_EQUAL((int)Phase::Dodo, (int)c.phase);
    TEST_ASSERT_TRUE(c.sansEcole);
    TEST_ASSERT_TRUE(c.forcerTypeProchainMatin(-1, soir));  // retour à l'automatique
    TEST_ASSERT_EQUAL(-1, c.typeForceProchainMatin(soir));
    TEST_ASSERT_EQUAL(0, c.typeJournee(lun));
    // un samedi forcé en « école » ; effacé le lendemain
    const int32_t sam = dim + 6;
    TEST_ASSERT_TRUE(c.forcerTypeProchainMatin(0, tempsA(sam - 1, 22, 0)));
    TEST_ASSERT_EQUAL(0, c.typeJournee(sam));
    TEST_ASSERT_FALSE(c.expirerForcages(tempsA(sam, 23, 0)));
    TEST_ASSERT_TRUE(c.expirerForcages(tempsA(sam + 1, 0, 5)));
    TEST_ASSERT_EQUAL(1, c.typeJournee(sam));
}

static void test_forcer_sieste() {
    Coeur c;
    const int32_t lun = joursDepuisCivil(2026, 11, 16);
    const Temps matin = tempsA(lun, 10, 0);
    TEST_ASSERT_FALSE(c.siesteAujourdhui(matin));  // aucune sieste par défaut
    TEST_ASSERT_TRUE(c.forcerSiesteAujourdhui(1, matin));
    TEST_ASSERT_TRUE(c.siesteAujourdhui(matin));
    TEST_ASSERT_EQUAL(1, c.siesteForceAujourdhui(matin));
    TEST_ASSERT_FALSE(c.siesteAujourdhui(tempsA(lun + 1, 10, 0)));  // le lendemain : selon le planning
    c.config.siesteJours = 1;  // sieste les jours d'école
    TEST_ASSERT_TRUE(c.forcerSiesteAujourdhui(0, matin));
    TEST_ASSERT_FALSE(c.siesteAujourdhui(matin));  // supprimée aujourd'hui
    TEST_ASSERT_TRUE(c.forcerSiesteAujourdhui(-1, matin));
    TEST_ASSERT_TRUE(c.siesteAujourdhui(matin));   // de nouveau selon le planning
    TEST_ASSERT_EQUAL(-1, c.siesteForceAujourdhui(matin));
    // interrupteur : « non » force, « oui » (= planning) revient à l'automatique
    TEST_ASSERT_TRUE(c.reglerSiesteAujourdhui(false, matin));
    TEST_ASSERT_EQUAL(0, c.siesteForceAujourdhui(matin));
    TEST_ASSERT_TRUE(c.reglerSiesteAujourdhui(true, matin));
    TEST_ASSERT_EQUAL(-1, c.siesteForceAujourdhui(matin));
    TEST_ASSERT_FALSE(c.reglerSiesteAujourdhui(true, matin));
    c.forcerSiesteAujourdhui(0, matin);
    TEST_ASSERT_TRUE(c.expirerForcages(tempsA(lun + 1, 0, 1)));
    TEST_ASSERT_EQUAL(0, c.siesteForceJour);
}

static void test_grasse_matinee_silencieuse() {
    Coeur c;
    const int32_t dim = joursDepuisCivil(2026, 11, 15), lun = dim + 1;
    const Temps soir = tempsA(dim, 21, 0);
    TEST_ASSERT_TRUE(c.reglerGrasseMatinee(true, soir, 1000));
    TEST_ASSERT_FALSE(c.reglerGrasseMatinee(true, soir, 1000));
    TEST_ASSERT_TRUE(c.grasseMatineeProchainMatin(soir));
    TEST_ASSERT_EQUAL(8 * 3600 + 15 * 60, (int)(c.nuitPour(lun).lever - (int64_t)lun * 86400));
    // pas d'annonce : rien ne s'allume dans la nuit (niveau de nuit, pas celui du tapotement)
    uint16_t out[NB_CANAUX];
    c.lumiere(0, true, 0.0f);  // chambre noire
    c.rendre(1000, 0.02f, soir, out);
    c.config.scene.lumNuit = 0.0f;
    c.config.scene.nuitDigits = c.config.scene.nuitFrise = false;
    for (int k = 0; k < 400; k++) c.rendre(1020 + 20 * k, 0.02f, soir, out);
    TEST_ASSERT_FALSE(allumee(c.scene, idxDigit(1)) && allumee(c.scene, IDX_FRISE + 5));
    TEST_ASSERT_TRUE(c.reglerGrasseMatinee(false, soir, 9000));
    TEST_ASSERT_FALSE(c.grasseMatineeProchainMatin(soir));
}

static void test_frise_jour_position() {
    ParamFrise p;
    TEST_ASSERT_EQUAL_FLOAT(0.0f, positionJour(1000, 2000, 900, p));
    TEST_ASSERT_EQUAL_FLOAT(19.0f, positionJour(1000, 2000, 1500, p));
    TEST_ASSERT_EQUAL_FLOAT(38.0f, positionJour(1000, 2000, 2500, p));
    // Curseur précis : une seule LED, celle qui contient x
    Curseur k = poidsCurseur(11.0f, 40, true);
    TEST_ASSERT_EQUAL(11, k.i0);
    TEST_ASSERT_EQUAL(-1, k.i1);
    TEST_ASSERT_EQUAL_FLOAT(1.0f, k.w0);
    k = poidsCurseur(10.99f, 40, true);
    TEST_ASSERT_EQUAL(10, k.i0);
    k = poidsCurseur(40.0f, 40, true);
    TEST_ASSERT_EQUAL(39, k.i0);
}

static void test_journee_sieste() {
    Coeur c;
    const int32_t MER = 20425, JEU = 20426;  // mercredi sans école, jeudi d'école
    // Journée du mercredi : lever « sans école » 08:00 + 60 min de vert → coucher de la nuit
    // vers jeudi (jour d'école) : 20:00
    Journee j = c.journeePour(MER);
    TEST_ASSERT_TRUE(j.valide());
    TEST_ASSERT_EQUAL_INT64((int64_t)MER * 86400 + 9 * 3600, j.debut);
    TEST_ASSERT_EQUAL_INT64((int64_t)MER * 86400 + 20 * 3600, j.fin);
    TEST_ASSERT_FALSE(j.sieste());  // aucune sieste par défaut
    c.config.siesteJours = 2;       // jours sans école seulement
    j = c.journeePour(MER);
    TEST_ASSERT_TRUE(j.sieste());
    TEST_ASSERT_EQUAL_INT64((int64_t)MER * 86400 + 13 * 3600 + 1800, j.siesteDebut);
    TEST_ASSERT_EQUAL_INT64((int64_t)MER * 86400 + 15 * 3600, j.siesteFin);
    TEST_ASSERT_FALSE(c.journeePour(JEU).sieste());  // jeudi : école
    // Rognée à la journée
    c.config.siesteDebutMin = 8 * 60;
    j = c.journeePour(MER);
    TEST_ASSERT_EQUAL_INT64(j.debut, j.siesteDebut);
    c.config.siesteDebutMin = 22 * 60;  // après le coucher : pas de sieste
    TEST_ASSERT_FALSE(c.journeePour(MER).sieste());
}

static bool vert(const Coeur& c, int i) { return c.scene.percu(IDX_FRISE + i, 1) > 0.05f && c.scene.percu(IDX_FRISE + i, 1) > 3.0f * c.scene.percu(IDX_FRISE + i, 0); }
static bool rouge(const Coeur& c, int i) { return c.scene.percu(IDX_FRISE + i, 0) > 0.05f && c.scene.percu(IDX_FRISE + i, 0) > 3.0f * c.scene.percu(IDX_FRISE + i, 1); }
static bool orange(const Coeur& c, int i) {
    const float r = c.scene.percu(IDX_FRISE + i, 0), v = c.scene.percu(IDX_FRISE + i, 1);
    return r > 0.05f && v > 0.25f * r && v < 0.6f * r;
}

static void test_scene_frise_jour() {
    const int32_t MER = 20425;
    uint32_t ms = 1000;
    {   // défaut : frise de jour, vert puis 2 LED rouges ; curseur au milieu à 14:30
        Coeur c;
        c.helloAuDemarrage = false;
        rendrePendant(c, ms, tempsA(MER, 14, 30), 3.0f);
        TEST_ASSERT_TRUE(c.phase == Phase::Jour);
        TEST_ASSERT_TRUE(vert(c, 0));
        TEST_ASSERT_TRUE(vert(c, 30));
        TEST_ASSERT_TRUE(rouge(c, 38));
        TEST_ASSERT_TRUE(rouge(c, 39));
        // curseur à 38 × 5,5 / 11 = 19,0 : LED 18 et 19 plus claires que le fond (bleu du curseur)
        TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE + 18, 2) > c.scene.percu(IDX_FRISE + 5, 2) + 0.05f);
        TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE + 19, 2) > c.scene.percu(IDX_FRISE + 5, 2) + 0.05f);
        // chiffres : couleur de jour (blanc chaud), pas la couleur de zone
        const int i = idxDigit(1) + 1;  // segment B du 4 de 14
        TEST_ASSERT_TRUE(c.scene.percu(i, 2) > 0.3f * c.scene.percu(i, 0));
    }
    {   // option décochée, pas de sieste : frise éteinte
        Coeur c;
        c.helloAuDemarrage = false;
        c.config.friseJour = false;
        rendrePendant(c, ms, tempsA(MER, 14, 30), 3.0f);
        for (int i = 0; i < NB_FRISE; i++) TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE + i, 0) < 0.01f);
    }
    {   // sieste 13:30 → 15:00 : LED 16 à 20 orange ; à 14:00, en sieste, chiffres orange
        Coeur c;
        c.helloAuDemarrage = false;
        c.config.siesteJours = 2;
        rendrePendant(c, ms, tempsA(MER, 14, 0), 4.0f);
        TEST_ASSERT_TRUE(c.enSieste);
        TEST_ASSERT_TRUE(vert(c, 15));
        // curseur à 38 × 5 / 11 = 17,3 : sur les LED 16 et 17 ; 18 à 20 orange
        for (int i = 18; i <= 20; i++) TEST_ASSERT_TRUE(orange(c, i));
        TEST_ASSERT_TRUE(vert(c, 21));
        const int i = idxDigit(1) + 1;  // segment B du 4 de 14
        TEST_ASSERT_TRUE(c.scene.percu(i, 0) > 0.05f && c.scene.percu(i, 2) < 0.05f * c.scene.percu(i, 0));
        // sans l'option « frise de jour », la sieste allume quand même la frise (options indépendantes)
        c.config.friseJour = false;
        rendrePendant(c, ms, tempsA(MER, 14, 0), 3.0f);
        TEST_ASSERT_TRUE(orange(c, 20));
        rendrePendant(c, ms, tempsA(MER, 16, 0), 4.0f);  // après la sieste : éteinte
        TEST_ASSERT_TRUE(c.scene.percu(IDX_FRISE + 20, 0) < 0.01f);
        TEST_ASSERT_FALSE(c.enSieste);
    }
}

// Au coucher : le vert glisse hors de la frise par la gauche en 3 s, la nuit entre par la droite.
static void test_scene_bascule_coucher() {
    const int32_t MER = 20425;
    uint32_t ms = 1000;
    Coeur c;
    c.helloAuDemarrage = false;
    rendrePendant(c, ms, tempsA(MER, 19, 59, 50), 3.0f);
    TEST_ASSERT_TRUE(vert(c, 5));
    TEST_ASSERT_TRUE(rouge(c, 39));
    Temps t = tempsA(MER, 20, 0, 1);
    rendrePendant(c, ms, t, 1.5f);  // mi-bascule : décalage 19 LED
    TEST_ASSERT_TRUE(c.phase == Phase::Dodo);
    TEST_ASSERT_TRUE(vert(c, 5));
    TEST_ASSERT_TRUE(rouge(c, 25));
    rendrePendant(c, ms, t, 3.0f);  // fini : frise de nuit (rouge, 3 jaunes, 2 vertes)
    TEST_ASSERT_TRUE(rouge(c, 5));
    TEST_ASSERT_TRUE(rouge(c, 30));
    TEST_ASSERT_TRUE(vert(c, 39));
    // Sans frise de jour : la nuit s'affiche directement
    Coeur d;
    d.helloAuDemarrage = false;
    d.config.friseJour = false;
    rendrePendant(d, ms, tempsA(MER, 19, 59, 50), 3.0f);
    rendrePendant(d, ms, t, 1.5f);
    TEST_ASSERT_TRUE(d.scene.percu(IDX_FRISE + 5, 1) < 0.5f * d.scene.percu(IDX_FRISE + 5, 0));
}

// Code du point d'accès (v0.8.0) : « ConF », puis le code, puis l'heure ; et « PASS » au démarrage.
static void test_code_point_acces() {
    Coeur c;
    uint32_t ms = 10000;
    Temps t = tempsA(20425, 18, 0);
    c.messageDemarrage = 1;
    uint8_t pass[4] = {LETTRE_P, LETTRE_A, LETTRE_S, LETTRE_S};
    auto chiffres = [&](uint8_t attendu[4]) {
        for (int d = 0; d < 4; d++)
            for (int s = 0; s < 7; s++)
                if (((attendu[d] >> s) & 1) != (c.scene.percu(idxDigit(d) + s, 0) > 0.2f)) return false;
        return true;
    };
    rendrePendant(c, ms, t, 2.0f);
    TEST_ASSERT_TRUE(chiffres(pass));
    rendrePendant(c, ms, t, 3.0f);
    uint8_t heure[4] = {SEGMENTS[1], SEGMENTS[8], SEGMENTS[0], SEGMENTS[0]};
    TEST_ASSERT_TRUE(chiffres(heure));
    c.attenteConfig = true;
    c.pointAcces = true;
    c.codeAp = 427;
    uint8_t code[4] = {SEGMENTS[0], SEGMENTS[4], SEGMENTS[2], SEGMENTS[7]};
    while (ms % 6000 != 0) ms += 20;
    rendrePendant(c, ms, t, 3.0f);  // 3 s : le code
    TEST_ASSERT_TRUE(chiffres(code));
    rendrePendant(c, ms, t, 2.0f);  // 5 s : l'heure
    TEST_ASSERT_TRUE(chiffres(heure));
    // Point d'accès de secours (pas en attente de configuration) : seulement après un double tapotement
    c.attenteConfig = false;
    while (ms % 6000 != 0) ms += 20;
    rendrePendant(c, ms, t, 3.0f);
    TEST_ASSERT_TRUE(chiffres(heure));
    c.reveiller(ms);
    while (ms % 6000 != 0) ms += 20;
    rendrePendant(c, ms, t, 3.0f);
    TEST_ASSERT_TRUE(chiffres(code));
}

// Bascule jour / nuit : confirmée après TEMPO_LUX_MS (3 s), dans les deux sens.
void test_lux_tempo() {
    Coeur c;
    c.config.seuilLux = 5.0f;
    c.config.hystLux = 2.0f;
    c.lumiere(0, true, 100.0f);           // première mesure : immédiat
    TEST_ASSERT_FALSE(c.sombre);
    c.lumiere(500, true, 1.0f);           // on éteint
    c.lumiere(3000, true, 1.0f);          // 2,5 s : pas encore
    TEST_ASSERT_FALSE(c.sombre);
    c.lumiere(3500, true, 1.0f);          // 3 s : bascule
    TEST_ASSERT_TRUE(c.sombre);
    c.lumiere(4000, true, 6.0f);          // dans l'hystérésis : reste sombre
    c.lumiere(9000, true, 6.0f);
    TEST_ASSERT_TRUE(c.sombre);
    c.lumiere(9500, true, 50.0f);         // on rallume
    c.lumiere(11000, true, 1.0f);         // éteint avant 3 s : rien
    c.lumiere(13000, true, 50.0f);
    c.lumiere(15500, true, 50.0f);        // 2,5 s
    TEST_ASSERT_TRUE(c.sombre);
    c.lumiere(16000, true, 50.0f);        // 3 s
    TEST_ASSERT_FALSE(c.sombre);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_calendrier);
    RUN_TEST(test_nuit_du_matin);
    RUN_TEST(test_nuit_coucher_apres_minuit);
    RUN_TEST(test_nuit_decalage);
    RUN_TEST(test_nuit_reveil_incoherent);
    RUN_TEST(test_phases);
    RUN_TEST(test_choisir_nuit);
    RUN_TEST(test_frise_echelle);
    RUN_TEST(test_frise_bascule);
    RUN_TEST(test_frise_nuit_courte);
    RUN_TEST(test_frise_zones);
    RUN_TEST(test_curseur_poids);
    RUN_TEST(test_plafond_table);
    RUN_TEST(test_plafond_hysteresis);
    RUN_TEST(test_ecretage);
    RUN_TEST(test_dither);
    RUN_TEST(test_taps);
    RUN_TEST(test_scene_digits);
    RUN_TEST(test_scene_dimanche);
    RUN_TEST(test_scene_heure_inconnue);
    RUN_TEST(test_scene_frise_nuit);
    RUN_TEST(test_scene_seuils);
    RUN_TEST(test_scene_bascule);
    RUN_TEST(test_scene_respiration);
    RUN_TEST(test_scene_francs);
    RUN_TEST(test_messages);
    RUN_TEST(test_lux_tempo);
    RUN_TEST(test_scene_veille_noire_et_tap);
    RUN_TEST(test_scene_plafond_jour);
    RUN_TEST(test_scene_couleurs);
    RUN_TEST(test_jours_ecole);
    RUN_TEST(test_annonce_depuis_page_web);
    RUN_TEST(test_tutoriel);
    RUN_TEST(test_frise_jour_position);
    RUN_TEST(test_journee_sieste);
    RUN_TEST(test_scene_frise_jour);
    RUN_TEST(test_scene_bascule_coucher);
    RUN_TEST(test_code_point_acces);
    RUN_TEST(test_scene_clignotement);
    RUN_TEST(test_scene_degrade);
    RUN_TEST(test_scene_fondu);
    RUN_TEST(test_scene_annonce);
    RUN_TEST(test_forcer_type);
    RUN_TEST(test_forcer_sieste);
    RUN_TEST(test_grasse_matinee_silencieuse);
    RUN_TEST(test_scene_maj);
    RUN_TEST(test_coeur_maj);
    RUN_TEST(test_gamma);
    RUN_TEST(test_garde_vbus);
    RUN_TEST(test_limiteur_pente);
    RUN_TEST(test_scene_courant_plein_jour);
    return UNITY_END();
}
