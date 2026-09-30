// Tasks and Habits screens
#include "ui.h"
#include "widgets.h"
#include "tasks.h"
#include "habits.h"
#include "buzzer.h"
#include "net.h"
#include "timekeeper.h"
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

void keepVisible(int sel, int& first, int visible)
{
    if (sel < first) first = sel;
    if (sel >= first + visible) first = sel - visible + 1;
    if (first < 0) first = 0;
}

void emptyState(Gfx& g, Icon ic, uint16_t col, const char* title)
{
    g.fillSmoothCircle(W / 2, 128, 36, SURF);
    w::icon(g, ic, W / 2, 128, 34, col, SURF);
    w::centerText(g, title, W / 2, 190, F_MEDB, TEXT, BG);
    w::centerText(g, "Add them from the web app:", W / 2, 218, F_TINY, TEXT2, BG);
    char url[40];
    if (net::mode() == net::ONLINE) snprintf(url, sizeof(url), "%s.local", net::hostname());
    else if (net::webReady())       snprintf(url, sizeof(url), "%s", net::ip());
    else                            snprintf(url, sizeof(url), "(connect Wi-Fi first)");
    w::centerText(g, url, W / 2, 240, F_SMALLB, accent(), BG);
    if (net::mode() == net::ONLINE) w::centerText(g, net::ip(), W / 2, 262, F_TINY, TEXT3, BG);
}

// ===========================================================================
//  Tasks
// ===========================================================================
int taskSel = 0, taskFirst = 0;

const char* const TASK_MENU[] = {"Star / unstar", "Move up", "Move down", "Delete", "Clear completed"};

void onTaskDeleteConfirm(int yes)
{
    if (yes && tasks::remove(taskSel)) ui::toast("Task deleted");
}

void onTaskMenu(int c)
{
    switch (c) {
        case 0: tasks::setStarred(taskSel, !tasks::at(taskSel).starred); break;
        case 1: if (tasks::move(taskSel, -1)) taskSel--; break;
        case 2: if (tasks::move(taskSel, +1)) taskSel++; break;
        case 3: ui::confirm("Delete task?", tasks::at(taskSel).name, onTaskDeleteConfirm); break;
        case 4: {
            int n = tasks::clearDone();
            char b[32];
            snprintf(b, sizeof(b), n ? "Cleared %d task%s" : "Nothing to clear", n, n == 1 ? "" : "s");
            ui::toast(b);
            break;
        }
    }
}

class TasksScreen : public Screen
{
    static constexpr int ROW_H = 37, TOP = 72, VISIBLE = 6;

public:
    bool key(const KeyEvent& e) override
    {
        int n = tasks::count();
        if (n == 0) return false;
        if (e.step(KEY_LEFT))  { taskSel = (taskSel + n - 1) % n; return true; }
        if (e.step(KEY_RIGHT)) { taskSel = (taskSel + 1) % n; return true; }
        if (e.is(KEY_OK)) {
            tasks::toggle(taskSel);
            if (tasks::at(taskSel).done) buzzer::play(buzzer::SUCCESS);
            return true;
        }
        if (e.is(KEY_OK, LONG_PRESS)) {
            ui::menu(tasks::at(taskSel).name, TASK_MENU, 5, onTaskMenu);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        int n = tasks::count(), d = tasks::doneCount();
        char right[20];
        snprintf(right, sizeof(right), "%d of %d done", d, n);
        w::header(g, "Tasks", n ? right : nullptr);
        if (n == 0) {
            emptyState(g, ICON_TASKS, SKY, "No tasks yet");
            return;
        }
        w::bar(g, PAD, 60, W - 2 * PAD, 4, (float)d / n, SKY);

        if (taskSel >= n) taskSel = n - 1;
        keepVisible(taskSel, taskFirst, VISIBLE);
        for (int row = 0; row < VISIBLE && taskFirst + row < n; row++) {
            int i = taskFirst + row;
            const Task& t = tasks::at(i);
            int y = TOP + row * ROW_H;
            bool s = i == taskSel;
            uint16_t bg = s ? SURF2 : BG;
            if (s) w::selection(g, PAD - 4, y, W - 2 * PAD + 2, ROW_H - 3, accent());
            int cy = y + (ROW_H - 3) / 2;
            w::checkCircle(g, PAD + 22, cy, 9, t.done, SKY, bg);
            g.setFont(F_SMALL);
            g.setTextColor(t.done ? TEXT3 : TEXT);
            g.setTextDatum(middle_left);
            int maxW = W - 2 * PAD - 44 - (t.starred ? 20 : 4);
            w::textFit(g, t.name, PAD + 40, cy + 1, maxW);
            if (t.done) {
                int tw = g.textWidth(t.name);
                if (tw > maxW) tw = maxW;
                g.drawFastHLine(PAD + 40, cy + 1, tw, TEXT3);
            }
            if (t.starred) w::icon(g, ICON_STAR, W - PAD - 12, cy, 14, AMBER, bg);
        }
        w::scrollbar(g, W - 5, TOP, VISIBLE * ROW_H - 3, taskFirst, VISIBLE, n);
        w::footer(g, {{HK_LR, "Move"}, {HK_OK, "Done"}, {HK_HOLD_OK, "More"}});
    }
} tasksScreen;

// ===========================================================================
//  Habits
// ===========================================================================
int habitSel = 0, habitFirst = 0;

const char* const HABIT_MENU[] = {"Move up", "Move down", "Delete"};

void onHabitDeleteConfirm(int yes)
{
    if (yes && habits::remove(habitSel)) ui::toast("Habit deleted");
}

void onHabitMenu(int c)
{
    switch (c) {
        case 0: if (habits::move(habitSel, -1)) habitSel--; break;
        case 1: if (habits::move(habitSel, +1)) habitSel++; break;
        case 2: ui::confirm("Delete habit?", "Its streak and history will be lost.", onHabitDeleteConfirm); break;
    }
}

class HabitsScreen : public Screen
{
    static constexpr int ROW_H = 54, TOP = 68, VISIBLE = 4;

public:
    bool key(const KeyEvent& e) override
    {
        int n = habits::count();
        if (n == 0) return false;
        if (e.step(KEY_LEFT))  { habitSel = (habitSel + n - 1) % n; return true; }
        if (e.step(KEY_RIGHT)) { habitSel = (habitSel + 1) % n; return true; }
        if (e.is(KEY_OK)) {
            if (habits::toggleToday(habitSel) && habits::doneToday(habitSel)) {
                buzzer::play(buzzer::SUCCESS);
                int s = habits::currentStreak(habitSel);
                if (s > 1) {
                    char b[32];
                    snprintf(b, sizeof(b), "%d day streak!", s);
                    ui::toast(b);
                }
            }
            return true;
        }
        if (e.is(KEY_OK, LONG_PRESS)) {
            ui::menu(habits::at(habitSel).name, HABIT_MENU, 3, onHabitMenu);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        int n = habits::count(), d = habits::doneTodayCount();
        char right[20];
        snprintf(right, sizeof(right), "%d of %d today", d, n);
        w::header(g, "Habits", n ? right : nullptr);
        if (n == 0) {
            emptyState(g, ICON_HABITS, ORANGE, "No habits yet");
            return;
        }
        if (habitSel >= n) habitSel = n - 1;
        keepVisible(habitSel, habitFirst, VISIBLE);

        struct tm t;
        bool ok = clk::local(t);
        for (int row = 0; row < VISIBLE && habitFirst + row < n; row++) {
            int i = habitFirst + row;
            const Habit& h = habits::at(i);
            int y = TOP + row * ROW_H;
            bool s = i == habitSel;
            uint16_t bg = s ? SURF2 : BG;
            if (s) w::selection(g, PAD - 4, y, W - 2 * PAD + 2, ROW_H - 4, accent());
            bool done = habits::doneToday(i);
            w::checkCircle(g, PAD + 22, y + 25, 11, done, ORANGE, bg);

            g.setFont(F_SMALLB);
            g.setTextColor(TEXT);
            g.setTextDatum(middle_left);
            w::textFit(g, h.name, PAD + 44, y + 15, W - 2 * PAD - 50);

            // streak + last 7 days
            int streak = habits::currentStreak(i);
            w::icon(g, ICON_HABITS, PAD + 49, y + 36, 11, streak ? ORANGE : TEXT3, bg);
            char sb[8];
            snprintf(sb, sizeof(sb), "%d", streak);
            g.setFont(F_TINY);
            g.setTextColor(streak ? TEXT2 : TEXT3);
            g.drawString(sb, PAD + 58, y + 37);
            for (int k = 0; k < 7; k++) {
                int daysAgo = 6 - k;
                int x = W - PAD - 16 - daysAgo * 14;
                bool dn = habits::doneOn(i, daysAgo);
                uint16_t c = dn ? ORANGE : (s ? LINE : TRACK);
                g.fillSmoothCircle(x, y + 37, 4, c);
                if (daysAgo == 0 && !dn) g.fillSmoothCircle(x, y + 37, 2, bg);
            }
        }
        // weekday letters under the dots of the first row
        if (ok) {
            int y = TOP + VISIBLE * ROW_H - 2;
            if (n < VISIBLE) y = TOP + n * ROW_H - 2;
            static const char L[] = "SMTWTFS";
            for (int k = 0; k < 7; k++) {
                int daysAgo = 6 - k;
                int x = W - PAD - 16 - daysAgo * 14;
                char s[2] = {L[((t.tm_wday - daysAgo) % 7 + 7) % 7], 0};
                w::centerText(g, s, x, y + 6, F_TINY, daysAgo == 0 ? TEXT2 : TEXT3, BG);
            }
        }
        w::scrollbar(g, W - 5, TOP, VISIBLE * ROW_H - 4, habitFirst, VISIBLE, n);
        w::footer(g, {{HK_LR, "Move"}, {HK_OK, "Done today"}, {HK_HOLD_OK, "More"}});
    }
} habitsScreen;

}  // namespace

Screen& SCR_TASKS = tasksScreen;
Screen& SCR_HABITS = habitsScreen;
