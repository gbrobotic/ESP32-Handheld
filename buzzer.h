#pragma once
// Non-blocking buzzer patterns (works with active or passive buzzers).
#include <stdint.h>

namespace buzzer {

enum Sound : uint8_t {
    CLICK,        // key click
    TICK,         // soft confirmation
    SUCCESS,      // task done / saved
    ERROR,
    NOTIFY,       // toast-worthy event
    ALARM,        // loops until stop()
    TIMER,        // loops until stop()
    CHIME,        // focus / break finished (loops until stop())
    STARTUP,
};

void begin();
void update();                 // call from loop()
void play(Sound s);            // respects the "sounds" / "key click" settings
void stop();
bool busy();

}  // namespace buzzer
