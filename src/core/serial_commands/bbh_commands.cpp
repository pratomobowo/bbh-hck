#include "bbh_commands.h"

#include <globals.h>

#include "modules/bbh/bbh_capture.h"
#include "modules/bbh/bbh_jam.h"
#include "modules/bbh/bbh_profiles.h"
#include "modules/bbh/bbh_wids.h"

/********************
**  wids scan|show|clear|dump [path]
 ********************/
static uint32_t widsScanCallback(cmd *c) {
    (void)c;
    bbhWids::ingestScan();
    bbhWids::printFeed();
    return true;
}

static uint32_t widsShowCallback(cmd *c) {
    (void)c;
    bbhWids::printFeed();
    return true;
}

static uint32_t widsClearCallback(cmd *c) {
    (void)c;
    bbhWids::clear();
    serialDevice->println("WIDS cleared");
    return true;
}

static uint32_t widsDumpCallback(cmd *c) {
    Command cmd(c);
    Argument arg = cmd.getArgument("path");
    String path = arg.getValue();
    path.trim();
    if (!path.length()) path = "/wids.json";
    if (!path.startsWith("/")) path = "/" + path;
    const size_t n = bbhWids::dumpTo(path);
    serialDevice->printf("WIDS dump: %u records -> %s\n", (unsigned)n, path.c_str());
    return n > 0;
}

/*********************
**  profile list|run <name>
 *********************/
static uint32_t profileListCallback(cmd *c) {
    (void)c;
    bbhProfiles::loadFromDir("/profiles");
    bbhProfiles::listToSerial();
    return true;
}

static uint32_t profileRunCallback(cmd *c) {
    Command cmd(c);
    Argument arg = cmd.getArgument("name");
    String name = arg.getValue();
    name.trim();
    if (!name.length()) {
        serialDevice->println("usage: profile run <name>");
        return false;
    }
    bbhProfiles::loadFromDir("/profiles");
    return bbhProfiles::run(name);
}

/*********************
**  total_denial <seconds>  (F3 — combo WiFi+BLE jam)
 *********************/
static uint32_t totalDenialCallback(cmd *c) {
    Command cmd(c);
    Argument secArg = cmd.getArgument("seconds");
    const String sec = secArg.getValue();
    long seconds = sec.length() ? sec.toInt() : 60;
    if (seconds <= 0) seconds = 60;
    bbhJam::totalDenial((uint32_t)seconds * 1000, true);
    return true;
}

/*********************
**  capture list|watch <n>|clear  (F4)
 *********************/
static uint32_t captureListCallback(cmd *c) {
    (void)c;
    bbhCapture::loadRecords();
    bbhCapture::listToSerial();
    return true;
}

static uint32_t captureWatchCallback(cmd *c) {
    Command cmd(c);
    Argument nArg = cmd.getArgument("count");
    const String nStr = nArg.getValue();
    int n = nStr.length() ? nStr.toInt() : 3;
    return bbhCapture::watchTop(n);
}

static uint32_t captureClearCallback(cmd *c) {
    (void)c;
    bbhCapture::clearRecords();
    bbhCapture::saveRecords();
    serialDevice->println("captures cleared");
    return true;
}

void createBbhCommands(SimpleCLI *cli) {
    Command widsCmd = cli->addCompositeCmd("wids");
    widsCmd.addCommand("scan", widsScanCallback);
    widsCmd.addCommand("show", widsShowCallback);
    widsCmd.addCommand("clear", widsClearCallback);
    Command dumpCmd = widsCmd.addCommand("dump", widsDumpCallback);
    dumpCmd.addPosArg("path");

    Command profileCmd = cli->addCompositeCmd("profile");
    profileCmd.addCommand("list", profileListCallback);
    Command runCmd = profileCmd.addCommand("run", profileRunCallback);
    runCmd.addPosArg("name");

    Command tdCmd = cli->addCommand("total_denial", totalDenialCallback);
    tdCmd.addPosArg("seconds");

    Command capCmd = cli->addCompositeCmd("capture");
    capCmd.addCommand("list", captureListCallback);
    Command watchCmd = capCmd.addCommand("watch", captureWatchCallback);
    watchCmd.addPosArg("count");
    capCmd.addCommand("clear", captureClearCallback);
}
