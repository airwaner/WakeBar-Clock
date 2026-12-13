#include "mqtt.h"

#include <WiFi.h>
#include <mqtt_client.h>

#include "appli.h"
#include "config.h"
#include "reglages.h"
#include "reseau.h"

using namespace wb;

// Sujets (v0.9.0) :
//   wakebar/<nom>/dispo   « online » / « offline » (testament : « offline » si le réveil disparaît)
//   wakebar/<nom>/etat    {"lux":3.2,"ambiance":"sombre","phase":"Dodo","rssi":-61}, retenu
//   homeassistant/sensor/<id>/<capteur>/config   découverte, retenue ; <id> = wakebar_<MAC>,
//   stable même si le nom change (les entités de Home Assistant restent les mêmes).
// Commandes (v0.10.0), sans retour visuel sur le réveil :
//   wakebar/<nom>/cmd/grasse_matinee  ON / OFF      grasse matinée du prochain matin
//   wakebar/<nom>/cmd/type_demain     Automatique / École / Sans école   type du prochain matin
//   wakebar/<nom>/cmd/sieste          ON / OFF      sieste aujourd'hui (OFF = supprimée)
// Le message arrive dans la tâche MQTT ; il passe par une file vers la boucle principale,
// seule à toucher au cœur.
static const uint32_t PERIODE_ETAT_MS = 60000;  // état republié au moins une fois par minute
static const uint32_t ECART_MIN_MS = 2000;      // et au plus toutes les 2 s sur variation du lux

static esp_mqtt_client_handle_t client = nullptr;
static volatile bool connecte = false, aAnnoncer = false;  // écrits par la tâche MQTT
static String signature;   // réglages avec lesquels le client tourne
static String id, base, sujetDispo, sujetEtat;
static String hote, util, mdp, idClient;  // gardés en vie pendant toute la vie du client
static uint32_t dernierEnvoiMs = 0;
static float luxPublie = -1.0f;
static String ambiancePubliee, phasePubliee, forcagesPublies;
static String sujetCmd;   // wakebar/<nom>/cmd/
struct Commande {
    char objet[20];
    char valeur[24];
};
static QueueHandle_t file = nullptr;

static void surEvenement(void*, esp_event_base_t, int32_t evenement, void* donnees) {
    if (evenement == MQTT_EVENT_CONNECTED) {
        connecte = true;
        aAnnoncer = true;
    } else if (evenement == MQTT_EVENT_DISCONNECTED) {
        connecte = false;
    } else if (evenement == MQTT_EVENT_DATA && file) {
        const esp_mqtt_event_handle_t e = (esp_mqtt_event_handle_t)donnees;
        // Un message retenu n'est pas une commande (il pourrait dater de plusieurs jours).
        if (e->retain || e->current_data_offset != 0) return;
        const int n = (int)sujetCmd.length();
        if (e->topic_len <= n || e->topic_len - n >= (int)sizeof(Commande::objet)) return;
        if (strncmp(e->topic, sujetCmd.c_str(), n) != 0 || e->data_len >= (int)sizeof(Commande::valeur)) return;
        Commande c = {};
        memcpy(c.objet, e->topic + n, e->topic_len - n);
        memcpy(c.valeur, e->data, e->data_len);
        xQueueSend(file, &c, 0);  // file pleine : la commande est perdue, Home Assistant la renverra
    }
}

static String jsonTexte(const char* s) {
    String r = "\"";
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') r += '\\';
        if ((unsigned char)*s >= 0x20) r += *s;
    }
    return r + "\"";
}

static String signatureReglages() {
    const Reglages& r = reglages;
    if (!r.mqttActif || !r.mqttHote[0]) return "";
    return String(r.mqttHote) + '\n' + r.mqttPort + '\n' + r.mqttUtil + '\n' + r.mqttMdp + '\n' + r.nom;
}

static void deposer(const String& sujet, const String& message, int qos, bool retenu) {
    esp_mqtt_client_enqueue(client, sujet.c_str(), message.c_str(), (int)message.length(), qos, retenu ? 1 : 0, true);
}

static void arreter() {
    if (!client) return;
    if (connecte) esp_mqtt_client_publish(client, sujetDispo.c_str(), "offline", 0, 1, 1);
    esp_mqtt_client_stop(client);
    esp_mqtt_client_destroy(client);
    client = nullptr;
    connecte = aAnnoncer = false;
    signature = "";
}

static void demarrer(const String& sig) {
    uint8_t mac[6];
    WiFi.macAddress(mac);
    char b[24];
    snprintf(b, sizeof(b), "wakebar_%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    id = b;
    idClient = id;
    base = String("wakebar/") + reglages.nom;
    sujetDispo = base + "/dispo";
    sujetEtat = base + "/etat";
    sujetCmd = base + "/cmd/";
    if (!file) file = xQueueCreate(4, sizeof(Commande));
    hote = reglages.mqttHote;
    util = reglages.mqttUtil;
    mdp = reglages.mqttMdp;

    esp_mqtt_client_config_t c = {};
    c.host = hote.c_str();
    c.port = reglages.mqttPort;
    c.transport = MQTT_TRANSPORT_OVER_TCP;
    c.client_id = idClient.c_str();
    if (util.length()) c.username = util.c_str();
    if (mdp.length()) c.password = mdp.c_str();
    c.lwt_topic = sujetDispo.c_str();
    c.lwt_msg = "offline";
    c.lwt_qos = 1;
    c.lwt_retain = 1;
    c.keepalive = 60;
    c.network_timeout_ms = 3000;     // borne aussi l'arrêt du client (changement de réglage)
    c.reconnect_timeout_ms = 15000;  // serveur absent : un essai toutes les 15 s, dans la tâche MQTT
    c.buffer_size = 1536;            // messages de découverte : 600 octets environ
    client = esp_mqtt_client_init(&c);
    if (!client) return;
    esp_mqtt_client_register_event(client, MQTT_EVENT_ANY, surEvenement, nullptr);
    if (esp_mqtt_client_start(client) != ESP_OK) {
        esp_mqtt_client_destroy(client);
        client = nullptr;
        return;
    }
    signature = sig;
}

// Une entité pour la découverte de Home Assistant. suite : champs propres à l'entité.
static void annoncerEntite(const char* type, const char* objet, const char* nom, const char* gabarit, const String& suite) {
    String j = "{\"name\":" + jsonTexte(nom);
    j += ",\"unique_id\":\"" + id + "_" + objet + "\"";
    j += ",\"has_entity_name\":true";
    j += ",\"state_topic\":\"" + sujetEtat + "\"";
    j += ",\"value_template\":\"{{ value_json." + String(gabarit) + " }}\"";
    j += ",\"availability_topic\":\"" + sujetDispo + "\"";
    j += suite;
    j += ",\"device\":{\"identifiers\":[\"" + id + "\"],\"name\":" + jsonTexte(reglages.nom);
    j += ",\"model\":\"WakeBar Clock\",\"manufacturer\":\"WakeBar\",\"sw_version\":\"" VERSION_FIRMWARE "\"";
    j += ",\"configuration_url\":\"http://" + reseau_ip() + "/\"}}";
    deposer(String("homeassistant/") + type + "/" + id + "/" + objet + "/config", j, 1, true);
}

static void annoncerCapteur(const char* objet, const char* nom, const char* gabarit, const String& suite) {
    annoncerEntite("sensor", objet, nom, gabarit, suite);
}

static String commande(const char* objet) { return ",\"command_topic\":\"" + sujetCmd + objet + "\""; }

static void annoncer() {
    annoncerCapteur("lux", "Luminosité", "lux",
                    ",\"unit_of_measurement\":\"lx\",\"device_class\":\"illuminance\",\"state_class\":\"measurement\"");
    annoncerCapteur("ambiance", "Ambiance", "ambiance",
                    ",\"device_class\":\"enum\",\"options\":[\"sombre\",\"éclairée\"],\"icon\":\"mdi:theme-light-dark\"");
    annoncerCapteur("phase", "Phase", "phase",
                    ",\"device_class\":\"enum\",\"options\":[\"Dodo\",\"Peut se réveiller\",\"Peut se lever\",\"Journée\",\"Sieste\"]"
                    ",\"icon\":\"mdi:weather-night\"");
    annoncerCapteur("rssi", "Signal Wi-Fi", "rssi",
                    ",\"unit_of_measurement\":\"dBm\",\"device_class\":\"signal_strength\",\"state_class\":\"measurement\""
                    ",\"entity_category\":\"diagnostic\"");
    annoncerEntite("switch", "grasse_matinee", "Grasse matinée demain", "grasse_matinee",
                   commande("grasse_matinee") + ",\"icon\":\"mdi:sleep\"");
    annoncerEntite("select", "type_demain", "Type de journée demain", "type_demain",
                   commande("type_demain") + ",\"options\":[\"Automatique\",\"École\",\"Sans école\"],\"icon\":\"mdi:calendar-today\"");
    annoncerEntite("switch", "sieste", "Sieste aujourd'hui", "sieste",
                   commande("sieste") + ",\"icon\":\"mdi:bed-clock\"");
    deposer(sujetDispo, "online", 1, true);
    esp_mqtt_client_subscribe(client, (sujetCmd + "#").c_str(), 1);
}

// Exécute les commandes reçues (boucle principale). Vrai si l'une a été traitée.
static bool executerCommandes() {
    Commande c;
    bool fait = false;
    while (file && xQueueReceive(file, &c, 0) == pdTRUE) {
        const String o = c.objet, v = c.valeur;
        if (o == "grasse_matinee") appli_grasseMatinee(v == "ON");
        else if (o == "sieste") appli_siesteVoulue(v == "ON");
        else if (o == "type_demain") appli_typeProchainMatin(v == "École" ? 0 : v == "Sans école" ? 1 : -1);
        else continue;
        fait = true;
    }
    return fait;
}

// Mêmes mots que la page de réglage.
static const char* nomPhase() {
    if (etat.enSieste) return "Sieste";
    switch (etat.phase) {
        case Phase::Dodo: return "Dodo";
        case Phase::Reveil: return "Peut se réveiller";
        case Phase::Lever: return "Peut se lever";
        default: return "Journée";
    }
}

static void publierEtat(uint32_t ms, bool force) {
    const String ambiance = etat.sombre ? "sombre" : "éclairée";
    static const char* const TYPES[2] = {"École", "Sans école"};
    String forcages = String(",\"grasse_matinee\":\"") + (etat.grasseMatineeProchain ? "ON" : "OFF") +
                      "\",\"type_demain\":\"" + (etat.typeForce < 0 ? "Automatique" : TYPES[etat.typeForce & 1]) +
                      "\",\"sieste\":\"" + (etat.siesteAujourdhui ? "ON" : "OFF") + "\"";
    const String phase = nomPhase();
    const float ecartLux = fabsf(etat.lux - luxPublie);
    const bool luxChange = luxPublie < 0.0f || ecartLux >= fmaxf(0.5f, 0.15f * luxPublie);
    const bool attendu = (int32_t)(ms - dernierEnvoiMs) >= (int32_t)PERIODE_ETAT_MS;
    const bool bascule = ambiance != ambiancePubliee || phase != phasePubliee || forcages != forcagesPublies;
    const bool variation = luxChange && (int32_t)(ms - dernierEnvoiMs) >= (int32_t)ECART_MIN_MS;
    if (!force && !attendu && !bascule && !variation) return;
    String j = "{\"lux\":";
    j += etat.luxOk ? String(etat.lux, 1) : String("null");
    j += ",\"ambiance\":\"" + ambiance + "\",\"phase\":\"" + phase + "\",\"rssi\":" + WiFi.RSSI() + forcages + "}";
    deposer(sujetEtat, j, 0, true);
    dernierEnvoiMs = ms;
    luxPublie = etat.lux;
    ambiancePubliee = ambiance;
    phasePubliee = phase;
    forcagesPublies = forcages;
}

void mqtt_boucle() {
    const String sig = signatureReglages();
    if (client && sig != signature) arreter();  // désactivé ou réglages changés
    if (!client && sig.length() && reseau_connecte()) demarrer(sig);
    if (!client || !connecte) return;
    const uint32_t ms = millis();
    const bool force = aAnnoncer;
    if (aAnnoncer) {
        aAnnoncer = false;
        annoncer();
    }
    executerCommandes();  // l'état republié tient compte de la commande au tour suivant (après rendu)
    publierEtat(ms, force);
}

const char* mqtt_etat() {
    if (!reglages.mqttActif) return "desactive";
    if (!reglages.mqttHote[0]) return "sans serveur";
    if (!client) return "attente wifi";
    return connecte ? "connecte" : "connexion";
}
