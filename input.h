#pragma once
// Three-button driver: debounced, non-blocking, separate pins or one analog
// pin with a resistor ladder.
//
//  Normal mode (lists, cards):
//    PRESS       on release after a short tap
//    LONG_PRESS  once the key has been held (◀ back, ▶ options, ● talk)
//    RELEASE     when a key that fired LONG_PRESS is let go (● stops recording)
//  Repeat mode (value editors, see setRepeat):
//    ◀ ▶ send PRESS on press-down, then REPEAT while held (accelerating)
#include <stdint.h>

enum Key : uint8_t { KEY_PREV = 0, KEY_SELECT, KEY_NEXT, KEY_COUNT };
enum KeyAction : uint8_t { PRESS = 0, LONG_PRESS, REPEAT, RELEASE };

struct KeyEvent {
    Key       key;
    KeyAction action;
    bool is(Key k, KeyAction a = PRESS) const { return key == k && action == a; }
    bool step(Key k) const { return key == k && (action == PRESS || action == REPEAT); }
};

namespace input {

void begin();
void update();                    // sample buttons, call as often as possible
bool pop(KeyEvent& out);
bool anyDown();
bool isDown(Key k);
void suppress();                  // ignore keys held right now until they are released
void setRepeat(bool arrowsRepeat);
uint32_t lastActivity();          // millis() of the last key change
void inject(Key key, KeyAction action);   // simulator / remote control

}  // namespace input
