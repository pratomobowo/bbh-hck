#include "bbh_sentry.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_heap_caps.h>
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

// ---- P2 wave 1: pcap-ng ring buffer (2MB SPIRAM attempt, 64KB heap fallback) ----
#define PCAP_SNAPLEN 512
struct PcapSlot {
    uint32_t tsUs; // rx timestamp (us)
    uint8_t ch;    // channel the frame was heard on
    uint16_t len;  // captured length (<= PCAP_SNAPLEN)
    uint8_t data[PCAP_SNAPLEN];
};
static PcapSlot *g_ring = nullptr;
static uint32_t g_ringCap = 0;
static volatile uint32_t g_ringHead = 0; // next write slot
static uint32_t g_ringCount = 0;         // occupancy
static volatile uint32_t g_ringDropped = 0;
static uint8_t g_pcapCh = 1; // current hop channel (set by start())

static void ringInit() {
    if (g_ring) {
        heap_caps_free(g_ring);
        g_ring = nullptr;
    }
    const size_t want = (size_t)2 * 1024 * 1024;
    const size_t slot = sizeof(PcapSlot);
    g_ringCap = (uint32_t)(want / slot);
    g_ring = (PcapSlot *)heap_caps_malloc(g_ringCap * slot, MALLOC_CAP_8BIT | MALLOC_CAP_SPIRAM);
    const bool spiram = (g_ring != nullptr);
    if (!g_ring) g_ring = (PcapSlot *)heap_caps_malloc(g_ringCap * slot, MALLOC_CAP_8BIT);
    if (!g_ring) {
        g_ringCap = 0;
        Serial.println("SENTRY ring: no memory — pcap disabled");
        return;
    }
    g_ringHead = 0;
    g_ringCount = 0;
    g_ringDropped = 0;
    Serial.printf("SENTRY ring cap=%u %s\n", (unsigned)g_ringCap, spiram ? "SPIRAM" : "heap");
}

static void ringPush(const wifi_promiscuous_pkt_t *pkt) {
    if (!g_ring) return;
    PcapSlot &s = g_ring[g_ringHead];
    s.tsUs = (uint32_t)pkt->rx_ctrl.timestamp;
    s.ch = g_pcapCh;
    const uint32_t sigLen = pkt->rx_ctrl.sig_len;
    s.len = (uint16_t)(sigLen > PCAP_SNAPLEN ? PCAP_SNAPLEN : sigLen);
    memcpy(s.data, pkt->payload, s.len);
    g_ringHead = (g_ringHead + 1) % g_ringCap;
    if (g_ringCount < g_ringCap) g_ringCount++;
    else g_ringDropped = g_ringDropped + 1;
}

/****************************
**  Promiscuous rx: count frames, parse beacon/probe SSIDs
 ****************************/
static void sentryRx(void *buf, wifi_promiscuous_pkt_type_t type) {
    (void)type;
    wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t *)buf;
    ringPush(pkt); // P2: raw frame into the pcap ring (all types)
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
    ringInit();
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
            g_pcapCh = ch;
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
            {"10 seconds", []() { start(10000);  exportJson("/sentry.json");  exportPcapNg("/sentry.pcapng"); } },
            {"30 seconds", []() { start(30000);  exportJson("/sentry.json");  exportPcapNg("/sentry.pcapng"); } },
            {"60 seconds", []() { start(60000);  exportJson("/sentry.json");  exportPcapNg("/sentry.pcapng"); } },
            {"Back",       []() {}                        },
        };
        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Sentry");
        if (selected == -1 || selected == (int)localOptions.size() - 1) return;
    }
}

uint32_t bbhSentry::pcapFrames() { return g_ringCount; }
uint32_t bbhSentry::pcapDropped() { return g_ringDropped; }

bool bbhSentry::exportPcapNg(const String &path) {
    if (!g_ring || g_ringCount == 0) {
        Serial.println("SENTRY pcap: ring empty — run sentry first");
        return false;
    }
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return false;
    File f = fs->open(path, "w");
    if (!f) return false;

    // Ring walk: oldest first. When full, head points at the oldest slot.
    const uint32_t start = (g_ringCount < g_ringCap) ? 0 : g_ringHead;
    std::vector<uint8_t> chans;
    for (uint32_t i = 0; i < g_ringCount; i++) {
        const PcapSlot &s = g_ring[(start + i) % g_ringCap];
        bool seen = false;
        for (uint8_t c : chans) if (c == s.ch) { seen = true; break; }
        if (!seen) chans.push_back(s.ch);
    }

    auto w16 = [&](uint16_t v) { f.write((const uint8_t *)&v, 2); };
    auto w32 = [&](uint32_t v) { f.write((const uint8_t *)&v, 4); };
    auto w64 = [&](uint64_t v) { f.write((const uint8_t *)&v, 8); };

    // Section Header Block (28B): magic, v1.0, unknown section length, endofopt.
    w32(0x0A0D0D0A); w32(28); w32(0x1A2B3C4D); w16(1); w16(0);
    w64(0xFFFFFFFFFFFFFFFFULL); w32(0);

    // One Interface Description Block per channel: DLT 105 (802.11), snaplen 512,
    // if_tsprec=6 (us). Readers ignore unknown option codes — harmless.
    const uint8_t tsprecOpt[8] = {9, 0, 1, 0, 6, 0, 0, 0};
    for (size_t ci = 0; ci < chans.size(); ci++) {
        w32(1); w32(28); w16(105); w16(0); w32(PCAP_SNAPLEN);
        f.write(tsprecOpt, 8);
        w32(0); // endofopt
    }

    // Packet Blocks.
    for (uint32_t i = 0; i < g_ringCount; i++) {
        const PcapSlot &s = g_ring[(start + i) % g_ringCap];
        uint32_t ifId = 0;
        for (size_t ci = 0; ci < chans.size(); ci++) {
            if (chans[ci] == s.ch) { ifId = (uint32_t)ci; break; }
        }
        const uint32_t capLen = s.len;
        const uint32_t pad = (4 - (capLen & 3)) & 3;
        w32(6); w32(28 + capLen + pad); w32(ifId);
        w32(0); w32(s.tsUs);       // ts = us since capture start (hi/lo)
        w32(capLen); w32(capLen);  // cap_len = orig_len (snaplen-truncated)
        f.write(s.data, capLen);
        if (pad) { const uint8_t z[3] = {0, 0, 0}; f.write(z, pad); }
    }
    f.flush();
    f.close();
    Serial.printf("SENTRY pcap %s %u %u\n", path.c_str(), (unsigned)g_ringCount, (unsigned)g_ringDropped);
    bbhJournal::log("sentry.pcap",
                    path + " frames=" + String((unsigned)g_ringCount) +
                        " dropped=" + String((unsigned)g_ringDropped));
    return true;
}
