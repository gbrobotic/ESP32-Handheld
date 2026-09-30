// Watch faces: Dashboard, Digital, Analog  (◀ ▶ switches, OK opens apps)
#include "ui.h"
#include "widgets.h"
#include "settings.h"
#include "timekeeper.h"
#include "tasks.h"
#include "habits.h"
#include "focus.h"
#include "timers.h"
#include "alarms.h"
#include "stats.h"
#include "net.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

constexpr int FACE_COUNT = 3;

// One-line "what's next" summary used by the faces.
void nextLine(char* out, size_t n, Icon& ic, uint16_t& col)
{
    char hm[24];
    if (focus::state() != focus::IDLE) {
        char d[12];
        w::fmtDuration(d, sizeof(d), focus::remainingMs());
        snprintf(out, n, "%s %s%s", focus::phase() == focus::FOCUS ? "Focus" : "Break", d,
                 focus::state() == focus::PAUSED ? " (paused)" : " left");
        ic = ICON_FOCUS;
        col = focus::phase() == focus::FOCUS ? ROSE : GREEN;
        return;
    }
    if (countdown::state() != countdown::IDLE) {
        char d[12];
        w::fmtDuration(d, sizeof(d), countdown::remainingMs());
        snprintf(out, n, "Timer %s%s", d, countdown::state() == countdown::PAUSED ? " (paused)" : "");
        ic = ICON_TIMER;
        col = AMBER;
        return;
    }
    if (alarms::snoozed()) {
        struct tm t;
        time_t s = alarms::snoozeUntil();
        localtime_r(&s, &t);
        clk::formatHM(hm, sizeof(hm), t.tm_hour, t.tm_min, settings.use12h);
        snprintf(out, n, "Snoozed until %s", hm);
        ic = ICON_ALARM;
        col = AMBER;
        return;
    }
    int idx;
    time_t when;
    if (alarms::next(idx, when)) {
        struct tm t;
        localtime_r(&when, &t);
        clk::formatHM(hm, sizeof(hm), t.tm_hour, t.tm_min, settings.use12h);
        long mins = (long)((when - clk::now() + 59) / 60);
        if (mins < 60)        snprintf(out, n, "%s  -  in %ld min", hm, mins);
        else if (mins < 1440) snprintf(out, n, "%s  -  in %ldh %02ldm", hm, mins / 60, mins % 60);
        else                  snprintf(out, n, "%s  -  %s", hm, clk::weekdayLong(t.tm_wday));
        ic = ICON_ALARM;
        col = VIOLET;
        return;
    }
    for (int i = 0; i < tasks::count(); i++) {
        if (!tasks::at(i).done) {
            snprintf(out, n, "Next: %s", tasks::at(i).name);
            ic = ICON_TASKS;
            col = SKY;
            return;
        }
    }
    if (!clk::valid()) {
        snprintf(out, n, net::webReady() ? "Open the web app to set time" : "Waiting for Wi-Fi...");
        ic = ICON_WIFI;
        col = TEXT3;
        return;
    }
    snprintf(out, n, tasks::count() ? "All tasks done!" : "Nothing planned. Enjoy!");
    ic = ICON_CHECK;
    col = GREEN;
}

void timeText(char* out, size_t n, const struct tm& t, bool ok, const char** suffix)
{
    *suffix = nullptr;
    if (!ok) { snprintf(out, n, "--:--"); return; }
    clk::formatHM(out, n, t.tm_hour, t.tm_min, settings.use12h, false);
    if (settings.use12h) *suffix = t.tm_hour < 12 ? "AM" : "PM";
}

void statCard(Gfx& g, int x, int y, const char* value, const char* label, float p, uint16_t col)
{
    const int cw = 68, ch = 92;
    g.fillSmoothRoundRect(x, y, cw, ch, 16, SURF);
    w::ring(g, x + cw / 2, y + 38, 26, 5, p, col, TRACK);
    w::centerText(g, value, x + cw / 2, y + 39, F_SMALLB, TEXT, SURF);
    w::centerText(g, label, x + cw / 2, y + 79, F_TINY, TEXT2, SURF);
}

// ---------------------------------------------------------------------------
void faceDashboard(Gfx& g, const struct tm& t, bool ok)
{
    char buf[64];
    if (ok) snprintf(buf, sizeof(buf), "%s, %d %s", clk::weekdayLong(t.tm_wday), t.tm_mday, clk::monthShort(t.tm_mon));
    else    snprintf(buf, sizeof(buf), "Clock not set");
    w::centerText(g, buf, W / 2, 44, F_SMALL, TEXT2, BG);

    const char* suffix;
    timeText(buf, sizeof(buf), t, ok, &suffix);
    g.setFont(F_CLOCK);
    int tw = g.textWidth(buf);
    int sx = suffix ? W / 2 - 12 : W / 2;
    w::centerText(g, buf, sx, 98, F_CLOCK, TEXT, BG);
    if (suffix) {
        g.setFont(F_SMALLB);
        g.setTextColor(TEXT2);
        g.setTextDatum(top_left);
        g.drawString(suffix, sx + tw / 2 + 4, 78);
    }
    if (ok) w::bar(g, W / 2 - 50, 136, 100, 3, t.tm_sec / 59.0f, accent(), TRACK);

    // today cards
    int tc = tasks::count(), td = tasks::doneCount();
    int hc = habits::count(), hd = habits::doneTodayCount();
    DayStat ds = stats::get(0);
    char a[12], b[12], c[12];
    snprintf(a, sizeof(a), "%d/%d", td, tc);
    snprintf(b, sizeof(b), "%d/%d", hd, hc);
    snprintf(c, sizeof(c), "%um", ds.focusMin);
    float goal = (float)settings.focusMin * focus::sessionsPerCycle();
    statCard(g, 14, 152, a, "Tasks", tc ? (float)td / tc : 0, SKY);
    statCard(g, 86, 152, b, "Habits", hc ? (float)hd / hc : 0, ORANGE);
    statCard(g, 158, 152, c, "Focus", goal > 0 ? ds.focusMin / goal : 0, ROSE);

    // next-up line
    Icon ic;
    uint16_t col;
    nextLine(buf, sizeof(buf), ic, col);
    g.fillSmoothRoundRect(14, 252, W - 28, 36, 18, SURF);
    g.fillSmoothCircle(34, 270, 11, mix(col, SURF, 170));
    w::icon(g, ic, 34, 270, 14, col, mix(col, SURF, 170));
    g.setFont(F_TINY);
    g.setTextColor(TEXT);
    g.setTextDatum(middle_left);
    w::textFit(g, buf, 52, 271, W - 28 - 52);

    w::footer(g, {{HK_LR, "Face"}, {HK_OK, "Apps"}});
}

// ---------------------------------------------------------------------------
void faceDigital(Gfx& g, const struct tm& t, bool ok)
{
    char buf[64];
    if (ok) {
        snprintf(buf, sizeof(buf), "%s  %d %s", clk::weekdayShort(t.tm_wday), t.tm_mday, clk::monthShort(t.tm_mon));
        for (char* p = buf; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    } else {
        snprintf(buf, sizeof(buf), "CLOCK NOT SET");
    }
    w::centerText(g, buf, W / 2, 62, F_SMALLB, accent(), BG);

    const char* suffix;
    timeText(buf, sizeof(buf), t, ok, &suffix);
    w::centerText(g, buf, W / 2, 132, F_CLOCKXL, TEXT, BG);
    if (suffix) w::centerText(g, suffix, W / 2, 184, F_SMALLB, TEXT2, BG);

    // seconds track: 60 ticks
    int y = 204;
    for (int i = 0; i < 60; i++) {
        int x = 21 + i * 200 / 59;
        bool on = ok && i <= t.tm_sec;
        int h = (i % 5 == 0) ? 10 : 6;
        g.fillRect(x - 1, y - h / 2, 2, h, on ? accent() : TRACK);
    }

    // week strip
    static const char* L[] = {"S", "M", "T", "W", "T", "F", "S"};
    for (int i = 0; i < 7; i++) {
        int x = 36 + i * 28;
        bool today = ok && i == t.tm_wday;
        if (today) g.fillSmoothCircle(x, 238, 11, accent());
        w::centerText(g, L[i], x, 239, F_TINY, today ? BG : TEXT3, BG);
    }

    Icon ic;
    uint16_t col;
    nextLine(buf, sizeof(buf), ic, col);
    g.setFont(F_TINY);
    g.setTextColor(TEXT2);
    g.setTextDatum(middle_center);
    w::textFit(g, buf, W / 2, 272, W - 30);

    w::footer(g, {{HK_LR, "Face"}, {HK_OK, "Apps"}});
}

// ---------------------------------------------------------------------------
void faceAnalog(Gfx& g, const struct tm& t, bool ok)
{
    const int cx = W / 2, cy = 150, R = 104;
    g.fillSmoothCircle(cx, cy, R, SURF);
    for (int i = 0; i < 60; i++) {
        float a = (i * 6 - 90) * (float)M_PI / 180.0f;
        float ca = cosf(a), sa = sinf(a);
        if (i % 5 == 0) {
            uint16_t c = i == 0 ? accent() : TEXT2;
            g.drawWideLine(cx + ca * (R - 16), cy + sa * (R - 16), cx + ca * (R - 6), cy + sa * (R - 6), 1.6f, c);
        } else {
            g.fillSmoothCircle(cx + (int)lroundf(ca * (R - 8)), cy + (int)lroundf(sa * (R - 8)), 1, TEXT3);
        }
    }
    static const char* NUM[] = {"12", "3", "6", "9"};
    for (int i = 0; i < 4; i++) {
        float a = (i * 90 - 90) * (float)M_PI / 180.0f;
        w::centerText(g, NUM[i], cx + (int)(cosf(a) * (R - 32)), cy + (int)(sinf(a) * (R - 32)) + 1, F_SMALLB, TEXT2, SURF);
    }

    if (ok) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%s %d", clk::weekdayShort(t.tm_wday), t.tm_mday);
        for (char* p = buf; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
        g.setFont(F_TINY);
        int bw = g.textWidth(buf) + 12;
        g.fillSmoothRoundRect(cx - bw / 2, cy + 30, bw, 18, 6, BG);
        w::centerText(g, buf, cx, cy + 40, F_TINY, accent(), BG);

        float hA = ((t.tm_hour % 12) + t.tm_min / 60.0f) * 30.0f - 90.0f;
        float mA = (t.tm_min + t.tm_sec / 60.0f) * 6.0f - 90.0f;
        float sA = t.tm_sec * 6.0f - 90.0f;
        auto hand = [&](float deg, float len, float r0, float r1, uint16_t c) {
            float a = deg * (float)M_PI / 180.0f;
            g.drawWedgeLine(cx, cy, cx + cosf(a) * len, cy + sinf(a) * len, r0, r1, c);
        };
        hand(hA, 54, 4.5f, 2.5f, TEXT);
        hand(mA, 82, 3.5f, 1.5f, TEXT);
        float a = sA * (float)M_PI / 180.0f;
        g.drawWideLine(cx - cosf(a) * 18, cy - sinf(a) * 18, cx + cosf(a) * 90, cy + sinf(a) * 90, 1.0f, accent());
        g.fillSmoothCircle(cx, cy, 6, accent());
        g.fillSmoothCircle(cx, cy, 2, SURF);
    } else {
        w::centerText(g, "Clock not set", cx, cy + 40, F_TINY, TEXT3, SURF);
    }

    // mini stats under the dial
    char a1[12], a2[12], a3[12];
    snprintf(a1, sizeof(a1), "%d/%d", tasks::doneCount(), tasks::count());
    snprintf(a2, sizeof(a2), "%d/%d", habits::doneTodayCount(), habits::count());
    snprintf(a3, sizeof(a3), "%um", stats::get(0).focusMin);
    const char* vals[3] = {a1, a2, a3};
    const Icon ics[3] = {ICON_TASKS, ICON_HABITS, ICON_FOCUS};
    const uint16_t cols[3] = {SKY, ORANGE, ROSE};
    for (int i = 0; i < 3; i++) {
        int x = 30 + i * 72;
        w::icon(g, ics[i], x, 274, 14, cols[i], BG);
        g.setFont(F_SMALLB);
        g.setTextColor(TEXT);
        g.setTextDatum(middle_left);
        g.drawString(vals[i], x + 12, 275);
    }
    w::footer(g, {{HK_LR, "Face"}, {HK_OK, "Apps"}});
}

// ---------------------------------------------------------------------------
class HomeScreen : public Screen
{
public:
    bool showStatusBar() override { return false; }
    Screen* parent() override { return this; }
    uint16_t refreshMs() override { return 1000; }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_OK)) { ui::open(SCR_LAUNCHER); return true; }
        if (e.is(KEY_LEFT) || e.is(KEY_RIGHT)) {
            int d = e.key == KEY_LEFT ? FACE_COUNT - 1 : 1;
            settings.watchface = (settings.watchface + d) % FACE_COUNT;
            cfg::save();
            return true;
        }
        return e.key == KEY_HOME;      // nothing to go back to
    }

    void draw(Gfx& g) override
    {
        w::statusBar(g, settings.watchface == 2);
        struct tm t;
        memset(&t, 0, sizeof(t));
        bool ok = clk::local(t);
        switch (settings.watchface % FACE_COUNT) {
            case 0: faceDashboard(g, t, ok); break;
            case 1: faceDigital(g, t, ok); break;
            default: faceAnalog(g, t, ok); break;
        }
    }
} homeScreen;

// ---------------------------------------------------------------------------
class LauncherScreen : public Screen
{
    int sel = 0;

public:
    Screen* parent() override { return &SCR_HOME; }

    bool key(const KeyEvent& e) override
    {
        int n = ui::appCount();
        if (e.step(KEY_LEFT))  { sel = (sel + n - 1) % n; return true; }
        if (e.step(KEY_RIGHT)) { sel = (sel + 1) % n; return true; }
        if (e.is(KEY_OK))      { ui::openApp(sel); return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        const int tile = 64, gap = 10, x0 = (W - 3 * tile - 2 * gap) / 2, y0 = 34, rowH = 86;
        for (int i = 0; i < ui::appCount(); i++) {
            const ui::AppInfo& a = ui::app(i);
            int x = x0 + (i % 3) * (tile + gap);
            int y = y0 + (i / 3) * rowH;
            bool s = i == sel;
            if (s) {
                g.fillSmoothRoundRect(x - 4, y - 4, tile + 8, tile + 8, 22, mix(a.color, BG, 190));
                g.fillSmoothRoundRect(x, y, tile, tile, 18, a.color);
                w::icon(g, (Icon)a.icon, x + tile / 2, y + tile / 2, 30, BG, a.color);
            } else {
                g.fillSmoothRoundRect(x, y, tile, tile, 18, SURF);
                w::icon(g, (Icon)a.icon, x + tile / 2, y + tile / 2, 28, a.color, SURF);
            }
            w::centerText(g, a.name, x + tile / 2, y + tile + 12, F_TINY, s ? TEXT : TEXT3, BG);
        }
        w::footer(g, {{HK_LR, "Move"}, {HK_OK, "Open"}, {HK_HOME, "Clock"}});
    }
} launcherScreen;

}  // namespace

Screen& SCR_HOME = homeScreen;
Screen& SCR_LAUNCHER = launcherScreen;
