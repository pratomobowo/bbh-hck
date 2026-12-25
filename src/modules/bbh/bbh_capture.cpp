#include "bbh_capture.h"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <algorithm>

#include "core/sd_functions.h"
#include "globals.h"
#include "modules/bbh/bbh_journal.h"
#include "modules/wifi/wifi_atks.h"

#define CAPTURE_DIR "/BrucePCAP/handshakes"
#define CAPTURES_JSON "/captures.json"

static std::vector<bbhCapture::CaptureRecord> g_records;

static void listDirNames(FS *fs, const String &dir, std::vector<String> &out) {
    File d = fs->open(dir);
    if (!d || !d.isDirectory()) return;
    bool isDir = false;
    d.rewindDirectory();
    String name = d.getNextFileName(&isDir);
    while (name.length() > 0) {
        if (!isDir) out.push_back(name);
        name = d.getNextFileName(&isDir);
    }
    d.close();
}

bool bbhCapture::loadRecords() {
    g_records.clear();
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return false;
    File f = fs->open(CAPTURES_JSON);
    if (!f) return false;
    JsonDocument doc;
    if (deserializeJson(doc, f)) { f.close(); return false; }
    f.close();
    const JsonArray arr = doc["records"].as<JsonArray>();
    for (JsonObject o : arr) {
        CaptureRecord r;
        r.path = o["path"].as<String>();
        r.ssid = o["ssid"].as<String>();
        r.bssid = o["bssid"].as<String>();
        r.status = o["status"].as<String>();
        r.channel = o["channel"] | 0;
        r.tsMs = o["tsMs"] | 0u;
        g_records.push_back(r);
    }
    return true;
}

bool bbhCapture::saveRecords() {
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return false;
    File f = fs->open(CAPTURES_JSON, "w");
    if (!f) return false;
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const auto &r : g_records) {
        JsonObject o = arr.add<JsonObject>();
        o["path"] = r.path;
        o["ssid"] = r.ssid;
        o["bssid"] = r.bssid;
        o["status"] = r.status;
        o["channel"] = r.channel;
        o["tsMs"] = r.tsMs;
    }
    serializeJson(doc, f);
    f.close();
    return true;
}

const std::vector<bbhCapture::CaptureRecord> &bbhCapture::records() { return g_records; }

void bbhCapture::clearRecords() { g_records.clear(); }

void bbhCapture::listToSerial() {
    Serial.printf("CAPTURE list (%u)\n", (unsigned)g_records.size());
    for (const auto &r : g_records) {
        Serial.printf("CAPTURE rec\t%s\t%s\t%s\tch%d\t%s\t%lu\n",
                      r.path.c_str(), r.ssid.c_str(), r.bssid.c_str(),
                      r.channel, r.status.c_str(), (unsigned long)r.tsMs);
    }
}

/************************
**  watchTop: scan -> top-n by RSSI -> capture_handshake each -> record
 ************************/
bool bbhCapture::watchTop(int n) {
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return false;

    struct T { String ssid, bssid; uint8_t ch; int rssi; };
    std::vector<T> ts;
    const int found = WiFi.scanNetworks(false, false);
    for (int i = 0; i < found; i++) {
        ts.push_back({WiFi.SSID(i), WiFi.BSSIDstr(i), (uint8_t)WiFi.channel(i), WiFi.RSSI(i)});
    }
    WiFi.scanDelete();
    std::sort(ts.begin(), ts.end(), [](const T &a, const T &b) { return a.rssi > b.rssi; });

    loadRecords(); // merge into existing records
    const int limit = n > 0 ? std::min(n, (int)ts.size()) : (int)ts.size();
    int done = 0;
    for (int i = 0; i < limit; i++) {
        const T &t = ts[i];
        std::vector<String> before, after;
        listDirNames(fs, CAPTURE_DIR, before);
        Serial.printf("[CAPTURE] target %s (%s ch%d)\n", t.ssid.c_str(), t.bssid.c_str(), t.ch);
        capture_handshake(t.ssid, t.bssid, t.ch); // blocking; ESC cancels
        listDirNames(fs, CAPTURE_DIR, after);
        String newest;
        for (const String &a : after) {
            bool seen = false;
            for (const String &b : before) if (b == a) { seen = true; break; }
            if (!seen) newest = a; // last new file wins
        }
        CaptureRecord r;
        r.ssid = t.ssid;
        r.bssid = t.bssid;
        r.channel = t.ch;
        r.tsMs = millis();
        r.status = newest.length() ? "pending" : "failed";
        r.path = newest.length() ? String(CAPTURE_DIR) + "/" + newest : String("(no new file)");
        g_records.push_back(r);
        Serial.printf("CAPTURE saved %s handshake %s\n", r.path.c_str(), t.ssid.c_str());
        bbhJournal::log("capture.saved", r.path + " " + r.ssid);
        done++;
        if (check(EscPress)) break;
    }
    saveRecords();
    return done > 0;
}
