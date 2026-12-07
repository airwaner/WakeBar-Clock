#include "leds.h"

#include <Arduino.h>
#include <string.h>

#include "config.h"
#include "courant.h"
#include "esp_timer.h"

using namespace wb;

// Ordre des couleurs sur le fil : V, R, B (WS2812B, 5050 comme 2020).
static const uint8_t ORDRE_FIL[3] = {1, 0, 2};

static portMUX_TYPE verrou = portMUX_INITIALIZER_UNLOCKED;
static uint16_t partage[NB_CANAUX];  // consignes écrêtées, écrites par leds_ecrire()
static TaskHandle_t tache = nullptr;
static float plafondTotal = 400.0f;
static float courantLumiere = 0.0f;
static float echelle = 1.0f;
static volatile uint32_t nbTrames = 0;
static const ParamCourant paramCourant;

// Garde rapide sur VBUS (v0.7.11) : tout est écrit par la tâche des LED et seulement lu
// ailleurs (flottants de 32 bits, lectures atomiques).
static GardeVbus garde;
static LimiteurPente limiteur;          // v0.7.13 : montée du courant limitée à 500 mA/s
static volatile float facteurPente = 1.0f;
static volatile float facteurGarde = 1.0f;
static volatile float vbusRapide = 0.0f, vbusMin = 99.0f;
static volatile uint32_t adcMaxUs = 0;
static const int TRAMES_PAR_MESURE = 4;  // 4 × 2,5 ms = une mesure toutes les 10 ms

EtatGarde leds_garde() {
    return {facteurGarde, garde.limite, garde.nbCoupes, vbusRapide, vbusMin, adcMaxUs, facteurPente};
}
void leds_razVbusMin() { vbusMin = 99.0f; }

static void mesurerVbus() {
    const int64_t t0 = esp_timer_get_time();
    const uint32_t mv = analogReadMilliVolts(PIN_VBUS_SENSE) + analogReadMilliVolts(PIN_VBUS_SENSE);
    const uint32_t us = (uint32_t)(esp_timer_get_time() - t0);
    if (us > adcMaxUs) adcMaxUs = us;
    const float v = (float)mv / 2.0f / 1000.0f / RAPPORT_VBUS;
    vbusRapide = v;
    if (v < vbusMin) vbusMin = v;
    facteurGarde = garde.pas(v, TRAMES_PAR_MESURE * PERIODE_TRAME_US * 1e-6f);
}

void leds_plafond(float mA) { plafondTotal = mA; }
float leds_courantLumiere_mA() { return courantLumiere; }
float leds_echelle() { return echelle; }
uint32_t leds_trames() { return nbTrames; }

void leds_ecrire(const uint16_t consignes[NB_CANAUX]) {
    uint16_t tmp[NB_CANAUX];
    echelle = ecreter(consignes, tmp, plafondTotal, paramCourant, &courantLumiere);
    portENTER_CRITICAL(&verrou);
    memcpy(partage, tmp, sizeof(partage));
    portEXIT_CRITICAL(&verrou);
}

// Calcule les octets de la trame suivante : dithering, puis mise dans l'ordre du fil.
static void preparerTrame(uint8_t filA[NB_A * 3], uint8_t filB[NB_B * 3]) {
    static uint16_t local[NB_CANAUX];
    static uint8_t accus[NB_CANAUX];
    static bool accusPrets = false;
    if (!accusPrets) {
        // Phases décalées d'un canal à l'autre : les LED ne scintillent pas à l'unisson.
        for (int i = 0; i < NB_CANAUX; i++) accus[i] = (uint8_t)((i * 5) & 7);
        accusPrets = true;
    }
    portENTER_CRITICAL(&verrou);
    memcpy(local, partage, sizeof(local));
    portEXIT_CRITICAL(&verrou);
    // Courant de lumière de la trame après la garde, puis limiteur de montée (v0.7.13).
    uint32_t s5050 = 0, s2020 = 0;
    for (int i = 0; i < NB_LEDS; i++) {
        const uint32_t s = (uint32_t)local[i * 3] + local[i * 3 + 1] + local[i * 3 + 2];
        if (est2020(i)) s2020 += s; else s5050 += s;
    }
    const float fg = facteurGarde;
    const float kp = limiteur.pas(courantLumiere_mA(s5050, s2020, paramCourant) * fg, PERIODE_TRAME_US * 1e-6f);
    facteurPente = kp;
    const float f = fg * kp;
    if (f < 1.0f) {  // garde rapide et limiteur : même facteur sur tous les canaux, la teinte est conservée
        const uint32_t k16 = (uint32_t)(f * 65536.0f);
        for (int i = 0; i < NB_CANAUX; i++) local[i] = (uint16_t)(((uint32_t)local[i] * k16) >> 16);
    }
    for (int i = 0; i < NB_LEDS; i++) {
        uint8_t* fil = i < NB_A ? &filA[i * 3] : &filB[(i - NB_A) * 3];
        for (int c = 0; c < 3; c++) {
            const int canal = i * 3 + ORDRE_FIL[c];
            fil[c] = pasDither(local[canal], accus[canal]);
        }
    }
}

#ifndef PILOTE_LEDS_RMT
// =====================================================================================
// Pilote SPI double ligne + DMA (défaut)
//
// Le SPI2 de l'ESP32-C3 est utilisé en mode « dual output » : à chaque coup d'horloge il
// sort 2 bits, un sur chaque ligne de données. Ligne D0 = GPIO10 = chaîne A, ligne D1 =
// GPIO1 = chaîne B. Un seul transfert DMA pilote donc les deux chaînes en parallèle,
// sans aucune interruption pendant la trame : le Wi-Fi ne peut pas la perturber.
//
// Horloge 3,2 MHz : 1 coup = 312,5 ns, 4 coups par bit WS2812 (1,25 µs).
//   bit 0 = 1000 (haut 312 ns)      bit 1 = 1100 (haut 625 ns)
// L'horloge elle-même ne sort sur aucune broche.
// =====================================================================================
#include "driver/gpio.h"
#include "driver/spi_master.h"

static const int TETE = 4;                              // octets à zéro avant les données
static const int QUEUE = 8;                             // octets à zéro après
static const int TAILLE = TETE + NB_B * 3 * 8 + QUEUE;  // 1 octet de couleur = 8 octets SPI
static spi_device_handle_t spi;
static uint8_t* tampon;
static uint32_t table[16];  // 4 bits WS2812 → 16 coups d'horloge sur la ligne D0

const char* leds_pilote() { return "SPI"; }

static void preparerTable() {
    for (int n = 0; n < 16; n++) {
        uint32_t mot = 0;
        for (int b = 0; b < 4; b++) {
            const bool un = n & (8 >> b);
            const uint32_t coups = un ? 0xC : 0x8;  // 1100 ou 1000, premier coup à gauche
            for (int k = 0; k < 4; k++) {
                if (coups & (8 >> k)) {
                    const int coup = b * 4 + k;      // 0 = premier coup émis
                    mot |= 1u << ((15 - coup) * 2);  // paire de bits du coup, bit de poids faible = D0
                }
            }
        }
        table[n] = mot;
    }
}

static inline void ecrireMot(uint8_t* p, uint32_t mot) {
    p[0] = (uint8_t)(mot >> 24);
    p[1] = (uint8_t)(mot >> 16);
    p[2] = (uint8_t)(mot >> 8);
    p[3] = (uint8_t)mot;
}

static void pilote_init() {
    preparerTable();
    tampon = (uint8_t*)heap_caps_calloc(1, TAILLE, MALLOC_CAP_DMA);

    spi_bus_config_t bus = {};
    bus.mosi_io_num = PIN_LED_A;  // D0
    bus.miso_io_num = PIN_LED_B;  // D1
    bus.sclk_io_num = -1;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = TAILLE;
    bus.flags = SPICOMMON_BUSFLAG_MASTER | SPICOMMON_BUSFLAG_DUAL;
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));

    spi_device_interface_config_t dev = {};
    dev.clock_speed_hz = 3200000;
    dev.mode = 0;
    dev.spics_io_num = -1;
    dev.queue_size = 1;
    dev.flags = SPI_DEVICE_HALFDUPLEX;
    ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &spi));

    // Entre deux trames, le contrôleur SPI peut relâcher les lignes : un tirage à la masse
    // garantit le niveau bas (= « reset » WS2812) à l'entrée du buffer U4.
    gpio_set_pull_mode((gpio_num_t)PIN_LED_A, GPIO_PULLDOWN_ONLY);
    gpio_set_pull_mode((gpio_num_t)PIN_LED_B, GPIO_PULLDOWN_ONLY);
}

static void pilote_envoyer(const uint8_t filA[NB_A * 3], const uint8_t filB[NB_B * 3]) {
    uint8_t* p = tampon + TETE;
    for (int i = 0; i < NB_B * 3; i++) {
        const uint8_t b = filB[i];
        uint32_t haut = table[b >> 4] << 1, bas = table[b & 15] << 1;  // ligne D1
        if (i < NB_A * 3) {                                            // ligne D0 ; ensuite elle reste basse
            const uint8_t a = filA[i];
            haut |= table[a >> 4];
            bas |= table[a & 15];
        }
        ecrireMot(p, haut);
        ecrireMot(p + 4, bas);
        p += 8;
    }
    spi_transaction_t t = {};
    t.flags = SPI_TRANS_MODE_DIO;
    t.length = TAILLE * 8;
    t.tx_buffer = tampon;
    spi_device_transmit(spi, &t);  // bloque la tâche (pas le processeur) jusqu'à la fin du transfert
}

#else
// =====================================================================================
// Pilote RMT (repli) : un canal RMT par chaîne. Plus classique, mais chaque trame dépend
// d'interruptions de remplissage : une écriture en flash ou une pointe d'activité Wi-Fi
// peut produire un scintillement ponctuel.
// =====================================================================================
#include "driver/rmt.h"

// Horloge RMT : 80 MHz / 2 = 40 MHz, 1 pas = 25 ns.
static const rmt_item32_t SYMBOLE_0 = {{{14, 1, 36, 0}}};  // haut 350 ns, bas 900 ns
static const rmt_item32_t SYMBOLE_1 = {{{28, 1, 22, 0}}};  // haut 700 ns, bas 550 ns

const char* leds_pilote() { return "RMT"; }

static void IRAM_ATTR traduire(const void* src, rmt_item32_t* dest, size_t tailleSrc, size_t nbVoulus,
                               size_t* tailleTraduite, size_t* nbItems) {
    const uint8_t* octets = (const uint8_t*)src;
    size_t n = 0, items = 0;
    while (n < tailleSrc && items + 8 <= nbVoulus) {
        for (int b = 7; b >= 0; b--) dest[items++] = (octets[n] >> b) & 1 ? SYMBOLE_1 : SYMBOLE_0;
        n++;
    }
    *tailleTraduite = n;
    *nbItems = items;
}

static void canal_init(rmt_channel_t canal, int broche) {
    rmt_config_t c = RMT_DEFAULT_CONFIG_TX((gpio_num_t)broche, canal);
    c.clk_div = 2;
    ESP_ERROR_CHECK(rmt_config(&c));
    ESP_ERROR_CHECK(rmt_driver_install(canal, 0, 0));
    ESP_ERROR_CHECK(rmt_translator_init(canal, traduire));
}

static void pilote_init() {
    canal_init(RMT_CHANNEL_0, PIN_LED_A);
    canal_init(RMT_CHANNEL_1, PIN_LED_B);
}

static void pilote_envoyer(const uint8_t filA[NB_A * 3], const uint8_t filB[NB_B * 3]) {
    rmt_write_sample(RMT_CHANNEL_0, filA, NB_A * 3, false);
    rmt_write_sample(RMT_CHANNEL_1, filB, NB_B * 3, true);
    rmt_wait_tx_done(RMT_CHANNEL_0, pdMS_TO_TICKS(10));
}
#endif

static void surTop(void*) { xTaskNotifyGive(tache); }

static void tacheLeds(void*) {
    static uint8_t filA[NB_A * 3], filB[NB_B * 3];
    int compteur = 0;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (++compteur >= TRAMES_PAR_MESURE) {
            compteur = 0;
            mesurerVbus();
        }
        preparerTrame(filA, filB);
        pilote_envoyer(filA, filB);
        nbTrames++;
    }
}

void leds_init() {
    memset(partage, 0, sizeof(partage));
    pilote_init();
    xTaskCreate(tacheLeds, "leds", 4096, nullptr, 10, &tache);
    esp_timer_create_args_t args = {};
    args.callback = surTop;
    args.name = "leds";
    esp_timer_handle_t minuterie;
    ESP_ERROR_CHECK(esp_timer_create(&args, &minuterie));
    ESP_ERROR_CHECK(esp_timer_start_periodic(minuterie, PERIODE_TRAME_US));
}
