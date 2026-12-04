#pragma once
// Screen timeout, the power switch / soft power-off, and the battery gauge.
#include <stdint.h>

namespace power {

void earlyCheck();                // very first thing in setup(): stay off while the switch is OFF
void begin();
void update(bool keepAwake);      // keepAwake: current screen wants to stay on
void wake();
void sleepNow();                  // screen off (device keeps running)
bool asleep();
void activity();                  // reset the idle timer

bool switchFitted();              // PIN_POWER_SENSE configured
void powerOff();                  // save, then deep sleep until the switch (or a key) wakes it

typedef void (*Hook)();
void onShutdown(Hook hook);       // called before deep sleep (finish recordings, ...)

int   batteryPercent();           // -1 when no battery monitor is fitted
float batteryVolts();
bool  batteryFitted();

// ---- v4.1 ------------------------------------------------------------------
enum Charge : uint8_t { BAT_UNKNOWN, BAT_DISCHARGING, BAT_CHARGING, BAT_FULL };
Charge chargeState();             // from the voltage trend (the XIAO has no USB-sense pin)
const char* chargeText();
int   minutesLeft(bool screenOn); // estimate, -1 = unknown / charging
float drainPerHour();             // measured % per hour, < 0 = not enough data yet
bool  low();                      // at or below BATTERY_LOW_PCT and not charging

void idle();                      // end of loop(): light sleep while the screen is off, else delay(1)
bool wokeFromDeepSleep();         // this boot came from an automatic deep sleep
const char* wakeReason();         // "key", "switch", "alarm", "power on"
uint32_t screenOffForMs();        // 0 while the screen is on
bool deepSleepAllowed();          // nothing running that a reboot would lose

}  // namespace power
