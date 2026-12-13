#include "coeur.h"

#include <math.h>

#include "calendrier.h"

namespace wb {

// Temps écoulé depuis « debut », jamais négatif. Indispensable : la boucle principale lit
// millis() une fois en début de tour, mais un événement venu de la page web (grasse
// matinée, réveil, aperçu) note son instant de début un peu PLUS TARD dans le même tour.
// Sans cette protection, ms - debut devenait négatif, donc énorme en non signé, et
// l'annonce était annulée avant d'apparaître (bug constaté le 2026-11-27).
static inline uint32_t ecoule(uint32_t ms, uint32_t debut) {
    const int32_t d = (int32_t)(ms - debut);
    return d > 0 ? (uint32_t)d : 0u;
}

// ---------- Planning ----------

Profil Coeur::profilPour(int32_t jour, int* type) const {
    int t = 0;
    if (typeForceJour != 0 && typeForceJour == jour && typeForce >= 0) t = typeForce;
    else if (!estJourEcole(jourSemaine(jour), config.joursEcole)) t = 1;
    else if (config.vacancesAuto && enVacances && enVacances(jour)) t = 2;
    if (type) *type = t;
    return t == 0 ? config.semaine : config.weekend;
}

Nuit Coeur::nuitPour(int32_t jour) const {
    const int decalage = (grasseMatineeJour != 0 && grasseMatineeJour == jour) ? DECALAGE_GRASSE_MATINEE_MIN : 0;
    return nuitDuMatin(jour, profilPour(jour), decalage);
}

int Coeur::typeJournee(int32_t jour) const {
    if (typeForceJour != 0 && typeForceJour == jour && typeForce >= 0) return typeForce;
    if (enVacances && enVacances(jour)) return 2;
    return estJourEcole(jourSemaine(jour), config.joursEcole) ? 0 : 1;
}

Journee Coeur::journeePour(int32_t jourMatin) const {
    Journee j;
    j.debut = nuitPour(jourMatin).lever + (int64_t)config.dureeVertMin * 60;
    j.fin = nuitPour(jourMatin + 1).coucher;
    if (!j.valide()) return j;
    bool prevue = (config.siesteJours >> typeJournee(jourMatin)) & 1;
    if (siesteForceJour != 0 && siesteForceJour == jourMatin && siesteForce >= 0) prevue = siesteForce == 1;
    if (prevue) {
        int64_t d = (int64_t)jourMatin * 86400 + (int64_t)config.siesteDebutMin * 60;
        int64_t f = d + (int64_t)config.siesteDureeMin * 60;
        // Gardée dans la journée : une sieste qui déborde est rognée, une sieste hors journée n'existe pas.
        if (d < j.debut) d = j.debut;
        if (f > j.fin) f = j.fin;
        if (f > d) j.siesteDebut = d, j.siesteFin = f;
    }
    return j;
}

// ---------- Événements ----------

void Coeur::reveiller(uint32_t ms) {
    tapActif_ = true;
    tapDebut_ = ms;
}

void Coeur::apercu(Apercu a, uint32_t ms, int jeu) {
    apercu_ = a;
    apercuJeu_ = jeu;
    apercuDebut_ = ms;
}

int Coeur::tapotement(uint32_t ms) {
    nbTaps++;
    int geste = compteur_.tap(ms);
    if (tuto_ && geste == 3) geste = 2;  // tutoriel : pas de grasse matinée, l'affichage se réveille seulement
    if (geste == 2) {
        reveiller(ms);
        if (tuto_) gestesTuto++;
    }
    return geste;
}

// ---------- Tutoriel parent / enfant ----------

bool Coeur::tutoriel(int etape, uint32_t ms) {
    if (etape <= 0 || etape > NB_ETAPES_TUTO) {
        tuto_ = 0;
        return etape == 0;
    }
    if (!heureConnue_) return false;
    tuto_ = etape;
    tutoDebut_ = ms;
    gestesTuto = 0;
    return true;
}

// Remplace, pour l'étape en cours, l'heure montrée et le contenu de l'image. s : secondes
// depuis le début de l'étape. La nuit montrée est la vraie prochaine nuit (« nuit »),
// avec son vrai profil, sans l'annoncer (choix de conception).
void Coeur::appliquerTuto(EntreeScene& e, const Temps& t, float s) const {
    const Nuit& n = nuit;
    const int32_t vert = (int32_t)config.dureeVertMin * 60;
    e.heureValidee = true;              // pas de pulsation pendant le tutoriel
    if (tuto_ != 8) e.tapActif = true;  // affichage visible, sauf la nuit « en vrai » de l'étape 8
    auto montrer = [&](int64_t f) {
        e.maintenant = f;
        e.phase = phaseDe(n, f, vert);
        const int32_t sec = (int32_t)(((f % 86400) + 86400) % 86400);
        e.heure = sec / 3600;
        e.minute = (sec / 60) % 60;
    };
    // Défilement de a à b en « duree » secondes, puis maintien « tenue » secondes ; en boucle
    // si boucle, sinon maintien indéfini à la fin.
    auto balayer = [&](int64_t a, int64_t b, float duree, float tenue, bool boucle) {
        const float x = boucle ? fmodf(s, duree + tenue) : s;
        const float k = x >= duree ? 1.0f : x / duree;
        montrer(a + (int64_t)((double)(b - a) * k));
    };
    switch (tuto_) {
        case 1: {  // Bonjour : noir 1 s, puis fondu de 3 s sur l'affichage normal
            const float v = (s - 1.0f) / 3.0f;
            e.voile = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
            break;
        }
        case 2:    // les 7 lettres, chacune de la couleur de son type de journée
        case 3:    // une lettre à la fois, de L à D
        case 4: {  // la vraie lettre du jour
            e.montrerDigits = e.montrerJour = e.montrerFrise = false;
            for (int j = 0; j < 7; j++) {
                const int32_t d = t.jour - t.jourSem + j;  // date de ce jour dans la semaine en cours
                e.jeuJours[j] = (enVacances && enVacances(d)) ? 2 : estJourEcole(j, config.joursEcole) ? 0 : 1;
            }
            if (tuto_ == 2) e.masqueJours = 0x7F;
            else if (tuto_ == 3) {
                const int k = (int)fmodf(s, 8.0f);
                e.masqueJours = k < 7 ? (uint8_t)(1u << k) : 0;
            } else if (t.jourSem >= 0 && t.jourSem <= 6) e.masqueJours = (uint8_t)(1u << t.jourSem);
            break;
        }
        case 5: {  // ta nuit : rouge, jaune, vert un par un, puis les trois
            montrer(n.coucher + 1);
            e.montrerDigits = e.montrerJour = false;
            e.curseur = 0.0f;
            const float x = fmodf(s, 13.0f);
            e.masqueZones = x < 3.0f ? 1 : x < 6.0f ? 2 : x < 9.0f ? 4 : 7;
            break;
        }
        case 6:  // le coucher : curseur tout à gauche, qui pulse
            montrer(n.coucher + 1);
            e.curseur = 0.35f + 0.65f * (0.5f + 0.5f * cosf(2.0f * (float)M_PI * s / 1.5f));
            break;
        case 7: {  // la nuit avance : du coucher à « peut se réveiller - 5 min » (décompte 1)
            const int64_t b = n.reveil - 300 > n.coucher ? n.reveil - 300 : n.coucher;
            balayer(n.coucher, b, 20.0f, 3.0f, true);
            break;
        }
        case 8: {  // réveil la nuit : 03:00, ou le milieu du rouge si 03:00 n'y est pas
            int64_t f = (n.lever / 86400) * 86400 + 3 * 3600;
            if (f < n.coucher + 1800 || f > n.reveil - 1800) f = (n.coucher + n.reveil) / 2;
            montrer(f);
            break;
        }
        case 9:  // le jaune : arrivée au jaune, bascule (3 s), puis le jaune défile
            balayer(n.reveil - 300, n.reveil + 900, 12.0f, 4.0f, true);
            break;
        case 10: {  // le vert
            const int64_t apres = vert > 240 ? 120 : vert / 2;
            balayer(n.lever - 900, n.lever + apres, 10.0f, 5.0f, true);
            break;
        }
        case 11: {  // la journée (v0.8.0) : la journée qui suit cette nuit, en accéléré, jusqu'après le coucher
            const Journee jr = journeePour(jourMatin_);
            if (!jr.valide()) break;
            const Nuit suivante = nuitPour(jourMatin_ + 1);
            const float duree = 24.0f, tenue = 4.0f;
            const float x = fmodf(s, duree + tenue);
            const float k = x >= duree ? 1.0f : x / duree;
            const int64_t a = jr.debut - 120, b = jr.fin + 300;
            const int64_t f = a + (int64_t)((double)(b - a) * k);
            montrer(f);
            if (f >= jr.fin) e.nuit = suivante, e.phase = phaseDe(suivante, f, vert);
            e.friseJour = true;  // montrée même si l'option est décochée : c'est le tutoriel
            e.journeeValide = true;
            e.jourDebut = jr.debut;
            e.jourFin = jr.fin;
            e.siesteDebut = jr.siesteDebut;
            e.siesteFin = jr.siesteFin;
            e.enSieste = e.phase == Phase::Jour && jr.sieste() && f >= jr.siesteDebut && f < jr.siesteFin;
            break;
        }
        case 12: {  // on récapitule : la nuit entière en 45 s, puis maintien sur le vert
            const int64_t apres = vert > 360 ? 180 : vert / 2;
            balayer(n.coucher, n.lever + apres, 45.0f, 0.0f, false);
            break;
        }
        default: break;
    }
}

bool Coeur::basculerGrasseMatinee(bool geste, const Temps& t, uint32_t ms, bool annonce) {
    if (!t.connue) return false;
    const int64_t maintenant = t.absolu();
    int32_t cible = 0;
    for (int32_t j = t.jour; j <= t.jour + 1 && cible == 0; j++) {
        const Nuit n = nuitPour(j);
        if (geste) {
            if (maintenant >= n.coucher - AVANCE_GESTE_S && maintenant < n.reveil) cible = j;
        } else if (maintenant < n.lever) {
            cible = j;
        }
    }
    if (cible == 0) return false;

    const bool active = grasseMatineeJour != cible;
    grasseMatineeJour = active ? cible : 0;
    if (!annonce) return true;

    // Retour visuel : l'heure de lever qui en résulte, en vert, et un balayage de la frise.
    const Nuit n = nuitPour(cible);
    const int32_t s = (int32_t)(n.lever - (int64_t)cible * 86400);
    annonceHeure_ = (s / 3600) % 24;
    annonceMinute_ = (s / 60) % 60;
    annonce_ = active ? Annonce::Active : Annonce::Annule;
    annonceDebut_ = ms;
    return true;
}

// ---------- Forçages ponctuels (v0.10.0) ----------

int32_t Coeur::prochainMatin(const Temps& t) const {
    if (!t.connue) return 0;
    const int64_t maintenant = t.absolu();
    for (int32_t j = t.jour; j <= t.jour + 1; j++) {
        if (maintenant < nuitPour(j).lever) return j;
    }
    return t.jour + 2;  // n'arrive pas : le lever de demain est toujours après maintenant
}

bool Coeur::grasseMatineeProchainMatin(const Temps& t) const {
    const int32_t j = prochainMatin(t);
    return j != 0 && grasseMatineeJour == j;
}

bool Coeur::reglerGrasseMatinee(bool active, const Temps& t, uint32_t ms) {
    if (!t.connue || grasseMatineeProchainMatin(t) == active) return false;
    return basculerGrasseMatinee(false, t, ms, false);
}

bool Coeur::forcerTypeProchainMatin(int type, const Temps& t) {
    const int32_t j = prochainMatin(t);
    if (j == 0) return false;
    if (type < 0 || type > 1) {  // automatique
        if (typeForceJour != j) return false;
        typeForceJour = 0, typeForce = -1;
        return true;
    }
    if (typeForceJour == j && typeForce == type) return false;
    typeForceJour = j, typeForce = type;
    return true;
}

int Coeur::typeForceProchainMatin(const Temps& t) const {
    const int32_t j = prochainMatin(t);
    return (j != 0 && typeForceJour == j) ? typeForce : -1;
}

bool Coeur::forcerSiesteAujourdhui(int force, const Temps& t) {
    if (!t.connue) return false;
    if (force < 0 || force > 1) {  // selon le planning
        if (siesteForceJour != t.jour) return false;
        siesteForceJour = 0, siesteForce = -1;
        return true;
    }
    if (siesteForceJour == t.jour && siesteForce == force) return false;
    siesteForceJour = t.jour, siesteForce = force;
    return true;
}

int Coeur::siesteForceAujourdhui(const Temps& t) const {
    return (t.connue && siesteForceJour == t.jour) ? siesteForce : -1;
}

bool Coeur::siesteAujourdhui(const Temps& t) const {
    return t.connue && journeePour(t.jour).sieste();
}

bool Coeur::reglerSiesteAujourdhui(bool voulue, const Temps& t) {
    if (!t.connue) return false;
    const int32_t j0 = siesteForceJour;
    const int f0 = siesteForce;
    siesteForceJour = 0, siesteForce = -1;
    const bool planning = siesteAujourdhui(t);
    if (planning != voulue) siesteForceJour = t.jour, siesteForce = voulue ? 1 : 0;
    return siesteForceJour != j0 || siesteForce != f0;
}

bool Coeur::expirerForcages(const Temps& t) {
    if (!t.validee) return false;
    bool change = false;
    if (typeForceJour != 0 && t.jour > typeForceJour) typeForceJour = 0, typeForce = -1, change = true;
    if (siesteForceJour != 0 && t.jour > siesteForceJour) siesteForceJour = 0, siesteForce = -1, change = true;
    return change;
}

bool Coeur::expirerGrasseMatinee(const Temps& t) {
    if (grasseMatineeJour == 0 || !t.validee || t.jour <= grasseMatineeJour) return false;
    grasseMatineeJour = 0;
    return true;
}

// ---------- Mesures ----------

void Coeur::lumiere(uint32_t ms, bool capteurOk, float mesure) {
    if (!capteurOk) {
        // Sans capteur : on se rabat sur l'heure.
        sombre = phase == Phase::Dodo || phase == Phase::Reveil;
        teinte = sombre ? 0.0f : 1.0f;
        return;
    }
    lux = mesure;
    const float bas = config.seuilLux;
    const float haut = bas + config.hystLux;
    if (luxPremiere_) {
        sombre = lux < bas;  // au démarrage, pas de temporisation
        luxPremiere_ = false;
    } else {
        bool voulu = sombre;
        if (lux < bas) voulu = true;
        else if (lux > haut) voulu = false;
        if (voulu == sombre) {
            luxAttente_ = false;
        } else if (!luxAttente_) {
            luxAttente_ = true;
            luxDepuis_ = ms;
        } else if (ecoule(ms, luxDepuis_) >= TEMPO_LUX_MS) {
            sombre = voulu;  // confirmé pendant TEMPO_LUX_MS (3 s) : pas un simple passage d'ombre
            luxAttente_ = false;
        }
    }
    // Teinte des digits : ambre dans le noir, blanc à partir de LUX_BLANC, glissement
    // logarithmique entre les deux.
    if (sombre || lux <= haut || haut >= LUX_BLANC) {
        teinte = sombre || lux <= haut ? 0.0f : 1.0f;
    } else {
        const float w = log10f(lux / haut) / log10f(LUX_BLANC / haut);
        teinte = w > 1.0f ? 1.0f : w;
    }
}

float Coeur::alimentation(float mesure) {
    vbus = mesure;
    indicePlafond = wb::indicePlafond(vbus, indicePlafond);
    // Transition progressive : descente rapide (protéger l'alimentation), montée lente
    // (éviter les oscillations visibles).
    const float cible = (float)plafond_mA(indicePlafond);
    if (plafond > cible) {
        plafond -= 200.0f;
        if (plafond < cible) plafond = cible;
    } else {
        plafond += 25.0f;
        if (plafond > cible) plafond = cible;
    }
    return plafond;
}

// ---------- Rendu ----------

void Coeur::rendre(uint32_t ms, float dt, const Temps& t, uint16_t consignes[NB_CANAUX]) {
    EntreeScene e;
    e.heureConnue = t.connue;
    e.heureValidee = t.validee;
    e.heure = t.heure;
    e.minute = t.minute;
    e.seconde = t.secondes % 60;
    e.jourSem = t.jourSem;

    phase = Phase::Jour;
    if (t.connue) {
        const int64_t maintenant = t.absolu();
        const int32_t vert = (int32_t)config.dureeVertMin * 60;
        const Nuit n0 = nuitPour(t.jour), n1 = nuitPour(t.jour + 1);
        const int k = choisirNuit(n0, n1, maintenant, vert);
        int32_t jourMatin;
        if (k >= 0) {
            nuit = k ? n1 : n0;
            jourMatin = t.jour + k;
            phase = phaseDe(nuit, maintenant, vert);
            // Jamais de passage au vert sur une heure non validée : on reste au jaune.
            if (phase == Phase::Lever && !t.validee) phase = Phase::Reveil;
            journee = Journee();
        } else {
            const bool avant = maintenant < n0.coucher;  // seulement si le coucher est après minuit
            nuit = avant ? n0 : n1;
            jourMatin = avant ? t.jour : t.jour + 1;
            journee = journeePour(jourMatin - 1);  // la journée en cours précède cette nuit
        }
        jourMatin_ = jourMatin;
        profilPour(jourMatin, &profil);
        // Type de la journée affichée (date du jour) : choisit le jeu de couleurs. Les
        // vacances sont lues dans le calendrier même si elles ne changent pas les horaires.
        vacances = enVacances && enVacances(t.jour);
        sansEcole = vacances || !estJourEcole(jourSemaine(t.jour), config.joursEcole);
        if (typeForceJour != 0 && typeForceJour == t.jour && typeForce >= 0) {  // type imposé (v0.10.0)
            sansEcole = typeForce == 1;
            if (typeForce == 0) vacances = false;
        }
        grasseMatinee = grasseMatineeJour != 0 && grasseMatineeJour == jourMatin;
        e.maintenant = maintenant;
    }
    if (!t.connue) journee = Journee();
    enSieste = phase == Phase::Jour && journee.valide() && journee.sieste() && t.connue &&
               t.absolu() >= journee.siesteDebut && t.absolu() < journee.siesteFin;
    e.phase = phase;
    e.nuit = nuit;
    e.friseJour = config.friseJour;
    e.journeeValide = journee.valide();
    e.jourDebut = journee.debut;
    e.jourFin = journee.fin;
    e.siesteDebut = journee.siesteDebut;
    e.siesteFin = journee.siesteFin;
    e.enSieste = enSieste;
    e.sombre = sombre;
    e.teinte = teinte;

    if (tapActif_ && ecoule(ms, tapDebut_) >= DUREE_TAP_MS) tapActif_ = false;
    if (apercu_ != Apercu::Aucun && ecoule(ms, apercuDebut_) >= DUREE_APERCU_MS) apercu_ = Apercu::Aucun, apercuJeu_ = -1;
    if (annonce_ != Annonce::Aucune && ecoule(ms, annonceDebut_) >= DUREE_ANNONCE_MS) {
        annonce_ = Annonce::Aucune;
        reveiller(ms);  // l'affichage reste réveillé après l'annonce, puis redescend en fondu
    }
    e.tapActif = tapActif_;
    e.apercu = apercu_;
    e.apercuJeu = apercu_ != Apercu::Aucun ? apercuJeu_ : -1;
    e.sansEcole = sansEcole;
    e.vacances = vacances;
    e.annonce = annonce_;
    e.annonceAvance = (float)ecoule(ms, annonceDebut_) / (float)DUREE_ANNONCE_MS;
    e.annonceHeure = annonceHeure_;
    e.annonceMinute = annonceMinute_;

    heureConnue_ = t.connue;
    if (tuto_ && (!t.connue || ecoule(ms, tutoDebut_) >= DELAI_TUTO_MS)) tuto_ = 0;
    if (tuto_) appliquerTuto(e, t, (float)ecoule(ms, tutoDebut_) / 1000.0f);

    if (!tuto_ && e.annonce == Annonce::Aucune) e.message = message(ms, e.masquesMessage);
    if (maj_ && ecoule(ms, majDernier_) >= (majFin_ ? DUREE_FIN_MAJ_MS : DELAI_MAJ_MS)) maj_ = false;
    if (maj_) {
        e.maj = true;
        e.majAvance = majAvance_;
        e.majFin = majFin_;
        e.voile = 1.0f;
    }

    scene.pas(e, config.scene, dt);
    scene.consignes(consignes);
}

void Coeur::miseAJour(uint32_t ms, float avance) {
    maj_ = true;
    majFin_ = 0;
    majAvance_ = avance;
    majDernier_ = ms;
}

void Coeur::finMiseAJour(uint32_t ms, bool reussie) {
    maj_ = true;
    majFin_ = reussie ? 1 : 2;
    majDernier_ = ms;
}

// Message à montrer sur les chiffres à cet instant, s'il y en a un.
bool Coeur::message(uint32_t ms, uint8_t m[4]) {
    // « HELLO » : défile de droite à gauche, un cran toutes les 300 ms (2,7 s en tout).
    static const uint8_t HELLO[] = {0, 0, 0, 0, LETTRE_H, LETTRE_E, LETTRE_L, LETTRE_L, LETTRE_O, 0, 0, 0, 0};
    static const uint32_t CRAN_MS = 300;
    static const int NB_CRANS = 9;  // fenêtres 1 à 9 : « H » entre à droite, « O » sort à gauche
    // Remise à zéro par débranchements (v0.8.0) : « PASS » ou « rSEt » 4 s à la place de « HELLO ».
    if (messageDemarrage && helloAuDemarrage && !helloFait_) {
        if (!helloEnCours_) helloEnCours_ = true, helloDebut_ = ms;
        if (ecoule(ms, helloDebut_) < 4000) {
            static const uint8_t PASS[4] = {LETTRE_P, LETTRE_A, LETTRE_S, LETTRE_S};
            static const uint8_t RSET[4] = {LETTRE_r, LETTRE_S, LETTRE_E, LETTRE_t};
            for (int d = 0; d < 4; d++) m[d] = messageDemarrage == 2 ? RSET[d] : PASS[d];
            return true;
        }
        helloFait_ = true;
    }
    if (helloAuDemarrage && !helloFait_) {
        if (!helloEnCours_) helloEnCours_ = true, helloDebut_ = ms;
        const int cran = 1 + (int)(ecoule(ms, helloDebut_) / CRAN_MS);
        if (cran <= NB_CRANS) {
            for (int d = 0; d < 4; d++) m[d] = HELLO[cran + d];
            return true;
        }
        helloFait_ = true;
    }
    // « ConF » 2 s, puis le code du point d'accès 2 s (s'il y en a un), puis l'affichage habituel
    // 2 s, en boucle. Sans code : « ConF » 2 s sur 5 s, comme avant la v0.8.0.
    const bool code = codeAp >= 0 && codeAp <= 9999;
    if (attenteConfig || (pointAcces && code && tapActif_)) {
        const uint32_t x = ms % (code ? 6000u : 5000u);
        if (x < 2000) {
            m[0] = LETTRE_C;
            m[1] = LETTRE_o;
            m[2] = LETTRE_n;
            m[3] = LETTRE_F;
            return true;
        }
        if (code && x < 4000) {
            m[0] = SEGMENTS[(codeAp / 1000) % 10];
            m[1] = SEGMENTS[(codeAp / 100) % 10];
            m[2] = SEGMENTS[(codeAp / 10) % 10];
            m[3] = SEGMENTS[codeAp % 10];
            return true;
        }
    }
    return false;
}

}  // namespace wb
