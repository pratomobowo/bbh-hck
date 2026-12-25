#ifndef __BBH_WIDS_H__
#define __BBH_WIDS_H__

#include <WString.h>
#include <cstdint>
#include <vector>

// WIDS (BBH-FEATURES F2) — scan-driven "who is around" table.
// v1: AP records from WiFi.scanNetworks; probe feed (karma hook) lands later.
struct WidsRecord {
    String mac;    // "AA:BB:CC:DD:EE:FF"
    String ssid;   // observed/requested SSID ("" = hidden)
    String type;   // "ap" | "probe"
    String vendor; // OUI lookup (best effort, "" = unknown)
    uint8_t channel;
    int rssi;
    uint32_t count;
    uint32_t firstSeenMs;
    uint32_t lastSeenMs;
};

namespace bbhWids {
    void ingestScan(); // WiFi.scanNetworks -> AP records
    void ingestAp(const String &mac, const String &ssid, uint8_t channel, int rssi);
    void ingestProbe(const String &mac, const String &ssid); // future: karma probe feed
    const std::vector<WidsRecord> &records();
    void clear();
    size_t dumpTo(const String &path); // JSON to SD; returns record count
    bool isEvilTwin(const WidsRecord &r); // same SSID, different BSSID
    void printFeed(); // WIDS dev/det lines to Serial
}

#endif
