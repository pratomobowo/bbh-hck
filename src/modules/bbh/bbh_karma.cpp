#include "bbh_karma.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "core/sd_functions.h"

#define KARMA_KNOWN_JSON "/karma_known.json"
#define KARMA_MAX 32

static std::vector<String> g_known;
static bool g_loaded = false;

static void loadInternal() {
    g_known.clear();
    FS *fs = nullptr;
    if (!getFsStorage(fs)) { g_loaded = true; return; }
    File f = fs->open(KARMA_KNOWN_JSON);
    if (!f) { g_loaded = true; return; }
    JsonDocument doc;
    if (deserializeJson(doc, f)) { f.close(); g_loaded = true; return; }
    f.close();
    const JsonArray arr = doc["known"].as<JsonArray>();
    for (JsonVariant v : arr) {
        const String s = v.as<String>();
        if (s.length() && g_known.size() < KARMA_MAX) g_known.push_back(s);
    }
    g_loaded = true;
}

bool bbhKarma::load() {
    loadInternal();
    return !g_known.empty();
}

bool bbhKarma::save() {
    FS *fs = nullptr;
    if (!getFsStorage(fs)) return false;
    File f = fs->open(KARMA_KNOWN_JSON, "w");
    if (!f) return false;
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const String &s : g_known) arr.add(s);
    serializeJson(doc, f);
    f.close();
    return true;
}

const std::vector<String> &bbhKarma::known() {
    if (!g_loaded) loadInternal(); // lazy load once
    return g_known;
}

bool bbhKarma::isKnown(const String &ssid) {
    if (!ssid.length()) return false;
    for (const String &s : known()) {
        if (s.equalsIgnoreCase(ssid)) return true;
    }
    return false;
}

bool bbhKarma::add(const String &ssid) {
    if (!ssid.length()) return false;
    loadInternal();
    if (isKnown(ssid)) return false;
    if (g_known.size() >= KARMA_MAX) return false;
    g_known.push_back(ssid);
    const bool ok = save();
    if (ok) {
        Serial.printf("KARMA known add %s (%u total)\n", ssid.c_str(), (unsigned)g_known.size());
    }
    return ok;
}

bool bbhKarma::remove(const String &ssid) {
    loadInternal();
    for (auto it = g_known.begin(); it != g_known.end(); ++it) {
        if (it->equalsIgnoreCase(ssid)) {
            g_known.erase(it);
            const bool ok = save();
            if (ok) Serial.printf("KARMA known del %s (%u left)\n", ssid.c_str(), (unsigned)g_known.size());
            return ok;
        }
    }
    return false;
}

void bbhKarma::clear() {
    g_known.clear();
    save();
    Serial.println("KARMA known cleared");
}
