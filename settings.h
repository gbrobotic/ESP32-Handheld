#pragma once
#include <stdint.h>

struct Settings {
    uint8_t accent;          // index into theme accent palette
    uint8_t brightness;      // 5..100 %, used when a backlight pin is configured
    uint8_t sleepIndex;      // index into SLEEP_OPTIONS
    uint8_t sounds;          // notification beeps (needs a buzzer)
    uint8_t keyClick;        // click on every key press
    uint8_t use12h;
    uint8_t focusMin;        // pomodoro lengths
    uint8_t shortBreakMin;
    uint8_t longBreakMin;
    uint8_t sessionsPerCycle;
    uint8_t autoBreak;       // start breaks automatically
    uint8_t snoozeMin;
    uint8_t stayAwakeTiming; // keep the screen on while a timer screen is running
    uint8_t introDone;       // first-run guide shown
    uint8_t voiceCommands;   // "task ..." / "habit ..." notes are filed automatically
    uint8_t keepAudio;       // keep recordings after transcription
    uint8_t micGain;         // 1..8
    uint8_t finish;          // 0 Auto (Paper by day, Graphite at night), 1 Paper, 2 Graphite
    uint8_t wifiMode;        // v4.1: 0 Smart (on only when needed), 1 Always on, 2 Off (manual only)
    uint8_t autoOff;         // v4.1: deep sleep after the screen is off for AUTO_OFF_OPTIONS[autoOff-1] min (0 = default)
    uint8_t powerSaver;      // v4.1: short timeouts, Wi-Fi off, slower CPU
    uint8_t reserved[1];
    uint16_t timerSec;       // last countdown length
    char    tz[40];
    char    wifiSsid[33];
    char    wifiPass[65];
};

// Speech-to-text service (any OpenAI-compatible /audio/transcriptions endpoint)
struct SttConfig {
    char url[112];
    char key[200];
    char model[48];
    char lang[8];
};

extern Settings  settings;
extern SttConfig stt;

namespace cfg {

constexpr int SLEEP_OPTION_COUNT = 7;
extern const uint16_t SLEEP_OPTIONS[SLEEP_OPTION_COUNT];   // seconds, 0 = never

enum WifiMode : uint8_t { WIFI_SMART = 0, WIFI_ALWAYS = 1, WIFI_MANUAL = 2, WIFI_MODE_COUNT };
extern const char* const WIFI_MODE_NAMES[WIFI_MODE_COUNT];
constexpr int AUTO_OFF_COUNT = 6;
extern const uint8_t AUTO_OFF_OPTIONS[AUTO_OFF_COUNT];      // minutes, 0 = never
constexpr int AUTO_OFF_DEFAULT = 2;                          // index: 15 min

void begin();                  // load (or defaults, or import from v2)
void save();                   // persist + notify
void saveStt();
void defaults();
uint32_t sleepTimeoutMs();      // screen off after (power saver: at most 15 s)
uint32_t autoOffMs();           // deep sleep after the screen has been off this long (0 = never)
WifiMode wifiMode();            // effective mode (power saver forces Manual)
int      autoOffIndex();        // 0..AUTO_OFF_COUNT-1

}  // namespace cfg
