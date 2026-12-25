#ifndef __BBH_PROFILES_H__
#define __BBH_PROFILES_H__

#include <WString.h>
#include <cstdint>
#include <vector>

// Attack profiles (BBH-FEATURES F1) — declarative step sequences, headless.
// One JSON file per profile in /profiles/*.json (schema: docs/BBH-FEATURES.md F1).
struct ProfileTarget {
    String ssid;
    String bssid; // "AA:BB:CC:DD:EE:FF"
    uint8_t channel;
    int rssi;
};

struct ProfileStep {
    String doWhat;      // scan | deauth_burst | capture | delay | report
    int top;            // deauth_burst/capture: how many targets (0 = all)
    int frames;         // deauth_burst: frames per target
    uint32_t durationMs; // delay step
};

struct Profile {
    String name;
    String description;
    String path; // source file on SD ("" = not file-backed)
    std::vector<ProfileStep> steps;
};

namespace bbhProfiles {
    bool loadFromDir(const String &dir); // scan dir for *.json (max 16)
    const std::vector<Profile> &profiles();
    Profile *find(const String &nameOrPath); // case-insensitive name or path
    bool run(const String &nameOrPath);      // execute steps; emits PROFILE feed
    void listToSerial();
}

#endif
