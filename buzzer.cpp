#include "buzzer.h"
#include "config.h"
#include "settings.h"
#include "recorder.h"
#include <Arduino.h>

namespace {

constexpr int BUZZER_PIN = PIN_BUZZER;   // int, so "-1 = not fitted" works
constexpr int LIGHT_PIN  = PIN_REC_LED;  // status light: flashes alerts when there is no buzzer

struct Step { uint16_t freq; uint16_t ms; };   // freq 0 = silence

const Step P_CLICK[]     = {{4000, 6}};
const Step P_TICK[]      = {{3000, 18}};
const Step P_SUCCESS[]   = {{2600, 45}, {0, 45}, {3400, 70}};
const Step P_ERROR[]     = {{900, 120}, {0, 60}, {900, 160}};
const Step P_NOTIFY[]    = {{3000, 70}, {0, 70}, {3000, 70}};
const Step P_STARTUP[]   = {{2000, 40}, {0, 30}, {2600, 40}, {0, 30}, {3200, 60}};
const Step P_ALARM[]     = {{2800, 110}, {0, 70}, {2800, 110}, {0, 70}, {2800, 110}, {0, 70},
                            {2800, 110}, {0, 650}};
const Step P_TIMER[]     = {{3300, 90}, {0, 90}, {3300, 90}, {0, 700}};
const Step P_CHIME[]     = {{2400, 160}, {0, 60}, {3000, 160}, {0, 60}, {3600, 260}, {0, 1600}};
const Step P_REC_START[] = {{3200, 30}};
const Step P_REC_STOP[]  = {{2400, 30}, {0, 40}, {2400, 30}};

struct Pattern { const Step* steps; uint8_t len; bool loop; };

#define PAT(a, loop) { a, (uint8_t)(sizeof(a) / sizeof(a[0])), loop }
const Pattern PATTERNS[] = {
    PAT(P_CLICK, false), PAT(P_TICK, false), PAT(P_SUCCESS, false), PAT(P_ERROR, false),
    PAT(P_NOTIFY, false), PAT(P_ALARM, true), PAT(P_TIMER, true), PAT(P_CHIME, true),
    PAT(P_STARTUP, false), PAT(P_REC_START, false), PAT(P_REC_STOP, false),
};

const Pattern* current = nullptr;
uint8_t  stepIdx = 0;
uint32_t stepStart = 0;
bool     lightMode = false;      // no buzzer: this pattern is shown on the status light

void light(bool on)
{
#ifndef HH_SIM
    if (LIGHT_PIN < 0) return;
    on = on || recorder::active();           // never switch the recording light off mid-recording
    pinMode(LIGHT_PIN, OUTPUT);
    digitalWrite(LIGHT_PIN, (on ^ (REC_LED_ACTIVE_LOW != 0)) ? HIGH : LOW);
#else
    (void)on;
#endif
}

void output(uint16_t freq)
{
    if (lightMode) { light(freq != 0); return; }
#ifndef HH_SIM
    if (BUZZER_PIN < 0) return;
#if BUZZER_PASSIVE
    if (freq) tone(BUZZER_PIN, freq);
    else      noTone(BUZZER_PIN);
#else
    digitalWrite(BUZZER_PIN, freq ? HIGH : LOW);
#endif
#else
    (void)freq;
#endif
}

void beginStep()
{
    stepStart = millis();
    output(current->steps[stepIdx].freq);
}

}  // namespace

namespace buzzer {

bool fitted() { return BUZZER_PIN >= 0; }

void begin()
{
#ifndef HH_SIM
    if (BUZZER_PIN >= 0) {
        pinMode(BUZZER_PIN, OUTPUT);
        digitalWrite(BUZZER_PIN, LOW);
    }
#endif
}

void play(Sound s)
{
    bool alert = (s == ALARM || s == TIMER || s == CHIME);
    if (BUZZER_PIN < 0 && !(alert && LIGHT_PIN >= 0)) return;   // nothing to play it on
    if (s == CLICK && !settings.keyClick) return;
    bool important = alert || s == REC_START || s == REC_STOP;
    if (!important && s != CLICK && !settings.sounds) return;
    if (current && current->loop && !alert) return;            // don't interrupt an alarm
    if (current) output(0);
    lightMode = BUZZER_PIN < 0;
    current = &PATTERNS[s];
    stepIdx = 0;
    beginStep();
}

void stop()
{
    if (current) output(0);
    current = nullptr;
    lightMode = false;
}

bool busy() { return current != nullptr; }

void update()
{
    if (!current) return;
    if (millis() - stepStart < current->steps[stepIdx].ms) return;
    stepIdx++;
    if (stepIdx >= current->len) {
        if (!current->loop) { stop(); return; }
        stepIdx = 0;
    }
    beginStep();
}

}  // namespace buzzer
