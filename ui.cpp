#include "ui.h"
#include "widgets.h"
#include "theme.h"
#include "events.h"
#include "buzzer.h"
#include "power.h"
#include "alarms.h"
#include "focus.h"
#include "timers.h"
#include "notes.h"
#include "settings.h"
#include "timekeeper.h"
#include "tasks.h"
#include "plan.h"
#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

Screen* Screen::parent() { return &SCR_HOME; }

namespace {

// ---------------------------------------------------------------------------
//  State
// ---------------------------------------------------------------------------
Screen*  cur        = nullptr;
bool     dirty      = true;
int      slideDir   = 0;
uint32_t lastFrame  = 0;
uint32_t lastDraw   = 0;

char     toastText[64];
uint32_t toastUntil = 0;
uint32_t toastStart = 0;

enum ModalKind : uint8_t { M_NONE, M_MENU, M_CONFIRM };
struct Modal {
    ModalKind kind = M_NONE;
    const char* title = nullptr;
    const char* text = nullptr;
    const char* const* items = nullptr;
    int count = 0;
    int sel = 0;
    ui::ChoiceFn fn = nullptr;
} modal;

enum AlertKind : uint8_t { AL_NONE, AL_ALARM, AL_TIMER, AL_FOCUS, AL_BREAK, AL_REMIND };
AlertKind alert = AL_NONE;
char      alertText[56];
uint32_t  alertStart = 0;

enum RecState : uint8_t { REC_NONE, REC_ACTIVE, REC_SAVING };
RecState  rec = REC_NONE;
txt::Kind recHint = txt::K_NOTE;

// ---------------------------------------------------------------------------
//  Alerts
// ---------------------------------------------------------------------------
void startAlert(AlertKind k, const char* text)
{
    alert = k;
    alertStart = millis();
    strncpy(alertText, text ? text : "", sizeof(alertText) - 1);
    alertText[sizeof(alertText) - 1] = 0;
    modal.kind = M_NONE;
    power::wake();
    buzzer::play(k == AL_ALARM ? buzzer::ALARM : k == AL_TIMER ? buzzer::TIMER : buzzer::CHIME);
    dirty = true;
}

void closeAlert()
{
    alert = AL_NONE;
    buzzer::stop();
    dirty = true;
}

// ---------------------------------------------------------------------------
//  Push-to-talk
// ---------------------------------------------------------------------------
void startTalk()
{
    recHint = cur->talkHint();
    const char* err = notes::startRecording(recHint);
    if (err) {
        ui::toast(err);
        buzzer::play(buzzer::ERROR);
        return;
    }
    rec = REC_ACTIVE;
    buzzer::play(buzzer::REC_START);
    power::wake();
}

void stopTalk(bool discard)
{
    notes::stopRecording(discard);
    rec = REC_SAVING;
    buzzer::play(buzzer::REC_STOP);
}

// ---------------------------------------------------------------------------
//  Drawing: overlays
// ---------------------------------------------------------------------------
void drawToast(Gfx& g)
{
    uint32_t now = millis();
    int wd = w::richWidth(g, toastText, F_BODY) + 36;
    if (wd > W - 24) wd = W - 24;
    const int h = 32;
    float t = (now - toastStart) / 150.0f;
    if (t > 1) t = 1;
    int y = H - 3 - (int)(h * (0.5f + 0.5f * t));   // over the soft-key row, not the content
    int x = (W - wd) / 2;
    g.fillSmoothRoundRect(x, y, wd, h, h / 2, TEXT);  // inverted: ink pill on Paper, ivory on Graphite
    if (w::richWidth(g, toastText, F_BODY) > wd - 24) w::text(g, toastText, W / 2, y + h / 2, F_BODY, BG, CENTER, wd - 24);
    else w::rich(g, toastText, W / 2, y + h / 2, F_BODY, BG, CENTER);
}

// A sheet that rises from the bottom
void drawMenu(Gfx& g)
{
    int rowH = 34;
    if (44 + modal.count * rowH + 6 > BOTTOM - 8) rowH = (BOTTOM - 8 - 50) / modal.count;   // long menus: tighter rows
    int h = 44 + modal.count * rowH + 6;
    int y0 = BOTTOM - h;
    g.fillRect(0, y0, W, H - y0, BG);
    g.drawFastHLine(0, y0, W, TEXT);
    char title[48];
    snprintf(title, sizeof(title), "%s", modal.title ? modal.title : "");
    int n = (int)strlen(title);
    if (n > (int)sizeof(title) - 4) n = sizeof(title) - 4;
    while (n > 4 && w::labelWidth(g, title) > W - 2 * PAD) {          // shorten long task names
        n--;
        while (n > 0 && ((uint8_t)title[n] & 0xC0) == 0x80) n--;
        strcpy(title + n, "\xE2\x80\xA6");
    }
    w::label(g, title, PAD, y0 + 20, TEXT3, LEFT, 1);
    for (int i = 0; i < modal.count; i++) {
        int y = y0 + 38 + i * rowH;
        bool sel = i == modal.sel;
        if (sel) w::selection(g, y, rowH - 2);
        w::text(g, modal.items[i], PAD + 8, y + (rowH - 2) / 2, sel ? F_BODYB : F_BODY, sel ? TEXT : TEXT2, LEFT, W - 2 * PAD - 16);
    }
    w::softkeys(g, "Up", "Select", "Down");
}

void card(Gfx& g, int x, int y, int cw, int ch)
{
    g.fillRect(x, y, cw, ch, BG);
    g.drawRect(x, y, cw, ch, TEXT);
}

void drawConfirm(Gfx& g)
{
    const int cw = W - 24, ch = 164;
    int x = 12, y = (H - ch) / 2 - 14;
    card(g, x, y, cw, ch);
    w::label(g, "CONFIRM", x + 18, y + 22, TEXT3, LEFT, 1);
    w::textAt(g, modal.title ? modal.title : "", x + 18, y + 62, F_TITLE, TEXT, LEFT, cw - 36);
    w::wrap(g, modal.text ? modal.text : "", x + 18, y + 76, cw - 36, 20, 0, 4, F_BODY, TEXT2);
    w::softkeys(g, "Cancel", "Confirm", nullptr);
}

void drawRecording(Gfx& g)
{
    uint32_t ms = notes::recordingMs();
    uint8_t lv = notes::level();
    const uint32_t maxMs = MAX_NOTE_SECONDS * 1000UL;
    // the bookmark runs down the edge as the note fills up
    float p = ms >= maxMs ? 1.0f : (float)ms / maxMs;
    w::ribbon(g, RIB_H + (int)(p * (H - RIB_H - 44)));

    const int cx = W / 2 - 4, cy = 114;
    const char* lbl = rec == REC_SAVING ? "SAVING" : recHint == txt::K_TASK ? "NEW TASK"
                    : recHint == txt::K_HABIT ? "NEW HABIT" : "LISTENING";
    w::label(g, lbl, cx, 44, accent(), CENTER, 3);

    bool live = rec == REC_ACTIVE;
    int halo = live ? 36 + lv * 16 / 100 : 36;
    w::arc(g, cx, cy, halo + 12, 1.0f, 0, 360, mix(accent(), BG, 190));
    w::arc(g, cx, cy, halo, 1.2f, 0, 360, mix(accent(), BG, 120));
    g.fillSmoothCircle(cx, cy, 26, live ? accent() : mix(accent(), BG, 110));
    w::icon(g, ICON_MIC, cx, cy + 1, 28, BG, live ? accent() : mix(accent(), BG, 110));

    char t[12];
    uint32_t s = ms / 1000;
    snprintf(t, sizeof(t), "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    w::num(g, t, cx, 232, F_NUML, TEXT, CENTER);

    uint8_t levels[42];
    int n = notes::levelHistory(levels, 42);
    w::waveform(g, levels, n, cx - 84 + (42 - n) * 168 / 42 / 2, 257, n * 168 / 42, 22, MARK, LINE);
    if (live) {
        uint32_t left = maxMs > ms ? maxMs - ms : 0;
        if (left < 10000) {
            char b[24];
            snprintf(b, sizeof(b), "%lu S LEFT", (unsigned long)(left / 1000 + 1));
            w::label(g, b, cx, 280, AMBER, CENTER, 2);
        } else {
            w::label(g, "RELEASE TO SAVE", cx, 280, TEXT3, CENTER, 2);
        }
        w::softkeys(g, "Discard", nullptr, nullptr);
    }
}

void drawAlarmAlert(Gfx& g)
{
    uint32_t t = millis() - alertStart;
    const Alarm& a = alarms::at(alarms::ringingIndex());
    w::label(g, "ALARM", W / 2, 56, accent(), CENTER, 3);
    char buf[12];
    w::clockText(buf, sizeof(buf), a.hour, a.minute);
    bool phase = (t / 600) % 2;
    w::num(g, buf, W / 2, 168, F_HERO, phase ? accent() : TEXT, CENTER, false);
    if (settings.use12h) w::label(g, a.hour < 12 ? "AM" : "PM", W / 2, 188, TEXT3, CENTER, 2);
    w::text(g, a.label[0] ? a.label : "Alarm", W / 2, 218, F_GREET, TEXT2, CENTER, W - 40);
    char sn[24];
    snprintf(sn, sizeof(sn), "SNOOZE %d MIN", settings.snoozeMin);
    w::label(g, sn, W / 2, 262, TEXT3, CENTER, 1);
    w::softkeys(g, "Snooze", "Stop", "Snooze");
}

void drawAlertCard(Gfx& g)
{
    const int cw = W - 24, ch = 186;
    int x = 12, y = (H - ch) / 2 - 16;
    card(g, x, y, cw, ch);
    uint32_t t = millis() - alertStart;
    float pulse = 0.5f + 0.5f * sinf(t / 180.0f);
    Icon ic = alert == AL_TIMER ? ICON_TIMER : alert == AL_REMIND ? ICON_TASKS : ICON_FOCUS;
    int icy = y + 44;
    w::arc(g, x + 40, icy, 24 + pulse * 3, 1.0f, 0, 360, mix(accent(), BG, 150));
    g.fillSmoothCircle(x + 40, icy, 19, accent());
    w::icon(g, ic, x + 40, icy, 20, BG, accent());
    const char* title = alert == AL_TIMER ? "Time's up" : alert == AL_FOCUS ? "Break time" : alert == AL_REMIND ? "Reminder" : "Back to focus";
    w::textAt(g, title, x + 18, y + 106, F_TITLE, TEXT, LEFT, cw - 36);
    w::wrap(g, alertText, x + 18, y + 118, cw - 36, 20, 0, 2, F_BODY, TEXT2);
    if (alert == AL_BREAK)                                         w::softkeys(g, "Later", "Start focus", nullptr);
    else if (alert == AL_FOCUS && focus::state() != focus::RUNNING) w::softkeys(g, "Later", "Start break", nullptr);
    else if (alert == AL_TIMER)                                    w::softkeys(g, "Restart", "Done", nullptr);
    else if (alert == AL_REMIND)                                   w::softkeys(g, "In 10 min", "Done", "Close");
    else                                                           w::softkeys(g, nullptr, "OK", nullptr);
}

// ---------------------------------------------------------------------------
//  Input
// ---------------------------------------------------------------------------
void alertKey(const KeyEvent& e)
{
    if (e.action == RELEASE || e.action == REPEAT) return;
    if (alert == AL_ALARM) {
        if (e.key == KEY_SELECT) { alarms::dismiss(); closeAlert(); }
        else { alarms::snooze(); closeAlert(); ui::toast("Snoozed"); }
        return;
    }
    if (alert == AL_REMIND) {                        // v4.2: planned task reminder
        int idx = tasks::indexOf(plan::reminderTask());
        closeAlert();
        if (e.key == KEY_SELECT) { if (idx >= 0) tasks::setDone(idx, true); ui::toast("Done"); }
        else if (e.key == KEY_PREV) { plan::snooze(10); ui::toast("Again in 10 min"); }
        return;
    }
    if (e.key == KEY_PREV && alert == AL_TIMER) {
        closeAlert();
        countdown::start();
        ui::open(SCR_TIMER);
        return;
    }
    if (e.key == KEY_SELECT) {
        AlertKind k = alert;
        closeAlert();
        if (k == AL_BREAK || (k == AL_FOCUS && focus::state() != focus::RUNNING)) {
            focus::start();
            ui::open(SCR_FOCUS);
        }
        return;
    }
    if (e.key == KEY_PREV) closeAlert();
}

void modalKey(const KeyEvent& e)
{
    if (e.action == RELEASE) return;
    if (e.is(KEY_PREV, LONG_PRESS)) { modal.kind = M_NONE; return; }
    if (modal.kind == M_MENU) {
        if (e.is(KEY_PREV)) modal.sel = (modal.sel + modal.count - 1) % modal.count;
        if (e.is(KEY_NEXT)) modal.sel = (modal.sel + 1) % modal.count;
        if (e.key == KEY_SELECT) {
            ui::ChoiceFn fn = modal.fn;
            int sel = modal.sel;
            modal.kind = M_NONE;
            if (fn) fn(sel);
        }
    } else if (modal.kind == M_CONFIRM) {
        if (e.key == KEY_SELECT) {
            ui::ChoiceFn fn = modal.fn;
            modal.kind = M_NONE;
            if (fn) fn(1);
        } else if (e.is(KEY_PREV)) {
            modal.kind = M_NONE;
        }
    }
}

void handleKey(KeyEvent e)
{
    power::activity();
    if (e.action == PRESS) buzzer::play(buzzer::CLICK);
    dirty = true;

    if (rec != REC_NONE) {
        if (rec == REC_ACTIVE && e.key == KEY_SELECT && (e.action == RELEASE || e.action == PRESS)) stopTalk(false);
        else if (rec == REC_ACTIVE && e.key == KEY_PREV && e.action != RELEASE) stopTalk(true);
        return;
    }
    if (alert != AL_NONE) {
        alertKey(e);
        if (alert == AL_NONE) input::suppress();   // a held key must not leak into the screen below
        return;
    }
    if (modal.kind != M_NONE) { modalKey(e); return; }

    if (e.is(KEY_SELECT, LONG_PRESS)) {
        if (cur->allowTalk()) { startTalk(); return; }
        e.action = PRESS;                            // editors: a long press is just a press
    }
    if (e.is(KEY_SELECT, RELEASE)) return;
    if (cur->key(e)) return;
    if (e.is(KEY_PREV, LONG_PRESS)) ui::back();
}

void handleEvent(const Event& ev)
{
    switch (ev.kind) {
        case EV_CHANGED:    dirty = true; break;
        case EV_TOAST:      ui::toast(ev.text); buzzer::play(buzzer::TICK); break;
        case EV_NOTE_FILED: ui::toast(ev.text); buzzer::play(buzzer::SUCCESS); break;
        case EV_TIMER_DONE: startAlert(AL_TIMER, ev.text); break;
        case EV_FOCUS_DONE: startAlert(AL_FOCUS, ev.text); break;
        case EV_BREAK_DONE: startAlert(AL_BREAK, ev.text); break;
        case EV_REMINDER:   if (alert == AL_NONE || alert == AL_REMIND) startAlert(AL_REMIND, ev.text); break;
    }
}

void render()
{
    theme::apply();                               // Auto finish: Paper by day, Graphite at night
    Gfx& g = display::gfx();
    g.startWrite();
    g.setBaseColor(BG);
    g.fillScreen(BG);
    if (rec != REC_NONE) {
        w::statusBar(g, true);
        drawRecording(g);
    } else if (alert == AL_ALARM) {
        w::statusBar(g, true);
        w::ribbon(g);
        drawAlarmAlert(g);
    } else {
        if (cur->showStatusBar()) w::statusBar(g, cur->showTime());
        cur->draw(g);
        if (cur->showStatusBar()) w::ribbon(g);
        if (modal.kind != M_NONE || alert != AL_NONE) {
            display::darken(theme::paper() ? 150 : 70);
            g.fillRect(0, BOTTOM + 4, W, H - BOTTOM - 4, BG);
            if (modal.kind == M_MENU) drawMenu(g);
            else if (modal.kind == M_CONFIRM) drawConfirm(g);
            else drawAlertCard(g);
        }
    }
    if (toastUntil && millis() < toastUntil) drawToast(g);
    g.endWrite();

    if (slideDir) display::slide(slideDir);
    else display::present();
    slideDir = 0;
}

}  // namespace

// ===========================================================================
namespace ui {

void begin()
{
    cur = settings.introDone ? &SCR_HOME : &SCR_INTRO;
    cur->enter();
    dirty = true;
}

Screen& current() { return *cur; }
void invalidate() { dirty = true; }
void slide(int dir) { slideDir = dir; dirty = true; }

void open(Screen& s)
{
    modal.kind = M_NONE;
    if (&s == cur) { dirty = true; return; }
    int dir = (&s == &SCR_HOME || &s == cur->parent()) ? -1 : 1;
    cur->leave();
    cur = &s;
    cur->enter();
    slideDir = dir;
    dirty = true;
}

void back()
{
    Screen* p = cur->parent();
    if (p && p != cur) open(*p);
}

void home() { open(SCR_HOME); }

void toast(const char* text)
{
    if (!text || !*text) return;
    strncpy(toastText, text, sizeof(toastText) - 1);
    toastText[sizeof(toastText) - 1] = 0;
    toastStart = millis();
    toastUntil = toastStart + 2200;
    dirty = true;
}

void edgeHint() { toast("Hold " KEY_L " to go back"); }

void menu(const char* title, const char* const* items, int count, ChoiceFn fn, int sel)
{
    modal.kind = M_MENU;
    modal.title = title;
    modal.items = items;
    modal.count = count;
    modal.sel = sel >= 0 && sel < count ? sel : 0;
    modal.fn = fn;
    dirty = true;
}

void confirm(const char* title, const char* text, ChoiceFn fn)
{
    modal.kind = M_CONFIRM;
    modal.title = title;
    modal.text = text;
    modal.fn = fn;
    dirty = true;
}

bool keepAwake()
{
    return alert != AL_NONE || rec != REC_NONE || cur->keepAwake();
}

void update()
{
    if (alarms::ringing() && alert != AL_ALARM) startAlert(AL_ALARM, "");
    if (!alarms::ringing() && alert == AL_ALARM) closeAlert();
    if (alert != AL_NONE && alert != AL_ALARM && buzzer::busy() && millis() - alertStart > 30000) buzzer::stop();
    if (alert == AL_REMIND && millis() - alertStart > 120000) closeAlert();   // nobody there: let the screen sleep

    input::setRepeat(rec == REC_NONE && alert == AL_NONE && modal.kind == M_NONE && cur->arrowRepeat());
    KeyEvent e;
    while (input::pop(e)) handleKey(e);
    Event ev;
    while (events::pop(ev)) handleEvent(ev);

    if (rec != REC_NONE && !notes::recording()) { rec = REC_NONE; dirty = true; }

    static bool wasAsleep = false;
    if (display::sleeping()) { wasAsleep = true; return; }
    if (wasAsleep) { wasAsleep = false; dirty = true; }

    uint32_t now = millis();
    uint16_t every = cur->refreshMs();
    if (alert != AL_NONE) every = 40;
    if (rec != REC_NONE) every = 40;
    if (toastUntil) {
        if (now < toastUntil) { if (now - toastStart < 180) every = 20; }
        else { toastUntil = 0; dirty = true; }
    }
    if (every && now - lastDraw >= every) dirty = true;

    if (dirty && now - lastFrame >= 16) {
        dirty = false;
        lastFrame = lastDraw = now;
        render();
    }
}

}  // namespace ui
