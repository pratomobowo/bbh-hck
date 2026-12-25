#ifndef __BBH_KARMA_H__
#define __BBH_KARMA_H__

#include <WString.h>
#include <vector>

// F7 Karma Deep (BBH-FEATURES) v1 — persistent known-SSID list.
// /karma_known.json; WIDS marks known SSIDs.
// P2 wave 1 — auto-responder: certkiller-style probe responder pinned to the
// strongest known-AP channel; responds to known-SSID probes (and wildcard
// probes with the first known SSID) so target phones auto-connect.
namespace bbhKarma {
    const std::vector<String> &known();
    bool isKnown(const String &ssid);
    bool add(const String &ssid);
    bool remove(const String &ssid);
    void clear();
    bool load();
    bool save();

    // P2: blocking auto-responder. preferCh = 0 -> pick strongest known-AP
    // channel from a scan (fallback: strongest any AP, then channel 1).
    void autoRespond(uint32_t durationMs, int preferCh = 0);
    void responderMenu(); // duration picker (30s..10m)
    uint32_t respondTotal();
}

#endif
