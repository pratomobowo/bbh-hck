#include "bbh_commands.h"

#include <globals.h>

#include "modules/bbh/bbh_capture.h"
#include "modules/bbh/bbh_jam.h"
#include "modules/bbh/bbh_journal.h"
#include "modules/bbh/bbh_karma.h"
#include "modules/bbh/bbh_sentry.h"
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

/*********************
**  sentry <seconds>  (F6 — channel-hop census)
 *********************/
static uint32_t sentryCallback(cmd *c) {
    Command cmd(c);
    Argument secArg = cmd.getArgument("seconds");
    const String sec = secArg.getValue();
    long seconds = sec.length() ? sec.toInt() : 30;
    if (seconds <= 0) seconds = 30;
    bbhSentry::start((uint32_t)seconds * 1000);
    bbhSentry::exportJson("/sentry.json");
    bbhSentry::exportPcapNg("/sentry.pcapng");
    return true;
}

/*********************
**  karma add|del|list|clear  (F7 — known SSID list)
 *********************/
static uint32_t karmaAddCallback(cmd *c) {
    Command cmd(c);
    Argument ssidArg = cmd.getArgument("ssid");
    String ssid = ssidArg.getValue();
    ssid.trim();
    if (!ssid.length()) { serialDevice->println("usage: karma add <ssid>"); return false; }
    return bbhKarma::add(ssid);
}

static uint32_t karmaDelCallback(cmd *c) {
    Command cmd(c);
    Argument ssidArg = cmd.getArgument("ssid");
    String ssid = ssidArg.getValue();
    ssid.trim();
    if (!ssid.length()) { serialDevice->println("usage: karma del <ssid>"); return false; }
    return bbhKarma::remove(ssid);
}

static uint32_t karmaListCallback(cmd *c) {
    (void)c;
    const std::vector<String> &k = bbhKarma::known();
    serialDevice->printf("KARMA known (%u)\n", (unsigned)k.size());
    for (const String &s : k) serialDevice->println(s);
    return true;
}

static uint32_t karmaClearCallback(cmd *c) {
    (void)c;
    bbhKarma::clear();
    return true;
}

/*********************
**  journal report|tail  (F8 — engagement journal)
 *********************/
static uint32_t journalReportCallback(cmd *c) {
    Command cmd(c);
    Argument pathArg = cmd.getArgument("path");
    String path = pathArg.getValue();
    path.trim();
    return bbhJournal::report(path);
}

static uint32_t journalTailCallback(cmd *c) {
    Command cmd(c);
    Argument nArg = cmd.getArgument("lines");
    const String nStr = nArg.getValue();
    const int n = nStr.length() ? nStr.toInt() : 20;
    bbhJournal::showTail(n);
    return true;
}

/*********************
**  karma respond [seconds]  (F7 P2 — auto-responder)
 *********************/
static uint32_t karmaRespondCallback(cmd *c) {
    Command cmd(c);
    Argument secArg = cmd.getArgument("seconds");
    const String sec = secArg.getValue();
    long seconds = sec.length() ? sec.toInt() : 60;
    if (seconds <= 0) seconds = 60;
    bbhKarma::autoRespond((uint32_t)seconds * 1000);
    return true;
}

/*********************
**  jam_auto [watch_sec] [thr_per_sec] [esc_sec]  (F3 P2 — watch+escalate)
 *********************/
static uint32_t jamAutoCallback(cmd *c) {
    Command cmd(c);
    Argument wArg = cmd.getArgument("watch");
    long watch = wArg.getValue().length() ? wArg.getValue().toInt() : 120;
    Argument tArg = cmd.getArgument("thr");
    long thr = tArg.getValue().length() ? tArg.getValue().toInt() : 10;
    Argument eArg = cmd.getArgument("esc");
    long esc = eArg.getValue().length() ? eArg.getValue().toInt() : 60;
    if (watch <= 0) watch = 120;
    if (thr <= 0) thr = 10;
    if (esc <= 0) esc = 60;
    bbhJam::jamAuto((uint32_t)watch * 1000, (uint16_t)thr, (uint32_t)esc * 1000);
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

    Command sentryCmd = cli->addCommand("sentry", sentryCallback);
    sentryCmd.addPosArg("seconds");

    Command karmaCmd = cli->addCompositeCmd("karma");
    Command kAddCmd = karmaCmd.addCommand("add", karmaAddCallback);
    kAddCmd.addPosArg("ssid");
    Command kDelCmd = karmaCmd.addCommand("del", karmaDelCallback);
    kDelCmd.addPosArg("ssid");
    karmaCmd.addCommand("list", karmaListCallback);
    karmaCmd.addCommand("clear", karmaClearCallback);
    Command kRespCmd = karmaCmd.addCommand("respond", karmaRespondCallback);
    kRespCmd.addPosArg("seconds");

    Command journalCmd = cli->addCompositeCmd("journal");
    Command jrRepCmd = journalCmd.addCommand("report", journalReportCallback);
    jrRepCmd.addPosArg("path");
    Command jrTailCmd = journalCmd.addCommand("tail", journalTailCallback);
    jrTailCmd.addPosArg("lines");

    Command jamAutoCmd = cli->addCommand("jam_auto", jamAutoCallback);
    jamAutoCmd.addPosArg("watch");
    jamAutoCmd.addPosArg("thr");
    jamAutoCmd.addPosArg("esc");
}
