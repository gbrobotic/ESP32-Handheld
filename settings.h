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
    uint8_t reserved[4];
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

void begin();                  // load (or defaults, or import from v2)
void save();                   // persist + notify
void saveStt();
void defaults();
uint32_t sleepTimeoutMs();

}  // namespace cfg
