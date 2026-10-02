// Focus (Pomodoro), Timer and Stopwatch
#include "ui.h"
#include "widgets.h"
#include "focus.h"
#include "timers.h"
#include "stats.h"
#include "settings.h"
#include "timekeeper.h"
#include "buzzer.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

constexpr int RING_CY = 158, RING_R = 80;

void upper(char* s)
{
    for (; *s; s++) if (*s >= 'a' && *s <= 'z') *s -= 32;
}

// "ENDS 10:24"
void endsAt(char* out, size_t n, uint32_t remainingMs)
{
    out[0] = 0;
    if (!clk::valid()) return;
    time_t e = clk::now() + (time_t)((remainingMs + 999) / 1000);
    struct tm t;
    localtime_r(&e, &t);
    char hm[12];
    clk::formatHM(hm, sizeof(hm), t.tm_hour, t.tm_min, settings.use12h);
    snprintf(out, n, "ENDS %s", hm);
    upper(out);
}

void dial(Gfx& g, float remain, bool running, bool idle, uint32_t ms, const char* state, bool stateAccent)
{
    const int cx = W / 2;
    w::ring(g, cx, RING_CY, RING_R, idle ? 0.0f : remain, running ? accent() : TEXT3);
    char t[12];
    w::fmtClock(t, sizeof(t), ms);
    const lgfx::IFont* f = w::numWidth(g, t, F_NUML) > 130 ? F_NUM : F_NUML;
    w::num(g, t, cx, RING_CY - 4 + theme::capHeight(f) / 2, f, TEXT, CENTER);
    w::label(g, state, cx, RING_CY + 38, stateAccent ? accent() : TEXT3, CENTER, 2);
}

// ===========================================================================
//  Focus
// ===========================================================================
const char* const FOCUS_MENU_IDLE[] = {"Skip to next phase", "Start a new cycle"};
const char* const FOCUS_MENU_RUN[]  = {"Skip to next phase", "Reset this phase", "Start a new cycle"};

void onFocusMenu(int c)
{
    bool idle = focus::state() == focus::IDLE;
    if (idle && c >= 1) c++;                 // idle menu has no "Reset"
    if (c == 0) { focus::skip(); ui::toast("Skipped"); }
    if (c == 1) { focus::reset(); ui::toast("Phase reset"); }
    if (c == 2) { focus::resetCycle(); ui::toast("New cycle"); }
}

class FocusScreen : public Screen
{
    bool saveLater = false;

public:
    uint16_t refreshMs() override { return focus::state() == focus::RUNNING ? 250 : 1000; }
    bool keepAwake() override { return settings.stayAwakeTiming && focus::state() == focus::RUNNING; }
    void leave() override { if (saveLater) { saveLater = false; cfg::save(); } }

    bool key(const KeyEvent& e) override
    {
        focus::State st = focus::state();
        if (e.is(KEY_SELECT)) { focus::toggle(); buzzer::play(buzzer::TICK); return true; }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            if (st == focus::IDLE) ui::menu("FOCUS", FOCUS_MENU_IDLE, 2, onFocusMenu);
            else ui::menu("FOCUS", FOCUS_MENU_RUN, 3, onFocusMenu);
            return true;
        }
        if (st == focus::IDLE && (e.is(KEY_PREV) || e.is(KEY_NEXT))) {
            int d = e.key == KEY_PREV ? -1 : 1;
            switch (focus::phase()) {
                case focus::FOCUS: {
                    int m = settings.focusMin + d * 5;
                    settings.focusMin = (uint8_t)(m < 5 ? 5 : m > 90 ? 90 : m);
                    break;
                }
                case focus::SHORT_BREAK: {
                    int m = settings.shortBreakMin + d;
                    settings.shortBreakMin = (uint8_t)(m < 1 ? 1 : m > 30 ? 30 : m);
                    break;
                }
                default: {
                    int m = settings.longBreakMin + d * 5;
                    settings.longBreakMin = (uint8_t)(m < 5 ? 5 : m > 60 ? 60 : m);
                    break;
                }
            }
            focus::applySettings();
            saveLater = true;
            return true;
        }
        return e.is(KEY_PREV) || e.is(KEY_NEXT);      // no-ops while running
    }

    void draw(Gfx& g) override
    {
        focus::Phase ph = focus::phase();
        focus::State st = focus::state();
        char right[20];
        int sess = focus::sessionInCycle() + (ph == focus::FOCUS ? 1 : 0);
        if (sess > focus::sessionsPerCycle()) sess = focus::sessionsPerCycle();
        snprintf(right, sizeof(right), "%d OF %d", sess, focus::sessionsPerCycle());
        w::header(g, "Focus", right);

        const char* state = st == focus::IDLE ? focus::phaseName(ph) : st == focus::PAUSED ? "PAUSED" : focus::phaseName(ph);
        dial(g, 1.0f - focus::progress(), st == focus::RUNNING, st == focus::IDLE, focus::remainingMs(), state,
             st == focus::RUNNING);

        // sessions in this cycle
        int n = focus::sessionsPerCycle(), done = focus::sessionInCycle();
        int x0 = W / 2 - (n - 1) * 7;
        for (int i = 0; i < n; i++) {
            int x = x0 + i * 14;
            if (i < done) g.fillSmoothCircle(x, 252, 3, accent());
            else if (i == done && ph == focus::FOCUS) w::arc(g, x, 252, 3, 1.0f, 0, 360, accent());
            else g.fillSmoothCircle(x, 252, 2, TEXT4);
        }

        char line[40];
        if (st == focus::IDLE) {
            int m = ph == focus::FOCUS ? settings.focusMin : ph == focus::SHORT_BREAK ? settings.shortBreakMin : settings.longBreakMin;
            snprintf(line, sizeof(line), KEY_L "   %d MIN   " KEY_R, m);
            w::rich(g, line, W / 2, 274, F_LABEL, TEXT2, CENTER);
        } else if (st == focus::RUNNING) {
            endsAt(line, sizeof(line), focus::remainingMs());
            w::label(g, line, W / 2, 274, TEXT3, CENTER, 1);
        } else {
            DayStat d = stats::get(0);
            snprintf(line, sizeof(line), "TODAY %u MIN", d.focusMin);
            w::label(g, line, W / 2, 274, TEXT3, CENTER, 1);
        }
        w::softkeys(g, "Back", st == focus::RUNNING ? "Pause" : st == focus::PAUSED ? "Resume" : "Start", "More");
    }
} focusScreen;

// ===========================================================================
//  Timer
// ===========================================================================
const char* const PRESETS[] = {"1 minute", "3 minutes", "5 minutes", "10 minutes", "15 minutes",
                               "25 minutes", "45 minutes", "60 minutes"};
const uint16_t PRESET_MIN[] = {1, 3, 5, 10, 15, 25, 45, 60};
const char* const TIMER_RUN_MENU[] = {"Reset", "Restart"};

void onPreset(int c)
{
    countdown::reset();
    countdown::setDuration(PRESET_MIN[c] * 60UL);
}

void onTimerRun(int c)
{
    countdown::reset();
    if (c == 1) countdown::start();
}

class TimerScreen : public Screen
{
public:
    uint16_t refreshMs() override { return countdown::state() == countdown::RUNNING ? 250 : 1000; }
    bool keepAwake() override { return settings.stayAwakeTiming && countdown::state() == countdown::RUNNING; }

    bool key(const KeyEvent& e) override
    {
        countdown::State st = countdown::state();
        if (e.is(KEY_SELECT)) { countdown::toggle(); buzzer::play(buzzer::TICK); return true; }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            if (st == countdown::IDLE) ui::menu("PRESETS", PRESETS, 8, onPreset);
            else ui::menu("TIMER", TIMER_RUN_MENU, 2, onTimerRun);
            return true;
        }
        if (st == countdown::IDLE && (e.is(KEY_PREV) || e.is(KEY_NEXT))) {
            int d = e.key == KEY_PREV ? -1 : 1;
            uint32_t cur = countdown::durationMs() / 1000;
            // 15 s steps below a minute, 1 min up to 20 min, then 5 min
            int32_t stepS = (cur < 60 || (cur == 60 && d < 0)) ? 15 : (cur < 1200 || (cur == 1200 && d < 0)) ? 60 : 300;
            countdown::adjust(d * stepS);
            return true;
        }
        return e.is(KEY_PREV) || e.is(KEY_NEXT);
    }

    void draw(Gfx& g) override
    {
        countdown::State st = countdown::state();
        char right[20] = "";
        if (st == countdown::RUNNING) endsAt(right, sizeof(right), countdown::remainingMs());
        w::header(g, "Timer", right);
        dial(g, 1.0f - countdown::progress(), st == countdown::RUNNING, st == countdown::IDLE, countdown::remainingMs(),
             st == countdown::IDLE ? "READY" : st == countdown::PAUSED ? "PAUSED" : "RUNNING", st == countdown::RUNNING);
        if (st == countdown::IDLE) w::rich(g, KEY_L "   ADJUST   " KEY_R, W / 2, 268, F_LABEL, TEXT2, CENTER);
        w::softkeys(g, "Back", st == countdown::RUNNING ? "Pause" : st == countdown::PAUSED ? "Resume" : "Start",
                    st == countdown::IDLE ? "Presets" : "More");
    }
} timerScreen;

// ===========================================================================
//  Stopwatch
// ===========================================================================
void swText(uint32_t ms, char* main, size_t n1, char* frac, size_t n2)
{
    uint32_t s = ms / 1000;
    if (s >= 3600) snprintf(main, n1, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    else           snprintf(main, n1, "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    snprintf(frac, n2, ".%02lu", (unsigned long)((ms / 10) % 100));
}

class StopwatchScreen : public Screen
{
public:
    uint16_t refreshMs() override { return stopwatch::running() ? 50 : 1000; }
    bool keepAwake() override { return settings.stayAwakeTiming && stopwatch::running(); }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_SELECT)) { stopwatch::toggle(); return true; }
        if (e.is(KEY_NEXT)) {
            if (stopwatch::running()) stopwatch::lap();
            else if (stopwatch::elapsedMs()) stopwatch::reset();
            return true;
        }
        return e.is(KEY_PREV);
    }

    void draw(Gfx& g) override
    {
        int laps = stopwatch::lapCount();
        char right[16] = "";
        if (laps) snprintf(right, sizeof(right), "%d LAP%s", laps, laps == 1 ? "" : "S");
        w::header(g, "Stopwatch", right);

        char m[16], f[8];
        uint32_t el = stopwatch::elapsedMs();
        swText(el, m, sizeof(m), f, sizeof(f));
        const lgfx::IFont* big = strlen(m) > 5 ? F_NUM : F_NUML;
        int wm = w::numWidth(g, m, big), wf = w::numWidth(g, f, F_NUM);
        int x = W / 2 - (wm + wf + 2) / 2;
        w::num(g, m, x, 140, big, TEXT, LEFT);
        w::num(g, f, x + wm + 2, 140, F_NUM, stopwatch::running() ? accent() : TEXT3, LEFT);

        // newest laps first; best in accent when there are three or more
        int kept = laps < MAX_LAPS ? laps : MAX_LAPS;
        int best = -1;
        for (int i = laps - kept; i < laps; i++)
            if (best < 0 || stopwatch::lapTime(i) < stopwatch::lapTime(best)) best = i;
        for (int row = 0; row < 3; row++) {
            int cy = 184 + row * 32;
            w::rule(g, cy - 16);
            if (row > laps) continue;
            char lbl[16], lm[16], lf[8], val[24];
            uint16_t c = TEXT2;
            if (row == 0) {
                if (!stopwatch::running() && !laps) continue;
                snprintf(lbl, sizeof(lbl), "LAP %d", laps + 1);
                swText(stopwatch::currentLapMs(), lm, sizeof(lm), lf, sizeof(lf));
                c = TEXT;
            } else {
                int i = laps - row;
                snprintf(lbl, sizeof(lbl), "LAP %d", i + 1);
                swText(stopwatch::lapTime(i), lm, sizeof(lm), lf, sizeof(lf));
                if (kept >= 3 && i == best) c = accent();
            }
            snprintf(val, sizeof(val), "%s%s", lm, lf);
            w::label(g, lbl, PAD, cy, TEXT3, LEFT, 1);
            w::num(g, val, W - PAD, cy + theme::capHeight(F_BODY) / 2, F_BODY, c, RIGHT);
        }
        if (laps || stopwatch::running()) w::rule(g, 184 + 3 * 32 - 16);
        bool run = stopwatch::running();
        w::softkeys(g, "Back", run ? "Stop" : el ? "Resume" : "Start", run ? "Lap" : el ? "Reset" : nullptr);
    }
} stopwatchScreen;

}  // namespace

Screen& SCR_FOCUS = focusScreen;
Screen& SCR_TIMER = timerScreen;
Screen& SCR_STOPWATCH = stopwatchScreen;
