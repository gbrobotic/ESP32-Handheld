// Desktop simulator: runs the real UI and model code, clicks through every
// screen, checks the logic and saves PNG screenshots.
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
#include "food.h"
#include "plan.h"
#include "notes.h"
#include "transcribe.h"
#include "power.h"
#include "net.h"
#include "system.h"
#include "ui.h"
#include "theme.h"
#include <cstdio>
#include <cstdlib>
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
        food::update();
        plan::update();
        notes::update();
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

static void clearToasts()
{
    tick(2600);
    Event e;
    while (events::pop(e)) {}
}

static time_t at(int y, int mo, int d, int h, int mi, int s)
{
    return (time_t)clk::dayNumber(y, mo, d) * 86400 + h * 3600 + mi * 60 + s - 19800;   // IST
}

// Hold the middle key, "speak" for `ms`, let go; the fake service returns `said`.
static void talk(const char* said, int ms, const char* midShot = nullptr)
{
    if (said) transcribe::simQueueText(said);
    input::inject(KEY_SELECT, LONG_PRESS);
    tick(ms / 2);
    if (midShot) shot(midShot);
    tick(ms - ms / 2);
    input::inject(KEY_SELECT, RELEASE);
    tick(120);
}

static bool hasTask(const char* name)
{
    for (int i = 0; i < tasks::count(); i++)
        if (!strcmp(tasks::at(i).name, name)) return true;
    return false;
}

static bool hasHabit(const char* name)
{
    for (int i = 0; i < habits::count(); i++)
        if (!strcmp(habits::at(i).name, name)) return true;
    return false;
}

int main(int argc, char** argv)
{
    if (argc > 1) outDir = argv[1];
    uint8_t finish = theme::FINISH_PAPER;
    if (argc > 2 && !strcmp(argv[2], "graphite")) finish = theme::FINISH_GRAPHITE;
    if (system("rm -rf simfs") != 0) {}            // fresh voice-note storage every run

    // ---- boot, as in setup() ------------------------------------------------
    storage::begin();
    cfg::begin();
    display::begin();
    settings.sleepIndex = 0;                      // never blank the screen in the simulator
    settings.finish = finish;
    strcpy(stt.key, "gsk_demo_0000000000000000demo");
    tasks::begin();
    habits::begin();
    alarms::begin();
    stats::begin();
    food::begin();
    plan::begin();
    notes::begin();
    input::begin();
    buzzer::begin();
    power::begin();
    clk::begin(settings.tz);
    net::begin();
    ui::begin();
    tick(200);

    // ---- text parsing ---------------------------------------------------------
    char body[64];
    CHECK(txt::parseCommand("Task: buy M3 screws.", txt::K_NOTE, body, sizeof(body)) == txt::K_TASK && !strcmp(body, "Buy M3 screws"));
    CHECK(txt::parseCommand("Remind me to call mom", txt::K_NOTE, body, sizeof(body)) == txt::K_TASK && !strcmp(body, "Call mom"));
    CHECK(txt::parseCommand("New habit, read 20 minutes", txt::K_NOTE, body, sizeof(body)) == txt::K_HABIT && !strcmp(body, "Read 20 minutes"));
    CHECK(txt::parseCommand("Taskbar looks odd today", txt::K_NOTE, body, sizeof(body)) == txt::K_NOTE);
    CHECK(txt::parseCommand("order more filament", txt::K_TASK, body, sizeof(body)) == txt::K_TASK && !strcmp(body, "Order more filament"));
    char folded[32];
    txt::foldAscii(folded, sizeof(folded), "Caf\xC3\xA9 \xE2\x80\x9Cok\xE2\x80\x9D \xE2\x82\xB9" "50");
    CHECK(!strcmp(folded, "Cafe \"ok\" Rs50"));

    // ---- first-run guide ------------------------------------------------------
    CHECK(&ui::current() == &SCR_INTRO);
    shot("01_intro_keys");
    press(KEY_NEXT);
    shot("02_intro_talk");
    press(KEY_NEXT);
    press(KEY_SELECT);
    CHECK(&ui::current() == &SCR_HOME && settings.introDone);

    // ---- ten days of history ----------------------------------------------------
    const char* habitNames[] = {"Morning workout", "Read 20 minutes", "Meditate", "Drink 3L water"};
    for (auto n : habitNames) habits::add(n);
    const uint16_t focusHist[] = {50, 75, 25, 100, 50, 125, 0, 75, 100};
    for (int d = 9; d >= 1; d--) {
        clk::setEpoch(at(2026, 10, 1, 20, 0, 0) - d * 86400);
        if (d != 3 && d != 6) habits::setToday(0, true);
        habits::setToday(1, true);
        if (d % 2 == 0) habits::setToday(2, true);
        if (d % 3 != 0) habits::setToday(3, true);
        stats::addFocus(focusHist[9 - d], false);
        for (int s = 0; s < focusHist[9 - d] / 25; s++) stats::addFocus(0, true);
        stats::taskDone(d % 4 + 1);
    }
    clk::setEpoch(at(2026, 10, 1, 9, 41, 12));
    CHECK(habits::currentStreak(1) == 9);
    CHECK(habits::currentStreak(0) == 2);
    habits::setToday(1, true);
    CHECK(habits::currentStreak(1) == 10);
    habits::setToday(1, false);
    CHECK(habits::currentStreak(1) == 9);
    habits::setToday(1, true);
    habits::setToday(3, true);

    tasks::add("Finish PCB layout v3", true);
    tasks::add("Reply to Rahul about the enclosure");
    int t2 = tasks::add("Order 18650 cells");
    tasks::add("Review weekly focus stats");
    tasks::setDone(t2, true);
    stats::addFocus(50, false);
    stats::addFocus(0, true);
    stats::addFocus(0, true);

    alarms::set(0, 6, 30, alarms::DAYS_WEEKDAYS, true, "Wake up");
    alarms::set(1, 9, 30, alarms::DAYS_DAILY, false, nullptr);
    alarms::set(2, 13, 0, alarms::DAYS_ONCE, true, "Standup call");
    alarms::set(3, 18, 0, 0x2A, true, nullptr);       // Mo We Fr
    alarms::set(4, 22, 30, alarms::DAYS_DAILY, true, "Wind down");
    clearToasts();

    // ---- voice: hold the middle key and speak --------------------------------------
    ui::openCard(0);                                   // Today card
    tick(100);
    talk("Task: call the PCB fab about the quote.", 2600, "10_recording");
    tick(1500);                                        // upload + transcription
    CHECK(hasTask("Call the PCB fab about the quote"));
    CHECK(notes::count() == 1 && notes::at(0).kind == txt::K_TASK && notes::at(0).state == NOTE_DONE);
    tick(300);
    shot("11_toast_voice_task");
    clearToasts();

    ui::openCard(3);                                   // Habits card: anything said becomes a habit
    tick(100);
    talk("Stretch for ten minutes", 1800);
    tick(1500);
    CHECK(hasHabit("Stretch for ten minutes"));
    clearToasts();

    ui::openCard(1);                                   // Notes card: a plain note
    tick(100);
    talk("Idea for the enclosure: use a magnetic back cover so the battery can be swapped without screws, "
         "and add a small lanyard hole at the top. Also check if the speaker grille can double as the mic port.", 6400);
    tick(1500);
    CHECK(notes::count() == 3 && notes::at(0).kind == txt::K_NOTE && notes::at(0).state == NOTE_DONE);
    int before = tasks::count();
    clearToasts();

    talk(nullptr, 300);                                // too short: discarded
    tick(200);
    CHECK(notes::count() == 3);
    clearToasts();

    sim_net_mode = net::CONNECTING;                    // offline: saved, waits for Wi-Fi
    talk("Note to self: the 3D printer needs new nozzle", 2200);
    tick(1500);
    CHECK(notes::count() == 4 && notes::at(0).state == NOTE_PENDING);
    CHECK(tasks::count() == before);
    clearToasts();

    // ---- food (v4.1) ------------------------------------------------------------------
    {
        int roti = food::save(0, "Roti", "roti", 120, 31, 182, 37);
        int dal  = food::save(0, "Dal", "cup", 180, 120, 260, 40);
        int rice = food::save(0, "Rice", "cup", 205, 43, 446, 4);
        int egg  = food::save(0, "Boiled egg", "egg", 78, 63, 6, 53);
        int milk = food::save(0, "Milk", "glass", 150, 80, 120, 80);
        food::save(0, "Banana", "piece", 105, 13, 270, 4);
        food::save(0, "Paneer", "100 g", 265, 183, 12, 208);
        CHECK(food::count() == 7 && roti == 0 && egg == 3);
        food::planAdd(food::at(egg).id, 8, 0);
        food::planAdd(food::at(milk).id, 4, 0);
        food::planAdd(food::at(roti).id, 12, 1);
        food::planAdd(food::at(dal).id, 4, 1);
        food::planAdd(food::at(rice).id, 4, 3);
        CHECK(food::planCount() == 5);
        CHECK(food::eatPlan(0, true) && food::eatPlan(1, true) && food::planEaten(0) && !food::planEaten(2));
        CHECK(food::today().kcal == 78 * 2 + 150);
        CHECK(food::log(food::at(5).id, 4));                       // banana, extra
        CHECK(food::logCount() == 3 && food::today().kcal == 78 * 2 + 150 + 105);
        Nutrients half = food::of(food::at(roti), 2);
        CHECK(half.kcal == 60);
        char q[12];
        food::qtyText(q, sizeof(q), 6);
        CHECK(!strcmp(q, "1.5"));
    }

    // ---- home cards ---------------------------------------------------------------
    focus::start();
    tick(7 * 60 * 1000 + 13000);
    countdown::setDuration(10 * 60);
    const char* cardShots[] = {"03_card_today", "04_card_notes", "05_card_tasks", "06_card_habits", "06b_card_food", "07_card_focus",
                               "08_card_timer", "08b_card_stopwatch", "08c_card_alarms", "08d_card_insights", "08f_card_battery",
                               "08e_card_system"};
    CHECK(ui::cardCount() == (int)(sizeof(cardShots) / sizeof(cardShots[0])));
    for (int c = 0; c < ui::cardCount(); c++) {
        ui::openCard(c);
        tick(60);
        shot(cardShots[c]);
    }
    sim_net_mode = net::ONLINE;
    tick(1500);                                        // back online: the waiting note is transcribed
    transcribe::simQueueText("Note to self: the 3D printer needs a new 0.4 nozzle and the bed needs levelling.");
    tick(2500);
    clearToasts();

    // ---- apps -------------------------------------------------------------------
    ui::openCard(1);
    tick(50);
    press(KEY_SELECT);                                 // open Notes
    CHECK(&ui::current() == &SCR_NOTES);
    press(KEY_NEXT);
    shot("12_notes");
    press(KEY_SELECT);                                 // open the enclosure idea
    CHECK(&ui::current() == &SCR_NOTE);
    shot("13_note");
    press(KEY_SELECT);
    shot("14_note_actions");
    press(KEY_SELECT);                                 // "Make it a task"
    CHECK(tasks::count() == before + 1);
    clearToasts();
    press(KEY_PREV, LONG_PRESS);                       // back to the list
    CHECK(&ui::current() == &SCR_NOTES);

    ui::open(SCR_TASKS);
    tick(50);
    press(KEY_NEXT);
    shot("15_tasks");
    press(KEY_NEXT, LONG_PRESS);
    shot("16_tasks_more");
    press(KEY_PREV, LONG_PRESS);                       // closes the menu
    CHECK(&ui::current() == &SCR_TASKS);
    press(KEY_SELECT);                                 // tick off "Reply to Rahul"
    CHECK(tasks::at(1).done);
    clearToasts();

    ui::open(SCR_HABITS);
    tick(50);
    press(KEY_NEXT); press(KEY_NEXT);
    shot("17_habits");

    ui::open(SCR_FOCUS);
    tick(50);
    shot("18_focus");

    ui::open(SCR_TIMER);
    tick(50);
    press(KEY_NEXT);
    CHECK(countdown::durationMs() == 11 * 60 * 1000);
    press(KEY_SELECT);
    tick(95 * 1000);
    shot("19_timer");
    press(KEY_NEXT, LONG_PRESS);                       // running: Reset / Restart
    press(KEY_SELECT);                                 // Reset
    CHECK(countdown::state() == countdown::IDLE);
    press(KEY_NEXT, LONG_PRESS);                       // idle: the 8 presets
    shot("19b_timer_presets");
    press(KEY_PREV, LONG_PRESS);

    ui::open(SCR_STOPWATCH);
    tick(50);
    press(KEY_SELECT);
    tick(31420); press(KEY_NEXT);
    tick(29870); press(KEY_NEXT);
    tick(33110); press(KEY_NEXT);
    tick(12340);
    shot("20_stopwatch");

    ui::open(SCR_ALARMS);
    tick(50);
    press(KEY_NEXT);
    shot("21_alarms");
    press(KEY_PREV);
    press(KEY_SELECT);
    CHECK(&ui::current() == &SCR_ALARM_EDIT);
    press(KEY_SELECT);                                 // minute field
    for (int i = 0; i < 5; i++) press(KEY_NEXT);
    shot("22_alarm_edit");
    press(KEY_SELECT); press(KEY_SELECT); press(KEY_SELECT);   // repeat, enabled, save
    CHECK(&ui::current() == &SCR_ALARMS && alarms::at(0).minute == 35);
    clearToasts();

    ui::open(SCR_INSIGHTS);
    tick(50);
    shot("23_insights");

    ui::open(SCR_SETTINGS);
    tick(50);
    for (int i = 0; i < 4; i++) press(KEY_NEXT);       // v4.1: past the Power section to Accent
    press(KEY_SELECT);                                 // edit accent
    shot("24_settings_edit");
    press(KEY_SELECT);
    for (int i = 0; i < 6; i++) press(KEY_NEXT);
    shot("25_settings");

    ui::open(SCR_DEVICE);
    tick(50);
    shot("26_web_app");

    // confirm dialog
    ui::open(SCR_TASKS);
    tick(50);
    press(KEY_NEXT, LONG_PRESS);
    press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT);
    press(KEY_SELECT);                                 // Delete -> confirm
    shot("27_confirm");
    press(KEY_PREV);
    clearToasts();

    // alarm rings; a "once" alarm turns itself off
    ui::home();
    clk::setEpoch(at(2026, 10, 1, 12, 59, 58));
    tick(3000);
    CHECK(alarms::ringing());
    tick(700);
    shot("28_alarm_ringing");
    press(KEY_SELECT);
    CHECK(!alarms::ringing() && alarms::at(2).enabled == 0);

    // focus session ends -> break card
    ui::open(SCR_FOCUS);
    tick((int)focus::remainingMs() + 300);
    CHECK(focus::phase() == focus::SHORT_BREAK);
    shot("29_alert_focus");
    press(KEY_SELECT);
    clearToasts();

    // ---- food screens (v4.1) -------------------------------------------------------
    ui::openCard(4);
    tick(60);
    press(KEY_SELECT);                                 // Food card -> Food
    CHECK(&ui::current() == &SCR_FOOD);
    tick(50);
    shot("40_food");
    press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT); // roti (planned, not eaten)
    press(KEY_SELECT);
    CHECK(food::planEaten(2));
    clearToasts();
    for (int i = 0; i < 4; i++) press(KEY_PREV);
    press(KEY_SELECT);                                 // Add food -> library
    CHECK(&ui::current() == &SCR_FOOD_PICK);
    press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT);   // paneer
    shot("41_food_pick");
    press(KEY_SELECT);
    CHECK(&ui::current() == &SCR_FOOD_QTY);
    press(KEY_PREV); press(KEY_PREV);                  // 1 -> 0.75 -> 0.5
    shot("42_food_amount");
    int logBefore = food::logCount();
    press(KEY_SELECT);
    CHECK(&ui::current() == &SCR_FOOD && food::logCount() == logBefore + 1 && food::logAt(logBefore).q == 2);
    tick(300);
    shot("43_food_after_add");
    clearToasts();
    ui::open(SCR_INSIGHTS);
    tick(50);
    press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT);  // calories
    shot("44_insights_calories");
    ui::home();
    clearToasts();

    // ---- power settings (v4.1) -------------------------------------------------------
    ui::open(SCR_SETTINGS);
    tick(50);
    for (int i = 0; i < 12; i++) press(KEY_PREV);      // to the top: Power saver
    clearToasts();
    shot("45_settings_power");
    press(KEY_SELECT);                                 // power saver on
    CHECK(settings.powerSaver == 1 && cfg::wifiMode() == cfg::WIFI_MANUAL && cfg::sleepTimeoutMs() == 15000);
    clearToasts();
    press(KEY_SELECT);                                 // and off again
    CHECK(settings.powerSaver == 0 && cfg::wifiMode() == cfg::WIFI_SMART);
    clearToasts();
    ui::home();

    // ---- v4.2: week plan import, daily tasks, reminders ------------------------------
    {
        clk::setEpoch(at(2026, 10, 1, 8, 50, 0));          // Thursday
        tick(1500);
        int32_t d0 = clk::today();
        while (tasks::count() > 0) tasks::remove(0);
        char wire[1200];
        snprintf(wire, sizeof(wire),
                 "R\t1\t1\t1\t1\n"
                 "T\t%ld\t0\t540\t1\tCall the PCB fab\n"
                 "T\t%ld\t0\t-1\t0\tPrint case rev 5\n"
                 "T\t0\t127\t1290\t0\tPlan tomorrow\n"
                 "T\t%ld\t0\t-1\t0\tOld task\n"
                 "H\tStretch 10 min\n"
                 "H\tRead 20 pages\n"
                 "A\t6\t30\t62\tWake up\n"
                 "F\t0\t8\t-1\t0\t0\t0\t\troti\n"
                 "F\t3\t4\t320\t120\t520\t60\tbowl\tDal rice\n"
                 "F\t1\t4\t-1\t0\t0\t0\t\tMystery stew\n",
                 (long)d0, (long)(d0 + 1), (long)(d0 - 1));
        PlanImport r;
        CHECK(plan::importText(wire, r));
        CHECK(r.tasks == 3 && r.skipped == 2 && r.alarms == 1 && r.foods == 2 && r.newFoods == 1);
        CHECK(plan::count() == 3 && plan::dueToday() == 2);
        CHECK(hasTask("09:00 Call the PCB fab") && hasTask("21:30 Plan tomorrow") && !hasTask("Print case rev 5"));
        CHECK(tasks::count() == 2 && !strcmp(tasks::at(0).name, "09:00 Call the PCB fab") && tasks::at(0).starred);
        CHECK(habits::count() == 2 && hasHabit("Stretch 10 min") && hasHabit("Read 20 pages"));
        CHECK(alarms::at(0).enabled && alarms::at(0).hour == 6 && alarms::at(0).minute == 30 && alarms::at(0).days == 62);
        CHECK(!alarms::at(1).enabled && !alarms::at(4).enabled);
        CHECK(food::planCount() == 2 && food::planAt(0).q == 8 && food::planAt(1).meal == 3);
        time_t nr;
        CHECK(plan::nextReminder(nr) && nr == at(2026, 10, 1, 9, 0, 0));
        // importing the same plan again adds no duplicates to today's list
        PlanImport r2;
        snprintf(wire, sizeof(wire), "R\t0\t0\t0\t0\nT\t%ld\t0\t540\t1\tCall the PCB fab\n", (long)d0);
        CHECK(plan::importText(wire, r2) && tasks::count() == 2);
        clearToasts();

        // 09:00: the reminder
        clk::setEpoch(at(2026, 10, 1, 9, 0, 5));
        tick(1500);
        CHECK(ui::keepAwake());
        shot("50_reminder");
        press(KEY_PREV);                                    // in 10 min
        CHECK(!ui::keepAwake());
        clearToasts();
        clk::setEpoch(at(2026, 10, 1, 9, 10, 10));
        tick(1500);
        CHECK(ui::keepAwake());
        press(KEY_SELECT);                                  // done
        CHECK(tasks::at(0).done);
        clearToasts();

        // next morning: the finished task leaves, Friday's tasks arrive
        clk::setEpoch(at(2026, 10, 2, 7, 0, 0));
        tick(1500);
        CHECK(!hasTask("09:00 Call the PCB fab") && hasTask("Print case rev 5") && hasTask("21:30 Plan tomorrow"));
        CHECK(plan::count() == 2);                          // Thursday's one-off is gone from the plan
        CHECK(plan::nextReminder(nr) && nr == at(2026, 10, 2, 21, 30, 0));
        ui::open(SCR_TASKS);
        tick(100);
        shot("51_tasks_from_plan");
        ui::home();
        clearToasts();
        plan::clear();
        CHECK(plan::count() == 0 && !hasTask("Print case rev 5"));
    }

    // ---- v4.2: jump list and card deck ----------------------------------------------
    {
        ui::openCard(0);
        tick(100);
        press(KEY_PREV, LONG_PRESS);                        // hold ◀ on the cards: GO TO
        tick(100);
        shot("52_goto");
        press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT); press(KEY_NEXT);
        press(KEY_SELECT);
        tick(600);
        CHECK(&ui::current() == &SCR_HOME && ui::cardFor(&SCR_FOOD) == 4);
        const uint8_t mine[] = {2, 4, 3};                    // Tasks, Food, Habits
        CHECK(ui::setCardOrder(mine, 3) && ui::cardCount() == 4);
        CHECK(ui::cardFor(&SCR_FOOD) == 2 && ui::cardFor(&SCR_TIMER) == -1);
        uint8_t got[16];
        CHECK(ui::cardOrder(got, 16) == 4 && got[0] == 0 && got[1] == 2 && got[3] == 3);
        ui::openCard(0);
        tick(100);
        shot("53_short_deck");
        uint8_t all[16];
        for (int i = 1; i < ui::allCardCount(); i++) all[i - 1] = (uint8_t)i;
        CHECK(ui::setCardOrder(all, ui::allCardCount() - 1) && ui::cardCount() == ui::allCardCount());
        ui::home();
        clearToasts();
    }

    // accents
    const char* accentShots[] = {"30_accent_signature", "31_accent_moss", "32_accent_cobalt", "33_accent_ink"};
    const int accentIdx[] = {0, 3, 4, 5};
    clk::setEpoch(at(2026, 10, 1, 9, 41, 12));
    tick(100);
    for (int i = 0; i < 4; i++) {
        settings.accent = (uint8_t)accentIdx[i];
        ui::openCard(0);
        tick(60);
        shot(accentShots[i]);
    }
    settings.accent = 0;

    // Auto follows the clock: Paper by day, Graphite at night
    settings.finish = theme::FINISH_AUTO;
    clk::setEpoch(at(2026, 10, 1, 21, 5, 0));
    tick(100);
    CHECK(!theme::paper());
    clk::setEpoch(at(2026, 10, 1, 9, 41, 12));
    tick(100);
    CHECK(theme::paper());

    printf("%s (%d failures)\n", failures ? "FAILED" : "OK", failures);
    return failures ? 1 : 0;
}
