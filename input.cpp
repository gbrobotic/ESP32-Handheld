#include "input.h"
#include "config.h"
#include <Arduino.h>

namespace {

const uint32_t DEBOUNCE_MS     = 25;
const uint32_t TALK_MS         = 380;     // hold ● -> push-to-talk
const uint32_t HOLD_MS         = 550;     // hold ◀ / ▶
const uint32_t REPEAT_DELAY_MS = 400;
const uint32_t REPEAT_SLOW_MS  = 120;
const uint32_t REPEAT_FAST_MS  = 45;
const uint32_t ACCEL_AFTER_MS  = 1500;

struct KeyState {
    bool     raw;
    bool     down;            // debounced state
    uint32_t rawChanged;
    uint32_t pressedAt;
    uint32_t lastRepeat;
    bool     longFired;
    bool     suppressed;
    bool     repeating;       // this press uses repeat mode
};

KeyState ks[KEY_COUNT];
bool repeatArrows = false;

constexpr int QLEN = 16;
KeyEvent queue[QLEN];
int qHead = 0, qTail = 0;
uint32_t lastAct = 0;

bool isArrow(int k) { return k == KEY_PREV || k == KEY_NEXT; }

void push(Key k, KeyAction a)
{
    int next = (qHead + 1) % QLEN;
    if (next == qTail) return;           // queue full: drop
    queue[qHead] = {k, a};
    qHead = next;
    lastAct = millis();
}

void readRaw(bool out[KEY_COUNT])
{
#ifdef HH_SIM
    for (int k = 0; k < KEY_COUNT; k++) out[k] = false;
#elif BUTTONS_LADDER
    int mv = analogReadMilliVolts(PIN_BTN_LADDER);
    int key = mv < LADDER_PREV_MV ? KEY_PREV : mv < LADDER_SELECT_MV ? KEY_SELECT : mv < LADDER_NEXT_MV ? KEY_NEXT : -1;
#if DISPLAY_FLIP
    if (key == KEY_PREV) key = KEY_NEXT; else if (key == KEY_NEXT) key = KEY_PREV;
#endif
#if defined(SWAP_ARROW_KEYS) && SWAP_ARROW_KEYS
    if (key == KEY_PREV) key = KEY_NEXT; else if (key == KEY_NEXT) key = KEY_PREV;
#endif
    for (int k = 0; k < KEY_COUNT; k++) out[k] = (k == key);
#else
    out[KEY_PREV]   = digitalRead(PIN_BTN_PREV) == LOW;
    out[KEY_SELECT] = digitalRead(PIN_BTN_SELECT) == LOW;
    out[KEY_NEXT]   = digitalRead(PIN_BTN_NEXT) == LOW;
#endif
}

}  // namespace

namespace input {

void begin()
{
#ifndef HH_SIM
#if BUTTONS_LADDER
    pinMode(PIN_BTN_LADDER, INPUT);          // external 10k pull-up (see config.h)
    analogSetPinAttenuation(PIN_BTN_LADDER, ADC_11db);
#else
    pinMode(PIN_BTN_PREV, INPUT_PULLUP);
    pinMode(PIN_BTN_SELECT, INPUT_PULLUP);
    pinMode(PIN_BTN_NEXT, INPUT_PULLUP);
#endif
#endif
    for (auto& s : ks) s = KeyState{};
    lastAct = millis();
}

void setRepeat(bool on) { repeatArrows = on; }

void update()
{
    uint32_t now = millis();
    bool raw[KEY_COUNT];
    readRaw(raw);
    for (int k = 0; k < KEY_COUNT; k++) {
        KeyState& s = ks[k];
        if (raw[k] != s.raw) {
            s.raw = raw[k];
            s.rawChanged = now;
        }
        if (s.down != s.raw && now - s.rawChanged >= DEBOUNCE_MS) {
            s.down = s.raw;
            lastAct = now;
            if (s.down) {
                s.pressedAt = now;
                s.lastRepeat = now;
                s.longFired = false;
                s.repeating = repeatArrows && isArrow(k);
                if (!s.suppressed && s.repeating) push((Key)k, PRESS);
            } else {
                if (!s.suppressed && !s.repeating) push((Key)k, s.longFired ? RELEASE : PRESS);
                s.suppressed = false;
            }
        }
        if (s.down && !s.suppressed) {
            uint32_t held = now - s.pressedAt;
            if (s.repeating) {
                if (held >= REPEAT_DELAY_MS) {
                    uint32_t every = held > ACCEL_AFTER_MS ? REPEAT_FAST_MS : REPEAT_SLOW_MS;
                    if (now - s.lastRepeat >= every) {
                        s.lastRepeat = now;
                        push((Key)k, REPEAT);
                    }
                }
            } else if (!s.longFired && held >= (k == KEY_SELECT ? TALK_MS : HOLD_MS)) {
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

bool isDown(Key k) { return ks[k].down; }

bool anyDown()
{
    bool raw[KEY_COUNT];
    readRaw(raw);
    for (int k = 0; k < KEY_COUNT; k++)
        if (ks[k].down || raw[k]) return true;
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
