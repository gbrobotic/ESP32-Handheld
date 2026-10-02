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
    g.fillArc(W / 2, 116, 30, 32, 0, 360, TEXT4);
    w::icon(g, ic, W / 2, 116, 26, TEXT2);
    w::text(g, title, W / 2, 174, F_TITLE, TEXT, CENTER);
    if (notes::micFitted()) {
        w::rich(g, "Hold " KEY_C " and say", W / 2, 206, F_BODY, TEXT3, CENTER);
        w::text(g, say, W / 2, 228, F_BODY, TEXT2, CENTER);
    } else {
        w::text(g, "Add them from the web app", W / 2, 206, F_BODY, TEXT3, CENTER);
        char url[40];
        snprintf(url, sizeof(url), "%s.local", net::hostname());
        w::text(g, url, W / 2, 228, F_BODY, TEXT2, CENTER);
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
    static constexpr int ROW_H = 34, VISIBLE = 6;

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
        w::header(g, "TASKS", n ? right : nullptr);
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
            int y = TOP + 2 + row * ROW_H;
            bool s = i == taskSel;
            uint16_t bg = s ? SURF2 : BG;
            if (s) w::selection(g, PAD - 6, y, W - 2 * PAD + 12, ROW_H - 4);
            int cy = y + (ROW_H - 4) / 2;
            w::checkCircle(g, PAD + 8, cy, 8, t.done, bg);
            int maxW = W - 2 * PAD - 30 - (t.starred ? 18 : 0);
            w::text(g, t.name, PAD + 26, cy, F_BODY, t.done ? TEXT3 : (s ? TEXT : TEXT2), LEFT, maxW);
            if (t.done) {
                g.setFont(F_BODY);
                int tw = g.textWidth(t.name);
                g.drawFastHLine(PAD + 26, cy, tw < maxW ? tw : maxW, TEXT3);
            }
            if (t.starred) w::icon(g, ICON_STAR, W - PAD - 6, cy, 12, accent(), bg);
        }
        w::scrollbar(g, W - 5, TOP + 2, VISIBLE * ROW_H - 4, taskFirst, VISIBLE, n);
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
        w::header(g, "HABITS", n ? right : nullptr);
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
            int y = TOP + 2 + row * ROW_H;
            bool s = i == habitSel;
            uint16_t bg = s ? SURF2 : BG;
            if (s) w::selection(g, PAD - 6, y, W - 2 * PAD + 12, ROW_H - 4);
            bool done = habits::doneToday(i);
            w::checkCircle(g, PAD + 8, y + 16, 8, done, bg);
            int streak = habits::currentStreak(i);
            char sb[8];
            snprintf(sb, sizeof(sb), "%d", streak);
            int sw = w::labelWidth(g, sb, 0);
            w::text(g, h.name, PAD + 26, y + 16, F_BODY, s ? TEXT : TEXT2, LEFT, W - 2 * PAD - 52 - sw);
            w::label(g, sb, W - PAD, y + 16, streak ? TEXT2 : TEXT4, RIGHT, 0);
            w::icon(g, ICON_FLAME, W - PAD - sw - 8, y + 16, 11, streak ? accent() : TEXT4, bg);
            // last 7 days, today on the right
            for (int k = 0; k < 7; k++) {
                int daysAgo = 6 - k;
                int dx = PAD + 30 + k * 14;
                int dy = y + 36;
                if (habits::doneOn(i, daysAgo)) g.fillSmoothCircle(dx, dy, 3, daysAgo == 0 ? accent() : TEXT2);
                else if (daysAgo == 0) g.fillArc(dx, dy, 2, 4, 0, 360, TEXT3);
                else g.fillSmoothCircle(dx, dy, 2, TEXT4);
            }
            if (s && ok) {
                char wd[4];
                snprintf(wd, sizeof(wd), "%.3s", clk::weekdayShort(t.tm_wday));
                for (char* p = wd; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
                w::label(g, wd, PAD + 30 + 6 * 14 + 10, y + 36, TEXT3, LEFT, 1);
            }
        }
        w::scrollbar(g, W - 5, TOP + 2, VISIBLE * ROW_H - 4, habitFirst, VISIBLE, n);
        w::softkeys(g, "Back", habits::doneToday(habitSel) ? "Undo" : "Done", "More");
    }
} habitsScreen;

}  // namespace

Screen& SCR_TASKS = tasksScreen;
Screen& SCR_HABITS = habitsScreen;
