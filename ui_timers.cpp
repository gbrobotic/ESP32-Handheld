// Focus (Pomodoro), Timer (countdown) and Stopwatch screens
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

using namespace theme;

namespace {

uint16_t phaseColor(focus::Phase p)
{
    return p == focus::FOCUS ? ROSE : p == focus::SHORT_BREAK ? GREEN : BLUE;
}

// "Ends at 10:24"
void endsAt(char* out, size_t n, uint32_t remainingMs)
{
    struct tm t;
    if (!clk::local(t)) { out[0] = 0; return; }
    time_t e = clk::now() + (time_t)((remainingMs + 999) / 1000);
    localtime_r(&e, &t);
    char hm[12];
    clk::formatHM(hm, sizeof(hm), t.tm_hour, t.tm_min, settings.use12h);
    snprintf(out, n, "Ends at %s", hm);
}

// ===========================================================================
//  Focus
// ===========================================================================
class FocusScreen : public Screen
{
public:
    uint16_t refreshMs() override { return focus::state() == focus::RUNNING ? 250 : 1000; }
    bool keepAwake() override { return settings.stayAwakeTiming && focus::state() == focus::RUNNING; }

    bool key(const KeyEvent& e) override
    {
        focus::State st = focus::state();
        if (e.is(KEY_OK)) {
            focus::toggle();
            buzzer::play(buzzer::TICK);
            return true;
        }
        if (e.is(KEY_OK, LONG_PRESS)) {
            focus::reset();
            ui::toast("Timer reset");
            return true;
        }
        if (st == focus::IDLE && (e.step(KEY_LEFT) || e.step(KEY_RIGHT))) {
            int d = e.key == KEY_LEFT ? -1 : 1;
            if (focus::phase() == focus::FOCUS) {
                int m = settings.focusMin + d * 5;
                if (m < 5) m = 5;
                if (m > 90) m = 90;
                settings.focusMin = (uint8_t)m;
            } else if (focus::phase() == focus::SHORT_BREAK) {
                int m = settings.shortBreakMin + d;
                settings.shortBreakMin = (uint8_t)(m < 1 ? 1 : (m > 30 ? 30 : m));
            } else {
                int m = settings.longBreakMin + d * 5;
                settings.longBreakMin = (uint8_t)(m < 5 ? 5 : (m > 60 ? 60 : m));
            }
            focus::applySettings();
            saveLater = true;
            return true;
        }
        if (st != focus::IDLE && e.is(KEY_RIGHT)) {
            focus::skip();
            ui::toast("Skipped");
            return true;
        }
        return false;
    }

    void leave() override
    {
        if (saveLater) { saveLater = false; cfg::save(); }
    }

    void draw(Gfx& g) override
    {
        focus::Phase ph = focus::phase();
        focus::State st = focus::state();
        uint16_t col = phaseColor(ph);
        char buf[32];
        int sess = focus::sessionInCycle() + (ph == focus::FOCUS ? 1 : 0);
        if (sess > focus::sessionsPerCycle()) sess = focus::sessionsPerCycle();
        snprintf(buf, sizeof(buf), "Session %d of %d", sess, focus::sessionsPerCycle());
        w::header(g, "Focus", buf);

        // phase chip
        g.setFont(F_TINY);
        const char* pn = focus::phaseName(ph);
        int cw = g.textWidth(pn) + 20;
        g.fillSmoothRoundRect(W / 2 - cw / 2, 64, cw, 20, 10, mix(col, BG, 185));
        w::centerText(g, pn, W / 2, 75, F_TINY, col, BG);

        // ring
        const int cx = W / 2, cy = 172, r = 80;
        float remain = 1.0f - focus::progress();
        w::ring(g, cx, cy, r, 10, st == focus::IDLE ? 1.0f : remain, st == focus::IDLE ? mix(col, BG, 120) : col);
        w::fmtDuration(buf, sizeof(buf), focus::remainingMs());
        w::centerText(g, buf, cx, cy - 4, F_HUGEB, TEXT, BG);
        const char* stTxt = st == focus::RUNNING ? "" : st == focus::PAUSED ? "Paused" : "Ready";
        if (st == focus::RUNNING) endsAt(buf, sizeof(buf), focus::remainingMs());
        w::centerText(g, st == focus::RUNNING ? buf : stTxt, cx, cy + 30, F_TINY, st == focus::PAUSED ? AMBER : TEXT2, BG);

        // cycle dots
        int n = focus::sessionsPerCycle();
        int done = focus::sessionInCycle();
        int x0 = W / 2 - (n - 1) * 9;
        for (int i = 0; i < n; i++) {
            int x = x0 + i * 18;
            if (i < done) g.fillSmoothCircle(x, 270, 5, ROSE);
            else if (i == done && ph == focus::FOCUS) {
                g.fillSmoothCircle(x, 270, 5, ROSE);
                g.fillSmoothCircle(x, 270, 3, BG);
            } else g.fillSmoothCircle(x, 270, 5, TRACK);
        }
        DayStat ds = stats::get(0);
        snprintf(buf, sizeof(buf), "Today  %u min  -  %u done", ds.focusMin, ds.sessions);
        w::centerText(g, buf, W / 2, 287, F_TINY, TEXT3, BG);

        if (st == focus::IDLE) w::footer(g, {{HK_LR, "Length"}, {HK_OK, "Start"}});
        else w::footer(g, {{HK_OK, st == focus::RUNNING ? "Pause" : "Resume"}, {HK_RIGHT, "Skip"}, {HK_HOLD_OK, "Reset"}});
    }

private:
    bool saveLater = false;
} focusScreen;

// ===========================================================================
//  Timer
// ===========================================================================
const char* const PRESET_NAMES[] = {"1 minute", "3 minutes", "5 minutes", "10 minutes", "15 minutes",
                                    "25 minutes", "45 minutes", "60 minutes"};
const uint16_t PRESET_MIN[] = {1, 3, 5, 10, 15, 25, 45, 60};

void onPreset(int c)
{
    countdown::reset();
    countdown::setDuration(PRESET_MIN[c] * 60UL);
}

class TimerScreen : public Screen
{
public:
    uint16_t refreshMs() override { return countdown::state() == countdown::RUNNING ? 250 : 1000; }
    bool keepAwake() override { return settings.stayAwakeTiming && countdown::state() == countdown::RUNNING; }

    bool key(const KeyEvent& e) override
    {
        countdown::State st = countdown::state();
        if (e.is(KEY_OK)) { countdown::toggle(); buzzer::play(buzzer::TICK); return true; }
        if (e.is(KEY_OK, LONG_PRESS)) {
            if (st == countdown::IDLE) ui::menu("Quick presets", PRESET_NAMES, 8, onPreset);
            else { countdown::reset(); ui::toast("Timer reset"); }
            return true;
        }
        if (st == countdown::IDLE && (e.step(KEY_LEFT) || e.step(KEY_RIGHT))) {
            int d = e.key == KEY_LEFT ? -1 : 1;
            uint32_t cur = countdown::durationMs() / 1000;
            // 15 s steps below 1 min, 1 min steps up to 20 min, then 5 min
            int32_t step = cur < 60 || (cur == 60 && d < 0) ? 15 : (cur < 1200 || (cur == 1200 && d < 0)) ? 60 : 300;
            countdown::adjust(d * step);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        countdown::State st = countdown::state();
        w::header(g, "Timer");
        const int cx = W / 2, cy = 160, r = 86;
        float remain = 1.0f - countdown::progress();
        w::ring(g, cx, cy, r, 10, st == countdown::IDLE ? 1.0f : remain, st == countdown::IDLE ? mix(AMBER, BG, 120) : AMBER);
        char buf[24];
        w::fmtDuration(buf, sizeof(buf), countdown::remainingMs());
        w::centerText(g, buf, cx, cy - 4, F_HUGEB, TEXT, BG);
        if (st == countdown::RUNNING) endsAt(buf, sizeof(buf), countdown::remainingMs());
        else snprintf(buf, sizeof(buf), "%s", st == countdown::PAUSED ? "Paused" : "Ready");
        w::centerText(g, buf, cx, cy + 32, F_TINY, st == countdown::PAUSED ? AMBER : TEXT2, BG);

        if (st == countdown::IDLE) {
            // quick hint of the step size
            w::centerText(g, "Hold OK for presets", W / 2, 272, F_TINY, TEXT3, BG);
            w::footer(g, {{HK_LR, "Adjust"}, {HK_OK, "Start"}});
        } else {
            w::footer(g, {{HK_OK, st == countdown::RUNNING ? "Pause" : "Resume"}, {HK_HOLD_OK, "Reset"}});
        }
    }
} timerScreen;

// ===========================================================================
//  Stopwatch
// ===========================================================================
void fmtSw(char* main, size_t n1, char* frac, size_t n2, uint32_t ms)
{
    uint32_t cs = (ms / 10) % 100;
    uint32_t s = ms / 1000;
    if (s >= 3600) snprintf(main, n1, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    else           snprintf(main, n1, "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    snprintf(frac, n2, ".%02lu", (unsigned long)cs);
}

class StopwatchScreen : public Screen
{
public:
    uint16_t refreshMs() override { return stopwatch::running() ? 50 : 1000; }
    bool keepAwake() override { return settings.stayAwakeTiming && stopwatch::running(); }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_OK)) { stopwatch::toggle(); return true; }
        if (e.is(KEY_RIGHT)) {
            if (stopwatch::running()) stopwatch::lap();
            else stopwatch::reset();
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        w::header(g, "Stopwatch");
        char m[16], f[8];
        uint32_t el = stopwatch::elapsedMs();
        fmtSw(m, sizeof(m), f, sizeof(f), el);
        g.setFont(F_HUGEB);
        int mw = g.textWidth(m);
        g.setFont(F_BIGB);
        int fw = g.textWidth(f);
        int x = (W - mw - fw) / 2;
        g.setFont(F_HUGEB);
        g.setTextColor(TEXT);
        g.setTextDatum(baseline_left);
        g.drawString(m, x, 128);
        g.setFont(F_BIGB);
        g.setTextColor(stopwatch::running() ? GREEN : TEXT2);
        g.drawString(f, x + mw, 128);

        int laps = stopwatch::lapCount();
        char buf[48];
        if (laps > 0 || stopwatch::running()) {
            char lm[16], lf[8];
            fmtSw(lm, sizeof(lm), lf, sizeof(lf), stopwatch::currentLapMs());
            snprintf(buf, sizeof(buf), "Lap %d   %s%s", laps + 1, lm, lf);
            w::centerText(g, buf, W / 2, 152, F_SMALL, TEXT2, BG);
        } else {
            w::centerText(g, "Press OK to start", W / 2, 152, F_SMALL, TEXT3, BG);
        }

        // lap list (newest first), best/worst highlighted
        int kept = laps < MAX_LAPS ? laps : MAX_LAPS;
        int best = -1, worst = -1;
        for (int i = laps - kept; i < laps; i++) {
            if (best < 0 || stopwatch::lapTime(i) < stopwatch::lapTime(best)) best = i;
            if (worst < 0 || stopwatch::lapTime(i) > stopwatch::lapTime(worst)) worst = i;
        }
        for (int row = 0; row < 4 && row < laps; row++) {
            int i = laps - 1 - row;
            int y = 176 + row * 28;
            g.fillSmoothRoundRect(PAD, y, W - 2 * PAD, 24, 8, SURF);
            char lm[16], lf[8];
            fmtSw(lm, sizeof(lm), lf, sizeof(lf), stopwatch::lapTime(i));
            snprintf(buf, sizeof(buf), "Lap %d", i + 1);
            g.setFont(F_TINY);
            g.setTextDatum(middle_left);
            g.setTextColor(TEXT2);
            g.drawString(buf, PAD + 10, y + 12);
            snprintf(buf, sizeof(buf), "%s%s", lm, lf);
            uint16_t c = TEXT;
            if (kept >= 3 && i == best) c = GREEN;
            if (kept >= 3 && i == worst) c = RED;
            g.setTextColor(c);
            g.setTextDatum(middle_right);
            g.drawString(buf, W - PAD - 10, y + 12);
        }

        if (stopwatch::running()) w::footer(g, {{HK_OK, "Stop"}, {HK_RIGHT, "Lap"}});
        else if (el > 0)          w::footer(g, {{HK_OK, "Resume"}, {HK_RIGHT, "Reset"}});
        else                      w::footer(g, {{HK_OK, "Start"}});
    }
} stopwatchScreen;

}  // namespace

Screen& SCR_FOCUS = focusScreen;
Screen& SCR_TIMER = timerScreen;
Screen& SCR_STOPWATCH = stopwatchScreen;
