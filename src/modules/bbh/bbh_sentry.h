#ifndef __BBH_SENTRY_H__
#define __BBH_SENTRY_H__

#include <WString.h>
#include <cstdint>
#include <vector>

// F6 Spectrum Sentry (BBH-FEATURES) — channel-hop census monitor.
// v1: per-channel frame counters + SSID census (beacon/probe parse) + best RSSI.
// P2 wave 1: every run ALSO records raw frames into a ring buffer
// (PSRAM 2MB on XIAO, 64KB internal fallback on DevKitC) exportable as
// pcap-ng (SHB + per-channel IDB + PB, DLT 105, snaplen 512). The ring keeps
// the MOST RECENT frames — older ones are overwritten (dropped counter).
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
    bool exportPcapNg(const String &path);    // ring -> pcap-ng; false when ring empty
    const std::vector<ChannelCensus> &census();
    uint32_t pcapFrames();                    // ring occupancy (frames kept)
    uint32_t pcapDropped();                   // frames overwritten since start()
}

#endif
