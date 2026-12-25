#ifndef __BBH_TOOLS_MENU_H__
#define __BBH_TOOLS_MENU_H__

#include <MenuItemInterface.h>
#include <FS.h>
#include <vector>

// BBH Tools — the custom BBH HCK toolbox: orchestrates the existing arsenal
// (wifi_atks, ble_spam, BLE_Suite, ducky_typer) instead of adding new radio
// primitives. Radio arbiter / attack profiles land here later (see ROADMAP).
class BbhToolsMenu : public MenuItemInterface {
public:
    BbhToolsMenu() : MenuItemInterface("BBH Tools") {}

    void optionsMenu(void);
    void drawIcon(float scale);
    bool hasTheme() { return false; }
    const String& themePath() override { static const String noTheme; return noTheme; }

private:
    void jamSuiteMenu(void);
    void payloadManagerMenu(void);
    void widsMenu(void);
    void profilesMenu(void);
    void collectPayloadFiles(FS* fs, const String& dir, std::vector<String>& out);
};

#endif
