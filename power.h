#pragma once
// Screen timeout, wake-up and battery monitoring.
#include <stdint.h>

namespace power {

void begin();
void update(bool keepAwake);      // keepAwake: current screen wants to stay on
void wake();
void sleepNow();
bool asleep();
void activity();                  // reset the idle timer

int   batteryPercent();           // -1 when no battery monitor is fitted
float batteryVolts();
bool  batteryFitted();

}  // namespace power
