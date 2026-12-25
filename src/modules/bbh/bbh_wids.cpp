#include "bbh_wids.h"

#include <ArduinoJson.h>
#include <WiFi.h>

#include "core/sd_functions.h"
#include "modules/bbh/bbh_journal.h"
#include "modules/bbh/bbh_karma.h"

#define WIDS_MAX 64

static std::vector<WidsRecord> g_records;

// Best-effort OUI table (3-byte prefix). Unknown -> "".
static const char *kOui[][2] = {
    {"24:0A:C4", "Espressif"}, {"84:CC:A8", "Espressif"}, {"24:6F:28", "Espressif"},
    {"24:62:8C", "Espressif"},
    {"DC:A6:32", "RaspberryPi"}, {"E4:5F:01", "RaspberryPi"}, {"D8:3A:DD", "RaspberryPi"},
    {"A4:83:E7", "Apple"}, {"F0:18:98", "Apple"}, {"3C:22:FB", "Apple"},
    {"F0:DB:E2", "Sony"}, {"AC:72:89", "Intel"}, {"40:45:FA", "Intel"},
    {"EC:9E:11", "Samsung"}, {"00:1A:11", "Google"},
};

static String ouiLookup(const String &mac) {
    if (mac.length() < 8) return "";
    const String pref = mac.substring(0, 8);
    for (const auto &e : kOui) {
        if (pref.equalsIgnoreCase(e[0])) return e[1];
    }
    return "";
}

static WidsRecord *findByMac(const String &mac) {
    for (auto &r : g_records) {
        if (r.mac.equalsIgnoreCase(mac)) return &r;
    }
    return nullptr;
}

static void evictIfNeeded() {
    if (g_records.size() < WIDS_MAX) return;
    size_t worst = 0;
    for (size_t i = 1; i < g_records.size(); i++) {
        if (g_records[i].count < g_records[worst].count) worst = i;
    }
    g_records.erase(g_records.begin() + worst);
}

void bbhWids::ingestAp(const String &mac, const String &ssid, uint8_t channel, int rssi) {
    WidsRecord *r = findByMac(mac);
    if (r) {
        r->count++;
        r->lastSeenMs = millis();
        r->rssi = rssi;
        r->channel = channel;
        if (ssid.length()) r->ssid = ssid;
        return;
    }
    evictIfNeeded();
    WidsRecord nr;
    nr.mac = mac;
    nr.ssid = ssid;
    nr.type = "ap";
    nr.vendor = ouiLookup(mac);
    nr.channel = channel;
    nr.rssi = rssi;
    nr.count = 1;
    nr.firstSeenMs = nr.lastSeenMs = millis();
    g_records.push_back(nr);
}

void bbhWids::ingestScan() {
    const int n = WiFi.scanNetworks(false, false);
    for (int i = 0; i < n; i++) {
        ingestAp(WiFi.BSSIDstr(i), WiFi.SSID(i), (uint8_t)WiFi.channel(i), WiFi.RSSI(i));
    }
    WiFi.scanDelete();
    Serial.printf("WIDS scan: %d APs\n", n);
}

void bbhWids::ingestProbe(const String &mac, const String &ssid) {
    WidsRecord *r = findByMac(mac);
    if (r) {
        r->count++;
        r->lastSeenMs = millis();
        if (ssid.length() && !r->ssid.length()) r->ssid = ssid;
        return;
    }
    evictIfNeeded();
    WidsRecord nr;
    nr.mac = mac;
    nr.ssid = ssid;
    nr.type = "probe";
    nr.vendor = ouiLookup(mac);
    nr.count = 1;
    nr.firstSeenMs = nr.lastSeenMs = millis();
    g_records.push_back(nr);
}

const std::vector<WidsRecord> &bbhWids::records() { return g_records; }

void bbhWids::clear() { g_records.clear(); }

size_t bbhWids::dumpTo(const String &path) {
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return 0;
    File f = fs->open(path, "w");
    if (!f) return 0;
    JsonDocument doc;
    JsonObject root = doc.to<JsonObject>();
    root["count"] = (int)g_records.size();
    root["generatedMs"] = (unsigned long)millis();
    JsonArray arr = root.createNestedArray("records");
    for (const auto &r : g_records) {
        JsonObject o = arr.add<JsonObject>();
        o["mac"] = r.mac;
        o["ssid"] = r.ssid;
        o["type"] = r.type;
        o["vendor"] = r.vendor;
        o["channel"] = r.channel;
        o["rssi"] = r.rssi;
        o["count"] = r.count;
        o["firstSeenMs"] = r.firstSeenMs;
        o["lastSeenMs"] = r.lastSeenMs;
        o["known"] = bbhKarma::isKnown(r.ssid);
    }
    serializeJson(doc, f);
    f.close();
    bbhJournal::log("wids.dump", path + " n=" + String((unsigned)g_records.size()));
    return g_records.size();
}

bool bbhWids::isEvilTwin(const WidsRecord &r) {
    if (!r.ssid.length()) return false;
    for (const auto &o : g_records) {
        if (!o.mac.equalsIgnoreCase(r.mac) && o.ssid.equalsIgnoreCase(r.ssid)) return true;
    }
    return false;
}

void bbhWids::printFeed() {
    Serial.printf("WIDS count=%u\n", (unsigned)g_records.size());
    for (const auto &r : g_records) {
        // Spec line (BBH-FEATURES F2): WIDS dev\t<mac>\t<oui>\t<rssi>\t<count>\t<type>
        Serial.printf("WIDS dev\t%s\t%s\t%d\t%lu\t%s\n",
                      r.mac.c_str(), r.vendor.c_str(), r.rssi,
                      (unsigned long)r.count, r.type.c_str());
        // Detail extension line (evil-twin/known flags + ssid + channel)
        String flags;
        if (isEvilTwin(r)) flags += "evil-twin?";
        if (bbhKarma::isKnown(r.ssid)) {
            if (flags.length()) flags += ",";
            flags += "known";
        }
        Serial.printf("WIDS det\t%s\t%s\tch%d\t%s\n",
                      r.mac.c_str(), r.ssid.c_str(), r.channel, flags.c_str());
    }
}
