#include "BbhToolsMenu.h"

#include "core/display.h"
#include "core/sd_functions.h"
#include "core/settings.h"
#include "modules/badusb_ble/ducky_typer.h"
#include "modules/ble/BLE_Suite.h"
#include "modules/ble/ble_spam.h"
#include "modules/bbh/bbh_jam.h"
#include "modules/bbh/bbh_journal.h"
#include "modules/bbh/bbh_karma.h"
#include "modules/bbh/bbh_profiles.h"
#include "modules/bbh/bbh_sentry.h"
#include "modules/bbh/bbh_wids.h"
#include "modules/wifi/wifi_atks.h"
#include <globals.h>

/*****************************
**  Top-level BBH Tools menu
 *****************************/
void BbhToolsMenu::optionsMenu(void) {
    while (true) {
        std::vector<Option> localOptions = {
            {"Jam Suite",       [this]() { jamSuiteMenu(); }       },
            {"Payload Manager", [this]() { payloadManagerMenu(); } },
            {"WIDS Scan+Dump",  [this]() { widsMenu(); }           },
            {"Profiles",        [this]() { profilesMenu(); }       },
            {"Sentry (channel census)", [this]() { bbhSentry::sentryMenu(); } },
            {"Karma Responder", []() { bbhKarma::responderMenu(); } },
            {"Journal report",  []() { bbhJournal::report(""); }   },
            {"Back",            []() {}                            },
        };
        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, getName().c_str());
        // ESC or Back leaves the toolbox (MainMenu re-renders on return)
        if (selected == -1 || selected == (int)localOptions.size() - 1) return;
    }
}

/*****************
**  Jam Suite
 *****************/
void BbhToolsMenu::jamSuiteMenu(void) {
    while (true) {
        std::vector<Option> localOptions = {
            {"Total Denial (WiFi+BLE)", [this]() { bbhJam::totalDenialMenu(); } },
            {"Auto Jam (watch+escalate)", []() { bbhJam::autoJamMenu(); } },
            {"Deauth Flood (WiFi)",  []() { deauthFloodAttack(); } },
            {"Beacon Attack (WiFi)", []() { beaconAttack(); }      },
            {"BLE Spam",             []() { spamMenu(); }          },
            {"BLE DoS Suite",        []() { BleSuiteMenu(); }      },
            {"Back",                 []() {}                       },
        };
        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Jam Suite");
        if (selected == -1 || selected == (int)localOptions.size() - 1) return;
    }
}

/*********************
**  Payload Manager
 *********************/
void BbhToolsMenu::collectPayloadFiles(FS* fs, const String& dir, std::vector<String>& out) {
    File d = fs->open(dir); // arduino-esp32 3.x: dirs open like files
    if (!d || !d.isDirectory()) return;
    d.rewindDirectory();
    bool isDir = false;
    String name = d.getNextFileName(&isDir);
    while (name != "" && out.size() < 32) {
        if (!isDir) {
            String lower = name;
            lower.toLowerCase();
            if (lower.endsWith(".txt") || lower.endsWith(".ducky") || lower.endsWith(".bhd")) {
                out.push_back(dir == "/" ? name : dir + "/" + name);
            }
        }
        name = d.getNextFileName(&isDir);
    }
    d.close();
}

void BbhToolsMenu::payloadManagerMenu(void) {
    FS* fs = nullptr;
    if (!getFsStorage(fs)) return;
    while (true) {
        std::vector<String> files;
        collectPayloadFiles(fs, "/", files);
        if (fs->exists("/BadUSB")) collectPayloadFiles(fs, "/BadUSB", files);
        // F5: one level of category folders under /BadUSB (recon/, loot/, ...)
        {
            File cat = fs->open("/BadUSB");
            if (cat && cat.isDirectory()) {
                bool isDir = false;
                cat.rewindDirectory();
                String nm = cat.getNextFileName(&isDir);
                while (nm.length() > 0) {
                    if (isDir) collectPayloadFiles(fs, "/BadUSB/" + nm, files);
                    nm = cat.getNextFileName(&isDir);
                }
                cat.close();
            }
        }

        std::vector<Option> localOptions;
        for (const String& path : files) {
            String label = path.startsWith("/") ? path.substring(1) : path;
            localOptions.push_back({label, [fs, path]() {
                // ducky_startKb self-allocates hid_ble when it is still nullptr
                ducky_startKb(hid_ble, true);
                key_input(*fs, path, hid_ble);
            }});
        }
        if (files.empty()) {
            localOptions.push_back({"(no .txt/.ducky/.bhd on SD)", []() {}});
        }
        localOptions.push_back({"Back", []() {}});
#ifdef USB_as_HID
        const char *kTransport = "USB HID (native)";
#else
        const char *kTransport = "BLE HID";
#endif
        const String title = String("Payload Manager (") + kTransport + ")";
        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, title.c_str());
        if (selected == -1 || selected == (int)localOptions.size() - 1) return;
    }
}

/*****************
**  WIDS (BBH-FEATURES F2 — fase 1)
 *****************/
void BbhToolsMenu::widsMenu(void) {
    bbhWids::ingestScan();
    const size_t n = bbhWids::dumpTo("/wids.json");
    bbhWids::printFeed();
    displayTextLine(String("WIDS: ") + String((unsigned)n) + " records -> /wids.json");
    std::vector<Option> localOptions = { {"Back", []() {}} };
    loopOptions(localOptions, MENU_TYPE_SUBMENU, "WIDS");
}

/*****************
**  Profiles (BBH-FEATURES F1 — fase 1)
 *****************/
void BbhToolsMenu::profilesMenu(void) {
    while (true) {
        bbhProfiles::loadFromDir("/profiles");
        const std::vector<Profile> &profs = bbhProfiles::profiles();
        std::vector<Option> localOptions;
        for (const Profile &p : profs) {
            String name = p.name; // copy for lambda capture
            localOptions.push_back({name, [name]() { bbhProfiles::run(name); }});
        }
        if (profs.empty()) {
            localOptions.push_back({"(no /profiles/*.json on SD)", []() {}});
        }
        localOptions.push_back({"Back", []() {}});
        int selected = loopOptions(localOptions, MENU_TYPE_SUBMENU, "Profiles");
        if (selected == -1 || selected == (int)localOptions.size() - 1) return;
    }
}

/**************
**  Icon
 **************/
void BbhToolsMenu::drawIcon(float scale) {
    // Shark fin + rising signal bars — pure vector, no theme asset needed.
    const int cx = iconCenterX;
    const int cy = iconCenterY;
    const int fw = (int)(scale * 44); // fin width
    const int fh = (int)(scale * 34); // fin height
    const int baseY = cy + fh / 2;
    tft.fillTriangle(
        cx - fw / 2, baseY,
        cx + fw / 2, baseY,
        cx + fw / 6, cy - fh / 2,
        bruceConfig.priColor
    );
    for (int i = 0; i < 3; i++) {
        const int bh = (int)(scale * (8 + 8 * i));
        const int bw = (int)(scale * 5);
        const int bx = cx + fw / 2 + (int)(scale * 6) + i * (int)(scale * 8);
        tft.fillRect(bx, baseY - bh, bw, bh, bruceConfig.priColor);
    }
}
