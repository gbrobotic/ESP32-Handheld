#pragma once
// Button driver: debounced, non-blocking, with long-press and auto-repeat.
//
//   LEFT / RIGHT : PRESS on press-down, then REPEAT while held (accelerates)
//   OK / HOME    : PRESS on release, LONG after ~0.6 s held (no PRESS then)
#include <stdint.h>

enum Key : uint8_t { KEY_LEFT = 0, KEY_OK, KEY_RIGHT, KEY_HOME, KEY_COUNT };
enum KeyAction : uint8_t { PRESS = 0, LONG_PRESS, REPEAT };

struct KeyEvent {
    Key       key;
    KeyAction action;
    bool is(Key k, KeyAction a = PRESS) const { return key == k && action == a; }
    // PRESS or REPEAT (for arrow keys)
    bool step(Key k) const { return key == k && (action == PRESS || action == REPEAT); }
};

namespace input {

void begin();
void update();                    // sample buttons, call as often as possible
bool pop(KeyEvent& out);
bool anyDown();
void suppress();                  // ignore keys held right now until they are released
uint32_t lastActivity();          // millis() of the last key change
void inject(Key key, KeyAction action);   // simulator / remote control

}  // namespace input
