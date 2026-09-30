// Desktop simulator: runs the real UI code and saves screenshots.
#include <Arduino.h>
#include "config.h"
#include "display.h"
#include "input.h"
#include "buzzer.h"
#include "storage.h"
#include "settings.h"
#include "events.h"
#include "timekeeper.h"
#include "tasks.h"
#include "habits.h"
#include "focus.h"
#include "timers.h"
#include "alarms.h"
#include "stats.h"
#include "power.h"
#include "net.h"
#include "system.h"
#include "ui.h"
#include <cstdio>
#include <cassert>
#include <string>

extern net::Mode sim_net_mode;
void sim_save(const char* path);
int sim_verify_panel();
static std::string outDir = "shots";
static int failures = 0;

#define CHECK(cond) do { if (!(cond)) { printf("CHECK FAILED %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static void tick(int ms)
{
    for (int t = 0; t < ms; t += 5) {
        sim_ms += 5;
        input::update();
        clk::update();
        focus::update();
        countdown::update();
        alarms::update();
        buzzer::update();
        ui::update();
        power::update(ui::keepAwake());
        sys::update();
    }
}

static void press(Key k, KeyAction a = PRESS) { input::inject(k, a); tick(80); }
static void shot(const char* name)
{
    ui::invalidate();
    tick(40);
    std::string p = outDir + "/" + name + ".png";
    int diff = sim_verify_panel();
    if (diff) { printf("PANEL MISMATCH in %s: %d pixels\n", name, diff); failures++; }
    sim_save(p.c_str());
    printf("saved %s\n", p.c_str());
}

static time_t at(int y, int mo, int d, int h, int mi, int s)
{
    return (time_t)clk::dayNumber(y, mo, d) * 86400 + h * 3600 + mi * 60 + s - 19800;   // IST
}

static void goTo(Screen& s) { ui::open(s); tick(50); }

int main(int argc, char** argv)
{
    if (argc > 1) outDir = argv[1];
    display::begin();
    storage::begin();
    cfg::begin();
    settings.sleepIndex = 0;
    tasks::begin();
    habits::begin();
    alarms::begin();
    stats::begin();
    input::begin();
    buzzer::begin();
    power::begin();
    clk::begin(settings.tz);
    net::begin();
    ui::begin();

    // ---- build ~10 days of history -------------------------------------
    const char* habitNames[] = {"Morning workout", "Read 20 minutes", "Meditate", "Drink 3L water"};
    for (auto n : habitNames) habits::add(n);
    const uint16_t focusHist[] = {50, 75, 25, 100, 50, 125, 0, 75, 100};
    for (int d = 9; d >= 1; d--) {
        clk::setEpoch(at(2026, 9, 30 - d, 20, 0, 0));
        if (d != 3 && d != 6) habits::setToday(0, true);
        habits::setToday(1, true);
        if (d % 2 == 0) habits::setToday(2, true);
        if (d % 3 != 0) habits::setToday(3, true);
        stats::addFocus(focusHist[9 - d], false);
        for (int s = 0; s < focusHist[9 - d] / 25; s++) stats::addFocus(0, true);
        stats::taskDone(d % 4 + 1);
    }
    clk::setEpoch(at(2026, 9, 30, 9, 41, 23));
    // streak logic checks
    CHECK(habits::currentStreak(1) == 9);     // read every day, not yet today
    CHECK(habits::currentStreak(0) == 2);     // missed 3 days ago
    habits::setToday(1, true);
    CHECK(habits::currentStreak(1) == 10);
    habits::setToday(1, false);
    CHECK(habits::currentStreak(1) == 9);
    habits::setToday(1, true);
    habits::setToday(3, true);
    CHECK(habits::doneTodayCount() == 2);
    CHECK(habits::doneOn(0, 3) == false && habits::doneOn(0, 2) == true);

    int t0 = tasks::add("Finish PCB layout v3", true);
    tasks::add("Reply to Rahul about the enclosure");
    int t2 = tasks::add("Order 18650 cells");
    tasks::add("Gym at 6 pm");
    int t4 = tasks::add("Buy M2 screws and standoffs for the case");
    tasks::add("Review weekly focus stats");
    tasks::setDone(t2, true);
    tasks::setDone(t4, true);
    CHECK(t0 == 0 && tasks::count() == 6 && tasks::doneCount() == 2);
    stats::addFocus(50, false);
    stats::addFocus(0, true);
    stats::addFocus(0, true);

    alarms::set(0, 6, 30, alarms::DAYS_WEEKDAYS, true, "Wake up");
    alarms::set(1, 9, 30, alarms::DAYS_DAILY, false, nullptr);
    alarms::set(2, 13, 0, alarms::DAYS_ONCE, true, "Standup call");
    alarms::set(3, 18, 0, 0x2A, true, nullptr);     // Mo We Fr
    alarms::set(4, 22, 30, alarms::DAYS_DAILY, true, "Wind down");
    int ni; time_t nw;
    CHECK(alarms::next(ni, nw) && ni == 2);           // 13:00 today is next

    tick(100);
    while (true) { Event e; if (!events::pop(e)) break; }
    ui::home();
    tick(2500);                                       // let toasts expire

    // ---- screenshots ------------------------------------------------------
    settings.watchface = 0; shot("01_home_dashboard");
    press(KEY_RIGHT); shot("02_home_digital");
    press(KEY_RIGHT); shot("03_home_analog");
    press(KEY_RIGHT);
    CHECK(settings.watchface == 0);

    press(KEY_OK);                                    // launcher
    press(KEY_RIGHT); press(KEY_RIGHT);               // select Focus
    shot("04_launcher");
    CHECK(&ui::current() == &SCR_LAUNCHER);

    goTo(SCR_TASKS);
    press(KEY_RIGHT);
    shot("05_tasks");
    press(KEY_OK, LONG_PRESS);
    shot("06_tasks_menu");
    press(KEY_HOME);

    goTo(SCR_HABITS);
    press(KEY_RIGHT); press(KEY_RIGHT);
    shot("07_habits");

    goTo(SCR_FOCUS);
    shot("08_focus_idle");
    press(KEY_OK);
    tick(7 * 60 * 1000 + 13000);
    shot("09_focus_running");
    CHECK(focus::state() == focus::RUNNING);

    goTo(SCR_TIMER);
    press(KEY_RIGHT); press(KEY_RIGHT);               // 5 -> 7 min
    CHECK(countdown::durationMs() == 7 * 60 * 1000);
    press(KEY_OK);
    tick(95 * 1000);
    shot("10_timer");

    goTo(SCR_STOPWATCH);
    press(KEY_OK);
    tick(31420); press(KEY_RIGHT);
    tick(29870); press(KEY_RIGHT);
    tick(33110); press(KEY_RIGHT);
    tick(12340);
    shot("11_stopwatch");

    goTo(SCR_ALARMS);
    press(KEY_RIGHT);
    shot("12_alarms");
    press(KEY_LEFT);
    press(KEY_OK);
    CHECK(&ui::current() == &SCR_ALARM_EDIT);
    press(KEY_OK); press(KEY_RIGHT); press(KEY_RIGHT); press(KEY_RIGHT); press(KEY_RIGHT); press(KEY_RIGHT);  // minute +5
    shot("13_alarm_edit");
    press(KEY_HOME);
    CHECK(alarms::at(0).minute == 35);
    tick(2300);                                       // let the "saved" toast fade

    goTo(SCR_STATS);
    shot("14_stats");

    goTo(SCR_SETTINGS);
    press(KEY_RIGHT);
    shot("15_settings");
    press(KEY_OK);
    shot("16_settings_edit");
    press(KEY_OK);

    goTo(SCR_DEVICE);
    shot("17_device");
    sim_net_mode = net::SETUP_AP;
    shot("18_device_setup");
    sim_net_mode = net::ONLINE;

    // alerts
    goTo(SCR_TASKS);
    press(KEY_OK, LONG_PRESS);
    press(KEY_RIGHT); press(KEY_RIGHT); press(KEY_RIGHT);
    press(KEY_OK);                                    // Delete -> confirm dialog
    shot("21_confirm");
    press(KEY_HOME);

    clk::setEpoch(at(2026, 9, 30, 12, 59, 58));
    tick(3000);
    CHECK(alarms::ringing());
    tick(700);
    shot("19_alert_alarm");
    press(KEY_OK);
    CHECK(!alarms::ringing());
    CHECK(alarms::at(2).enabled == 0);                // "once" alarm turned itself off

    goTo(SCR_FOCUS);
    tick((int)focus::remainingMs() + 300);            // finish the focus session
    shot("20_alert_focus");
    CHECK(focus::phase() == focus::SHORT_BREAK);
    press(KEY_OK);

    goTo(SCR_HABITS);
    press(KEY_RIGHT); press(KEY_RIGHT);               // Meditate -> Drink water -> Morning workout
    press(KEY_OK);                                    // "Morning workout" -> 3 day streak toast
    CHECK(habits::doneToday(0) && habits::currentStreak(0) == 3);
    tick(60);
    shot("22_toast");

    printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
