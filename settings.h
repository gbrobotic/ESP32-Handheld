#pragma once
#include <stdint.h>

struct Settings {
    uint8_t accent;          // index into theme accent palette
    uint8_t brightness;      // 5..100 %, used when a backlight pin is configured
    uint8_t sleepIndex;      // index into SLEEP_OPTIONS
    uint8_t sounds;          // notification beeps
    uint8_t keyClick;        // click on every key press
    uint8_t use12h;
    uint8_t watchface;       // 0 dashboard, 1 digital, 2 analog
    uint8_t focusMin;        // pomodoro lengths
    uint8_t shortBreakMin;
    uint8_t longBreakMin;
    uint8_t sessionsPerCycle;
    uint8_t autoBreak;       // start breaks automatically
    uint8_t snoozeMin;
    uint8_t stayAwakeTiming; // keep the screen on while a timer screen is running
    uint16_t timerSec;       // last countdown length
    char    tz[40];
    char    wifiSsid[33];
    char    wifiPass[65];
};

extern Settings settings;

namespace cfg {

constexpr int SLEEP_OPTION_COUNT = 7;
extern const uint16_t SLEEP_OPTIONS[SLEEP_OPTION_COUNT];   // seconds, 0 = never

void begin();                  // load (or defaults)
void save();                   // persist + notify
void defaults();
uint32_t sleepTimeoutMs();

}  // namespace cfg
