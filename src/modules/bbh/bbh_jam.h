#ifndef __BBH_JAM_H__
#define __BBH_JAM_H__

#include <cstdint>

// F3 Total Denial (BBH-FEATURES) — WiFi deauth jam + BLE adv spam in ONE loop.
// Arbiter-lite v1: the BLE start/stop cycle gaps double as uplink windows,
// so the app/WebUI link survives during the jam (no separate scheduler yet).
// P2 wave 1: jamAuto = watch-and-escalate — hops channels 1-11 counting the
// deauth/disassoc rate; whenever a channel crosses the threshold it fires a
// totalDenial burst, then resumes watching (jam_auto in BBH-FEATURES F3 v2).
namespace bbhJam {
    void totalDenial(uint32_t durationMs, bool bleJam = true);
    void totalDenialMenu(); // duration picker (30s..30min), combo mode

    void jamAuto(uint32_t watchMs = 0, uint16_t thrPerSec = 0, uint32_t escMs = 0);
    void autoJamMenu();     // watch-duration picker (2/5/10m), thr 10/s esc 60s
}

#endif
