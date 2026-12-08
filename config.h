#pragma once
// ============================================================================
//  handheld v4 (perfboard build) - hardware & feature configuration
//  Pins match the soldered perfboard: D0 is NOT used (damaged on this XIAO).
//  Everything you might need to change for your build lives in this file.
//  The XIAO ESP32-S3 has 11 pins (D0-D10); the tables in README.md show
//  which combinations fit.
// ============================================================================

#define BRAND_NAME  "handheld"
#define FW_NAME     "handheld"
#define FW_VERSION  "4.2.0"

// ---------------------------------------------------------------------------
//  Display: ST7789 240x320 on SPI - 4 pins. RST and BL may be tied to 3V3.
// ---------------------------------------------------------------------------
#define PIN_TFT_SCLK   D8
#define PIN_TFT_MOSI   D9          // LCD DIN
#define PIN_TFT_DC     D6
#define PIN_TFT_CS     D7
#define PIN_TFT_RST    -1
#define PIN_TFT_BL     -1          // backlight on a GPIO (through a transistor) enables dimming; -1 = tied to 3V3
#define TFT_SPI_HZ     20000000    // safe for perfboard wiring (v3 used 40 MHz)
#define TFT_INVERT     true
#define TFT_RGB_ORDER  false

// Screen orientation.  0 = normal (buttons on the LEFT side, USB-C top-right)
//                      1 = upside down (buttons on the RIGHT side, USB-C bottom-left)
// With 1 the picture is turned 180 deg and PREV/NEXT are swapped so the top
// button is still "PREV".
#define DISPLAY_FLIP   0

// Swap the up/down (◀ ▶) keys only, without turning the screen.
// 1 on this build: the physical TOP key is now "up / previous".
// (The 0 V key - the one that wakes from deep sleep - is the BOTTOM key.)
#define SWAP_ARROW_KEYS 1

// ---------------------------------------------------------------------------
//  Buttons: three keys  ◀ PREV   ● SELECT   ▶ NEXT
//
//  BUTTONS_LADDER 0 : each button between its own pin and GND (3 pins)
//  BUTTONS_LADDER 1 : all three on ONE analog pin (frees 2 pins):
//                     3V3 -- 10k -- PIN_BTN_LADDER
//                     PIN_BTN_LADDER -- PREV button --------- GND
//                     PIN_BTN_LADDER -- SELECT button -- 4k7 -- GND
//                     PIN_BTN_LADDER -- NEXT button --- 15k --- GND
//                     (v4 perfboard: 22k or 10k+4k7 on NEXT - both work with
//                      the thresholds below)
// ---------------------------------------------------------------------------
#define BUTTONS_LADDER  1

#define PIN_BTN_PREV    D1         // only used when BUTTONS_LADDER is 0 (D0 is damaged)
#define PIN_BTN_SELECT  D4
#define PIN_BTN_NEXT    D5

#define PIN_BTN_LADDER    D4       // must be an analog pin: D0-D5 or D8-D10
#define LADDER_PREV_MV    500      // below this = PREV   (~0 mV)
#define LADDER_SELECT_MV  1600     // below this = SELECT (~1050 mV)
#define LADDER_NEXT_MV    2700     // below this = NEXT   (~1980 mV with 15k, ~2270 mV with 22k), above = no key

// The only key that can wake the chip from DEEP sleep (auto deep sleep and
// Settings > Power off). On the ladder that is the key wired straight to GND
// (0 V): the other two sit at ~1 V / ~2 V, which the chip's wake circuit can't
// see. From the normal "screen off" state ALL three keys wake the screen.
// Shown on screen, so name it by where it is on your build.
#if BUTTONS_LADDER
#define WAKE_KEY_NAME     "bottom"
#else
#define WAKE_KEY_NAME     "middle"
#endif

// ---------------------------------------------------------------------------
//  Microphone (voice notes)
//    MIC_I2S : INMP441 / ICS-43434 / SPH0645 (3 pins).  Mic L/R -> GND, VDD -> 3V3
//    MIC_PDM : XIAO ESP32-S3 *Sense* on-board mic (no D pins used)
//    MIC_NONE: no microphone (voice notes disabled)
// ---------------------------------------------------------------------------
#define MIC_NONE 0
#define MIC_I2S  1
#define MIC_PDM  2

#define MIC_TYPE         MIC_NONE  // v4: no mic yet. Later: MIC_I2S with the pins below
#define PIN_MIC_SCK      D1        // INMP441 SCK  (reserved on the perfboard)
#define PIN_MIC_WS       D2        // INMP441 WS
#define PIN_MIC_SD       D3        // INMP441 SD
#define MIC_SLOT_RIGHT   0         // 0: mic L/R pin to GND (left slot)   1: L/R pin to 3V3 (right slot)
#define PIN_MIC_PDM_CLK  42        // Sense board, fixed
#define PIN_MIC_PDM_DATA 41        // Sense board, fixed
#define MIC_SAMPLE_RATE  16000
#define MAX_NOTE_SECONDS 60

// Privacy light: lit only while recording. GPIO21 is the XIAO's own user LED
// (active LOW) - put it behind a light pipe, or wire an external LED. -1 = off.
#define PIN_REC_LED      21
#define REC_LED_ACTIVE_LOW 1

// ---------------------------------------------------------------------------
//  Power switch (the "real off" - see docs/HARDWARE.md, "Charging and the switch")
//
//  Battery stays on the XIAO's BAT pads ALL the time (so USB always charges it).
//  The slide switch powers the DISPLAY instead:   3V3 -> switch -> display VCC + BL
//  and PIN_POWER_SENSE watches that switched rail:  display VCC -> 1k -> D1
//
//  Switch OFF -> screen goes dark, firmware saves and deep-sleeps (~20 uA),
//                the battery keeps charging from USB.
//  Switch ON  -> the rail powers up, the chip wakes and boots in ~1 s.
//
//  Leave at -1 until the switch is wired this way, or the device will stay asleep.
// ---------------------------------------------------------------------------
#define PIN_POWER_SENSE       D10    // v4 perfboard: switched rail -> 1k -> D10.  Set -1 if the switch is not wired (must be D0-D5 or D8-D10: they can wake the chip)
#define POWER_SENSE_ON_LEVEL  HIGH   // HIGH: senses the switched display rail (above)
                                     // LOW : a second switch pole connects the pin to GND when ON

// ---------------------------------------------------------------------------
//  Buzzer or vibration motor (through a transistor). -1 = not fitted.
//  Without one, alarms and timers flash the status light (PIN_REC_LED) instead.
// ---------------------------------------------------------------------------
#define PIN_BUZZER      -1         // e.g. D4 when the buttons use the ladder
#define BUZZER_PASSIVE  0          // 1 = passive piezo (needs a tone)

// ---------------------------------------------------------------------------
//  Battery gauge (optional): LiPo+ -> 100k -> PIN -> 100k -> GND
// ---------------------------------------------------------------------------
#define PIN_BATTERY      D5        // v4 perfboard: 100k/100k divider
#define BATTERY_DIVIDER  2.0f

// ----------------------------------------------------------------------------
//  v4.1 power saving
// ----------------------------------------------------------------------------
#define BATTERY_MAH       300        // your cell's capacity (for the time-left estimate). v4.1.1: 300 mAh cell
#define BATTERY_EMPTY_V   3.40f      // below this (on battery) the device saves and deep-sleeps
#define BATTERY_LOW_PCT   20         // "battery low" warning (20% of 300 mAh is about an hour of screen-on time)
// Rough current draw used for the estimate until real drain has been measured.
// The backlight is tied to 3V3 on the perfboard build, so it is lit whenever
// the slide switch is ON - the screen "off" state still draws it.
#define I_SCREEN_ON_MA    45
#define I_STANDBY_MA      20         // screen off (backlight still lit), CPU in light sleep
#define I_WIFI_MA         30         // extra while Wi-Fi is connected
#define CPU_MHZ_ACTIVE    160        // screen on (power saver: CPU_MHZ_IDLE)
#define CPU_MHZ_IDLE      80         // screen off; Wi-Fi needs at least 80
#define LIGHT_SLEEP_MS    120        // screen off: wake this often to check the keys
#define ENABLE_LIGHT_SLEEP 1         // 0 = never light-sleep (test: if the keys then wake the screen, light sleep was the problem)
#define ENABLE_DEEP_SLEEP  1         // 0 = never auto deep sleep (only the WAKE_KEY_NAME key can wake from it)
#define POWER_DEBUG        0         // 1 = print the key ladder (mV) on Serial every 2 s while the screen is off
// A small cell can't deliver Wi-Fi's ~350 mA transmit peaks well when it is low
// (the voltage dips and the chip may reset). 15 dBm cuts the peaks; use
// WIFI_POWER_19_5dBm for full range, or comment the line out for the default.
#define WIFI_TX_POWER      WIFI_POWER_15dBm


// ---------------------------------------------------------------------------
//  Network
// ---------------------------------------------------------------------------
#define WIFI_DEFAULT_SSID  "ESP_AP"        // for development; use "" in a product
#define WIFI_DEFAULT_PASS  "12345678"
#define SETUP_AP_PREFIX    "handheld"
#define SETUP_AP_PASS      "handheld"      // "" = unique per-device password derived from the chip ID
#define MDNS_NAME          "handheld"      // -> http://handheld.local

// Transcription: any OpenAI-compatible /audio/transcriptions endpoint.
// Everything here can be changed later from the web dashboard (Device > Voice).
#define STT_DEFAULT_URL    "https://api.groq.com/openai/v1/audio/transcriptions"
#define STT_DEFAULT_MODEL  "whisper-large-v3-turbo"
#define STT_DEFAULT_LANG   "en"            // "" = auto-detect (the device font shows Latin text only)

// ---------------------------------------------------------------------------
//  Time
// ---------------------------------------------------------------------------
#define TZ_DEFAULT   "IST-5:30"            // POSIX TZ string (India)
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.google.com"

// ---------------------------------------------------------------------------
//  Capacity
// ---------------------------------------------------------------------------
#define MAX_TASKS      20                  // v4.2: was 12 (old lists are migrated)
#define MAX_HABITS     6
#define MAX_ALARMS     5
#define MAX_NOTES      40
#define NAME_LEN       40                  // incl. terminator
#define LABEL_LEN      20
#define NOTE_TITLE_LEN 64
#define MAX_LAPS       20
