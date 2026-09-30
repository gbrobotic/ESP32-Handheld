#pragma once
// ============================================================================
//  Handheld v2 — hardware & feature configuration
//  Everything you might want to change for your build lives in this file.
// ============================================================================

#define FW_NAME     "Handheld"
#define FW_VERSION  "2.0.0"

// ---------------------------------------------------------------------------
//  Display: ST7789 240x320 on SPI (same wiring as v1)
// ---------------------------------------------------------------------------
#define PIN_TFT_SCLK   D8
#define PIN_TFT_MOSI   D10
#define PIN_TFT_DC     D2
#define PIN_TFT_CS     D3
#define PIN_TFT_RST    -1
#define PIN_TFT_BL     -1          // backlight pin (e.g. D9) if wired to a GPIO; -1 = always on
#define TFT_SPI_HZ     40000000    // 40 MHz is safe; many ST7789 panels run fine at 80 MHz
#define TFT_INVERT     true
#define TFT_RGB_ORDER  false

// ---------------------------------------------------------------------------
//  Buttons (to GND, internal pull-ups)
// ---------------------------------------------------------------------------
#define PIN_BTN_LEFT   D0
#define PIN_BTN_OK     D4
#define PIN_BTN_RIGHT  D5
#define PIN_BTN_HOME   D6

// ---------------------------------------------------------------------------
//  Buzzer
// ---------------------------------------------------------------------------
#define PIN_BUZZER      D7
#define BUZZER_PASSIVE  0          // 0 = active buzzer (HIGH = sound), 1 = passive (needs a tone)

// ---------------------------------------------------------------------------
//  Battery monitor (optional): LiPo+ -> 100k -> PIN -> 100k -> GND
// ---------------------------------------------------------------------------
#define PIN_BATTERY      -1        // e.g. D1 (GPIO2 on XIAO ESP32-S3); -1 = not fitted
#define BATTERY_DIVIDER  2.0f

// ---------------------------------------------------------------------------
//  Network defaults (Wi-Fi can be changed later from the web dashboard)
// ---------------------------------------------------------------------------
#define WIFI_DEFAULT_SSID  "ESP_AP"
#define WIFI_DEFAULT_PASS  "12345678"
#define SETUP_AP_PREFIX    "Handheld-Setup"
#define SETUP_AP_PASS      "handheld"      // min. 8 characters
#define MDNS_NAME          "handheld"      // -> http://handheld.local

// ---------------------------------------------------------------------------
//  Time
// ---------------------------------------------------------------------------
#define TZ_DEFAULT   "IST-5:30"            // POSIX TZ string (India)
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.google.com"

// ---------------------------------------------------------------------------
//  Capacity
// ---------------------------------------------------------------------------
#define MAX_TASKS     12
#define MAX_HABITS    6
#define MAX_ALARMS    5
#define NAME_LEN      40                   // incl. terminator
#define LABEL_LEN     20
#define MAX_LAPS      20
