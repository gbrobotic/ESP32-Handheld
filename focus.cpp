#include "focus.h"
#include "settings.h"
#include "stats.h"
#include "events.h"
#include <Arduino.h>

namespace {
focus::Phase ph    = focus::FOCUS;
focus::State st    = focus::IDLE;
uint32_t durMs     = 25UL * 60UL * 1000UL;
uint32_t startedAt = 0;      // millis() when the current run started
uint32_t accMs     = 0;      // elapsed time before the current run
uint8_t  cycle     = 0;      // completed focus sessions in this cycle

uint32_t lengthFor(focus::Phase p)
{
    uint32_t m = p == focus::FOCUS ? settings.focusMin
               : p == focus::SHORT_BREAK ? settings.shortBreakMin
               : settings.longBreakMin;
    if (m == 0) m = 1;
    return m * 60UL * 1000UL;
}

void enter(focus::Phase p, bool run)
{
    ph = p;
    durMs = lengthFor(p);
    accMs = 0;
    st = run ? focus::RUNNING : focus::IDLE;
    startedAt = millis();
    events::changed();
}

void logPartialFocus()
{
    if (ph != focus::FOCUS) return;
    uint32_t min = focus::elapsedMs() / 60000UL;
    if (min > 0) stats::addFocus((uint16_t)min, false);
}

void complete()
{
    if (ph == focus::FOCUS) {
        stats::addFocus((uint16_t)(durMs / 60000UL), true);
        cycle++;
        bool longBreak = cycle >= focus::sessionsPerCycle();
        events::post(EV_FOCUS_DONE, longBreak ? "Great work. Take a long break." : "Focus done. Take a short break.");
        enter(longBreak ? focus::LONG_BREAK : focus::SHORT_BREAK, settings.autoBreak);
    } else {
        if (ph == focus::LONG_BREAK) cycle = 0;
        events::post(EV_BREAK_DONE, "Break over. Ready to focus?");
        enter(focus::FOCUS, false);
    }
}
}  // namespace

namespace focus {

uint8_t sessionsPerCycle()
{
    uint8_t n = settings.sessionsPerCycle;
    return n < 2 ? 4 : n;
}

uint32_t elapsedMs()
{
    uint32_t e = accMs + (st == RUNNING ? (millis() - startedAt) : 0);
    return e > durMs ? durMs : e;
}

uint32_t durationMs() { return durMs; }
uint32_t remainingMs() { return durMs - elapsedMs(); }
float progress() { return durMs ? (float)elapsedMs() / (float)durMs : 0.f; }
Phase phase() { return ph; }
State state() { return st; }
uint8_t sessionInCycle() { return cycle; }

const char* phaseName(Phase p)
{
    switch (p) {
        case FOCUS:       return "FOCUS";
        case SHORT_BREAK: return "SHORT BREAK";
        default:          return "LONG BREAK";
    }
}

void update()
{
    if (st == RUNNING && accMs + (millis() - startedAt) >= durMs) complete();
}

void start()
{
    if (st == RUNNING) return;
    if (st == IDLE) { durMs = lengthFor(ph); accMs = 0; }
    startedAt = millis();
    st = RUNNING;
    events::changed();
}

void pause()
{
    if (st != RUNNING) return;
    accMs += millis() - startedAt;
    st = PAUSED;
    events::changed();
}

void toggle() { st == RUNNING ? pause() : start(); }

void reset()
{
    logPartialFocus();
    enter(ph, false);
}

void skip()
{
    logPartialFocus();
    if (ph == FOCUS) {
        bool longBreak = (cycle + 1) >= sessionsPerCycle();
        enter(longBreak ? LONG_BREAK : SHORT_BREAK, false);
    } else {
        if (ph == LONG_BREAK) cycle = 0;
        enter(FOCUS, false);
    }
}

void resetCycle()
{
    logPartialFocus();
    cycle = 0;
    enter(FOCUS, false);
}

void applySettings()
{
    if (st == IDLE) {
        durMs = lengthFor(ph);
        events::changed();
    }
}

}  // namespace focus
