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
#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------
void upper(char* s)
{
    for (; *s; s++)
        if (*s >= 'a' && *s <= 'z') *s = (char)(*s - 32);
}

void talkHintLine(Gfx& g, const char* what)
{
    char b[48];
    snprintf(b, sizeof(b), "Hold " KEY_C " %s", what);
    w::rich(g, b, W / 2, 282, F_LABEL, TEXT3, CENTER);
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

void timeDots(Gfx& g, int hour, int minute, int cx, int cy, float pitch, float r, bool colon, uint16_t on)
{
    char buf[8];
    int hh = hour;
    if (settings.use12h) { hh %= 12; if (!hh) hh = 12; }
    snprintf(buf, sizeof(buf), settings.use12h ? "%d:%02d" : "%02d:%02d", hh, minute);
    uint16_t cols[6] = {0, 0, 0, 0, 0, 0};
    const char* c = strchr(buf, ':');
    if (c && !colon) cols[c - buf] = DOT_OFF;
    w::dots(g, buf, cx, cy, pitch, r, on, DOT_OFF, CENTER, cols);
    if (settings.use12h) {
        int wd = w::dotsWidth(buf, pitch);
        w::label(g, hour < 12 ? "AM" : "PM", cx + wd / 2 + 6, (int)(cy + 3 * pitch - 5), TEXT3, LEFT, 1);
    }
}

// ---------------------------------------------------------------------------
//  Cards
// ---------------------------------------------------------------------------
void cardToday(Gfx& g)
{
    struct tm t;
    bool ok = clk::local(t);
    char date[24] = "";
    if (ok) { snprintf(date, sizeof(date), "%s %d %s", clk::weekdayShort(t.tm_wday), t.tm_mday, clk::monthShort(t.tm_mon)); upper(date); }
    w::header(g, "TODAY", date);

    if (ok) {
        timeDots(g, t.tm_hour, t.tm_min, W / 2, 100, 8.0f, 3.0f, (millis() / 500) % 2 == 0, TEXT);
        const char* hello = t.tm_hour < 5 ? "Late night" : t.tm_hour < 12 ? "Good morning" : t.tm_hour < 17 ? "Good afternoon" : "Good evening";
        w::text(g, hello, W / 2, 143, F_BODY, TEXT2, CENTER);
    } else {
        w::dots(g, "--:--", W / 2, 100, 8.0f, 3.0f, TEXT3, DOT_OFF);
        w::text(g, net::webReady() ? "Open the web app to set the time" : "Waiting for Wi-Fi to set the time", W / 2, 143, F_LABEL, TEXT3, CENTER);
    }

    // up next
    struct Row { Icon ic; char text[64]; };
    Row rows[3];
    int n = 0;
    char b[24];
    if (focus::state() != focus::IDLE && n < 3) {
        w::fmtClock(b, sizeof(b), focus::remainingMs());
        snprintf(rows[n].text, sizeof(rows[n].text), "%s  %s%s", focus::phase() == focus::FOCUS ? "Focus" : "Break", b,
                 focus::state() == focus::PAUSED ? "  paused" : "");
        rows[n++].ic = ICON_FOCUS;
    }
    if (countdown::state() != countdown::IDLE && n < 3) {
        w::fmtClock(b, sizeof(b), countdown::remainingMs());
        snprintf(rows[n].text, sizeof(rows[n].text), "Timer  %s", b);
        rows[n++].ic = ICON_TIMER;
    }
    int ai;
    time_t when;
    if (n < 3 && alarms::next(ai, when)) {
        struct tm at;
        localtime_r(&when, &at);
        char hm[12], in[20];
        clk::formatHM(hm, sizeof(hm), at.tm_hour, at.tm_min, settings.use12h);
        inText(in, sizeof(in), when);
        const Alarm& a = alarms::at(ai);
        snprintf(rows[n].text, sizeof(rows[n].text), "%s  %s", hm, a.label[0] ? a.label : in);
        rows[n++].ic = ICON_BELL;
    }
    int ti = firstOpenTask();
    if (n < 3 && ti >= 0) {
        snprintf(rows[n].text, sizeof(rows[n].text), "%s", tasks::at(ti).name);
        rows[n++].ic = ICON_TASKS;
    }
    int pend = notes::pendingCount();
    if (n < 3 && pend) {
        snprintf(rows[n].text, sizeof(rows[n].text), "%d note%s to transcribe", pend, pend == 1 ? "" : "s");
        rows[n++].ic = ICON_UPLOAD;
    }
    for (int i = 0; i < n; i++) {
        int y = 174 + i * 22;
        w::icon(g, rows[i].ic, PAD + 7, y, 14, i == 0 ? accent() : TEXT3);
        w::text(g, rows[i].text, PAD + 24, y, F_BODY, TEXT, LEFT, W - 2 * PAD - 24);
    }
    if (!n) w::rich(g, "Hold " KEY_C " to capture a thought", W / 2, 196, F_BODY, TEXT3, CENTER);

    // today's progress
    struct Stat { const char* label; char value[12]; float p; };
    Stat st[3];
    int tc = tasks::count(), td = tasks::doneCount(), hc = habits::count(), hd = habits::doneTodayCount();
    DayStat ds = stats::get(0);
    float goal = (float)settings.focusMin * focus::sessionsPerCycle();
    st[0].label = "TASKS";  st[0].p = tc ? (float)td / tc : 0;
    st[1].label = "HABITS"; st[1].p = hc ? (float)hd / hc : 0;
    st[2].label = "FOCUS";  st[2].p = goal > 0 ? ds.focusMin / goal : 0;
    snprintf(st[0].value, sizeof(st[0].value), "%d/%d", td, tc);
    snprintf(st[1].value, sizeof(st[1].value), "%d/%d", hd, hc);
    snprintf(st[2].value, sizeof(st[2].value), "%um", ds.focusMin);
    for (int i = 0; i < 3; i++) {
        int x = PAD + i * 72;
        w::text(g, st[i].value, x, 250, F_BODYB, TEXT);
        w::bar(g, x, 262, 62, 3, st[i].p, accent());
        w::label(g, st[i].label, x, 276, TEXT3, LEFT, 1);
    }
}

void cardNotes(Gfx& g)
{
    char right[16] = "";
    if (notes::count()) snprintf(right, sizeof(right), "%d", notes::count());
    w::header(g, "NOTES", right);
    const int cx = W / 2, cy = 110;
    bool mic = notes::micFitted();
    g.fillArc(cx, cy, 33, 35, 0, 360, TEXT4);
    g.fillSmoothCircle(cx, cy, 26, mic ? accent() : SURF2);
    w::icon(g, ICON_MIC, cx, cy + 1, 26, mic ? BG : TEXT3, mic ? accent() : SURF2);
    if (mic) w::rich(g, "Hold " KEY_C " to capture", cx, 164, F_BODY, TEXT2, CENTER);
    else     w::text(g, "No microphone fitted", cx, 164, F_BODY, TEXT3, CENTER);

    if (!notes::count()) {
        w::text(g, "Say \"task ...\" to add a task,", cx, 214, F_LABEL, TEXT3, CENTER);
        w::text(g, "\"habit ...\" for a habit.", cx, 232, F_LABEL, TEXT3, CENTER);
        return;
    }
    const Note& no = notes::at(0);
    char when[24], meta[48];
    clk::formatWhen(when, sizeof(when), no.created, settings.use12h);
    snprintf(meta, sizeof(meta), "LATEST  %s", when);
    upper(meta);
    w::label(g, meta, PAD, 198, TEXT3, LEFT, 1);
    char status[48];
    notes::statusText(no, status, sizeof(status));
    if (no.state == NOTE_DONE) {
        w::wrap(g, no.title, PAD, 208, W - 2 * PAD, 20, 0, 2, F_BODY, TEXT);
        if (no.kind != txt::K_NOTE) {
            w::icon(g, ICON_ARROW, PAD + 6, 262, 12, accent());
            w::label(g, no.kind == txt::K_TASK ? "ADDED AS TASK" : "ADDED AS HABIT", PAD + 18, 262, accent(), LEFT, 1);
        }
    } else {
        w::text(g, status, PAD, 220, F_BODY, no.state == NOTE_WORKING ? accent() : TEXT2, LEFT, W - 2 * PAD);
    }
    int pend = notes::pendingCount();
    if (pend && no.state == NOTE_DONE) {
        char b[32];
        snprintf(b, sizeof(b), "%d MORE TO TRANSCRIBE", pend);
        w::label(g, b, W - PAD, 262, TEXT3, RIGHT, 1);
    }
}

void cardTasks(Gfx& g)
{
    char right[16];
    snprintf(right, sizeof(right), "%d/%d", tasks::doneCount(), tasks::count());
    w::header(g, "TASKS", tasks::count() ? right : "");
    int shown = 0, open = tasks::count() - tasks::doneCount();
    for (int pass = 0; pass < 2; pass++) {                    // starred first
        for (int i = 0; i < tasks::count() && shown < 6; i++) {
            const Task& t = tasks::at(i);
            if (t.done || (bool)t.starred != (pass == 0)) continue;
            int y = 74 + shown * 30;
            g.fillArc(PAD + 7, y, 5, 7, 0, 360, TEXT3);
            w::text(g, t.name, PAD + 22, y, F_BODY, TEXT, LEFT, W - 2 * PAD - 22 - (t.starred ? 16 : 0));
            if (t.starred) w::icon(g, ICON_STAR, W - PAD - 5, y, 11, accent());
            shown++;
        }
    }
    if (open > shown) {
        char b[20];
        snprintf(b, sizeof(b), "+%d MORE", open - shown);
        w::label(g, b, PAD + 22, 74 + shown * 30, TEXT3, LEFT, 1);
    }
    if (!tasks::count()) {
        w::text(g, "No tasks yet", W / 2, 150, F_TITLE, TEXT2, CENTER);
    } else if (!open) {
        w::icon(g, ICON_CHECK, W / 2, 132, 30, accent());
        w::text(g, "All done", W / 2, 170, F_TITLE, TEXT2, CENTER);
    }
    talkHintLine(g, "to add by voice");
}

void habitDots(Gfx& g, int i, int x, int cy)
{
    for (int k = 0; k < 7; k++) {
        int daysAgo = 6 - k;
        int dx = x + k * 13;
        bool done = habits::doneOn(i, daysAgo);
        if (done) g.fillSmoothCircle(dx, cy, 4, accent());
        else if (daysAgo == 0) g.fillArc(dx, cy, 3, 5, 0, 360, TEXT3);
        else g.fillSmoothCircle(dx, cy, 3, TEXT4);
    }
}

void cardHabits(Gfx& g)
{
    char right[20];
    snprintf(right, sizeof(right), "%d/%d TODAY", habits::doneTodayCount(), habits::count());
    w::header(g, "HABITS", habits::count() ? right : "");
    if (!habits::count()) {
        w::text(g, "No habits yet", W / 2, 150, F_TITLE, TEXT2, CENTER);
        talkHintLine(g, "to add one by voice");
        return;
    }
    for (int i = 0; i < habits::count() && i < 4; i++) {
        const Habit& h = habits::at(i);
        int y = 66 + i * 52;
        bool done = habits::doneToday(i);
        w::text(g, h.name, PAD, y + 10, F_BODY, done ? TEXT2 : TEXT, LEFT, W - 2 * PAD - 40);
        int s = habits::currentStreak(i);
        char b[8];
        snprintf(b, sizeof(b), "%d", s);
        w::label(g, b, W - PAD, y + 10, s ? TEXT2 : TEXT4, RIGHT, 0);
        w::icon(g, ICON_FLAME, W - PAD - w::labelWidth(g, b, 0) - 9, y + 10, 11, s ? accent() : TEXT4);
        habitDots(g, i, PAD + 4, y + 32);
    }
    if (habits::count() > 4) {
        char b[20];
        snprintf(b, sizeof(b), "+%d MORE", habits::count() - 4);
        w::label(g, b, W / 2, 282, TEXT3, CENTER, 1);
    } else {
        talkHintLine(g, "to add one by voice");
    }
}

void ringWithTime(Gfx& g, float remain, bool running, bool idle, uint32_t ms, const char* state, bool stateAccent)
{
    const int cx = W / 2, cy = 150;
    uint16_t on = idle ? TEXT3 : running ? accent() : TEXT2;
    w::dotRing(g, cx, cy, 84, 60, idle ? 1.0f : remain, on, DOT_OFF, 2.1f);
    char t[12];
    w::fmtClock(t, sizeof(t), ms);
    w::dots(g, t, cx, cy - 4, 5.0f, 1.8f, TEXT, DOT_OFF);
    w::label(g, state, cx, cy + 34, stateAccent ? accent() : TEXT3, CENTER, 2);
}

void cardFocus(Gfx& g)
{
    char right[16];
    int sess = focus::sessionInCycle() + (focus::phase() == focus::FOCUS ? 1 : 0);
    if (sess > focus::sessionsPerCycle()) sess = focus::sessionsPerCycle();
    snprintf(right, sizeof(right), "%d OF %d", sess, focus::sessionsPerCycle());
    w::header(g, "FOCUS", right);
    focus::State st = focus::state();
    const char* s = st == focus::IDLE ? "READY" : st == focus::PAUSED ? "PAUSED" : focus::phaseName(focus::phase());
    ringWithTime(g, 1.0f - focus::progress(), st == focus::RUNNING, st == focus::IDLE, focus::remainingMs(), s, st == focus::RUNNING);
    DayStat d = stats::get(0);
    char b[40];
    snprintf(b, sizeof(b), "TODAY  %u MIN  -  %u SESSIONS", d.focusMin, d.sessions);
    w::label(g, b, W / 2, 262, TEXT3, CENTER, 1);
}

void cardTimer(Gfx& g)
{
    w::header(g, "TIMER");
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

void cardStopwatch(Gfx& g)
{
    char right[16] = "";
    if (stopwatch::lapCount()) snprintf(right, sizeof(right), "%d LAPS", stopwatch::lapCount());
    w::header(g, "STOPWATCH", right);
    char m[16], f[8];
    swParts(stopwatch::elapsedMs(), m, sizeof(m), f, sizeof(f));
    float pitch = strlen(m) > 5 ? 5.0f : 7.0f;
    w::dots(g, m, W / 2, 132, pitch, pitch * 0.37f, TEXT, DOT_OFF);
    w::text(g, f, W / 2, 184, F_TITLEB, stopwatch::running() ? accent() : TEXT3, CENTER);
    w::label(g, stopwatch::running() ? "RUNNING" : stopwatch::elapsedMs() ? "STOPPED" : "READY", W / 2, 216,
             stopwatch::running() ? accent() : TEXT3, CENTER, 2);
}

void cardAlarms(Gfx& g)
{
    char right[16] = "";
    int on = alarms::enabledCount();
    if (on) snprintf(right, sizeof(right), "%d ON", on);
    w::header(g, "ALARMS", right);
    int ni;
    time_t when;
    if (!alarms::next(ni, when)) {
        w::dots(g, "--:--", W / 2, 110, 7.0f, 2.6f, TEXT3, DOT_OFF);
        w::text(g, clk::valid() ? "No alarms set" : "Clock not set", W / 2, 164, F_BODY, TEXT3, CENTER);
        return;
    }
    const Alarm& a = alarms::at(ni);
    timeDots(g, a.hour, a.minute, W / 2, 110, 7.0f, 2.6f, true, TEXT);
    char days[24], in[24], line[64];
    alarms::daysText(a.days, days, sizeof(days));
    inText(in, sizeof(in), when);
    snprintf(line, sizeof(line), "%s%s%s", a.label[0] ? a.label : "", a.label[0] ? "  -  " : "", days);
    w::text(g, line, W / 2, 156, F_BODY, TEXT2, CENTER, W - 2 * PAD);
    upper(in);
    w::label(g, in, W / 2, 178, accent(), CENTER, 1);
    int row = 0;
    for (int i = 0; i < alarms::count() && row < 3; i++) {
        const Alarm& o = alarms::at(i);
        if (!o.enabled || i == ni) continue;
        int y = 214 + row * 22;
        char hm[12];
        clk::formatHM(hm, sizeof(hm), o.hour, o.minute, settings.use12h);
        w::text(g, hm, PAD, y, F_BODYB, TEXT2);
        alarms::daysText(o.days, days, sizeof(days));
        w::text(g, o.label[0] ? o.label : days, W - PAD, y, F_LABEL, TEXT3, RIGHT, 120);
        row++;
    }
}

void cardInsights(Gfx& g)
{
    w::header(g, "INSIGHTS", "7 DAYS");
    int vals[7], maxV = 1, total = 0;
    for (int i = 0; i < 7; i++) {
        vals[i] = stats::get(6 - i).focusMin;
        if (vals[i] > maxV) maxV = vals[i];
        total += vals[i];
    }
    struct tm t;
    bool ok = clk::local(t);
    const int rows = 10, base = 184, x0 = 36, colW = 28;
    for (int c = 0; c < 7; c++) {
        int lit = vals[c] ? 1 + (vals[c] * (rows - 1) + maxV / 2) / maxV : 0;
        for (int r = 0; r < rows; r++)
            g.drawSpot(x0 + c * colW, base - r * 11, 3.2f, r < lit ? (c == 6 ? accent() : TEXT2) : DOT_OFF);
        char l[3] = "-";
        if (ok) snprintf(l, sizeof(l), "%.1s", clk::weekdayShort(t.tm_wday - (6 - c)));
        w::label(g, l, x0 + c * colW, base + 18, c == 6 ? TEXT : TEXT3, CENTER, 0);
    }
    char a[16], b[16], c[16], d[16];
    snprintf(a, sizeof(a), "%d MIN", total);
    int tasksWeek = 0;
    for (int i = 0; i < 7; i++) tasksWeek += stats::get(i).tasksDone;
    snprintf(b, sizeof(b), "%d", tasksWeek);
    snprintf(c, sizeof(c), "%d DAYS", habits::bestStreak());
    snprintf(d, sizeof(d), "%d", notes::countToday());
    const char* labels[4] = {"FOCUS", "TASKS DONE", "BEST STREAK", "NOTES TODAY"};
    const char* values[4] = {a, b, c, d};
    for (int i = 0; i < 4; i++) {
        int x = PAD + (i % 2) * 112, y = 230 + (i / 2) * 34;
        w::label(g, labels[i], x, y, TEXT3, LEFT, 1);
        w::text(g, values[i], x, y + 16, F_BODYB, TEXT);
    }
}

void cardSystem(Gfx& g)
{
    w::header(g, "SYSTEM", "V" FW_VERSION);
    struct Row { const char* k; char v[48]; uint16_t c; };
    Row rows[5];
    int n = 0;
    auto add = [&](const char* k, uint16_t c) -> Row& { Row& r = rows[n++]; r.k = k; r.v[0] = 0; r.c = c; return r; };
    net::Mode m = net::mode();
    Row& wifi = add("WI-FI", m == net::ONLINE ? TEXT : AMBER);
    snprintf(wifi.v, sizeof(wifi.v), "%s", m == net::ONLINE ? net::ssid() : m == net::SETUP_AP ? "Setup hotspot" : "Connecting...");
    Row& addr = add("WEB APP", TEXT2);
    if (m == net::ONLINE) snprintf(addr.v, sizeof(addr.v), "%s.local", net::hostname());
    else snprintf(addr.v, sizeof(addr.v), "%s", m == net::SETUP_AP ? net::ip() : "-");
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
        int y = 78 + i * 34;
        w::label(g, rows[i].k, PAD, y, TEXT3, LEFT, 1);
        w::text(g, rows[i].v, W - PAD, y, F_BODY, rows[i].c, RIGHT, 140);
        if (i < n - 1) g.drawFastHLine(PAD, y + 17, W - 2 * PAD, TRACK);
    }
    w::rich(g, KEY_C " Settings", W / 2, 262, F_LABEL, TEXT3, CENTER);
}

struct Card { const char* name; Screen* app; void (*draw)(Gfx&); txt::Kind hint; };
const Card CARDS[] = {
    {"Today",     &SCR_TASKS,     cardToday,     txt::K_NOTE},
    {"Notes",     &SCR_NOTES,     cardNotes,     txt::K_NOTE},
    {"Tasks",     &SCR_TASKS,     cardTasks,     txt::K_TASK},
    {"Habits",    &SCR_HABITS,    cardHabits,    txt::K_HABIT},
    {"Focus",     &SCR_FOCUS,     cardFocus,     txt::K_NOTE},
    {"Timer",     &SCR_TIMER,     cardTimer,     txt::K_NOTE},
    {"Stopwatch", &SCR_STOPWATCH, cardStopwatch, txt::K_NOTE},
    {"Alarms",    &SCR_ALARMS,    cardAlarms,    txt::K_NOTE},
    {"Insights",  &SCR_INSIGHTS,  cardInsights,  txt::K_NOTE},
    {"System",    &SCR_SETTINGS,  cardSystem,    txt::K_NOTE},
};
constexpr int CARD_COUNT = sizeof(CARDS) / sizeof(CARDS[0]);
int card = 0;

// ---------------------------------------------------------------------------
const char* POWER_MENU_SWITCH[] = {"Screen off", "Restart", "Key guide"};
const char* POWER_MENU[]        = {"Screen off", "Power off", "Restart", "Key guide"};

void onRestart(int yes) { if (yes) { ui::toast("Restarting..."); sys::restart(); } }

void onPowerMenu(int c)
{
    if (power::switchFitted() && c >= 1) c++;          // no "Power off" item with a switch
    switch (c) {
        case 0: power::sleepNow(); break;
        case 1: ui::confirm("Power off?", "Press the middle key to turn it back on.", [](int yes) { if (yes) power::powerOff(); }); break;
        case 2: ui::confirm("Restart?", "The device will reboot. Your data is kept.", onRestart); break;
        case 3: ui::open(SCR_INTRO); break;
    }
}

class HomeScreen : public Screen
{
public:
    Screen* parent() override { return this; }
    bool showTime() override { return card != 0; }
    txt::Kind talkHint() override { return CARDS[card].hint; }

    uint16_t refreshMs() override
    {
        if (card == 0) return 500;
        if (card == 6 && stopwatch::running()) return 60;
        if ((card == 4 && focus::state() == focus::RUNNING) || (card == 5 && countdown::state() == countdown::RUNNING)) return 250;
        return 1000;
    }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_PREV))   { card = (card + CARD_COUNT - 1) % CARD_COUNT; ui::slide(-1); return true; }
        if (e.is(KEY_NEXT))   { card = (card + 1) % CARD_COUNT; ui::slide(1); return true; }
        if (e.is(KEY_SELECT)) { ui::open(*CARDS[card].app); return true; }
        if (e.is(KEY_PREV, LONG_PRESS)) { power::sleepNow(); return true; }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            if (power::switchFitted()) ui::menu("DEVICE", POWER_MENU_SWITCH, 3, onPowerMenu);
            else ui::menu("DEVICE", POWER_MENU, 4, onPowerMenu);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        CARDS[card].draw(g);
        w::pageDots(g, CARD_COUNT, card, KEYS_Y);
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
        // three key caps, the middle one in the accent colour
        const int xs[3] = {W / 2 - 52, W / 2, W / 2 + 52};
        for (int i = 0; i < 3; i++) {
            bool hi = highlight < 0 || highlight == i;
            uint16_t c = i == 1 ? accent() : (hi ? TEXT2 : TEXT4);
            if (i == 1) g.fillSmoothCircle(xs[i], cy, 15, hi ? c : mix(c, BG, 170));
            else g.fillArc(xs[i], cy, 13, 15, 0, 360, c);
            if (i == 0) g.fillTriangle(xs[i] + 3, cy - 6, xs[i] + 3, cy + 6, xs[i] - 5, cy, c);
            if (i == 2) g.fillTriangle(xs[i] - 3, cy - 6, xs[i] - 3, cy + 6, xs[i] + 5, cy, c);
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
        g.fillSmoothCircle(W / 2, 60, 4, accent());
        w::label(g, BRAND_NAME, W / 2, 80, TEXT3, CENTER, 3);
        if (page == 0) {
            w::text(g, "Three keys.", W / 2, 124, F_TITLEB, TEXT, CENTER);
            keys(g, 170, -1);
            w::rich(g, KEY_L " " KEY_R "  move      " KEY_C "  select", W / 2, 214, F_BODY, TEXT2, CENTER);
            w::rich(g, "Hold " KEY_L " to go back", W / 2, 240, F_BODY, TEXT2, CENTER);
            w::rich(g, "Hold " KEY_R " for options", W / 2, 262, F_BODY, TEXT2, CENTER);
        } else if (page == 1) {
            w::text(g, "Hold to talk.", W / 2, 124, F_TITLEB, TEXT, CENTER);
            keys(g, 170, 1);
            w::wrap(g, "Hold the middle key anywhere and speak. Let go to save.", PAD + 8, 196, W - 2 * PAD - 16, 20, 0, 2, F_BODY, TEXT2);
            w::wrap(g, "Start with \"task\" or \"habit\" to file it.", PAD + 8, 242, W - 2 * PAD - 16, 20, 0, 2, F_BODY, TEXT3);
        } else {
            w::text(g, "Your notes, anywhere.", W / 2, 124, F_TITLEB, TEXT, CENTER);
            w::icon(g, ICON_WIFI, W / 2, 168, 34, TEXT2);
            char url[48];
            snprintf(url, sizeof(url), "http://%s.local", net::hostname());
            w::wrap(g, "Transcripts, tasks and settings live in the web app:", PAD + 8, 196, W - 2 * PAD - 16, 20, 0, 2, F_BODY, TEXT2);
            w::text(g, url, W / 2, 252, F_BODYB, accent(), CENTER);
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

int cardCount() { return CARD_COUNT; }

int cardFor(Screen* app)
{
    for (int i = 1; i < CARD_COUNT; i++)
        if (CARDS[i].app == app) return i;
    return -1;
}

void openCard(int index)
{
    card = (index % CARD_COUNT + CARD_COUNT) % CARD_COUNT;
    home();
    invalidate();
}

}  // namespace ui
