#ifndef __BBH_KARMA_H__
#define __BBH_KARMA_H__

#include <WString.h>
#include <vector>

// F7 Karma Deep (BBH-FEATURES) v1 — persistent known-SSID list.
// /karma_known.json; WIDS marks known SSIDs; deep probe-responder
// integration (certkiller-style auto-respond) = P2.
namespace bbhKarma {
    const std::vector<String> &known();
    bool isKnown(const String &ssid);
    bool add(const String &ssid);
    bool remove(const String &ssid);
    void clear();
    bool load();
    bool save();
}

#endif
