#pragma once
// Countdown timer and stopwatch.
#include <stdint.h>
#include "config.h"

namespace countdown {

enum State : uint8_t { IDLE, RUNNING, PAUSED };

void update();
void setDuration(uint32_t seconds);      // only while idle
void adjust(int32_t deltaSeconds);       // only while idle
void start();
void pause();
void toggle();
void reset();

State    state();
uint32_t durationMs();
uint32_t remainingMs();
float    progress();

}  // namespace countdown

namespace stopwatch {

void start();
void stop();
void toggle();
void reset();
void lap();

bool     running();
uint32_t elapsedMs();
int      lapCount();                     // total laps recorded (may exceed MAX_LAPS)
uint32_t lapTime(int n);                 // split of lap n (0 = first), newest kept
uint32_t currentLapMs();

}  // namespace stopwatch
