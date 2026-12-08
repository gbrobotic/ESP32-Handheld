// Home: a deck of full-screen cards (◀ ▶ to flip, ● to open), plus the
// first-run guide.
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
#include "notes.h"
#include "transcribe.h"
#include "net.h"
#include "power.h"
#include "system.h"
#include "config.h"
#include "storage.h"
#include <Arduino.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------
void talkHintLine(Gfx& g, const char* what)
{
    char b[48];
    snprintf(b, sizeof(b), "HOLD " KEY_C " %s", what);
    w::rich(g, b, W / 2, 278, F_LABEL, TEXT3, CENTER);
}

// "in 8h 49m" / "in 12 min"
void inText(char* out, size_t n, time_t when)
{
    long mins = (long)((when - clk::now() + 59) / 60);
    if (mins < 60) snprintf(out, n, "in %ld min", mins);
    else if (mins < 24 * 60) snprintf(out, n, "in %ldh %ldm", mins / 60, mins % 60);
    else snprintf(out, n, "in %ld days", mins / (24 * 60));
}

int firstOpenTask()
{
    for (int i = 0; i < tasks::count(); i++)
        if (!tasks::at(i).done && tasks::at(i).starred) return i;
    for (int i = 0; i < tasks::count(); i++)
        if (!tasks::at(i).done) return i;
    return -1;
}

// Numerals centred on cy (their cap height straddles it)
void numCentred(Gfx& g, const char* s, int cx, int cy, const lgfx::IFont* f, uint16_t c)
{
    w::num(g, s, cx, cy + theme::capHeight(f) / 2, f, c, CENTER);
}

// A timer value inside a ring; long values drop to the smaller numerals
void ringTime(Gfx& g, const char* t, int cx, int cy, uint16_t c)
{
    const lgfx::IFont* f = F_NUML;
    if (w::numWidth(g, t, f) > 128) f = F_NUM;
    numCentred(g, t, cx, cy - 4, f, c);
}

// ---------------------------------------------------------------------------
//  Cards
// ---------------------------------------------------------------------------
void cardToday(Gfx& g)
{
    struct tm t;
    bool ok = clk::local(t);
    char date[32];
    if (ok) snprintf(date, sizeof(date), "%s %d %s", clk::weekdayShort(t.tm_wday), t.tm_mday, clk::monthShort(t.tm_mon));
    w::label(g, ok ? date : "TODAY", PAD, STATUS_Y, TEXT2, LEFT, 1);

    const int heroBase = paper() ? 120 : 112;
    if (ok) {
        char hm[8];
        w::clockText(hm, sizeof(hm), t.tm_hour, t.tm_min);
        w::num(g, hm, PAD - 3, heroBase, F_HERO, TEXT, LEFT, false);
        if (settings.use12h) {
            int wd = w::numWidth(g, hm, F_HERO, false);
            w::label(g, t.tm_hour < 12 ? "AM" : "PM", PAD + wd + 4, heroBase - 6, TEXT3, LEFT, 1);
        }
        const char* hello = t.tm_hour < 5 ? "Late night" : t.tm_hour < 12 ? "Good morning" : t.tm_hour < 17 ? "Good afternoon" : "Good evening";
        w::textAt(g, hello, PAD, heroBase + 27, F_GREET, TEXT2);
    } else {
        w::num(g, "--:--", PAD - 3, heroBase, F_HERO, TEXT4, LEFT, false);
        w::textAt(g, net::webReady() ? "Open the web app to set the time" : "Waiting for Wi-Fi to set the time",
                  PAD, heroBase + 26, F_SMALL, TEXT3);
    }
    w::dayLine(g, 162, PAD, W - PAD);

    // up next: [left column] text
    struct Row { char left[12]; int glyph; char text[64]; uint16_t lc; };   // glyph: 0 text, 1 open task, 2 upload
    Row rows[3];
    int n = 0;
    auto add = [&](int glyph, uint16_t lc) -> Row& { Row& r = rows[n++]; r.left[0] = 0; r.glyph = glyph; r.text[0] = 0; r.lc = lc; return r; };
    if (focus::state() != focus::IDLE && n < 3) {
        Row& r = add(0, focus::state() == focus::RUNNING ? accent() : TEXT3);
        w::fmtClock(r.left, sizeof(r.left), focus::remainingMs());
        snprintf(r.text, sizeof(r.text), "%s%s", focus::phase() == focus::FOCUS ? "Focus" : "Break",
                 focus::state() == focus::PAUSED ? " \xC2\xB7 paused" : "");
    }
    if (countdown::state() != countdown::IDLE && n < 3) {
        Row& r = add(0, countdown::state() == countdown::RUNNING ? accent() : TEXT3);
        w::fmtClock(r.left, sizeof(r.left), countdown::remainingMs());
        snprintf(r.text, sizeof(r.text), "Timer");
    }
    int ai;
    time_t when;
    if (n < 3 && alarms::next(ai, when)) {
        struct tm at;
        localtime_r(&when, &at);
        Row& r = add(0, n == 0 ? accent() : TEXT2);
        w::clockText(r.left, sizeof(r.left), at.tm_hour, at.tm_min);
        char in[20];
        inText(in, sizeof(in), when);
        const Alarm& a = alarms::at(ai);
        snprintf(r.text, sizeof(r.text), "%s", a.label[0] ? a.label : in);
        if (!a.label[0]) r.text[0] = (char)toupper(r.text[0]);
    }
    int ti = firstOpenTask();
    if (n < 3 && ti >= 0) {
        Row& r = add(1, TEXT3);
        snprintf(r.text, sizeof(r.text), "%s", tasks::at(ti).name);
    }
    int pend = notes::pendingCount();
    if (n < 3 && pend) {
        Row& r = add(2, TEXT3);
        snprintf(r.text, sizeof(r.text), "%d note%s to transcribe", pend, pend == 1 ? "" : "s");
    }
    for (int i = 0; i < n; i++) {
        int cy = 183 + i * 22;
        if (rows[i].glyph == 1) w::arc(g, PAD + 5, cy, 4.5f, 1.1f, 0, 360, TEXT3);
        else if (rows[i].glyph == 2) w::icon(g, ICON_UPLOAD, PAD + 5, cy, 12, TEXT3);
        else w::label(g, rows[i].left, PAD, cy, rows[i].lc, LEFT, 0);
        w::text(g, rows[i].text, PAD + 46, cy, F_BODY, TEXT, LEFT, W - 2 * PAD - 46);
    }
    if (!n) w::rich(g, "Hold " KEY_C " to capture a thought", W / 2, 205, F_BODY, TEXT3, CENTER);

    // today's progress
    int tc = tasks::count(), td = tasks::doneCount(), hc = habits::count(), hd = habits::doneTodayCount();
    DayStat ds = stats::get(0);
    char v[3][12];
    snprintf(v[0], sizeof(v[0]), "%d/%d", td, tc);
    snprintf(v[1], sizeof(v[1]), "%d/%d", hd, hc);
    snprintf(v[2], sizeof(v[2]), "%um", ds.focusMin);
    static const char* const L[3] = {"TASKS", "HABITS", "FOCUS"};
    for (int i = 0; i < 3; i++) {
        int x = PAD + i * 74;
        w::num(g, v[i], x, 264, F_NUM, TEXT, LEFT, false);
        w::label(g, L[i], x + 1, 280, TEXT3, LEFT, 1);
    }
}

void micMark(Gfx& g, int cx, int cy, bool mic)
{
    w::arc(g, cx, cy, 40, 1.0f, 0, 360, LINE);
    g.fillSmoothCircle(cx, cy, 28, mic ? accent() : SURF2);
    w::icon(g, ICON_MIC, cx, cy + 1, 28, mic ? BG : TEXT3, mic ? accent() : SURF2);
}

void cardNotes(Gfx& g)
{
    char right[16] = "";
    if (notes::count()) snprintf(right, sizeof(right), "%d", notes::count());
    w::header(g, "Notes", right);
    const int cx = W / 2;
    bool mic = notes::micFitted();
    micMark(g, cx, 116, mic);
    if (mic) w::rich(g, "Hold " KEY_C " to capture", cx, 176, F_BODY, TEXT2, CENTER);
    else     w::text(g, "No microphone fitted", cx, 176, F_BODY, TEXT3, CENTER);

    if (!notes::count()) {
        w::text(g, "Say \"task ...\" to add a task,", cx, 222, F_SMALL, TEXT3, CENTER);
        w::text(g, "\"habit ...\" for a habit.", cx, 240, F_SMALL, TEXT3, CENTER);
        return;
    }
    w::rule(g, 198);
    const Note& no = notes::at(0);
    char when[24], meta[48];
    clk::formatWhen(when, sizeof(when), no.created, settings.use12h);
    snprintf(meta, sizeof(meta), "LATEST \xC2\xB7 %s", when);
    w::label(g, meta, PAD, 214, TEXT3, LEFT, 1);
    char status[48];
    notes::statusText(no, status, sizeof(status));
    if (no.state == NOTE_DONE) {
        w::wrap(g, no.title, PAD, 224, W - 2 * PAD, 20, 0, 2, F_BODY, TEXT);
        if (no.kind != txt::K_NOTE)
            w::label(g, no.kind == txt::K_TASK ? "ADDED AS TASK" : "ADDED AS HABIT", W - PAD, 214, accent(), RIGHT, 1);
    } else {
        w::text(g, status, PAD, 236, F_BODY, no.state == NOTE_WORKING ? accent() : TEXT2, LEFT, W - 2 * PAD);
    }
    int pend = notes::pendingCount();
    if (pend && no.state == NOTE_DONE) {
        char b[32];
        snprintf(b, sizeof(b), "%d MORE TO TRANSCRIBE", pend);
        w::label(g, b, PAD, 278, TEXT3, LEFT, 1);
    }
}

void emptyLine(Gfx& g, const char* title, int cy)
{
    w::text(g, title, W / 2, cy, F_GREET, TEXT2, CENTER);
}

void cardTasks(Gfx& g)
{
    char right[16];
    snprintf(right, sizeof(right), "%d/%d", tasks::doneCount(), tasks::count());
    w::header(g, "Tasks", tasks::count() ? right : "");
    int shown = 0, open = tasks::count() - tasks::doneCount();
    for (int pass = 0; pass < 2; pass++) {                    // starred first
        for (int i = 0; i < tasks::count() && shown < 5; i++) {
            const Task& t = tasks::at(i);
            if (t.done || (bool)t.starred != (pass == 0)) continue;
            int cy = 84 + shown * 34;
            w::arc(g, PAD + 7, cy, 6.5f, 1.1f, 0, 360, TEXT3);
            w::text(g, t.name, PAD + 24, cy, F_BODY, TEXT, LEFT, W - 2 * PAD - 24 - (t.starred ? 14 : 0));
            if (t.starred) g.fillSmoothCircle(W - PAD - 3, cy, 3, accent());
            if (shown < 4) w::rule(g, cy + 17, PAD + 24, W - PAD);
            shown++;
        }
    }
    if (open > shown) {
        char b[20];
        snprintf(b, sizeof(b), "+%d MORE", open - shown);
        w::label(g, b, PAD + 24, 84 + shown * 34, TEXT3, LEFT, 1);
    }
    if (!tasks::count()) emptyLine(g, "No tasks yet", 150);
    else if (!open) {
        w::icon(g, ICON_CHECK, W / 2, 128, 30, MARK);
        emptyLine(g, "All done", 168);
    }
    talkHintLine(g, "TO ADD BY VOICE");
}

void habitWeek(Gfx& g, int i, int x, int cy)
{
    for (int k = 0; k < 7; k++) {
        int daysAgo = 6 - k;
        int dx = x + k * 14;
        bool done = habits::doneOn(i, daysAgo);
        if (done) g.fillSmoothCircle(dx, cy, 3, daysAgo == 0 ? accent() : TEXT2);
        else if (daysAgo == 0) w::arc(g, dx, cy, 3, 1.0f, 0, 360, TEXT3);
        else g.fillSmoothCircle(dx, cy, 2, TEXT4);
    }
}

void streakTag(Gfx& g, int i, int right, int cy)
{
    int s = habits::currentStreak(i);
    char b[8];
    snprintf(b, sizeof(b), "%d", s);
    w::label(g, b, right, cy, s ? TEXT2 : TEXT4, RIGHT, 0);
    w::icon(g, ICON_FLAME, right - w::labelWidth(g, b, 0) - 8, cy, 11, s ? accent() : TEXT4);
}

void cardHabits(Gfx& g)
{
    char right[20];
    snprintf(right, sizeof(right), "%d/%d TODAY", habits::doneTodayCount(), habits::count());
    w::header(g, "Habits", habits::count() ? right : "");
    if (!habits::count()) {
        emptyLine(g, "No habits yet", 150);
        talkHintLine(g, "TO ADD ONE BY VOICE");
        return;
    }
    for (int i = 0; i < habits::count() && i < 4; i++) {
        const Habit& h = habits::at(i);
        int y = TOP + i * 52;
        bool done = habits::doneToday(i);
        w::text(g, h.name, PAD, y + 16, F_BODY, done ? TEXT2 : TEXT, LEFT, W - 2 * PAD - 40);
        streakTag(g, i, W - PAD, y + 16);
        habitWeek(g, i, PAD + 3, y + 36);
        if (i < 3 && i < habits::count() - 1) w::rule(g, y + 50);
    }
    if (habits::count() > 4) {
        char b[20];
        snprintf(b, sizeof(b), "+%d MORE", habits::count() - 4);
        w::label(g, b, W / 2, 278, TEXT3, CENTER, 1);
    } else {
        talkHintLine(g, "TO ADD ONE BY VOICE");
    }
}

constexpr int RING_CY = 162, RING_R = 78;

void ringWithTime(Gfx& g, float remain, bool running, bool idle, uint32_t ms, const char* state, bool stateAccent)
{
    const int cx = W / 2;
    w::ring(g, cx, RING_CY, RING_R, idle ? 0.0f : remain, running ? accent() : TEXT3);
    char t[12];
    w::fmtClock(t, sizeof(t), ms);
    ringTime(g, t, cx, RING_CY, TEXT);
    w::label(g, state, cx, RING_CY + 38, stateAccent ? accent() : TEXT3, CENTER, 2);
}

void cardFocus(Gfx& g)
{
    char right[16];
    int sess = focus::sessionInCycle() + (focus::phase() == focus::FOCUS ? 1 : 0);
    if (sess > focus::sessionsPerCycle()) sess = focus::sessionsPerCycle();
    snprintf(right, sizeof(right), "%d OF %d", sess, focus::sessionsPerCycle());
    w::header(g, "Focus", right);
    focus::State st = focus::state();
    const char* s = st == focus::IDLE ? "READY" : st == focus::PAUSED ? "PAUSED" : focus::phaseName(focus::phase());
    ringWithTime(g, 1.0f - focus::progress(), st == focus::RUNNING, st == focus::IDLE, focus::remainingMs(), s, st == focus::RUNNING);
    DayStat d = stats::get(0);
    char b[40];
    snprintf(b, sizeof(b), "TODAY %u MIN \xC2\xB7 %u SESSIONS", d.focusMin, d.sessions);
    w::label(g, b, W / 2, 270, TEXT3, CENTER, 1);
}

void cardTimer(Gfx& g)
{
    w::header(g, "Timer");
    countdown::State st = countdown::state();
    ringWithTime(g, 1.0f - countdown::progress(), st == countdown::RUNNING, st == countdown::IDLE, countdown::remainingMs(),
                 st == countdown::IDLE ? "READY" : st == countdown::PAUSED ? "PAUSED" : "RUNNING", st == countdown::RUNNING);
}

void swParts(uint32_t ms, char* main, size_t n1, char* frac, size_t n2)
{
    uint32_t s = ms / 1000;
    if (s >= 3600) snprintf(main, n1, "%lu:%02lu:%02lu", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60), (unsigned long)(s % 60));
    else           snprintf(main, n1, "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    snprintf(frac, n2, ".%02lu", (unsigned long)((ms / 10) % 100));
}

// "12:34" in the large numerals with ".56" after it, centred as one
void stopwatchTime(Gfx& g, uint32_t ms, int baseline, bool running)
{
    char m[16], f[8];
    swParts(ms, m, sizeof(m), f, sizeof(f));
    const lgfx::IFont* big = strlen(m) > 5 ? F_NUM : F_NUML;
    int wm = w::numWidth(g, m, big), wf = w::numWidth(g, f, F_NUM);
    int x = W / 2 - (wm + wf + 2) / 2;
    w::num(g, m, x, baseline, big, TEXT, LEFT);
    w::num(g, f, x + wm + 2, baseline, F_NUM, running ? accent() : TEXT3, LEFT);
}

void cardStopwatch(Gfx& g)
{
    char right[16] = "";
    if (stopwatch::lapCount()) snprintf(right, sizeof(right), "%d LAPS", stopwatch::lapCount());
    w::header(g, "Stopwatch", right);
    stopwatchTime(g, stopwatch::elapsedMs(), 166, stopwatch::running());
    w::label(g, stopwatch::running() ? "RUNNING" : stopwatch::elapsedMs() ? "STOPPED" : "READY", W / 2, 200,
             stopwatch::running() ? accent() : TEXT3, CENTER, 2);
}

void cardAlarms(Gfx& g)
{
    char right[16] = "";
    int on = alarms::enabledCount();
    if (on) snprintf(right, sizeof(right), "%d ON", on);
    w::header(g, "Alarms", right);
    int ni;
    time_t when;
    if (!alarms::next(ni, when)) {
        w::num(g, "--:--", W / 2, 140, F_NUML, TEXT4, CENTER);
        w::text(g, clk::valid() ? "No alarms set" : "Clock not set", W / 2, 172, F_GREET, TEXT3, CENTER);
        return;
    }
    const Alarm& a = alarms::at(ni);
    char tb[8];
    w::clockText(tb, sizeof(tb), a.hour, a.minute);
    w::num(g, tb, W / 2, 140, F_NUML, TEXT, CENTER, false);
    if (settings.use12h) w::label(g, a.hour < 12 ? "AM" : "PM", W / 2 + w::numWidth(g, tb, F_NUML, false) / 2 + 4, 134, TEXT3, LEFT, 1);
    char days[24], in[24], line[64];
    alarms::daysText(a.days, days, sizeof(days));
    inText(in, sizeof(in), when);
    snprintf(line, sizeof(line), "%s%s%s", a.label[0] ? a.label : "", a.label[0] ? " \xC2\xB7 " : "", days);
    w::text(g, line, W / 2, 164, F_BODY, TEXT2, CENTER, W - 2 * PAD);
    w::label(g, in, W / 2, 186, accent(), CENTER, 1);
    int row = 0;
    for (int i = 0; i < alarms::count() && row < 3; i++) {
        const Alarm& o = alarms::at(i);
        if (!o.enabled || i == ni) continue;
        int cy = 222 + row * 24;
        w::rule(g, cy - 12);
        char hm[12];
        w::clockText(hm, sizeof(hm), o.hour, o.minute);
        w::text(g, hm, PAD, cy, F_BODYB, TEXT2);
        alarms::daysText(o.days, days, sizeof(days));
        w::text(g, o.label[0] ? o.label : days, W - PAD, cy, F_SMALL, TEXT3, RIGHT, 130);
        row++;
    }
}

void weekBars(Gfx& g, const int* vals, int base, int maxH)
{
    int maxV = 1;
    for (int i = 0; i < 7; i++) if (vals[i] > maxV) maxV = vals[i];
    struct tm t;
    bool ok = clk::local(t);
    const int colW = 29, x0 = W / 2 - 3 * colW;
    for (int c = 0; c < 7; c++) {
        int x = x0 + c * colW;
        int h = vals[c] ? 3 + (vals[c] * (maxH - 3) + maxV / 2) / maxV : 2;
        uint16_t col = !vals[c] ? LINE : c == 6 ? accent() : TEXT2;
        g.fillRect(x - 4, base - h, 8, h, col);
        char l[2] = "-";
        if (ok) l[0] = clk::weekdayShort(t.tm_wday - (6 - c))[0];
        w::label(g, l, x, base + 13, c == 6 ? TEXT : TEXT3, CENTER, 0);
    }
}

void statPair(Gfx& g, int x, int labelCy, const char* lbl, const char* value, uint16_t c)
{
    w::label(g, lbl, x, labelCy, TEXT3, LEFT, 1);
    w::num(g, value, x, labelCy + 30, F_NUM, c, LEFT, false);
}

void cardInsights(Gfx& g)
{
    w::header(g, "Insights", "7 DAYS");
    int vals[7], total = 0;
    for (int i = 0; i < 7; i++) {
        vals[i] = stats::get(6 - i).focusMin;
        total += vals[i];
    }
    weekBars(g, vals, 160, 80);
    char a[16], b[16], c[16], d[16];
    snprintf(a, sizeof(a), "%dm", total);
    int tasksWeek = 0;
    for (int i = 0; i < 7; i++) tasksWeek += stats::get(i).tasksDone;
    snprintf(b, sizeof(b), "%d", tasksWeek);
    snprintf(c, sizeof(c), "%dd", habits::bestStreak());
    snprintf(d, sizeof(d), "%d", notes::countToday());
    w::rule(g, 184);
    statPair(g, PAD, 198, "FOCUS", a, TEXT);
    statPair(g, PAD + 112, 198, "TASKS DONE", b, TEXT);
    statPair(g, PAD, 244, "BEST STREAK", c, TEXT);
    statPair(g, PAD + 112, 244, "NOTES TODAY", d, TEXT);
}

void cardSystem(Gfx& g)
{
    w::header(g, "System", "V" FW_VERSION);
    struct Row { const char* k; char v[48]; uint16_t c; };
    Row rows[5];
    int n = 0;
    auto add = [&](const char* k, uint16_t c) -> Row& { Row& r = rows[n++]; r.k = k; r.v[0] = 0; r.c = c; return r; };
    net::Mode m = net::mode();
    Row& wifi = add("WI-FI", m == net::ONLINE ? TEXT : m == net::OFF ? TEXT2 : AMBER);
    if (m == net::OFF) snprintf(wifi.v, sizeof(wifi.v), "Off \xC2\xB7 %s", cfg::WIFI_MODE_NAMES[cfg::wifiMode()]);
    else snprintf(wifi.v, sizeof(wifi.v), "%s", m == net::ONLINE ? net::ssid() : m == net::SETUP_AP ? "Setup hotspot" : "Connecting...");
    Row& addr = add("WEB APP", TEXT2);
    if (m == net::ONLINE) snprintf(addr.v, sizeof(addr.v), "%s.local", net::hostname());
    else snprintf(addr.v, sizeof(addr.v), "%s", m == net::SETUP_AP ? net::ip() : m == net::OFF ? "Wi-Fi is off" : "-");
    Row& voice = add("VOICE", TEXT2);
    if (!notes::micFitted()) snprintf(voice.v, sizeof(voice.v), "No microphone");
    else { uint32_t s = notes::secondsLeft(); snprintf(voice.v, sizeof(voice.v), "%lu:%02lu free", (unsigned long)(s / 60), (unsigned long)(s % 60)); }
    Row& tr = add("TRANSCRIBE", transcribe::configured() ? TEXT2 : AMBER);
    snprintf(tr.v, sizeof(tr.v), "%s", transcribe::configured() ? "Ready" : "Not set up");
    if (power::batteryFitted()) {
        Row& bat = add("BATTERY", TEXT2);
        snprintf(bat.v, sizeof(bat.v), "%d%%  %.2f V", power::batteryPercent(), power::batteryVolts());
    }
    for (int i = 0; i < n; i++) {
        int cy = 84 + i * 36;
        w::label(g, rows[i].k, PAD, cy, TEXT3, LEFT, 1);
        w::text(g, rows[i].v, W - PAD, cy, F_BODY, rows[i].c, RIGHT, 136);
        if (i < n - 1) w::rule(g, cy + 18);
    }
    w::rich(g, KEY_C " SETTINGS", W / 2, 278, F_LABEL, TEXT3, CENTER);
}

struct Card { const char* name; Screen* app; void (*draw)(Gfx&); txt::Kind hint; };
const Card CARDS[] = {
    {"Today",     &SCR_TASKS,     cardToday,     txt::K_NOTE},
    {"Notes",     &SCR_NOTES,     cardNotes,     txt::K_NOTE},
    {"Tasks",     &SCR_TASKS,     cardTasks,     txt::K_TASK},
    {"Habits",    &SCR_HABITS,    cardHabits,    txt::K_HABIT},
    {"Food",      &SCR_FOOD,      cards::food,   txt::K_NOTE},
    {"Focus",     &SCR_FOCUS,     cardFocus,     txt::K_NOTE},
    {"Timer",     &SCR_TIMER,     cardTimer,     txt::K_NOTE},
    {"Stopwatch", &SCR_STOPWATCH, cardStopwatch, txt::K_NOTE},
    {"Alarms",    &SCR_ALARMS,    cardAlarms,    txt::K_NOTE},
    {"Insights",  &SCR_INSIGHTS,  cardInsights,  txt::K_NOTE},
    {"Battery",   &SCR_SETTINGS,  cards::battery, txt::K_NOTE},
    {"System",    &SCR_SETTINGS,  cardSystem,    txt::K_NOTE},
};
constexpr int CARD_COUNT = sizeof(CARDS) / sizeof(CARDS[0]);
int card = 0;                       // position in the deck (not an index into CARDS)

// v4.2: the deck - which cards are shown, in which order (set in the web app,
// Device > Cards). Today (the clock) is always first.
const char* KEY_CARDS = "cards1";
struct Deck { uint8_t n; uint8_t order[16]; } deck;
bool deckLoaded = false;

void deckDefaults()
{
    deck.n = CARD_COUNT;
    for (int i = 0; i < CARD_COUNT; i++) deck.order[i] = (uint8_t)i;
}

bool deckValid(const Deck& d)
{
    if (d.n < 1 || d.n > CARD_COUNT || d.order[0] != 0) return false;
    uint32_t seen = 0;
    for (int i = 0; i < d.n; i++) {
        if (d.order[i] >= CARD_COUNT || (seen & (1u << d.order[i]))) return false;
        seen |= 1u << d.order[i];
    }
    return true;
}

Deck& D()
{
    if (!deckLoaded) {
        deckLoaded = true;
        if (!storage::load(KEY_CARDS, &deck, sizeof(deck)) || !deckValid(deck)) deckDefaults();
    }
    if (card >= deck.n) card = 0;
    return deck;
}

const Card& cur() { return CARDS[D().order[card]]; }

// hold ◀ on the cards: jump straight to one
const char* goNames[16];
void onGoTo(int c)
{
    if (c < 0 || c >= D().n || c == card) return;
    int dir = c > card ? 1 : -1;
    card = c;
    ui::slide(dir);
}

// ---------------------------------------------------------------------------
const char* POWER_MENU_SWITCH[] = {"Screen off", "Wi-Fi on for 15 min", "Restart", "Key guide"};
const char* POWER_MENU[]        = {"Screen off", "Wi-Fi on for 15 min", "Power off", "Restart", "Key guide"};

void onRestart(int yes) { if (yes) { ui::toast("Restarting..."); sys::restart(); } }

void onPowerMenu(int c)
{
    if (power::switchFitted() && c >= 2) c++;          // no "Power off" item with a switch
    switch (c) {
        case 0: power::sleepNow(); break;
        case 1: net::request(15 * 60, true); ui::toast("Wi-Fi on for 15 min"); break;
        case 2: ui::confirm("Power off?", "Press the " WAKE_KEY_NAME " key to turn it back on.", [](int yes) { if (yes) power::powerOff(); }); break;
        case 3: ui::confirm("Restart?", "The device will reboot. Your data is kept.", onRestart); break;
        case 4: ui::open(SCR_INTRO); break;
    }
}

class HomeScreen : public Screen
{
public:
    Screen* parent() override { return this; }
    bool showTime() override { return D().order[card] != 0; }
    txt::Kind talkHint() override { return cur().hint; }

    uint16_t refreshMs() override
    {
        Screen* app = cur().app;
        if (D().order[card] == 0) return 1000;
        if (app == &SCR_STOPWATCH && stopwatch::running()) return 60;
        if ((app == &SCR_FOCUS && focus::state() == focus::RUNNING) || (app == &SCR_TIMER && countdown::state() == countdown::RUNNING)) return 250;
        return 1000;
    }

    bool key(const KeyEvent& e) override
    {
        int n = D().n;
        if (e.is(KEY_PREV))   { card = (card + n - 1) % n; ui::slide(-1); return true; }
        if (e.is(KEY_NEXT))   { card = (card + 1) % n; ui::slide(1); return true; }
        if (e.is(KEY_SELECT)) { ui::open(*cur().app); return true; }
        if (e.is(KEY_PREV, LONG_PRESS)) {                // v4.2: jump list (screen off moved to the hold-▶ menu)
            for (int i = 0; i < n; i++) goNames[i] = CARDS[deck.order[i]].name;
            ui::menu("GO TO", goNames, n, onGoTo, card);
            return true;
        }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            if (power::switchFitted()) ui::menu("DEVICE", POWER_MENU_SWITCH, 4, onPowerMenu);
            else ui::menu("DEVICE", POWER_MENU, 5, onPowerMenu);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        cur().draw(g);
        w::pager(g, D().n, card, KEYS_Y);
    }
} homeScreen;

// ---------------------------------------------------------------------------
//  First-run guide
// ---------------------------------------------------------------------------
class IntroScreen : public Screen
{
    int page = 0;

    void keys(Gfx& g, int cy, int highlight)
    {
        // three keys, the middle one in the accent colour
        const int xs[3] = {W / 2 - 54, W / 2, W / 2 + 54};
        for (int i = 0; i < 3; i++) {
            bool hi = highlight < 0 || highlight == i;
            if (i == 1) {
                g.fillSmoothCircle(xs[i], cy, 16, hi ? accent() : mix(accent(), BG, 170));
            } else {
                uint16_t c = hi ? TEXT2 : TEXT4;
                w::arc(g, xs[i], cy, 15.5f, 1.2f, 0, 360, c);
                g.drawWideLine(xs[i] + (i ? -3 : 3), cy - 6, xs[i] + (i ? 3 : -3), cy, 0.9f, c);
                g.drawWideLine(xs[i] + (i ? 3 : -3), cy, xs[i] + (i ? -3 : 3), cy + 6, 0.9f, c);
            }
        }
    }

public:
    Screen* parent() override { return &SCR_HOME; }
    bool showTime() override { return false; }
    bool allowTalk() override { return page != 0; }
    void enter() override { page = 0; }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_PREV) && page > 0) { page--; ui::slide(-1); return true; }
        if (e.is(KEY_SELECT) || e.is(KEY_NEXT)) {
            if (page < 2) { page++; ui::slide(1); return true; }
            if (!settings.introDone) { settings.introDone = 1; cfg::save(); }
            ui::home();
            return true;
        }
        return e.is(KEY_PREV);
    }

    void draw(Gfx& g) override
    {
        w::label(g, BRAND_NAME, PAD, STATUS_Y, TEXT3, LEFT, 3);
        static const char* const TITLES[3] = {"Three keys.", "Hold to talk.", "Your notes, anywhere."};
        w::textAt(g, TITLES[page], PAD, 84, F_TITLE, TEXT, LEFT, W - 2 * PAD);
        w::rule(g, 98);
        if (page == 0) {
            keys(g, 140, -1);
            w::rich(g, KEY_L " " KEY_R "  move      " KEY_C "  select", W / 2, 192, F_BODY, TEXT2, CENTER);
            w::rich(g, "Hold " KEY_L " to go back", W / 2, 214, F_BODY, TEXT2, CENTER);
            w::rich(g, "Hold " KEY_R " for options", W / 2, 238, F_BODY, TEXT2, CENTER);
            w::rich(g, "On the cards: hold " KEY_L " to jump", W / 2, 262, F_BODY, TEXT3, CENTER);
        } else if (page == 1) {
            keys(g, 136, 1);
            w::wrap(g, "Hold the middle key anywhere and speak. Let go to save.", PAD, 166, W - 2 * PAD, 21, 0, 3, F_BODY, TEXT2);
            w::wrap(g, "Start with \"task\" or \"habit\" to file it.", PAD, 236, W - 2 * PAD, 21, 0, 2, F_BODY, TEXT3);
        } else {
            w::icon(g, ICON_WIFI, W / 2, 140, 34, TEXT2);
            char url[48];
            snprintf(url, sizeof(url), "http://%s.local", net::hostname());
            w::wrap(g, "Transcripts, tasks and settings live in the web app:", PAD, 178, W - 2 * PAD, 21, 0, 2, F_BODY, TEXT2);
            w::text(g, url, PAD, 238, F_BODYB, accent(), LEFT);
        }
        char pg[16];
        snprintf(pg, sizeof(pg), "%d / 3", page + 1);
        w::softkeys(g, page ? "Back" : nullptr, page < 2 ? "Next" : "Start", pg);
    }
} introScreen;

}  // namespace

Screen& SCR_HOME = homeScreen;
Screen& SCR_INTRO = introScreen;

namespace ui {

int cardCount() { return D().n; }

int cardFor(Screen* app)
{
    for (int i = 1; i < D().n; i++)
        if (CARDS[deck.order[i]].app == app) return i;
    return -1;
}

void openCard(int index)
{
    int n = D().n;
    card = (index % n + n) % n;
    home();
    invalidate();
}

int allCardCount() { return CARD_COUNT; }
const char* allCardName(int i) { return i >= 0 && i < CARD_COUNT ? CARDS[i].name : ""; }

int cardOrder(uint8_t* out, int max)
{
    int n = D().n < max ? D().n : max;
    for (int i = 0; i < n; i++) out[i] = deck.order[i];
    return n;
}

bool setCardOrder(const uint8_t* order, int n)
{
    Deck d = {};
    d.order[d.n++] = 0;                                  // Today first, always
    uint32_t seen = 1;
    for (int i = 0; i < n && d.n < CARD_COUNT; i++) {
        if (order[i] >= CARD_COUNT || (seen & (1u << order[i]))) continue;
        seen |= 1u << order[i];
        d.order[d.n++] = order[i];
    }
    if (!deckValid(d)) return false;
    uint8_t showing = D().order[card];
    deck = d;
    card = 0;
    for (int i = 0; i < deck.n; i++)
        if (deck.order[i] == showing) card = i;
    storage::save(KEY_CARDS, &deck, sizeof(deck));
    invalidate();
    return true;
}

}  // namespace ui
