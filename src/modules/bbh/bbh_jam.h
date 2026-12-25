#ifndef __BBH_JAM_H__
#define __BBH_JAM_H__

#include <cstdint>

// F3 Total Denial (BBH-FEATURES) — WiFi deauth jam + BLE adv spam in ONE loop.
// Arbiter-lite v1: the BLE start/stop cycle gaps double as uplink windows,
// so the app/WebUI link survives during the jam (no separate scheduler yet).
namespace bbhJam {
    void totalDenial(uint32_t durationMs, bool bleJam = true);
    void totalDenialMenu(); // duration picker (30s..30min), combo mode
}

#endif
