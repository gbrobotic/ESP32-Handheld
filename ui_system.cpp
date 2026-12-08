// Insights, Settings and Device
#include "ui.h"
#include "widgets.h"
#include "settings.h"
#include "stats.h"
#include "habits.h"
#include "tasks.h"
#include "notes.h"
#include "focus.h"
#include "transcribe.h"
#include "timekeeper.h"
#include "buzzer.h"
#include "net.h"
#include "power.h"
#include "system.h"
#include "config.h"
#include "food.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

// ===========================================================================
//  Insights
// ===========================================================================
int notesOn(int daysAgo)
{
    int32_t want = clk::today() - daysAgo;
    if (!clk::valid()) return 0;
    int c = 0;
    for (int i = 0; i < notes::count(); i++) {
        time_t t = notes::at(i).created;
        if (!t) continue;
        struct tm a;
        localtime_r(&t, &a);
        if (clk::dayNumber(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday) == want) c++;
    }
    return c;
}

class InsightsScreen : public Screen
{
    int metric = 0;
    static constexpr int METRICS = 5;

    int value(int daysAgo)
    {
        switch (metric) {
            case 0:  return stats::get(daysAgo).focusMin;
            case 1:  return stats::get(daysAgo).tasksDone;
            case 2:  return habits::doneCountOn(daysAgo);
            case 3:  return food::kcalOn(daysAgo);
            default: return notesOn(daysAgo);
        }
    }

public:
    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_PREV))   { metric = (metric + METRICS - 1) % METRICS; return true; }
        if (e.is(KEY_NEXT) || e.is(KEY_SELECT)) { metric = (metric + 1) % METRICS; return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        w::header(g, "Insights", "LAST 7 DAYS");
        static const char* NAMES[METRICS] = {"FOCUS MINUTES", "TASKS DONE", "HABITS DONE", "CALORIES", "VOICE NOTES"};
        char t[40];
        snprintf(t, sizeof(t), KEY_L "   %s   " KEY_R, NAMES[metric]);
        w::rich(g, t, W / 2, 80, F_LABEL, TEXT2, CENTER);

        int vals[7], maxV = 1, total = 0;
        for (int i = 0; i < 7; i++) {
            vals[i] = value(6 - i);
            if (vals[i] > maxV) maxV = vals[i];
            total += vals[i];
        }
        struct tm tm;
        bool ok = clk::local(tm);
        const int base = 180, maxH = 80, colW = 29, x0 = W / 2 - 3 * colW;
        for (int c = 0; c < 7; c++) {
            int x = x0 + c * colW;
            int h = vals[c] ? 3 + (vals[c] * (maxH - 3) + maxV / 2) / maxV : 2;
            g.fillRect(x - 4, base - h, 8, h, !vals[c] ? LINE : c == 6 ? accent() : TEXT2);
            char l[2] = "-";
            if (ok) { l[0] = clk::weekdayShort(tm.tm_wday - (6 - c))[0]; }
            w::label(g, l, x, base + 13, c == 6 ? TEXT : TEXT3, CENTER, 0);
        }
        w::rule(g, 202);

        char a[16], b[16], c[16], d[16];
        snprintf(a, sizeof(a), "%d", vals[6]);
        snprintf(b, sizeof(b), "%d", total);
        snprintf(c, sizeof(c), "%dd", habits::bestStreak());
        snprintf(d, sizeof(d), "%u", stats::get(0).sessions);
        const char* labels[4] = {"TODAY", "7 DAYS", "BEST STREAK", "SESSIONS"};
        const char* values[4] = {a, b, c, d};
        for (int i = 0; i < 4; i++) {
            int x = PAD + (i % 2) * 112, cy = 216 + (i / 2) * 38;
            w::label(g, labels[i], x, cy, TEXT3, LEFT, 1);
            w::num(g, values[i], x, cy + 26, F_NUM, i == 0 ? accent() : TEXT, LEFT, false);
        }
        w::softkeys(g, "Back", "Next", nullptr);
    }
} insightsScreen;

// ===========================================================================
//  Settings
// ===========================================================================
enum SettingId : uint8_t {
    H_POWER, S_SAVER, S_WIFIMODE, S_AUTOOFF,
    H_DISPLAY, S_FINISH, S_ACCENT, S_BRIGHT, S_SLEEP, S_24H,
    H_SOUND, S_SOUNDS, S_CLICKS,
    H_FOCUS, S_FOCUS, S_SHORT, S_LONG, S_CYCLE, S_AUTOBREAK, S_AWAKE, S_SNOOZE,
    H_VOICE, S_VOICECMD, S_KEEPAUDIO, S_MICGAIN,
    H_DEVICE, S_WIFI, S_GUIDE, S_POWEROFF, S_RESTART, S_RESET,
};
enum ItemType : uint8_t { T_SECTION, T_CHOICE, T_TOGGLE, T_ACTION };
struct Item { SettingId id; const char* label; ItemType type; };

const Item ITEMS[] = {
    {H_POWER,     "POWER",                T_SECTION},
    {S_SAVER,     "Power saver",          T_TOGGLE},
    {S_WIFIMODE,  "Wi-Fi",                T_CHOICE},
    {S_AUTOOFF,   "Deep sleep after",     T_CHOICE},
    {H_DISPLAY,   "DISPLAY",              T_SECTION},
    {S_FINISH,    "Finish",               T_CHOICE},
    {S_ACCENT,    "Accent",               T_CHOICE},
    {S_BRIGHT,    "Brightness",           T_CHOICE},
    {S_SLEEP,     "Screen off after",     T_CHOICE},
    {S_24H,       "24-hour clock",        T_TOGGLE},
    {H_SOUND,     "SOUND",                T_SECTION},
    {S_SOUNDS,    "Sounds",               T_TOGGLE},
    {S_CLICKS,    "Key clicks",           T_TOGGLE},
    {H_FOCUS,     "FOCUS & ALARMS",       T_SECTION},
    {S_FOCUS,     "Focus length",         T_CHOICE},
    {S_SHORT,     "Short break",          T_CHOICE},
    {S_LONG,      "Long break",           T_CHOICE},
    {S_CYCLE,     "Sessions per cycle",   T_CHOICE},
    {S_AUTOBREAK, "Auto-start breaks",    T_TOGGLE},
    {S_AWAKE,     "Stay on while timing", T_TOGGLE},
    {S_SNOOZE,    "Snooze",               T_CHOICE},
    {H_VOICE,     "VOICE",                T_SECTION},
    {S_VOICECMD,  "Voice commands",       T_TOGGLE},
    {S_KEEPAUDIO, "Keep recordings",      T_TOGGLE},
    {S_MICGAIN,   "Mic sensitivity",      T_CHOICE},
    {H_DEVICE,    "DEVICE",               T_SECTION},
    {S_WIFI,      "Wi-Fi & web app",      T_ACTION},
    {S_GUIDE,     "Key guide",            T_ACTION},
    {S_POWEROFF,  "Power off",            T_ACTION},
    {S_RESTART,   "Restart",              T_ACTION},
    {S_RESET,     "Factory reset",        T_ACTION},
};
constexpr int ITEM_COUNT = sizeof(ITEMS) / sizeof(ITEMS[0]);

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void onRestart(int yes) { if (yes) { ui::toast("Restarting..."); sys::restart(); } }
void onReset(int yes)   { if (yes) { ui::toast("Erasing..."); sys::factoryReset(); } }
void onPowerOff(int yes) { if (yes) power::powerOff(); }

class SettingsScreen : public Screen
{
    static constexpr int ROW_H = 31, VISIBLE = 7;
    int  rows[ITEM_COUNT];
    int  count = 0;
    int  sel = 1, first = 0;
    bool editing = false;

    bool visible(SettingId id)
    {
        switch (id) {
            case S_BRIGHT:                         return display::hasBacklight();
            case H_SOUND: case S_SOUNDS: case S_CLICKS: return buzzer::fitted();
            case H_VOICE: case S_VOICECMD: case S_KEEPAUDIO: case S_MICGAIN: return notes::micFitted();
            case S_POWEROFF:                       return !power::switchFitted();
            default:                               return true;
        }
    }

    void build()
    {
        count = 0;
        for (int i = 0; i < ITEM_COUNT; i++)
            if (visible(ITEMS[i].id)) rows[count++] = i;
        if (sel >= count) sel = count - 1;
        if (ITEMS[rows[sel]].type == T_SECTION) sel++;
    }

    const Item& item(int r) { return ITEMS[rows[r]]; }

    void value(SettingId id, char* out, size_t n)
    {
        switch (id) {
            case S_FINISH:
                if (settings.finish == FINISH_AUTO) snprintf(out, n, "Auto \xC2\xB7 %s", paper() ? "Paper" : "Graphite");
                else snprintf(out, n, "%s", FINISH_NAMES[settings.finish % FINISH_COUNT]);
                break;
            case S_ACCENT: snprintf(out, n, "%s", ACCENT_NAMES[settings.accent % ACCENT_COUNT]); break;
            case S_BRIGHT: snprintf(out, n, "%d%%", settings.brightness); break;
            case S_SLEEP: {
                uint16_t s = cfg::SLEEP_OPTIONS[settings.sleepIndex % cfg::SLEEP_OPTION_COUNT];
                if (!s) snprintf(out, n, "Never");
                else if (s < 60) snprintf(out, n, "%u sec", s);
                else snprintf(out, n, "%u min", s / 60);
                break;
            }
            case S_FOCUS:   snprintf(out, n, "%u min", settings.focusMin); break;
            case S_SHORT:   snprintf(out, n, "%u min", settings.shortBreakMin); break;
            case S_LONG:    snprintf(out, n, "%u min", settings.longBreakMin); break;
            case S_CYCLE:   snprintf(out, n, "%u", settings.sessionsPerCycle); break;
            case S_SNOOZE:  snprintf(out, n, "%u min", settings.snoozeMin); break;
            case S_MICGAIN: snprintf(out, n, "%u / 8", settings.micGain); break;
            case S_WIFIMODE:
                snprintf(out, n, "%s", settings.powerSaver ? "Manual (saver)" : cfg::WIFI_MODE_NAMES[settings.wifiMode % cfg::WIFI_MODE_COUNT]);
                break;
            case S_AUTOOFF: {
                uint8_t m = cfg::AUTO_OFF_OPTIONS[cfg::autoOffIndex()];
                if (settings.powerSaver && (m == 0 || m > 5)) snprintf(out, n, "5 min (saver)");
                else if (!m) snprintf(out, n, "Never");
                else if (m < 60) snprintf(out, n, "%u min", m);
                else snprintf(out, n, "%u h", m / 60);
                break;
            }
            case S_WIFI:
                snprintf(out, n, "%s", net::mode() == net::ONLINE ? net::ssid() : net::mode() == net::SETUP_AP ? "Setup" : "Offline");
                break;
            default: out[0] = 0;
        }
    }

    bool toggleValue(SettingId id)
    {
        switch (id) {
            case S_24H:       return !settings.use12h;
            case S_SOUNDS:    return settings.sounds;
            case S_CLICKS:    return settings.keyClick;
            case S_AUTOBREAK: return settings.autoBreak;
            case S_AWAKE:     return settings.stayAwakeTiming;
            case S_VOICECMD:  return settings.voiceCommands;
            case S_KEEPAUDIO: return settings.keepAudio;
            case S_SAVER:     return settings.powerSaver;
            default:          return false;
        }
    }

    void flip(SettingId id)
    {
        switch (id) {
            case S_24H:       settings.use12h = !settings.use12h; break;
            case S_SOUNDS:    settings.sounds = !settings.sounds; break;
            case S_CLICKS:    settings.keyClick = !settings.keyClick; break;
            case S_AUTOBREAK: settings.autoBreak = !settings.autoBreak; break;
            case S_AWAKE:     settings.stayAwakeTiming = !settings.stayAwakeTiming; break;
            case S_VOICECMD:  settings.voiceCommands = !settings.voiceCommands; break;
            case S_KEEPAUDIO: settings.keepAudio = !settings.keepAudio; break;
            case S_SAVER:
                settings.powerSaver = !settings.powerSaver;
                cfg::save();
                net::applyMode();
                ui::toast(settings.powerSaver ? "Power saver on" : "Power saver off");
                return;
            default: return;
        }
        cfg::save();
    }

    void change(SettingId id, int d)
    {
        switch (id) {
            case S_FINISH:
                settings.finish = (uint8_t)((settings.finish + d + FINISH_COUNT) % FINISH_COUNT);
                theme::apply();
                break;
            case S_ACCENT: settings.accent = (uint8_t)((settings.accent + d + ACCENT_COUNT) % ACCENT_COUNT); break;
            case S_BRIGHT:
                settings.brightness = (uint8_t)clampi(settings.brightness + d * 10, 10, 100);
                display::setBrightness(settings.brightness);
                break;
            case S_SLEEP:   settings.sleepIndex = (uint8_t)clampi(settings.sleepIndex + d, 0, cfg::SLEEP_OPTION_COUNT - 1); break;
            case S_FOCUS:   settings.focusMin = (uint8_t)clampi(settings.focusMin + d * 5, 5, 90); focus::applySettings(); break;
            case S_SHORT:   settings.shortBreakMin = (uint8_t)clampi(settings.shortBreakMin + d, 1, 30); focus::applySettings(); break;
            case S_LONG:    settings.longBreakMin = (uint8_t)clampi(settings.longBreakMin + d * 5, 5, 60); focus::applySettings(); break;
            case S_CYCLE:   settings.sessionsPerCycle = (uint8_t)clampi(settings.sessionsPerCycle + d, 2, 8); break;
            case S_SNOOZE:  settings.snoozeMin = (uint8_t)clampi(settings.snoozeMin + d, 1, 30); break;
            case S_MICGAIN: settings.micGain = (uint8_t)clampi(settings.micGain + d, 1, 8); break;
            case S_WIFIMODE:
                settings.wifiMode = (uint8_t)((settings.wifiMode + d + cfg::WIFI_MODE_COUNT) % cfg::WIFI_MODE_COUNT);
                net::applyMode();
                break;
            case S_AUTOOFF: settings.autoOff = (uint8_t)(clampi(cfg::autoOffIndex() + d, 0, cfg::AUTO_OFF_COUNT - 1) + 1); break;
            default: break;
        }
    }

    void moveSel(int d)
    {
        int s = sel;
        do { s += d; } while (s >= 0 && s < count && item(s).type == T_SECTION);
        if (s < 0 || s >= count) { if (d < 0) ui::edgeHint(); return; }
        sel = s;
    }

public:
    bool arrowRepeat() override { return editing; }
    bool allowTalk() override { return !editing; }
    void enter() override { build(); editing = false; }
    void leave() override { if (editing) { editing = false; cfg::save(); } }

    bool key(const KeyEvent& e) override
    {
        const Item& it = item(sel);
        if (editing) {
            if (e.step(KEY_PREV)) { change(it.id, -1); return true; }
            if (e.step(KEY_NEXT)) { change(it.id, +1); return true; }
            if (e.is(KEY_SELECT)) { editing = false; cfg::save(); return true; }
            return true;
        }
        if (e.is(KEY_PREV)) { moveSel(-1); return true; }
        if (e.is(KEY_NEXT)) { moveSel(+1); return true; }
        if (!e.is(KEY_SELECT)) return false;
        switch (it.type) {
            case T_TOGGLE: flip(it.id); break;
            case T_CHOICE: editing = true; break;
            default:
                if (it.id == S_WIFI) ui::open(SCR_DEVICE);
                else if (it.id == S_GUIDE) ui::open(SCR_INTRO);
                else if (it.id == S_POWEROFF) ui::confirm("Power off?", "Press the " WAKE_KEY_NAME " key to turn it back on.", onPowerOff);
                else if (it.id == S_RESTART) ui::confirm("Restart?", "The device will reboot. Your data is kept.", onRestart);
                else if (it.id == S_RESET) ui::confirm("Factory reset?", "Erases tasks, habits, notes, alarms and settings.", onReset);
                break;
        }
        return true;
    }

    void draw(Gfx& g) override
    {
        if (!count) build();
        w::header(g, "Settings", "V" FW_VERSION);
        if (sel < first) first = sel;
        if (sel - 1 >= 0 && item(sel - 1).type == T_SECTION && sel - 1 < first) first = sel - 1;
        if (sel >= first + VISIBLE) first = sel - VISIBLE + 1;
        for (int r = 0; r < VISIBLE && first + r < count; r++) {
            int i = first + r;
            const Item& it = item(i);
            int y = TOP + r * ROW_H;
            int cy = y + ROW_H / 2;
            if (it.type == T_SECTION) {
                w::label(g, it.label, PAD, cy + 5, TEXT3, LEFT, 2);
                continue;
            }
            bool s = i == sel;
            if (s) w::selection(g, y + 1, ROW_H - 2);
            w::text(g, it.label, PAD, cy, F_BODY, it.id == S_RESET ? RED : TEXT);
            if (it.type == T_TOGGLE) { w::toggle(g, W - PAD - 30, cy, toggleValue(it.id)); continue; }
            char v[28];
            value(it.id, v, sizeof(v));
            if (s && editing) {
                char b[40];
                snprintf(b, sizeof(b), KEY_L " %s " KEY_R, v);
                w::rich(g, b, W - PAD, cy, F_BODYB, accent(), RIGHT);
            } else if (v[0]) {
                int x = W - PAD - (it.type == T_ACTION ? 12 : 0);
                w::text(g, v, x, cy, F_BODY, TEXT3, RIGHT, 110);
                if (it.id == S_ACCENT) g.fillSmoothCircle(x - w::textWidth(g, v, F_BODY) - 10, cy, 4, accent());
            }
            if (it.type == T_ACTION && !(s && editing)) w::rich(g, KEY_R, W - PAD + 4, cy, F_BODY, TEXT4, RIGHT);
        }
        w::scrollbar(g, W - 4, TOP + 2, VISIBLE * ROW_H - 4, first, VISIBLE, count);
        if (editing) w::softkeys(g, "-", "Done", "+");
        else w::softkeys(g, "Back", item(sel).type == T_TOGGLE ? "Toggle" : "Change", nullptr);
    }
} settingsScreen;

// ===========================================================================
//  Device: Wi-Fi status, QR code to the web app
// ===========================================================================
const char* const WIFI_MENU[] = {"Start setup hotspot", "Reconnect Wi-Fi", "Restart device"};

void onWifiMenu(int c)
{
    if (c == 0) { net::startSetupAP(); ui::toast("Setup hotspot on"); }
    if (c == 1) { net::setCredentials(settings.wifiSsid, settings.wifiPass); ui::toast("Reconnecting..."); }
    if (c == 2) ui::confirm("Restart?", "The device will reboot. Your data is kept.", onRestart);
}

class DeviceScreen : public Screen
{
    bool showJoin = true;

    void row(Gfx& g, int y, const char* k, const char* v, uint16_t vc)
    {
        w::label(g, k, PAD, y, TEXT3, LEFT, 1);
        w::text(g, v, W - PAD, y, F_SMALL, vc, RIGHT, 150);
    }

    void qr(Gfx& g, const char* text, int y)
    {
        const int s = 112;
        g.fillRect(W / 2 - s / 2 - 8, y - 8, s + 16, s + 16, 0xFFFF);
        g.drawRect(W / 2 - s / 2 - 8, y - 8, s + 16, s + 16, LINE);
        g.qrcode(text, W / 2 - s / 2, y, s, 2);
    }

public:
    Screen* parent() override { return &SCR_SETTINGS; }
    uint16_t refreshMs() override { return net::mode() == net::CONNECTING || net::mode() == net::OFF ? 80 : 1000; }
    void enter() override { net::request(300, true); }      // v4.1: Wi-Fi on while this screen is open (+5 min)

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_PREV) || e.is(KEY_NEXT)) { showJoin = !showJoin; return true; }
        if (e.is(KEY_SELECT) || e.is(KEY_NEXT, LONG_PRESS)) { ui::menu("WI-FI", WIFI_MENU, 3, onWifiMenu); return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        net::request(300, true);
        w::header(g, "Web app");
        char buf[96];
        net::Mode m = net::mode();
        if (m == net::ONLINE) {
            snprintf(buf, sizeof(buf), "http://%s/", net::ip());
            qr(g, buf, 80);
            w::text(g, "Scan to open the web app", W / 2, 214, F_BODY, TEXT2, CENTER);
            snprintf(buf, sizeof(buf), "%s.local", net::hostname());
            row(g, 238, "ADDRESS", buf, accent());
            row(g, 256, "IP", net::ip(), TEXT2);
            row(g, 274, "WI-FI", net::ssid(), TEXT2);
        } else if (m == net::SETUP_AP) {
            if (showJoin) snprintf(buf, sizeof(buf), "WIFI:T:WPA;S:%s;P:%s;;", net::apName(), net::apPass());
            else snprintf(buf, sizeof(buf), "http://%s/", net::ip());
            qr(g, buf, 80);
            w::text(g, showJoin ? "1  Scan to join the hotspot" : "2  Scan to open setup", W / 2, 214, F_BODY, AMBER, CENTER);
            row(g, 238, "HOTSPOT", net::apName(), TEXT);
            row(g, 256, "PASSWORD", net::apPass(), TEXT);
            snprintf(buf, sizeof(buf), "http://%s", net::ip());
            row(g, 274, "THEN OPEN", buf, accent());
        } else {
            float a = (millis() % 1200) / 1200.0f * 360.0f;
            w::arc(g, W / 2, 130, 32, 1.0f, 0, 360, LINE);
            w::arc(g, W / 2, 130, 32, 2.5f, a, a + 80, accent());
            w::icon(g, ICON_WIFI, W / 2, 126, 26, TEXT2);
            if (m == net::OFF) snprintf(buf, sizeof(buf), "Turning Wi-Fi on...");
            else snprintf(buf, sizeof(buf), "Connecting to %s", settings.wifiSsid);
            w::text(g, buf, W / 2, 194, F_BODY, TEXT, CENTER, W - 2 * PAD);
            w::text(g, "A setup hotspot opens if this fails", W / 2, 216, F_SMALL, TEXT3, CENTER);
        }
        if (m == net::SETUP_AP) w::softkeys(g, "Back", "Wi-Fi", "Switch");
        else w::softkeys(g, "Back", "Wi-Fi", nullptr);
    }
} deviceScreen;

}  // namespace

Screen& SCR_INSIGHTS = insightsScreen;
Screen& SCR_SETTINGS = settingsScreen;
Screen& SCR_DEVICE = deviceScreen;
