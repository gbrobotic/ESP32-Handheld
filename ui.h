#pragma once
// Screen manager: navigation, rendering loop, dialogs, toasts and alerts.
#include <stdint.h>
#include "display.h"
#include "input.h"

class Screen
{
public:
    virtual ~Screen() {}
    virtual void enter() {}
    virtual void leave() {}
    virtual void draw(Gfx& g) = 0;
    virtual bool key(const KeyEvent& e) = 0;       // return true when handled
    virtual uint16_t refreshMs() { return 1000; }  // periodic redraw while visible
    virtual bool showStatusBar() { return true; }
    virtual bool keepAwake() { return false; }
    virtual Screen* parent();                      // where "back" goes
};

// All screens (defined in the ui_*.cpp files)
extern Screen& SCR_HOME;
extern Screen& SCR_LAUNCHER;
extern Screen& SCR_TASKS;
extern Screen& SCR_HABITS;
extern Screen& SCR_FOCUS;
extern Screen& SCR_TIMER;
extern Screen& SCR_STOPWATCH;
extern Screen& SCR_ALARMS;
extern Screen& SCR_ALARM_EDIT;
extern Screen& SCR_STATS;
extern Screen& SCR_SETTINGS;
extern Screen& SCR_DEVICE;

namespace ui {

typedef void (*ChoiceFn)(int choice);

void begin();
void update();
bool keepAwake();                // an alert or a running timer screen is visible

void open(Screen& s);           // go forward (slides in from the right)
void back();                     // go to parent (slides in from the left)
void home();                     // straight to the watch face
Screen& current();
void invalidate();

void toast(const char* text);
void menu(const char* title, const char* const* items, int count, ChoiceFn fn);
void confirm(const char* title, const char* text, ChoiceFn fn);   // fn(1) on "yes"

// App registry (launcher order)
struct AppInfo {
    const char* name;
    uint8_t     icon;       // Icon enum (widgets.h)
    uint16_t    color;
    Screen*     screen;
};
int  appCount();
const AppInfo& app(int index);
void openApp(int index);

}  // namespace ui
