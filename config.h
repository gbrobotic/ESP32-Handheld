#pragma once
// ============================================================================
//  handheld v3 - hardware & feature configuration
//  Everything you might need to change for your build lives in this file.
//  The XIAO ESP32-S3 has 11 pins (D0-D10); the tables in README.md show
//  which combinations fit.
// ============================================================================

#define BRAND_NAME  "handheld"
#define FW_NAME     "handheld"
#define FW_VERSION  "3.0.0"

// ---------------------------------------------------------------------------
//  Display: ST7789 240x320 on SPI - 4 pins. RST and BL may be tied to 3V3.
// ---------------------------------------------------------------------------
#define PIN_TFT_SCLK   D8
#define PIN_TFT_MOSI   D10
#define PIN_TFT_DC     D3
#define PIN_TFT_CS     D2
#define PIN_TFT_RST    -1
#define PIN_TFT_BL     -1          // backlight on a GPIO (through a transistor) enables dimming; -1 = tied to 3V3
#define TFT_SPI_HZ     40000000
#define TFT_INVERT     true
#define TFT_RGB_ORDER  false

// ---------------------------------------------------------------------------
//  Buttons: three keys  ◀ PREV   ● SELECT   ▶ NEXT
//
//  BUTTONS_LADDER 0 : each button between its own pin and GND (3 pins)
//  BUTTONS_LADDER 1 : all three on ONE analog pin (frees 2 pins):
//                     3V3 -- 10k -- PIN_BTN_LADDER
//                     PIN_BTN_LADDER -- PREV button --------- GND
//                     PIN_BTN_LADDER -- SELECT button -- 4k7 -- GND
//                     PIN_BTN_LADDER -- NEXT button --- 15k --- GND
// ---------------------------------------------------------------------------
#define BUTTONS_LADDER  1

#define PIN_BTN_PREV    D0
#define PIN_BTN_SELECT  D4
#define PIN_BTN_NEXT    D5

#define PIN_BTN_LADDER    D4       // must be an analog pin: D0-D5 or D8-D10
#define LADDER_PREV_MV    500      // below this = PREV   (~0 mV)
#define LADDER_SELECT_MV  1500     // below this = SELECT (~1060 mV)
#define LADDER_NEXT_MV    2600     // below this = NEXT   (~1980 mV), above = no key

// ---------------------------------------------------------------------------
//  Microphone (voice notes)
//    MIC_I2S : INMP441 / ICS-43434 / SPH0645 (3 pins).  Mic L/R -> GND, VDD -> 3V3
//    MIC_PDM : XIAO ESP32-S3 *Sense* on-board mic (no D pins used)
//    MIC_NONE: no microphone (voice notes disabled)
// ---------------------------------------------------------------------------
#define MIC_NONE 0
#define MIC_I2S  1
#define MIC_PDM  2

#define MIC_TYPE         MIC_I2S
#define PIN_MIC_SCK      D6        // INMP441 SCK
#define PIN_MIC_WS       D7        // INMP441 WS
#define PIN_MIC_SD       D9        // INMP441 SD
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
#define PIN_POWER_SENSE       -1     // D1 recommended (must be D0-D5 or D8-D10: they can wake the chip)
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
#define PIN_BATTERY      -1        // e.g. D5 when the buttons use the ladder
#define BATTERY_DIVIDER  2.0f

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
#define MAX_TASKS      12
#define MAX_HABITS     6
#define MAX_ALARMS     5
#define MAX_NOTES      40
#define NAME_LEN       40                  // incl. terminator
#define LABEL_LEN      20
#define NOTE_TITLE_LEN 64
#define MAX_LAPS       20
