#include "core/powerSave.h"
#include <interface.h>

#define BTN_PIN 0
#define BTN_ACT LOW

/***************************************************************************************
** Function name: _setup_gpio()
** Location: main.cpp
** Description:   initial setup for the device
***************************************************************************************/
void _setup_gpio() {
    pinMode(BTN_PIN, INPUT_PULLUP);

    bruceConfigPins.rotation = 1;
    bruceConfigPins.i2c_bus = {(gpio_num_t)21, (gpio_num_t)22}; // sda, scl
    // UART0 (GPIO1/3) carries the USB link to the app, so external UART devices use UART2 pins.
    bruceConfigPins.uart_bus = {(gpio_num_t)16, (gpio_num_t)17};   // rx, tx
    bruceConfigPins.gps_bus = {(gpio_num_t)16, (gpio_num_t)17};    // rx, tx
    bruceConfigPins.badusb_bus = {(gpio_num_t)16, (gpio_num_t)17}; // rx, tx (CH9329)
    bruceConfigPins.outer_bus = {(gpio_num_t)18, (gpio_num_t)19, (gpio_num_t)23, (gpio_num_t)27};
    bruceConfigPins.SDCARD_bus = {
        (gpio_num_t)18, (gpio_num_t)19, (gpio_num_t)23, (gpio_num_t)13
    }; // sck,miso,mosi,cs
}

/*********************************************************************
** Function: setBrightness
** location: settings.cpp
**********************************************************************/
void _setBrightness(uint8_t brightval) {}

/*********************************************************************
** Function: InputHandler
** The app drives navigation over serial; BOOT is a local Select key.
**********************************************************************/
void InputHandler(void) {
    if (digitalRead(BTN_PIN) == BTN_ACT) {
        AnyKeyPress = true;
        SelPress = true;
        long tmp = millis();
        while ((millis() - tmp) < 200 && digitalRead(BTN_PIN) == BTN_ACT);
    }
}

/*********************************************************************
** Function: powerOff
** location: mykeyboard.cpp
**********************************************************************/
void powerOff() { esp_deep_sleep_start(); }

/*********************************************************************
** Function: goToDeepSleep
** location: mykeyboard.cpp
**********************************************************************/
void goToDeepSleep() { esp_deep_sleep_start(); }

/*********************************************************************
** Function: checkReboot
** location: mykeyboard.cpp
**********************************************************************/
void checkReboot() {}
