#pragma once
// Screen manager: navigation, rendering loop, push-to-talk, dialogs, toasts
// and alerts.
//
// Keys everywhere:   ◀ / ▶  previous / next      ●  select
//                    hold ◀ back    hold ▶ options    hold ● talk
#include <stdint.h>
#include "display.h"
#include "input.h"
#include "textutil.h"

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
    virtual bool showTime() { return true; }
    virtual bool keepAwake() { return false; }
    virtual bool arrowRepeat() { return false; }   // value editors: hold ◀ ▶ to repeat
    virtual bool allowTalk() { return true; }
    virtual txt::Kind talkHint() { return txt::K_NOTE; }   // what a voice note here becomes
    virtual Screen* parent();                      // where "back" goes
};

// All screens (defined in the ui_*.cpp files)
extern Screen& SCR_HOME;
extern Screen& SCR_INTRO;
extern Screen& SCR_TASKS;
extern Screen& SCR_HABITS;
extern Screen& SCR_NOTES;
extern Screen& SCR_NOTE;
extern Screen& SCR_FOCUS;
extern Screen& SCR_TIMER;
extern Screen& SCR_STOPWATCH;
extern Screen& SCR_ALARMS;
extern Screen& SCR_ALARM_EDIT;
extern Screen& SCR_INSIGHTS;
extern Screen& SCR_SETTINGS;
extern Screen& SCR_DEVICE;
extern Screen& SCR_FOOD;           // v4.1
extern Screen& SCR_FOOD_PICK;
extern Screen& SCR_FOOD_QTY;

// Home cards defined outside ui_home.cpp (v4.1)
namespace cards {
void food(Gfx& g);
void battery(Gfx& g);
}

namespace ui {

typedef void (*ChoiceFn)(int choice);

void begin();
void update();
bool keepAwake();                // an alert, a recording or a running timer screen is visible

void open(Screen& s);            // go forward (slides in from the right)
void back();                     // go to parent (slides in from the left)
void home();                     // straight to the card deck
Screen& current();
void invalidate();
void slide(int dir);             // animate the next frame (card flips)

void toast(const char* text);
void menu(const char* title, const char* const* items, int count, ChoiceFn fn, int sel = 0);
void confirm(const char* title, const char* text, ChoiceFn fn);   // fn(1) on "yes"
void edgeHint();                 // "hold ◀ to go back" when a list can't move further

// Cards on the home screen (in order) and the app each one opens
int  cardCount();                // cards shown (v4.2: you can hide and reorder them)
int  cardFor(Screen* app);       // -1 if the app has no card (or it is hidden)
void openCard(int index);        // show a card on the home screen (web "open app")
// v4.2 card deck: every card there is, and which are shown in which order
int  allCardCount();
const char* allCardName(int i);
int  cardOrder(uint8_t* out, int max);                 // indices into the full list, Today first
bool setCardOrder(const uint8_t* order, int n);        // Today is always kept first

}  // namespace ui
