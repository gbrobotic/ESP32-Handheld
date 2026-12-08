#pragma once
// Week plan (v4.2). A plan written by an AI (or by hand) in the fixed format
// is pasted into the web app, which checks it and sends it here.
//
//  - Plan tasks fall on a date ("Mon", "2026-12-15") or repeat on weekdays
//    ("Daily", "Mon-Fri"), optionally at a time ("09:00").
//  - Each day the day's tasks are put on the normal task list (timed ones
//    first, as "09:00 Call the fab"). Finished ones leave the list the next
//    day; unfinished ones stay until you tick or delete them.
//  - A timed task that is not done yet raises a reminder at its time
//    (screen on + chime, or the LED flash without a buzzer).
//  - importText() also fills habits, alarms and the food plan.
#include <stdint.h>
#include <stddef.h>
#include <time.h>
#include "config.h"

constexpr int PLAN_MAX = 48;

struct PlanTask {
    char    name[NAME_LEN];
    int32_t day;          // day number (clk::today()) for a one-off, 0 = repeats on `days`
    int16_t minute;       // minute of the day, -1 = no time
    uint8_t days;         // repeating: bit0 = Sunday ... bit6 = Saturday
    uint8_t star;
};

struct PlanImport {
    int tasks, habits, alarms, foods, newFoods;     // added
    int skipped;                                    // lines that did not fit (list full, unknown food, ...)
    char note[72];                                  // first problem, for the web app
};

namespace plan {

void begin();
void update();                       // call from loop(): new day, reminders

int  count();
const PlanTask& at(int i);
bool dueOn(const PlanTask& t, int32_t day, int wday);
int  dueToday();                     // plan tasks that fall on today

void clear();                        // forget the plan; its unfinished tasks leave today's list
bool importText(const char* text, PlanImport& out);   // the web app's checked plan (see plan.cpp)

bool nextReminder(time_t& when);     // earliest reminder still to come (for deep sleep)
uint16_t reminderTask();             // task id of the reminder on screen
void snooze(int minutes);            // remind again later

}  // namespace plan
