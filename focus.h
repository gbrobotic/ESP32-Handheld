#pragma once
// Pomodoro engine: focus -> short break -> focus ... -> long break.
#include <stdint.h>

namespace focus {

enum Phase : uint8_t { FOCUS, SHORT_BREAK, LONG_BREAK };
enum State : uint8_t { IDLE, RUNNING, PAUSED };

void update();                 // call from loop()

void start();
void pause();
void toggle();                 // start / pause / resume
void reset();                  // back to the start of the current phase
void skip();                   // jump to the next phase
void resetCycle();             // back to focus #1

Phase    phase();
State    state();
uint32_t durationMs();
uint32_t remainingMs();
uint32_t elapsedMs();
float    progress();           // 0..1
uint8_t  sessionInCycle();     // completed focus sessions in this cycle
uint8_t  sessionsPerCycle();
const char* phaseName(Phase p);

void applySettings();          // re-read lengths from settings (when idle)

}  // namespace focus
