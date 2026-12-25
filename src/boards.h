// Everything that differs between boards. To add one, copy a block and change the pins.
//
// NEXT_BUTTON        next screen; hold for Wi-Fi
// SLEEP_BUTTON       previous screen; hold to sleep, press to wake (must be an RTC pin)
// ONE_BUTTON         set when both of those are the same button
// BATTERY_PIN        battery voltage through a 1:2 divider, if the board has one
#pragma once
#define LGFX_USE_V1

#if defined(BOARD_TDISPLAY)
#include <LovyanGFX.hpp>
#define BOARD_NAME "LilyGO T-Display"
#define NEXT_BUTTON 0
#define SLEEP_BUTTON 35
#define SLEEP_BUTTON_MODE INPUT  // GPIO35 has no internal pull-up; the board has its own
#define BATTERY_PIN 34
#define BATTERY_ENABLE_PIN 14

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_SPI bus;
  lgfx::Light_PWM light;

 public:
  LGFX() {
    auto b = bus.config();
    b.spi_host = VSPI_HOST;
    b.freq_write = 40000000;
    b.spi_3wire = true;
    b.pin_sclk = 18;
    b.pin_mosi = 19;
    b.pin_miso = -1;
    b.pin_dc = 16;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = 5;
    p.pin_rst = 23;
    p.panel_width = 135;
    p.panel_height = 240;
    p.offset_x = 52;
    p.offset_y = 40;
    p.invert = true;
    p.readable = false;
    p.bus_shared = false;
    panel.config(p);

    auto l = light.config();
    l.pin_bl = 4;
    l.freq = 12000;
    l.pwm_channel = 7;
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};

#elif defined(BOARD_TDISPLAY_S3)
#include <LovyanGFX.hpp>
#define BOARD_NAME "LilyGO T-Display S3"
#define NEXT_BUTTON 0
#define SLEEP_BUTTON 14
#define SLEEP_BUTTON_MODE INPUT_PULLUP
#define BATTERY_PIN 4
#define DISPLAY_POWER_PIN 15  // must be high for the screen to work on battery

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789 panel;
  lgfx::Bus_Parallel8 bus;
  lgfx::Light_PWM light;

 public:
  LGFX() {
    auto b = bus.config();
    b.freq_write = 16000000;
    b.pin_wr = 8;
    b.pin_rd = 9;
    b.pin_rs = 7;
    b.pin_d0 = 39;
    b.pin_d1 = 40;
    b.pin_d2 = 41;
    b.pin_d3 = 42;
    b.pin_d4 = 45;
    b.pin_d5 = 46;
    b.pin_d6 = 47;
    b.pin_d7 = 48;
    bus.config(b);
    panel.setBus(&bus);

    auto p = panel.config();
    p.pin_cs = 6;
    p.pin_rst = 5;
    p.panel_width = 170;
    p.panel_height = 320;
    p.offset_x = 35;
    p.invert = true;
    p.readable = false;
    p.bus_shared = false;
    panel.config(p);

    auto l = light.config();
    l.pin_bl = 38;
    l.freq = 12000;
    l.pwm_channel = 7;
    light.config(l);
    panel.setLight(&light);
    setPanel(&panel);
  }
};

#elif defined(BOARD_CYD)
// Sold with two different display chips, so let the library work out which one it is.
#define LGFX_SUNTON_ESP32_2432S028
#include <LovyanGFX.hpp>
#include <LGFX_AUTODETECT.hpp>
#define BOARD_NAME "ESP32-2432S028 (Cheap Yellow Display)"
#define NEXT_BUTTON 0
#define SLEEP_BUTTON 0
#define SLEEP_BUTTON_MODE INPUT_PULLUP
#define ONE_BUTTON

#else
#error "Pick a board with -e, for example: pio run -e tdisplay"
#endif
