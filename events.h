#pragma once
// Tiny event queue that decouples the models / web server from the UI.
#include <stdint.h>

enum EventKind : uint8_t {
    EV_CHANGED,       // some data changed -> redraw
    EV_TOAST,         // short message at the bottom of the screen
    EV_TIMER_DONE,    // countdown finished
    EV_FOCUS_DONE,    // focus session finished (break starts)
    EV_BREAK_DONE,    // break finished
    EV_NOTE_FILED,    // a voice note became a task / habit (text = what was created)
    EV_REMINDER,      // v4.2: a planned task's time has come (text = the task)
};

struct Event {
    EventKind kind;
    char      text[56];
};

namespace events {

void post(EventKind kind, const char* text = nullptr);
bool pop(Event& out);

void changed();              // shorthand for post(EV_CHANGED) + revision bump
uint32_t revision();         // increments on every data change (used by the web UI)

}  // namespace events
