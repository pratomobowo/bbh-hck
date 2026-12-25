#ifndef __BBH_SENTRY_H__
#define __BBH_SENTRY_H__

#include <WString.h>
#include <cstdint>
#include <vector>

// F6 Spectrum Sentry (BBH-FEATURES) — channel-hop census monitor.
// v1: per-channel frame counters + SSID census (beacon/probe parse) + best RSSI.
// Full pcap-ng ring buffer (PSRAM) = P2 extension; v1 dumps JSON census.
namespace bbhSentry {
    struct ChannelCensus {
        uint8_t channel;
        uint32_t frames;
        std::vector<String> ssids;
        int bestRssi; // strongest seen on this channel
    };
    void start(uint32_t durationMs);          // blocking hop monitor + SENTRY feeds
    void sentryMenu();                        // duration picker (10/30/60s) + run + dump
    bool exportJson(const String &path);      // census dump; returns channels recorded
    const std::vector<ChannelCensus> &census();
}

#endif
