#include "timers.h"
#include "settings.h"
#include "events.h"
#include <Arduino.h>

// ---------------------------------------------------------------------------
//  Countdown
// ---------------------------------------------------------------------------
namespace {
countdown::State cdState = countdown::IDLE;
uint32_t cdDur     = 300000;
uint32_t cdStarted = 0;
uint32_t cdAcc     = 0;
bool     cdLoaded  = false;

void cdLoad()
{
    if (cdLoaded) return;
    cdLoaded = true;
    cdDur = (uint32_t)settings.timerSec * 1000UL;
    if (cdDur == 0) cdDur = 300000;
}
}  // namespace

namespace countdown {

State state() { return cdState; }

uint32_t durationMs() { cdLoad(); return cdDur; }

static uint32_t elapsed()
{
    uint32_t e = cdAcc + (cdState == RUNNING ? millis() - cdStarted : 0);
    return e > cdDur ? cdDur : e;
}

uint32_t remainingMs() { cdLoad(); return cdDur - elapsed(); }
float progress() { cdLoad(); return cdDur ? (float)elapsed() / (float)cdDur : 0.f; }

void update()
{
    if (cdState == RUNNING && cdAcc + (millis() - cdStarted) >= cdDur) {
        cdState = IDLE;
        cdAcc = 0;
        events::post(EV_TIMER_DONE, "Your timer has finished.");
        events::changed();
    }
}

void setDuration(uint32_t seconds)
{
    cdLoad();
    if (cdState != IDLE) return;
    if (seconds < 5) seconds = 5;
    if (seconds > 99UL * 60UL + 59UL) seconds = 99UL * 60UL + 59UL;
    cdDur = seconds * 1000UL;
    settings.timerSec = (uint16_t)seconds;
    events::changed();
}

void adjust(int32_t delta)
{
    cdLoad();
    int32_t s = (int32_t)(cdDur / 1000UL) + delta;
    if (s < 5) s = 5;
    setDuration((uint32_t)s);
}

void start()
{
    cdLoad();
    if (cdState == RUNNING) return;
    if (cdState == IDLE) {
        cdAcc = 0;
        static uint16_t savedSec = 0;           // remember the last length across reboots
        if (savedSec != settings.timerSec) {
            savedSec = settings.timerSec;
            cfg::save();
        }
    }
    cdStarted = millis();
    cdState = RUNNING;
    events::changed();
}

void pause()
{
    if (cdState != RUNNING) return;
    cdAcc += millis() - cdStarted;
    cdState = PAUSED;
    events::changed();
}

void toggle() { cdState == RUNNING ? pause() : start(); }

void reset()
{
    cdState = IDLE;
    cdAcc = 0;
    events::changed();
}

}  // namespace countdown

// ---------------------------------------------------------------------------
//  Stopwatch
// ---------------------------------------------------------------------------
namespace {
bool     swRunning = false;
uint32_t swStarted = 0;
uint32_t swAcc     = 0;
uint32_t laps[MAX_LAPS];          // split times, ring buffer
int      lapTotal  = 0;
uint32_t lastSplit = 0;
}  // namespace

namespace stopwatch {

bool running() { return swRunning; }

uint32_t elapsedMs() { return swAcc + (swRunning ? millis() - swStarted : 0); }

void start()
{
    if (swRunning) return;
    swStarted = millis();
    swRunning = true;
    events::changed();
}

void stop()
{
    if (!swRunning) return;
    swAcc += millis() - swStarted;
    swRunning = false;
    events::changed();
}

void toggle() { swRunning ? stop() : start(); }

void reset()
{
    swRunning = false;
    swAcc = 0;
    lapTotal = 0;
    lastSplit = 0;
    events::changed();
}

void lap()
{
    if (!swRunning) return;
    uint32_t now = elapsedMs();
    laps[lapTotal % MAX_LAPS] = now - lastSplit;
    lastSplit = now;
    lapTotal++;
    events::changed();
}

int lapCount() { return lapTotal; }

uint32_t lapTime(int n)
{
    if (n < 0 || n >= lapTotal || n < lapTotal - MAX_LAPS) return 0;
    return laps[n % MAX_LAPS];
}

uint32_t currentLapMs() { return elapsedMs() - lastSplit; }

}  // namespace stopwatch
