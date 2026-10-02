#pragma once
// Non-blocking sound / vibration patterns (active buzzer, passive piezo or a
// vibration motor on a transistor). Does nothing when PIN_BUZZER is -1.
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
    REC_START,    // push-to-talk started
    REC_STOP,
};

void begin();
void update();                 // call from loop()
void play(Sound s);            // respects the "sounds" / "key click" settings
void stop();
bool busy();
bool fitted();

}  // namespace buzzer
