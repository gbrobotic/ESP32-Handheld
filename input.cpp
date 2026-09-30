#include "input.h"
#include "config.h"
#include <Arduino.h>

namespace {

const uint32_t DEBOUNCE_MS     = 25;
const uint32_t LONG_MS         = 600;
const uint32_t REPEAT_DELAY_MS = 420;
const uint32_t REPEAT_SLOW_MS  = 110;
const uint32_t REPEAT_FAST_MS  = 45;
const uint32_t ACCEL_AFTER_MS  = 1600;

struct KeyState {
    bool     raw;
    bool     down;           // debounced state
    uint32_t rawChanged;
    uint32_t pressedAt;
    uint32_t lastRepeat;
    bool     longFired;
    bool     suppressed;
};

KeyState ks[KEY_COUNT];

constexpr int QLEN = 16;
KeyEvent queue[QLEN];
int qHead = 0, qTail = 0;
uint32_t lastAct = 0;

bool isArrow(int k) { return k == KEY_LEFT || k == KEY_RIGHT; }

void push(Key k, KeyAction a)
{
    int next = (qHead + 1) % QLEN;
    if (next == qTail) return;           // queue full: drop
    queue[qHead] = {k, a};
    qHead = next;
    lastAct = millis();
}

bool readRaw(int k)
{
#ifdef HH_SIM
    (void)k;
    return false;
#else
    static const uint8_t PINS[KEY_COUNT] = {PIN_BTN_LEFT, PIN_BTN_OK, PIN_BTN_RIGHT, PIN_BTN_HOME};
    return digitalRead(PINS[k]) == LOW;
#endif
}

}  // namespace

namespace input {

void begin()
{
#ifndef HH_SIM
    pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
    pinMode(PIN_BTN_OK, INPUT_PULLUP);
    pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
    pinMode(PIN_BTN_HOME, INPUT_PULLUP);
#endif
    for (auto& s : ks) s = KeyState{};
    lastAct = millis();
}

void update()
{
    uint32_t now = millis();
    for (int k = 0; k < KEY_COUNT; k++) {
        KeyState& s = ks[k];
        bool raw = readRaw(k);
        if (raw != s.raw) {
            s.raw = raw;
            s.rawChanged = now;
        }
        if (s.down != s.raw && now - s.rawChanged >= DEBOUNCE_MS) {
            s.down = s.raw;
            lastAct = now;
            if (s.down) {
                s.pressedAt = now;
                s.lastRepeat = now;
                s.longFired = false;
                if (!s.suppressed && isArrow(k)) push((Key)k, PRESS);
            } else {
                if (!s.suppressed && !isArrow(k) && !s.longFired) push((Key)k, PRESS);
                s.suppressed = false;
            }
        }
        if (s.down && !s.suppressed) {
            uint32_t held = now - s.pressedAt;
            if (isArrow(k)) {
                if (held >= REPEAT_DELAY_MS) {
                    uint32_t every = held > ACCEL_AFTER_MS ? REPEAT_FAST_MS : REPEAT_SLOW_MS;
                    if (now - s.lastRepeat >= every) {
                        s.lastRepeat = now;
                        push((Key)k, REPEAT);
                    }
                }
            } else if (!s.longFired && held >= LONG_MS) {
                s.longFired = true;
                push((Key)k, LONG_PRESS);
            }
        }
    }
}

bool pop(KeyEvent& out)
{
    if (qTail == qHead) return false;
    out = queue[qTail];
    qTail = (qTail + 1) % QLEN;
    return true;
}

bool anyDown()
{
    for (int k = 0; k < KEY_COUNT; k++)
        if (ks[k].down || readRaw(k)) return true;
    return false;
}

void suppress()
{
    for (auto& s : ks)
        if (s.down || s.raw) s.suppressed = true;
    qHead = qTail = 0;
}

uint32_t lastActivity() { return lastAct; }

void inject(Key key, KeyAction action) { push(key, action); }

}  // namespace input
