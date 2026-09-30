// Stats, Settings and Device screens
#include "ui.h"
#include "widgets.h"
#include "settings.h"
#include "stats.h"
#include "habits.h"
#include "tasks.h"
#include "focus.h"
#include "timekeeper.h"
#include "net.h"
#include "power.h"
#include "system.h"
#include "config.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

// ===========================================================================
//  Stats
// ===========================================================================
class StatsScreen : public Screen
{
    int metric = 0;   // 0 focus minutes, 1 tasks done, 2 habits done

    int value(int daysAgo)
    {
        if (metric == 0) return stats::get(daysAgo).focusMin;
        if (metric == 1) return stats::get(daysAgo).tasksDone;
        return habits::doneCountOn(daysAgo);
    }

    void tile(Gfx& g, int x, int y, const char* val, const char* label, uint16_t col)
    {
        g.fillSmoothRoundRect(x, y, 102, 40, 12, SURF);
        g.fillSmoothRoundRect(x + 8, y + 10, 4, 20, 2, col);
        g.setFont(F_MEDB);
        g.setTextColor(TEXT);
        g.setTextDatum(middle_left);
        g.drawString(val, x + 20, y + 15);
        g.setFont(F_TINY);
        g.setTextColor(TEXT2);
        g.drawString(label, x + 20, y + 31);
    }

public:
    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_LEFT))  { metric = (metric + 2) % 3; return true; }
        if (e.is(KEY_RIGHT)) { metric = (metric + 1) % 3; return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        w::header(g, "Stats", "Today");
        DayStat d = stats::get(0);
        char a[12], b[12], c[12], e[12];
        snprintf(a, sizeof(a), "%um", d.focusMin);
        snprintf(b, sizeof(b), "%u", d.sessions);
        snprintf(c, sizeof(c), "%d/%d", tasks::doneCount(), tasks::count());
        snprintf(e, sizeof(e), "%d/%d", habits::doneTodayCount(), habits::count());
        tile(g, PAD, 62, a, "Focus", ROSE);
        tile(g, W - PAD - 102, 62, b, "Sessions", ROSE);
        tile(g, PAD, 108, c, "Tasks", SKY);
        tile(g, W - PAD - 102, 108, e, "Habits", ORANGE);

        static const char* NAMES[] = {"Focus minutes", "Tasks completed", "Habits done"};
        static const uint16_t COLS[] = {ROSE, SKY, ORANGE};
        uint16_t col = COLS[metric];
        // metric selector
        g.fillSmoothRoundRect(PAD, 156, W - 2 * PAD, 24, 12, SURF);
        w::centerText(g, NAMES[metric], W / 2, 169, F_TINY, TEXT, SURF);
        g.fillTriangle(PAD + 10, 168, PAD + 15, 163, PAD + 15, 173, TEXT3);
        g.fillTriangle(W - PAD - 10, 168, W - PAD - 15, 163, W - PAD - 15, 173, TEXT3);

        // 7-day bar chart
        int vals[7], maxV = 1, total = 0;
        for (int i = 0; i < 7; i++) {
            vals[i] = value(6 - i);
            if (vals[i] > maxV) maxV = vals[i];
            total += vals[i];
        }
        const int base = 262, chartH = 62, bw = 18;
        struct tm t;
        bool ok = clk::local(t);
        for (int i = 0; i < 7; i++) {
            int x = PAD + 8 + i * 29;
            int h = vals[i] * chartH / maxV;
            bool today = i == 6;
            g.fillSmoothRoundRect(x, base - chartH, bw, chartH, 6, TRACK);
            if (h > 0) g.fillSmoothRoundRect(x, base - (h < 8 ? 8 : h), bw, h < 8 ? 8 : h, 6, today ? col : mix(col, BG, 110));
            if (vals[i] > 0) {
                char v[12];
                snprintf(v, sizeof(v), "%d", vals[i]);
                w::centerText(g, v, x + bw / 2, base - chartH - 8, F_TINY, today ? TEXT : TEXT3, BG);
            }
            char l[4] = "-";
            if (ok) snprintf(l, sizeof(l), "%.2s", clk::weekdayShort(t.tm_wday - (6 - i)));
            w::centerText(g, l, x + bw / 2, base + 11, F_TINY, today ? TEXT : TEXT3, BG);
        }
        char sum[40];
        if (metric == 0) snprintf(sum, sizeof(sum), "Week: %d min  -  best streak %d", total, habits::bestStreak());
        else snprintf(sum, sizeof(sum), "Week total: %d", total);
        w::centerText(g, sum, W / 2, 288, F_TINY, TEXT3, BG);
        w::footer(g, {{HK_LR, "Chart"}, {HK_HOME, "Back"}});
    }
} statsScreen;

// ===========================================================================
//  Settings
// ===========================================================================
enum SettingId : uint8_t {
    S_FACE, S_ACCENT, S_BRIGHT, S_SLEEP, S_SOUNDS, S_CLICKS, S_24H,
    S_FOCUS, S_SHORT, S_LONG, S_CYCLE, S_AUTOBREAK, S_AWAKE, S_SNOOZE,
    S_WIFI, S_RESTART, S_RESET, S_COUNT
};
enum ItemType : uint8_t { T_CHOICE, T_TOGGLE, T_ACTION };

struct SettingItem { SettingId id; const char* label; ItemType type; };
const SettingItem ITEMS[] = {
    {S_FACE,      "Watch face",          T_CHOICE},
    {S_ACCENT,    "Accent colour",       T_CHOICE},
    {S_BRIGHT,    "Brightness",          T_CHOICE},
    {S_SLEEP,     "Screen off after",    T_CHOICE},
    {S_SOUNDS,    "Sounds",              T_TOGGLE},
    {S_CLICKS,    "Key clicks",          T_TOGGLE},
    {S_24H,       "24-hour clock",       T_TOGGLE},
    {S_FOCUS,     "Focus length",        T_CHOICE},
    {S_SHORT,     "Short break",         T_CHOICE},
    {S_LONG,      "Long break",          T_CHOICE},
    {S_CYCLE,     "Sessions per cycle",  T_CHOICE},
    {S_AUTOBREAK, "Auto-start breaks",   T_TOGGLE},
    {S_AWAKE,     "Stay on while timing",T_TOGGLE},
    {S_SNOOZE,    "Snooze length",       T_CHOICE},
    {S_WIFI,      "Wi-Fi & dashboard",   T_ACTION},
    {S_RESTART,   "Restart",             T_ACTION},
    {S_RESET,     "Factory reset",       T_ACTION},
};

int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

void onRestart(int yes) { if (yes) { ui::toast("Restarting..."); sys::restart(); } }
void onReset(int yes)   { if (yes) { ui::toast("Erasing..."); sys::factoryReset(); } }

class SettingsScreen : public Screen
{
    static constexpr int ROW_H = 36, TOP = 66, VISIBLE = 6;
    int sel = 0, first = 0;
    bool editing = false;
    int visibleIdx[S_COUNT];
    int count = 0;

    void build()
    {
        count = 0;
        for (auto& it : ITEMS) {
            if (it.id == S_BRIGHT && (int)PIN_TFT_BL < 0) continue;
            visibleIdx[count++] = (int)(&it - ITEMS);
        }
    }

    const SettingItem& item(int i) { return ITEMS[visibleIdx[i]]; }

    void valueText(SettingId id, char* out, size_t n)
    {
        static const char* FACES[] = {"Dashboard", "Digital", "Analog"};
        switch (id) {
            case S_FACE:   snprintf(out, n, "%s", FACES[settings.watchface % 3]); break;
            case S_ACCENT: snprintf(out, n, "%s", ACCENT_NAMES[settings.accent % ACCENT_COUNT]); break;
            case S_BRIGHT: snprintf(out, n, "%d%%", settings.brightness); break;
            case S_SLEEP: {
                uint16_t s = cfg::SLEEP_OPTIONS[settings.sleepIndex % cfg::SLEEP_OPTION_COUNT];
                if (s == 0) snprintf(out, n, "Never");
                else if (s < 60) snprintf(out, n, "%u sec", s);
                else snprintf(out, n, "%u min", s / 60);
                break;
            }
            case S_FOCUS:  snprintf(out, n, "%u min", settings.focusMin); break;
            case S_SHORT:  snprintf(out, n, "%u min", settings.shortBreakMin); break;
            case S_LONG:   snprintf(out, n, "%u min", settings.longBreakMin); break;
            case S_CYCLE:  snprintf(out, n, "%u", settings.sessionsPerCycle); break;
            case S_SNOOZE: snprintf(out, n, "%u min", settings.snoozeMin); break;
            case S_WIFI:
                snprintf(out, n, "%s", net::mode() == net::ONLINE ? net::ssid()
                                       : net::mode() == net::SETUP_AP ? "Setup mode" : "Offline");
                break;
            default: out[0] = 0;
        }
    }

    bool toggleValue(SettingId id)
    {
        switch (id) {
            case S_SOUNDS:    return settings.sounds;
            case S_CLICKS:    return settings.keyClick;
            case S_24H:       return !settings.use12h;
            case S_AUTOBREAK: return settings.autoBreak;
            case S_AWAKE:     return settings.stayAwakeTiming;
            default:          return false;
        }
    }

    void flip(SettingId id)
    {
        switch (id) {
            case S_SOUNDS:    settings.sounds = !settings.sounds; break;
            case S_CLICKS:    settings.keyClick = !settings.keyClick; break;
            case S_24H:       settings.use12h = !settings.use12h; break;
            case S_AUTOBREAK: settings.autoBreak = !settings.autoBreak; break;
            case S_AWAKE:     settings.stayAwakeTiming = !settings.stayAwakeTiming; break;
            default: return;
        }
        cfg::save();
    }

    void change(SettingId id, int d)
    {
        switch (id) {
            case S_FACE:   settings.watchface = (uint8_t)((settings.watchface + d + 3) % 3); break;
            case S_ACCENT: settings.accent = (uint8_t)((settings.accent + d + ACCENT_COUNT) % ACCENT_COUNT); break;
            case S_BRIGHT:
                settings.brightness = (uint8_t)clampi(settings.brightness + d * 10, 10, 100);
                display::setBrightness(settings.brightness);
                break;
            case S_SLEEP:
                settings.sleepIndex = (uint8_t)clampi(settings.sleepIndex + d, 0, cfg::SLEEP_OPTION_COUNT - 1);
                break;
            case S_FOCUS:  settings.focusMin = (uint8_t)clampi(settings.focusMin + d * 5, 5, 90); focus::applySettings(); break;
            case S_SHORT:  settings.shortBreakMin = (uint8_t)clampi(settings.shortBreakMin + d, 1, 30); focus::applySettings(); break;
            case S_LONG:   settings.longBreakMin = (uint8_t)clampi(settings.longBreakMin + d * 5, 5, 60); focus::applySettings(); break;
            case S_CYCLE:  settings.sessionsPerCycle = (uint8_t)clampi(settings.sessionsPerCycle + d, 2, 8); break;
            case S_SNOOZE: settings.snoozeMin = (uint8_t)clampi(settings.snoozeMin + d, 1, 30); break;
            default: break;
        }
    }

public:
    void enter() override { build(); editing = false; }
    void leave() override { if (editing) { editing = false; cfg::save(); } }

    bool key(const KeyEvent& e) override
    {
        const SettingItem& it = item(sel);
        if (editing) {
            if (e.step(KEY_LEFT))  { change(it.id, -1); return true; }
            if (e.step(KEY_RIGHT)) { change(it.id, +1); return true; }
            if (e.is(KEY_OK) || e.is(KEY_HOME)) { editing = false; cfg::save(); return true; }
            return true;
        }
        if (e.step(KEY_LEFT))  { sel = (sel + count - 1) % count; return true; }
        if (e.step(KEY_RIGHT)) { sel = (sel + 1) % count; return true; }
        if (e.is(KEY_OK)) {
            if (it.type == T_TOGGLE) flip(it.id);
            else if (it.type == T_CHOICE) editing = true;
            else if (it.id == S_WIFI) ui::open(SCR_DEVICE);
            else if (it.id == S_RESTART) ui::confirm("Restart?", "The device will reboot. Your data is kept.", onRestart);
            else if (it.id == S_RESET) ui::confirm("Factory reset?", "All tasks, habits, alarms and settings will be erased.", onReset);
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        if (!count) build();
        w::header(g, "Settings");
        if (sel < first) first = sel;
        if (sel >= first + VISIBLE) first = sel - VISIBLE + 1;
        for (int row = 0; row < VISIBLE && first + row < count; row++) {
            int i = first + row;
            const SettingItem& it = item(i);
            int y = TOP + row * ROW_H;
            bool s = i == sel;
            if (s) w::selection(g, PAD - 4, y, W - 2 * PAD + 2, ROW_H - 3, accent());
            int cy = y + (ROW_H - 3) / 2;
            g.setFont(F_SMALL);
            g.setTextColor(it.id == S_RESET ? RED : TEXT);
            g.setTextDatum(middle_left);
            g.drawString(it.label, PAD + 10, cy + 1);

            if (it.type == T_TOGGLE) {
                w::toggle(g, W - PAD - 42, cy - 10, toggleValue(it.id), accent());
                continue;
            }
            char v[24];
            valueText(it.id, v, sizeof(v));
            if (!v[0]) continue;
            g.setFont(F_TINY);
            int vw = g.textWidth(v);
            int vx = W - PAD - 8;
            if (s && editing) {
                int cw = vw + 34;
                g.fillSmoothRoundRect(vx - cw, cy - 11, cw, 22, 11, accent());
                g.fillTriangle(vx - cw + 7, cy, vx - cw + 12, cy - 5, vx - cw + 12, cy + 5, BG);
                g.fillTriangle(vx - 7, cy, vx - 12, cy - 5, vx - 12, cy + 5, BG);
                w::centerText(g, v, vx - cw / 2, cy + 1, F_TINY, BG, BG);
            } else {
                if (it.id == S_ACCENT) g.fillSmoothCircle(vx - vw - 12, cy, 5, accent());
                g.setTextColor(TEXT2);
                g.setTextDatum(middle_right);
                if (it.type == T_ACTION) {
                    w::textFit(g, v, vx - 10, cy + 1, 90);
                    g.fillTriangle(vx - 4, cy, vx - 8, cy - 4, vx - 8, cy + 4, TEXT3);
                } else {
                    g.drawString(v, vx, cy + 1);
                }
            }
        }
        w::scrollbar(g, W - 5, TOP, VISIBLE * ROW_H - 3, first, VISIBLE, count);
        if (editing) w::footer(g, {{HK_LR, "Adjust"}, {HK_OK, "Done"}});
        else         w::footer(g, {{HK_LR, "Move"}, {HK_OK, "Change"}, {HK_HOME, "Back"}});
    }
} settingsScreen;

// ===========================================================================
//  Device
// ===========================================================================
const char* const DEVICE_MENU[] = {"Start setup hotspot", "Reconnect Wi-Fi", "Restart device"};

void onDeviceMenu(int c)
{
    if (c == 0) { net::startSetupAP(); ui::toast("Setup hotspot on"); }
    if (c == 1) { net::setCredentials(settings.wifiSsid, settings.wifiPass); ui::toast("Reconnecting..."); }
    if (c == 2) ui::confirm("Restart?", "The device will reboot. Your data is kept.", onRestart);
}

class DeviceScreen : public Screen
{
    bool showJoin = true;    // in setup mode: QR joins the hotspot, else opens the page

    void row(Gfx& g, int y, const char* k, const char* v, uint16_t vc = TEXT)
    {
        g.setFont(F_TINY);
        g.setTextColor(TEXT3);
        g.setTextDatum(middle_left);
        g.drawString(k, PAD + 2, y);
        g.setTextColor(vc);
        g.setTextDatum(middle_right);
        w::textFit(g, v, W - PAD - 2, y, 150);
    }

    void qr(Gfx& g, const char* text, int y)
    {
        const int s = 116;
        g.fillSmoothRoundRect(W / 2 - s / 2 - 6, y - 6, s + 12, s + 12, 12, TEXT);
        g.qrcode(text, W / 2 - s / 2, y, s, 2);
    }

public:
    uint16_t refreshMs() override { return net::mode() == net::CONNECTING ? 100 : 1000; }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_LEFT) || e.is(KEY_RIGHT)) { showJoin = !showJoin; return true; }
        if (e.is(KEY_OK, LONG_PRESS) || e.is(KEY_OK)) { ui::menu("Wi-Fi", DEVICE_MENU, 3, onDeviceMenu); return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        w::header(g, "Device");
        char buf[96];
        net::Mode m = net::mode();

        if (m == net::ONLINE) {
            snprintf(buf, sizeof(buf), "http://%s/", net::ip());
            qr(g, buf, 66);
            w::centerText(g, "Scan to open the dashboard", W / 2, 202, F_TINY, TEXT2, BG);
            snprintf(buf, sizeof(buf), "%s  (%d dBm)", net::ssid(), net::rssi());
            row(g, 222, "Wi-Fi", buf, GREEN);
            row(g, 239, "Address", net::ip());
            snprintf(buf, sizeof(buf), "%s.local", net::hostname());
            row(g, 256, "Name", buf, accent());
        } else if (m == net::SETUP_AP) {
            if (showJoin) snprintf(buf, sizeof(buf), "WIFI:T:WPA;S:%s;P:%s;;", net::apName(), net::apPass());
            else          snprintf(buf, sizeof(buf), "http://%s/", net::ip());
            qr(g, buf, 66);
            w::centerText(g, showJoin ? "1. Scan to join the hotspot" : "2. Scan to open setup page", W / 2, 202, F_TINY, AMBER, BG);
            row(g, 222, "Hotspot", net::apName(), TEXT);
            row(g, 239, "Password", net::apPass());
            snprintf(buf, sizeof(buf), "http://%s", net::ip());
            row(g, 256, "Then open", buf, accent());
        } else {
            float a = (millis() % 1200) / 1200.0f * 360.0f;
            g.fillArc(W / 2, 124, 34, 40, 0, 360, TRACK);
            g.fillArc(W / 2, 124, 34, 40, a, a + 90, accent());
            w::icon(g, ICON_WIFI, W / 2, 120, 30, TEXT2);
            snprintf(buf, sizeof(buf), "Connecting to %s", settings.wifiSsid);
            g.setFont(F_SMALL);
            g.setTextColor(TEXT);
            g.setTextDatum(middle_center);
            w::textFit(g, buf, W / 2, 190, W - 30);
            w::centerText(g, "A setup hotspot starts if this fails", W / 2, 212, F_TINY, TEXT3, BG);
        }

        uint32_t up = sys::uptimeSec();
        if (up >= 86400) snprintf(buf, sizeof(buf), "%lud %luh", (unsigned long)(up / 86400), (unsigned long)(up / 3600 % 24));
        else snprintf(buf, sizeof(buf), "%luh %02lum", (unsigned long)(up / 3600), (unsigned long)(up / 60 % 60));
        row(g, 273, "Uptime", buf, TEXT2);
        snprintf(buf, sizeof(buf), "v%s  -  %lu KB free", FW_VERSION, (unsigned long)(sys::freeHeap() / 1024));
        row(g, 290 - 1, "Firmware", buf, TEXT2);

        if (m == net::SETUP_AP) w::footer(g, {{HK_LR, "Switch QR"}, {HK_OK, "Wi-Fi menu"}});
        else                    w::footer(g, {{HK_OK, "Wi-Fi menu"}, {HK_HOME, "Back"}});
    }
} deviceScreen;

}  // namespace

Screen& SCR_STATS = statsScreen;
Screen& SCR_SETTINGS = settingsScreen;
Screen& SCR_DEVICE = deviceScreen;
