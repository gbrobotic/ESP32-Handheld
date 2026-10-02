// Tasks and Habits
//   ◀ ▶ move    ● done    hold ▶ options    hold ● add by voice    hold ◀ back
#include "ui.h"
#include "widgets.h"
#include "tasks.h"
#include "habits.h"
#include "notes.h"
#include "buzzer.h"
#include "timekeeper.h"
#include "net.h"
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

void keepVisible(int sel, int& first, int visible, int total)
{
    if (sel < first) first = sel;
    if (sel >= first + visible) first = sel - visible + 1;
    if (first > total - visible) first = total - visible;
    if (first < 0) first = 0;
}

// Move a list selection without wrapping; at the ends, remind how to go back.
bool step(const KeyEvent& e, int& sel, int count)
{
    if (e.is(KEY_PREV)) {
        if (sel > 0) sel--;
        else ui::edgeHint();
        return true;
    }
    if (e.is(KEY_NEXT)) {
        if (sel < count - 1) sel++;
        return true;
    }
    return false;
}

void emptyState(Gfx& g, Icon ic, const char* title, const char* say)
{
    w::arc(g, W / 2, 118, 30, 1.0f, 0, 360, LINE);
    w::icon(g, ic, W / 2, 118, 24, TEXT2);
    w::text(g, title, W / 2, 176, F_GREET, TEXT, CENTER);
    if (notes::micFitted()) {
        w::rich(g, "Hold " KEY_C " and say", W / 2, 210, F_BODY, TEXT3, CENTER);
        w::text(g, say, W / 2, 232, F_BODY, TEXT2, CENTER);
    } else {
        w::text(g, "Add them from the web app", W / 2, 210, F_BODY, TEXT3, CENTER);
        char url[40];
        snprintf(url, sizeof(url), "%s.local", net::hostname());
        w::text(g, url, W / 2, 232, F_BODY, TEXT2, CENTER);
    }
}

// ===========================================================================
//  Tasks
// ===========================================================================
int taskSel = 0, taskFirst = 0;

const char* const TASK_MENU_STAR[]   = {"Star", "Move up", "Move down", "Delete", "Clear completed"};
const char* const TASK_MENU_UNSTAR[] = {"Unstar", "Move up", "Move down", "Delete", "Clear completed"};

void onTaskDelete(int yes)
{
    if (yes && tasks::remove(taskSel)) ui::toast("Task deleted");
}

void onTaskMenu(int c)
{
    switch (c) {
        case 0: tasks::setStarred(taskSel, !tasks::at(taskSel).starred); break;
        case 1: if (tasks::move(taskSel, -1)) taskSel--; break;
        case 2: if (tasks::move(taskSel, +1)) taskSel++; break;
        case 3: ui::confirm("Delete task?", tasks::at(taskSel).name, onTaskDelete); break;
        case 4: {
            int n = tasks::clearDone();
            char b[32];
            if (n) snprintf(b, sizeof(b), "Cleared %d task%s", n, n == 1 ? "" : "s");
            else snprintf(b, sizeof(b), "Nothing to clear");
            ui::toast(b);
            break;
        }
    }
}

class TasksScreen : public Screen
{
    static constexpr int ROW_H = 44, VISIBLE = 5;

public:
    txt::Kind talkHint() override { return txt::K_TASK; }

    bool key(const KeyEvent& e) override
    {
        int n = tasks::count();
        if (!n) return false;
        if (step(e, taskSel, n)) return true;
        if (e.is(KEY_SELECT)) {
            tasks::toggle(taskSel);
            if (tasks::at(taskSel).done) buzzer::play(buzzer::SUCCESS);
            return true;
        }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            ui::menu(tasks::at(taskSel).name, tasks::at(taskSel).starred ? TASK_MENU_UNSTAR : TASK_MENU_STAR, 5, onTaskMenu);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        int n = tasks::count(), open = n - tasks::doneCount();
        char right[16];
        snprintf(right, sizeof(right), "%d LEFT", open);
        w::header(g, "Tasks", n ? right : nullptr);
        if (!n) {
            emptyState(g, ICON_TASKS, "No tasks yet", "\"task buy cables\"");
            w::softkeys(g, "Back", nullptr, nullptr);
            return;
        }
        if (taskSel >= n) taskSel = n - 1;
        keepVisible(taskSel, taskFirst, VISIBLE, n);
        for (int row = 0; row < VISIBLE && taskFirst + row < n; row++) {
            int i = taskFirst + row;
            const Task& t = tasks::at(i);
            int y = TOP + row * ROW_H;
            bool s = i == taskSel;
            uint16_t bg = s ? SURF : BG;
            if (s) w::selection(g, y, ROW_H - 1);
            int cy = y + ROW_H / 2;
            w::checkCircle(g, PAD + 9, cy, 9, t.done, bg);
            int maxW = W - 2 * PAD - 32 - (t.starred ? 14 : 0);
            w::text(g, t.name, PAD + 30, cy, F_BODY, t.done ? TEXT3 : TEXT, LEFT, maxW);
            if (t.done) {
                int tw = w::textWidth(g, t.name, F_BODY);
                g.drawFastHLine(PAD + 30, cy, tw < maxW ? tw : maxW, TEXT3);
            }
            if (t.starred) g.fillSmoothCircle(W - PAD - 3, cy, 3, accent());
            if (!s && i + 1 != taskSel && row + 1 < VISIBLE && i + 1 < n) w::rule(g, y + ROW_H - 1, PAD + 30, W - PAD);
        }
        w::scrollbar(g, W - 4, TOP + 2, VISIBLE * ROW_H - 4, taskFirst, VISIBLE, n);
        w::softkeys(g, "Back", tasks::at(taskSel).done ? "Undo" : "Done", "More");
    }
} tasksScreen;

// ===========================================================================
//  Habits
// ===========================================================================
int habitSel = 0, habitFirst = 0;

const char* const HABIT_MENU[] = {"Move up", "Move down", "Delete"};

void onHabitDelete(int yes)
{
    if (yes && habits::remove(habitSel)) ui::toast("Habit deleted");
}

void onHabitMenu(int c)
{
    switch (c) {
        case 0: if (habits::move(habitSel, -1)) habitSel--; break;
        case 1: if (habits::move(habitSel, +1)) habitSel++; break;
        case 2: ui::confirm("Delete habit?", "Its streak and history will be lost.", onHabitDelete); break;
    }
}

class HabitsScreen : public Screen
{
    static constexpr int ROW_H = 54, VISIBLE = 4;

public:
    txt::Kind talkHint() override { return txt::K_HABIT; }

    bool key(const KeyEvent& e) override
    {
        int n = habits::count();
        if (!n) return false;
        if (step(e, habitSel, n)) return true;
        if (e.is(KEY_SELECT)) {
            if (habits::toggleToday(habitSel) && habits::doneToday(habitSel)) {
                buzzer::play(buzzer::SUCCESS);
                int s = habits::currentStreak(habitSel);
                if (s > 1) {
                    char b[32];
                    snprintf(b, sizeof(b), "%d day streak", s);
                    ui::toast(b);
                }
            }
            return true;
        }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            ui::menu(habits::at(habitSel).name, HABIT_MENU, 3, onHabitMenu);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        int n = habits::count();
        char right[20];
        snprintf(right, sizeof(right), "%d/%d TODAY", habits::doneTodayCount(), n);
        w::header(g, "Habits", n ? right : nullptr);
        if (!n) {
            emptyState(g, ICON_FLAME, "No habits yet", "\"habit read 20 minutes\"");
            w::softkeys(g, "Back", nullptr, nullptr);
            return;
        }
        if (habitSel >= n) habitSel = n - 1;
        keepVisible(habitSel, habitFirst, VISIBLE, n);
        struct tm t;
        bool ok = clk::local(t);
        for (int row = 0; row < VISIBLE && habitFirst + row < n; row++) {
            int i = habitFirst + row;
            const Habit& h = habits::at(i);
            int y = TOP + row * ROW_H;
            bool s = i == habitSel;
            uint16_t bg = s ? SURF : BG;
            if (s) w::selection(g, y, ROW_H - 1);
            bool done = habits::doneToday(i);
            w::checkCircle(g, PAD + 9, y + 18, 9, done, bg);
            int streak = habits::currentStreak(i);
            char sb[8];
            snprintf(sb, sizeof(sb), "%d", streak);
            int sw = w::labelWidth(g, sb, 0);
            w::text(g, h.name, PAD + 30, y + 18, F_BODY, TEXT, LEFT, W - 2 * PAD - 56 - sw);
            w::label(g, sb, W - PAD, y + 18, streak ? TEXT2 : TEXT4, RIGHT, 0);
            w::icon(g, ICON_FLAME, W - PAD - sw - 8, y + 18, 11, streak ? accent() : TEXT4, bg);
            // last 7 days, today on the right
            for (int k = 0; k < 7; k++) {
                int daysAgo = 6 - k;
                int dx = PAD + 33 + k * 14;
                int dy = y + 39;
                if (habits::doneOn(i, daysAgo)) g.fillSmoothCircle(dx, dy, 3, daysAgo == 0 ? accent() : TEXT2);
                else if (daysAgo == 0) w::arc(g, dx, dy, 3, 1.0f, 0, 360, TEXT3);
                else g.fillSmoothCircle(dx, dy, 2, TEXT4);
            }
            if (s && ok) {
                char wd[4];
                snprintf(wd, sizeof(wd), "%.3s", clk::weekdayShort(t.tm_wday));
                w::label(g, wd, PAD + 33 + 6 * 14 + 10, y + 39, TEXT3, LEFT, 1);
            }
            if (!s && i + 1 != habitSel && row + 1 < VISIBLE && i + 1 < n) w::rule(g, y + ROW_H - 1, PAD + 30, W - PAD);
        }
        w::scrollbar(g, W - 4, TOP + 2, VISIBLE * ROW_H - 4, habitFirst, VISIBLE, n);
        w::softkeys(g, "Back", habits::doneToday(habitSel) ? "Undo" : "Done", "More");
    }
} habitsScreen;

}  // namespace

Screen& SCR_TASKS = tasksScreen;
Screen& SCR_HABITS = habitsScreen;
