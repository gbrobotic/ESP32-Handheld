#include "ui.h"
#include "widgets.h"
#include "theme.h"
#include "events.h"
#include "buzzer.h"
#include "power.h"
#include "alarms.h"
#include "focus.h"
#include "timers.h"
#include "settings.h"
#include "timekeeper.h"
#include <Arduino.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

using namespace theme;

Screen* Screen::parent() { return &SCR_LAUNCHER; }

namespace {

// ---------------------------------------------------------------------------
//  App registry
// ---------------------------------------------------------------------------
const ui::AppInfo APPS[] = {
    {"Tasks",     ICON_TASKS,     SKY,    &SCR_TASKS},
    {"Habits",    ICON_HABITS,    ORANGE, &SCR_HABITS},
    {"Focus",     ICON_FOCUS,     ROSE,   &SCR_FOCUS},
    {"Timer",     ICON_TIMER,     AMBER,  &SCR_TIMER},
    {"Stopwatch", ICON_STOPWATCH, GREEN,  &SCR_STOPWATCH},
    {"Alarms",    ICON_ALARM,     VIOLET, &SCR_ALARMS},
    {"Stats",     ICON_STATS,     TEAL,   &SCR_STATS},
    {"Settings",  ICON_SETTINGS,  GREY,   &SCR_SETTINGS},
    {"Device",    ICON_DEVICE,    BLUE,   &SCR_DEVICE},
};
constexpr int APP_COUNT = sizeof(APPS) / sizeof(APPS[0]);

// ---------------------------------------------------------------------------
//  State
// ---------------------------------------------------------------------------
Screen*  cur        = nullptr;
bool     dirty      = true;
int      slideDir   = 0;
uint32_t lastFrame  = 0;
uint32_t lastDraw   = 0;

// toast
char     toastText[48];
uint32_t toastUntil = 0;
uint32_t toastStart = 0;

// modal dialog (menu / confirm)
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

// alerts
enum AlertKind : uint8_t { AL_NONE, AL_ALARM, AL_TIMER, AL_FOCUS, AL_BREAK };
AlertKind alert = AL_NONE;
char      alertText[48];
uint32_t  alertStart = 0;

// ---------------------------------------------------------------------------
//  Helpers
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

// Word-wrap `text` into up to `maxLines` lines centred at cx.
void drawWrapped(Gfx& g, const char* text, int cx, int y, int maxW, int lineH, int maxLines)
{
    char line[64];
    const char* p = text;
    for (int ln = 0; ln < maxLines && *p; ln++) {
        int best = 0, i = 0;
        while (p[i] && i < (int)sizeof(line) - 1) {
            if (p[i] == ' ' || p[i + 1] == 0) {
                int len = p[i] == ' ' ? i : i + 1;
                memcpy(line, p, len);
                line[len] = 0;
                if (g.textWidth(line) <= maxW) best = len;
                else break;
            }
            i++;
        }
        if (best == 0) best = i;   // single very long word
        memcpy(line, p, best);
        line[best] = 0;
        g.drawString(line, cx, y + ln * lineH);
        p += best;
        while (*p == ' ') p++;
    }
}

// ---------------------------------------------------------------------------
//  Drawing: overlays
// ---------------------------------------------------------------------------
void drawToast(Gfx& g)
{
    uint32_t now = millis();
    g.setFont(F_SMALLB);
    int tw = g.textWidth(toastText) + 32;
    if (tw > W - 20) tw = W - 20;
    int h = 32;
    float t = (now - toastStart) / 160.0f;
    if (t > 1) t = 1;
    int y = FOOTER_Y - 12 - (int)(h * (0.4f + 0.6f * t));
    int x = (W - tw) / 2;
    g.fillSmoothRoundRect(x, y, tw, h, h / 2, TEXT);
    g.setTextColor(BG);
    g.setTextDatum(middle_center);
    w::textFit(g, toastText, W / 2, y + h / 2 + 1, tw - 20);
}

void drawMenu(Gfx& g)
{
    const int rowH = 36;
    int h = 52 + modal.count * rowH + 34;
    int y0 = H - h;
    g.fillSmoothRoundRect(6, y0, W - 12, h + 20, 18, SURF);
    g.fillSmoothRoundRect(W / 2 - 18, y0 + 7, 36, 4, 2, LINE);
    g.setFont(F_SMALLB);
    g.setTextColor(TEXT2);
    g.setTextDatum(middle_left);
    w::textFit(g, modal.title ? modal.title : "", 22, y0 + 30, W - 44);
    for (int i = 0; i < modal.count; i++) {
        int y = y0 + 48 + i * rowH;
        bool sel = i == modal.sel;
        if (sel) w::selection(g, 14, y, W - 28, rowH - 4, accent());
        g.setFont(F_SMALL);
        g.setTextColor(sel ? TEXT : TEXT2);
        g.setTextDatum(middle_left);
        g.drawString(modal.items[i], 30, y + (rowH - 4) / 2 + 1);
    }
    w::footer(g, {{HK_LR, "Move"}, {HK_OK, "Select"}, {HK_HOME, "Cancel"}});
}

void drawConfirm(Gfx& g)
{
    const int cw = 212, ch = 164;
    int x = (W - cw) / 2, y = (H - ch) / 2 - 10;
    g.fillSmoothRoundRect(x, y, cw, ch, 18, SURF);
    g.setFont(F_MEDB);
    g.setTextColor(TEXT);
    g.setTextDatum(middle_center);
    g.drawString(modal.title ? modal.title : "", W / 2, y + 32);
    g.setFont(F_SMALL);
    g.setTextColor(TEXT2);
    drawWrapped(g, modal.text ? modal.text : "", W / 2, y + 64, cw - 28, 20, 3);
    // buttons
    int by = y + ch - 44;
    g.fillSmoothRoundRect(x + 14, by, 86, 32, 16, SURF2);
    g.fillSmoothRoundRect(x + cw - 100, by, 86, 32, 16, accent());
    g.setFont(F_SMALLB);
    g.setTextColor(TEXT2);
    g.drawString("Cancel", x + 14 + 43, by + 17);
    g.setTextColor(BG);
    g.drawString("OK", x + cw - 100 + 43, by + 17);
    w::footer(g, {{HK_HOME, "Cancel"}, {HK_OK, "Confirm"}});
}

void drawAlarmAlert(Gfx& g)
{
    uint32_t t = millis() - alertStart;
    int idx = alarms::ringingIndex();
    const Alarm& a = alarms::at(idx);
    const int cx = W / 2, cy = 112;
    // pulsing rings
    for (int i = 0; i < 3; i++) {
        float ph = fmodf(t / 1400.0f + i / 3.0f, 1.0f);
        int r = 36 + (int)(ph * 64);
        uint16_t c = mix(VIOLET, BG, (uint8_t)(90 + ph * 165));
        g.fillArc(cx, cy, r - 3, r, 0, 360, c);
    }
    g.fillSmoothCircle(cx, cy, 38, VIOLET);
    // gentle wiggle of the bell
    int wig = (int)(sinf(t / 60.0f) * 2.5f);
    w::icon(g, ICON_ALARM, cx + wig, cy, 40, BG, VIOLET);

    char buf[16];
    clk::formatHM(buf, sizeof(buf), a.hour, a.minute, settings.use12h, true);
    w::centerText(g, buf, cx, 214, F_HUGEB, TEXT, BG);
    w::centerText(g, a.label[0] ? a.label : "Alarm", cx, 250, F_SMALL, TEXT2, BG);

    char sn[24];
    snprintf(sn, sizeof(sn), "Snooze %dm", settings.snoozeMin);
    w::footer(g, {{HK_OK, "Stop"}, {HK_LR, sn}});
}

void drawAlertCard(Gfx& g)
{
    const int cw = 212, ch = 190;
    int x = (W - cw) / 2, y = (H - ch) / 2 - 12;
    uint16_t col = alert == AL_TIMER ? AMBER : alert == AL_FOCUS ? GREEN : ROSE;
    Icon ic = alert == AL_TIMER ? ICON_TIMER : ICON_FOCUS;
    g.fillSmoothRoundRect(x, y, cw, ch, 20, SURF);
    uint32_t t = millis() - alertStart;
    float pulse = 0.5f + 0.5f * sinf(t / 180.0f);
    g.fillSmoothCircle(W / 2, y + 48, 30 + (int)(pulse * 3), mix(col, SURF, 150));
    g.fillSmoothCircle(W / 2, y + 48, 26, col);
    w::icon(g, ic, W / 2, y + 48, 28, SURF, col);

    const char* title = alert == AL_TIMER ? "Time's up!" : alert == AL_FOCUS ? "Break time" : "Back to focus";
    w::centerText(g, title, W / 2, y + 100, F_MEDB, TEXT, SURF);
    g.setFont(F_SMALL);
    g.setTextColor(TEXT2);
    g.setTextDatum(middle_center);
    drawWrapped(g, alertText, W / 2, y + 130, cw - 24, 20, 2);

    if (alert == AL_BREAK)       w::footer(g, {{HK_OK, "Start focus"}, {HK_HOME, "Later"}});
    else if (alert == AL_FOCUS && focus::state() != focus::RUNNING)
                                 w::footer(g, {{HK_OK, "Start break"}, {HK_HOME, "Later"}});
    else if (alert == AL_TIMER)  w::footer(g, {{HK_OK, "Dismiss"}, {HK_HOLD_OK, "Restart"}});
    else                         w::footer(g, {{HK_OK, "Got it"}});
}

// ---------------------------------------------------------------------------
//  Input
// ---------------------------------------------------------------------------
void alertKey(const KeyEvent& e)
{
    if (alert == AL_ALARM) {
        if (e.is(KEY_OK) || e.is(KEY_OK, LONG_PRESS)) { alarms::dismiss(); closeAlert(); }
        else if (e.action == PRESS) { alarms::snooze(); closeAlert(); ui::toast("Snoozed"); }
        return;
    }
    if (e.action == REPEAT) return;
    if (alert == AL_TIMER && e.is(KEY_OK, LONG_PRESS)) {
        closeAlert();
        countdown::start();
        ui::open(SCR_TIMER);
        return;
    }
    if (e.is(KEY_OK)) {
        AlertKind k = alert;
        closeAlert();
        if (k == AL_BREAK) { focus::start(); ui::open(SCR_FOCUS); }
        else if (k == AL_FOCUS && focus::state() != focus::RUNNING) { focus::start(); ui::open(SCR_FOCUS); }
        return;
    }
    if (e.key == KEY_HOME) closeAlert();
}

void modalKey(const KeyEvent& e)
{
    if (modal.kind == M_MENU) {
        if (e.step(KEY_LEFT))  modal.sel = (modal.sel + modal.count - 1) % modal.count;
        if (e.step(KEY_RIGHT)) modal.sel = (modal.sel + 1) % modal.count;
        if (e.is(KEY_OK)) {
            ui::ChoiceFn fn = modal.fn;
            int sel = modal.sel;
            modal.kind = M_NONE;
            if (fn) fn(sel);
        }
    } else if (modal.kind == M_CONFIRM) {
        if (e.is(KEY_OK)) {
            ui::ChoiceFn fn = modal.fn;
            modal.kind = M_NONE;
            if (fn) fn(1);
        }
    }
    if (e.key == KEY_HOME && e.action == PRESS) modal.kind = M_NONE;
}

void handleKey(const KeyEvent& e)
{
    power::activity();
    if (e.action != REPEAT) buzzer::play(buzzer::CLICK);
    dirty = true;

    if (alert != AL_NONE) {
        alertKey(e);
        if (alert == AL_NONE) input::suppress();   // a held key must not leak into the screen below
        return;
    }
    if (modal.kind != M_NONE) { modalKey(e); return; }

    if (e.is(KEY_HOME, LONG_PRESS)) {
        if (cur == &SCR_HOME) power::sleepNow();
        else ui::home();
        return;
    }
    if (cur->key(e)) return;
    if (e.is(KEY_HOME)) ui::back();
}

void handleEvent(const Event& ev)
{
    switch (ev.kind) {
        case EV_CHANGED:    dirty = true; break;
        case EV_TOAST:      ui::toast(ev.text); buzzer::play(buzzer::TICK); break;
        case EV_TIMER_DONE: startAlert(AL_TIMER, "Your countdown has finished."); break;
        case EV_FOCUS_DONE: startAlert(AL_FOCUS, ev.text); break;
        case EV_BREAK_DONE: startAlert(AL_BREAK, ev.text); break;
    }
}

void render()
{
    Gfx& g = display::gfx();
    g.startWrite();
    g.fillScreen(BG);
    if (alert == AL_ALARM) {
        w::statusBar(g, true);
        drawAlarmAlert(g);
    } else {
        if (cur->showStatusBar()) w::statusBar(g, true);
        cur->draw(g);
        if (modal.kind != M_NONE) {
            display::darken(70);
            g.fillRect(0, FOOTER_Y - 2, W, H - FOOTER_Y + 2, BG);
            if (modal.kind == M_MENU) drawMenu(g);
            else drawConfirm(g);
        } else if (alert != AL_NONE) {
            display::darken(70);
            g.fillRect(0, FOOTER_Y - 2, W, H - FOOTER_Y + 2, BG);
            drawAlertCard(g);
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

int appCount() { return APP_COUNT; }
const AppInfo& app(int i) { return APPS[(i % APP_COUNT + APP_COUNT) % APP_COUNT]; }
void openApp(int i) { open(*app(i).screen); }

void begin()
{
    cur = &SCR_HOME;
    cur->enter();
    dirty = true;
}

Screen& current() { return *cur; }
void invalidate() { dirty = true; }

void open(Screen& s)
{
    modal.kind = M_NONE;
    if (&s == cur) { dirty = true; return; }
    int dir = (&s == &SCR_HOME || (cur != &SCR_HOME && &s == cur->parent())) ? -1 : 1;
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
    toastUntil = toastStart + 2000;
    dirty = true;
}

void menu(const char* title, const char* const* items, int count, ChoiceFn fn)
{
    modal.kind = M_MENU;
    modal.title = title;
    modal.items = items;
    modal.count = count;
    modal.sel = 0;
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

void update()
{
    // alarm state drives its own full-screen alert
    if (alarms::ringing() && alert != AL_ALARM) startAlert(AL_ALARM, "");
    if (!alarms::ringing() && alert == AL_ALARM) closeAlert();

    // stop non-alarm alert sounds after 30 s (the card stays)
    if (alert != AL_NONE && alert != AL_ALARM && buzzer::busy() && millis() - alertStart > 30000) buzzer::stop();

    KeyEvent e;
    while (input::pop(e)) handleKey(e);
    Event ev;
    while (events::pop(ev)) handleEvent(ev);

    static bool wasAsleep = false;
    if (display::sleeping()) { wasAsleep = true; return; }
    if (wasAsleep) { wasAsleep = false; dirty = true; }

    uint32_t now = millis();
    uint16_t every = cur->refreshMs();
    if (alert != AL_NONE) every = 40;
    if (toastUntil) {
        if (now < toastUntil) { if (now - toastStart < 200) every = 20; }
        else { toastUntil = 0; dirty = true; }
    }
    if (every && now - lastDraw >= every) dirty = true;

    if (dirty && now - lastFrame >= 16) {
        dirty = false;
        lastFrame = lastDraw = now;
        render();
    }
}

bool keepAwake()
{
    return alert != AL_NONE || cur->keepAwake();
}

}  // namespace ui
