#include "bbh_commands.h"

#include <globals.h>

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
}
