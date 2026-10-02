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

}  // namespace power
