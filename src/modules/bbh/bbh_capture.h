#ifndef __BBH_CAPTURE_H__
#define __BBH_CAPTURE_H__

#include <WString.h>
#include <cstdint>
#include <vector>

// F4 Capture Pipeline (BBH-FEATURES) — handshake captures with metadata.
// Records live in /captures.json; upload/crack status feeds arrive with the
// server hook (open question #1: captureUploadUrl).
namespace bbhCapture {
    struct CaptureRecord {
        String path;   // /BrucePCAP/handshakes/<name>
        String ssid;
        String bssid;
        String status; // pending | cracked | failed
        uint8_t channel;
        uint32_t tsMs;
    };
    bool watchTop(int n);            // scan -> top-n by RSSI -> capture each -> record + feed
    const std::vector<CaptureRecord> &records();
    bool loadRecords();              // /captures.json -> memory
    bool saveRecords();              // memory -> /captures.json
    void clearRecords();
    void listToSerial();             // CAPTURE rec lines
}

#endif
