// Alarms list + alarm editor
#include "ui.h"
#include "widgets.h"
#include "alarms.h"
#include "settings.h"
#include "timekeeper.h"
#include "buzzer.h"
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

int alarmSel = 0;
int editIdx = 0;
Alarm draft;

void timeParts(int h, int m, char* out, size_t n, const char** suffix)
{
    clk::formatHM(out, n, h, m, settings.use12h, false);
    *suffix = settings.use12h ? (h < 12 ? "AM" : "PM") : nullptr;
}

// ===========================================================================
class AlarmsScreen : public Screen
{
    static constexpr int ROW_H = 55, TOP = 66, VISIBLE = 4;
    int first = 0;

public:
    bool key(const KeyEvent& e) override
    {
        int n = alarms::count();
        if (e.step(KEY_LEFT))  { alarmSel = (alarmSel + n - 1) % n; return true; }
        if (e.step(KEY_RIGHT)) { alarmSel = (alarmSel + 1) % n; return true; }
        if (e.is(KEY_OK)) {
            editIdx = alarmSel;
            ui::open(SCR_ALARM_EDIT);
            return true;
        }
        if (e.is(KEY_OK, LONG_PRESS)) {
            bool en = !alarms::at(alarmSel).enabled;
            alarms::setEnabled(alarmSel, en);
            ui::toast(en ? "Alarm on" : "Alarm off");
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        char right[32] = "";
        int ni;
        time_t when;
        if (alarms::next(ni, when)) {
            long mins = (long)((when - clk::now() + 59) / 60);
            if (mins < 60) snprintf(right, sizeof(right), "in %ld min", mins);
            else           snprintf(right, sizeof(right), "in %ldh %ldm", mins / 60, mins % 60);
        } else if (!clk::valid()) {
            snprintf(right, sizeof(right), "clock not set");
        }
        w::header(g, "Alarms", right[0] ? right : nullptr, !clk::valid() ? AMBER : TEXT2);

        int n = alarms::count();
        if (alarmSel < first) first = alarmSel;
        if (alarmSel >= first + VISIBLE) first = alarmSel - VISIBLE + 1;
        for (int row = 0; row < VISIBLE && first + row < n; row++) {
            int i = first + row;
            const Alarm& a = alarms::at(i);
            int y = TOP + row * ROW_H;
            bool s = i == alarmSel;
            if (s) w::selection(g, PAD - 4, y, W - 2 * PAD + 2, ROW_H - 4, accent());
            char tb[12];
            const char* suf;
            timeParts(a.hour, a.minute, tb, sizeof(tb), &suf);
            g.setFont(F_BIGB);
            g.setTextColor(a.enabled ? TEXT : TEXT3);
            g.setTextDatum(top_left);
            g.drawString(tb, PAD + 12, y + 5);
            int tw = g.textWidth(tb);
            if (suf) {
                g.setFont(F_SMALLB);
                g.drawString(suf, PAD + 16 + tw, y + 14);
            }
            // second line: label and repeat days
            char db[24], sub[48];
            alarms::daysText(a.days, db, sizeof(db));
            if (a.label[0]) snprintf(sub, sizeof(sub), "%s  -  %s", a.label, db);
            else snprintf(sub, sizeof(sub), "%s", db);
            g.setFont(F_TINY);
            g.setTextColor(a.enabled ? TEXT2 : TEXT3);
            g.setTextDatum(top_left);
            w::textFit(g, sub, PAD + 12, y + 32, W - 2 * PAD - 70);
            w::toggle(g, W - PAD - 44, y + (ROW_H - 4) / 2 - 10, a.enabled, VIOLET);
        }
        w::scrollbar(g, W - 5, TOP, VISIBLE * ROW_H - 4, first, VISIBLE, n);
        w::footer(g, {{HK_LR, "Move"}, {HK_OK, "Edit"}, {HK_HOLD_OK, "On/off"}});
    }
} alarmsScreen;

// ===========================================================================
const uint8_t PRESETS[] = {alarms::DAYS_ONCE, alarms::DAYS_DAILY, alarms::DAYS_WEEKDAYS, alarms::DAYS_WEEKENDS};

class AlarmEditScreen : public Screen
{
    int field = 0;         // 0 hour, 1 minute, 2 repeat, 3 enabled
    uint8_t customDays = 0;

public:
    Screen* parent() override { return &SCR_ALARMS; }

    void enter() override
    {
        draft = alarms::at(editIdx);
        field = 0;
        customDays = 0;
        bool preset = false;
        for (uint8_t p : PRESETS) preset |= p == draft.days;
        if (!preset) customDays = draft.days;
    }

    void leave() override
    {
        alarms::set(editIdx, draft.hour, draft.minute, draft.days, draft.enabled, nullptr);
    }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_OK)) { field = (field + 1) % 4; return true; }
        if (e.is(KEY_HOME)) {
            ui::back();
            ui::toast(draft.enabled ? "Alarm saved" : "Saved (off)");
            return true;
        }
        if (!(e.step(KEY_LEFT) || e.step(KEY_RIGHT))) return false;
        int d = e.key == KEY_LEFT ? -1 : 1;
        switch (field) {
            case 0: draft.hour = (uint8_t)((draft.hour + d + 24) % 24); draft.enabled = 1; break;
            case 1: {
                int step = e.action == REPEAT ? 5 : 1;
                int m = draft.minute + d * step;
                if (step == 5) m = (m / 5) * 5;
                draft.minute = (uint8_t)((m % 60 + 60) % 60);
                draft.enabled = 1;
                break;
            }
            case 2: {
                uint8_t opts[5];
                int n = 0;
                for (uint8_t p : PRESETS) opts[n++] = p;
                if (customDays) opts[n++] = customDays;
                int cur = 0;
                for (int i = 0; i < n; i++) if (opts[i] == draft.days) cur = i;
                draft.days = opts[(cur + d + n) % n];
                break;
            }
            case 3: draft.enabled = !draft.enabled; break;
        }
        return true;
    }

    void draw(Gfx& g) override
    {
        char title[24];
        snprintf(title, sizeof(title), "Alarm %d", editIdx + 1);
        w::header(g, title);

        // time with editable fields
        char hb[4], mb[4];
        int hh = draft.hour;
        if (settings.use12h) { hh = hh % 12; if (hh == 0) hh = 12; }
        snprintf(hb, sizeof(hb), settings.use12h ? "%d" : "%02d", hh);
        snprintf(mb, sizeof(mb), "%02d", draft.minute);
        const int cy = 116;
        g.setFont(F_HUGEB);
        int hw = 70, gap = 18;
        int hx = W / 2 - gap / 2 - hw, mx = W / 2 + gap / 2;
        for (int f = 0; f < 2; f++) {
            int x = f == 0 ? hx : mx;
            bool s = field == f;
            g.fillSmoothRoundRect(x, cy - 34, hw, 68, 16, s ? mix(VIOLET, BG, 170) : SURF);
            if (s) {
                g.fillSmoothRoundRect(x + 18, cy + 24, hw - 36, 4, 2, VIOLET);
                g.fillTriangle(x + hw / 2 - 5, cy - 46, x + hw / 2 + 5, cy - 46, x + hw / 2, cy - 40, VIOLET);
            }
            w::centerText(g, f == 0 ? hb : mb, x + hw / 2, cy - 2, F_HUGEB, s ? TEXT : TEXT2, BG);
        }
        w::centerText(g, ":", W / 2, cy - 4, F_HUGEB, TEXT3, BG);
        if (settings.use12h) w::centerText(g, draft.hour < 12 ? "AM" : "PM", W / 2, cy + 50, F_SMALLB, TEXT2, BG);

        // repeat row
        int ry = 178;
        bool rs = field == 2;
        g.fillSmoothRoundRect(PAD, ry, W - 2 * PAD, 58, 14, rs ? mix(VIOLET, BG, 170) : SURF);
        g.setFont(F_SMALL);
        g.setTextColor(TEXT2);
        g.setTextDatum(middle_left);
        g.drawString("Repeat", PAD + 12, ry + 16);
        char db[24];
        g.setFont(F_SMALLB);
        g.setTextColor(rs ? TEXT : TEXT2);
        g.setTextDatum(middle_right);
        g.drawString(alarms::daysText(draft.days, db, sizeof(db)), W - PAD - 12, ry + 16);
        static const char L[] = "MTWTFSS";
        for (int k = 0; k < 7; k++) {
            int d = (k + 1) % 7;                     // Monday first
            bool on = draft.days == alarms::DAYS_ONCE ? false : (draft.days >> d) & 1;
            int x = PAD + 22 + k * 27;
            g.fillSmoothCircle(x, ry + 41, 10, on ? VIOLET : (rs ? SURF2 : TRACK));
            char s[2] = {L[k], 0};
            w::centerText(g, s, x, ry + 42, F_TINY, on ? BG : TEXT3, BG);
        }

        // enabled row
        int ey = 244;
        bool es = field == 3;
        g.fillSmoothRoundRect(PAD, ey, W - 2 * PAD, 40, 14, es ? mix(VIOLET, BG, 170) : SURF);
        g.setFont(F_SMALL);
        g.setTextColor(TEXT2);
        g.setTextDatum(middle_left);
        g.drawString("Enabled", PAD + 12, ey + 21);
        w::toggle(g, W - PAD - 48, ey + 10, draft.enabled, VIOLET);

        w::footer(g, {{HK_LR, "Change"}, {HK_OK, "Next"}, {HK_HOME, "Save"}});
    }
} alarmEditScreen;

}  // namespace

Screen& SCR_ALARMS = alarmsScreen;
Screen& SCR_ALARM_EDIT = alarmEditScreen;
