#include "bbh_sentry.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <algorithm>
#include <set>

#include "core/display.h"
#include "core/sd_functions.h"
#include "globals.h"
#include "modules/bbh/bbh_journal.h"
#include "modules/wifi/sniffer.h" // all_wifi_channels[]

static std::vector<bbhSentry::ChannelCensus> g_census;
static uint32_t g_chFrames = 0;
static int g_chBestRssi = -128;
static std::set<String> g_chSsids;

/****************************
**  Promiscuous rx: count frames, parse beacon/probe SSIDs
 ****************************/
static void sentryRx(void *buf, wifi_promiscuous_pkt_type_t type) {
    (void)type;
    wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t *)buf;
    g_chFrames++;
    if (pkt->rx_ctrl.rssi > g_chBestRssi) g_chBestRssi = pkt->rx_ctrl.rssi;
    const uint8_t *f = pkt->payload;
    const uint16_t fc = (uint16_t)(f[0] | ((uint16_t)f[1] << 8));
    const uint8_t ftype = (fc >> 2) & 0x3;
    if (ftype != 0) return; // management frames only
    const uint8_t subtype = (fc >> 4) & 0xF;
    if (subtype != 0x8 && subtype != 0x4 && subtype != 0x5) return; // beacon/probe req/resp
    const uint8_t toDS = (fc >> 1) & 0x1;
    const uint8_t fromDS = (fc >> 3) & 0x1;
    int off = 24 + ((toDS && fromDS) ? 6 : 0); // addr4 only when both DS bits set
    if (off + 1 >= 300) return;
    const uint8_t tag = f[off];
    const uint8_t len = f[off + 1];
    if (tag != 0 || len == 0 || len > 32 || off + 2 + len > 300) return; // SSID = tag 0
    String ssid((const char *)(f + off + 2), len);
    for (char &c : ssid) {
        if (c < 32 || c > 126) c = '_'; // sanitize non-printables
    }
    g_chSsids.insert(ssid);
}

void bbhSentry::start(uint32_t durationMs) {
    if (durationMs == 0) durationMs = 30000;
    g_census.clear();
    const int nCh = (int)sizeof(all_wifi_channels);
    const uint32_t t0 = millis();

    esp_wifi_set_promiscuous(true);
    esp_wifi_set_promiscuous_rx_cb(sentryRx);

    wifi_second_chan_t none = WIFI_SECOND_CHAN_NONE;
    Serial.printf("SENTRY start durationMs=%lu channels=%d\n", (unsigned long)durationMs, nCh);
    bbhJournal::log("sentry.start", "durationMs=" + String(durationMs));

    while ((uint32_t)(millis() - t0) < durationMs && !check(EscPress)) {
        for (int i = 0; i < nCh; i++) {
            if ((uint32_t)(millis() - t0) >= durationMs) break;
            const uint8_t ch = all_wifi_channels[i];
            g_chFrames = 0;
            g_chBestRssi = -128;
            g_chSsids.clear();
            esp_wifi_set_channel(ch, none);
            const uint32_t chT0 = millis();
            while ((uint32_t)(millis() - chT0) < 250) {
                vTaskDelay(pdMS_TO_TICKS(10));
                if (check(EscPress)) break;
            }
            ChannelCensus c;
            c.channel = ch;
            c.frames = g_chFrames;
            c.ssids.assign(g_chSsids.begin(), g_chSsids.end());
            c.bestRssi = g_chBestRssi;
            g_census.push_back(c);
            Serial.printf("SENTRY ch=%d frames=%u ssids=%u best=%d\n",
                          ch, (unsigned)c.frames, (unsigned)c.ssids.size(), c.bestRssi);
        }
    }
    esp_wifi_set_promiscuous(false);
    Serial.printf("SENTRY done channels=%u\n", (unsigned)g_census.size());
    bbhJournal::log("sentry.done",
                    "channels=" + String((unsigned)g_census.size()) +
                    " durationMs=" + String(durationMs));
}

bool bbhSentry::exportJson(const String &path) {
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return false;
    File f = fs->open(path, "w");
    if (!f) return false;
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const auto &c : g_census) {
        JsonObject o = arr.add<JsonObject>();
        o["channel"] = c.channel;
        o["frames"] = c.frames;
        o["bestRssi"] = c.bestRssi;
        JsonArray ss = o.createNestedArray("ssids");
        for (const String &s : c.ssids) ss.add(s);
    }
    serializeJson(doc, f);
    f.close();
    return true;
}

const std::vector<bbhSentry::ChannelCensus> &bbhSentry::census() { return g_census; }

/*****************
**  Duration picker menu
 *****************/
void bbhSentry::sentryMenu(void) {
    while (true) {
        std::vector<Option> localOptions = {
            {"10 seconds", []() { start(10000);  exportJson("/sentry.json"); } },
            {"30 seconds", []() { start(30000);  exportJson("/sentry.json"); } },
            {"60 seconds", []() { start(60000);  exportJson("/sentry.json"); } },
            {"Back",       []() {}                        },
        };
        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Sentry");
        if (selected == -1 || selected == (int)localOptions.size() - 1) return;
    }
}
