#include "journal.h"

#include <Arduino.h>
#include <WiFi.h>
#include <lwip/sockets.h>

#include "appli.h"
#include "leds.h"

static void tacheJournal(void*) {
    int s = -1;
    char ligne[200];
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (WiFi.status() != WL_CONNECTED) continue;
        if (s < 0) {
            s = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
            if (s < 0) continue;
            int oui = 1;
            lwip_setsockopt(s, SOL_SOCKET, SO_BROADCAST, &oui, sizeof(oui));
        }
        const EtatGarde g = leds_garde();
        const int n = snprintf(ligne, sizeof ligne,
                               "t=%lu tours=%lu etape=%u trames=%lu garde=%.2f pente=%.2f lim=%.2f coupes=%lu vbus=%.2f vmin=%.2f "
                               "adc_us=%lu rssi=%d tas=%lu\n",
                               (unsigned long)millis(), (unsigned long)appli_toursBoucle(), (unsigned)appli_etapeCourante(),
                               (unsigned long)leds_trames(), g.facteur, g.pente, g.limite, (unsigned long)g.coupes, g.vbus,
                               g.vbusMin, (unsigned long)g.adcMaxUs, (int)WiFi.RSSI(), (unsigned long)ESP.getFreeHeap());
        sockaddr_in dest = {};
        dest.sin_family = AF_INET;
        dest.sin_port = htons(JOURNAL_PORT);
        dest.sin_addr.s_addr = htonl(INADDR_BROADCAST);
        lwip_sendto(s, ligne, n, 0, (sockaddr*)&dest, sizeof(dest));
    }
}

void journal_init() { xTaskCreate(tacheJournal, "journal", 4096, nullptr, 2, nullptr); }
