// Alarms list + editor
//   list:   ◀ ▶ move   ● edit   hold ▶ on/off   hold ◀ back
//   editor: ◀ ▶ change value (hold to repeat)   ● next field / save
#include "ui.h"
#include "widgets.h"
#include "alarms.h"
#include "settings.h"
#include "timekeeper.h"
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

int sel = 0, first = 0;
int editIdx = 0;

// ===========================================================================
class AlarmsScreen : public Screen
{
    static constexpr int ROW_H = 44, VISIBLE = 5;

public:
    bool key(const KeyEvent& e) override
    {
        int n = alarms::count();
        if (e.is(KEY_PREV)) { if (sel > 0) sel--; else ui::edgeHint(); return true; }
        if (e.is(KEY_NEXT)) { if (sel < n - 1) sel++; return true; }
        if (e.is(KEY_SELECT)) { editIdx = sel; ui::open(SCR_ALARM_EDIT); return true; }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            bool on = !alarms::at(sel).enabled;
            alarms::setEnabled(sel, on);
            ui::toast(on ? "Alarm on" : "Alarm off");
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
            if (mins < 60) snprintf(right, sizeof(right), "IN %ld MIN", mins);
            else snprintf(right, sizeof(right), "IN %ldH %ldM", mins / 60, mins % 60);
        } else if (!clk::valid()) {
            snprintf(right, sizeof(right), "CLOCK NOT SET");
        }
        w::header(g, "Alarms", right);

        int n = alarms::count();
        if (sel < first) first = sel;
        if (sel >= first + VISIBLE) first = sel - VISIBLE + 1;
        for (int row = 0; row < VISIBLE && first + row < n; row++) {
            int i = first + row;
            const Alarm& a = alarms::at(i);
            int y = TOP + row * ROW_H;
            bool s = i == sel;
            if (s) w::selection(g, y, ROW_H - 1);
            char tb[8];
            w::clockText(tb, sizeof(tb), a.hour, a.minute);
            int base = y + 24;
            w::num(g, tb, PAD, base, F_NUM, a.enabled ? TEXT : TEXT4, LEFT, false);
            int tw = w::numWidth(g, tb, F_NUM, false);
            if (settings.use12h) w::label(g, a.hour < 12 ? "AM" : "PM", PAD + tw + 5, base - 4, TEXT3, LEFT, 1);
            char days[24], sub[48];
            alarms::daysText(a.days, days, sizeof(days));
            if (a.label[0]) snprintf(sub, sizeof(sub), "%s \xC2\xB7 %s", a.label, days);
            else snprintf(sub, sizeof(sub), "%s", days);
            w::text(g, sub, PAD, y + 36, F_SMALL, a.enabled ? TEXT2 : TEXT4, LEFT, W - 2 * PAD - 50);
            w::toggle(g, W - PAD - 30, y + ROW_H / 2, a.enabled);
            if (!s && i + 1 != sel && row + 1 < VISIBLE && i + 1 < n) w::rule(g, y + ROW_H - 1);
        }
        w::softkeys(g, "Back", "Edit", "On/Off");
    }
} alarmsScreen;

// ===========================================================================
const uint8_t REPEATS[] = {alarms::DAYS_ONCE, alarms::DAYS_DAILY, alarms::DAYS_WEEKDAYS, alarms::DAYS_WEEKENDS};

class AlarmEditScreen : public Screen
{
    enum Field { F_HOUR, F_MIN, F_REPEAT, F_ON, F_COUNT };
    int     field = F_HOUR;
    Alarm   draft;
    uint8_t custom = 0;          // custom day set from the web app, kept as an option

public:
    Screen* parent() override { return &SCR_ALARMS; }
    bool arrowRepeat() override { return true; }
    bool allowTalk() override { return false; }

    void enter() override
    {
        draft = alarms::at(editIdx);
        field = F_HOUR;
        custom = 0;
        bool preset = false;
        for (uint8_t r : REPEATS) preset |= r == draft.days;
        if (!preset) custom = draft.days;
    }

    bool key(const KeyEvent& e) override
    {
        if (e.is(KEY_SELECT)) {
            if (field < F_ON) { field++; return true; }
            alarms::set(editIdx, draft.hour, draft.minute, draft.days, draft.enabled, nullptr);
            ui::back();
            ui::toast(draft.enabled ? "Alarm saved" : "Saved (off)");
            return true;
        }
        if (!(e.step(KEY_PREV) || e.step(KEY_NEXT))) return false;
        int d = e.key == KEY_PREV ? -1 : 1;
        switch (field) {
            case F_HOUR:
                draft.hour = (uint8_t)((draft.hour + d + 24) % 24);
                draft.enabled = 1;
                break;
            case F_MIN: {
                int stepM = e.action == REPEAT ? 5 : 1;
                int m = draft.minute + d * stepM;
                if (stepM == 5) m = d > 0 ? (m / 5) * 5 : ((m + 4) / 5) * 5;
                draft.minute = (uint8_t)((m % 60 + 60) % 60);
                draft.enabled = 1;
                break;
            }
            case F_REPEAT: {
                uint8_t opts[5];
                int n = 0;
                for (uint8_t r : REPEATS) opts[n++] = r;
                if (custom) opts[n++] = custom;
                int cur = 0;
                for (int i = 0; i < n; i++) if (opts[i] == draft.days) cur = i;
                draft.days = opts[(cur + d + n) % n];
                break;
            }
            case F_ON:
                draft.enabled = !draft.enabled;
                break;
        }
        return true;
    }

    void draw(Gfx& g) override
    {
        char title[24];
        snprintf(title, sizeof(title), "Alarm %d", editIdx + 1);
        w::header(g, title, field <= F_MIN ? (field == F_HOUR ? "HOUR" : "MINUTE") : nullptr);

        // the time, with the field being edited in the accent and underlined
        char hh[4], mm[4];
        int hv = draft.hour;
        if (settings.use12h) { hv %= 12; if (!hv) hv = 12; }
        snprintf(hh, sizeof(hh), "%d", hv);
        snprintf(mm, sizeof(mm), "%02d", draft.minute);
        const lgfx::IFont* f = F_NUML;
        int wh = w::numWidth(g, hh, f), wc = w::numWidth(g, ":", f), wmn = w::numWidth(g, mm, f);
        int x = W / 2 - (wh + wc + wmn) / 2;
        const int base = 140;
        uint16_t idle = field <= F_MIN ? TEXT3 : TEXT;
        w::num(g, hh, x, base, f, field == F_HOUR ? accent() : idle, LEFT);
        w::num(g, ":", x + wh, base, f, idle, LEFT);
        w::num(g, mm, x + wh + wc, base, f, field == F_MIN ? accent() : idle, LEFT);
        if (field == F_HOUR) g.fillRect(x, base + 8, wh, 2, accent());
        if (field == F_MIN) g.fillRect(x + wh + wc, base + 8, wmn, 2, accent());
        if (settings.use12h) w::label(g, draft.hour < 12 ? "AM" : "PM", x + wh + wc + wmn + 6, base - 6, TEXT3, LEFT, 1);

        // repeat
        int ry = 166;
        bool rs = field == F_REPEAT;
        if (rs) w::selection(g, ry, 64);
        w::label(g, "REPEAT", PAD, ry + 16, TEXT3, LEFT, 2);
        char days[24];
        alarms::daysText(draft.days, days, sizeof(days));
        w::text(g, days, W - PAD, ry + 16, F_BODY, rs ? TEXT : TEXT2, RIGHT);
        static const char L[] = "MTWTFSS";
        for (int k = 0; k < 7; k++) {
            int day = (k + 1) % 7;                   // Monday first
            bool on = draft.days != alarms::DAYS_ONCE && ((draft.days >> day) & 1);
            int cx = PAD + 13 + k * 30;
            char ch[2] = {L[k], 0};
            if (on) g.fillSmoothCircle(cx, ry + 44, 10, rs ? accent() : MARK);
            else w::arc(g, cx, ry + 44, 9.5f, 1.0f, 0, 360, LINE);
            w::label(g, ch, cx, ry + 44, on ? BG : TEXT3, CENTER, 0);
        }

        // enabled
        int ey = 238;
        bool es = field == F_ON;
        if (es) w::selection(g, ey, 40);
        w::label(g, "ENABLED", PAD, ey + 20, TEXT3, LEFT, 2);
        w::toggle(g, W - PAD - 30, ey + 20, draft.enabled);

        w::softkeys(g, "-", field == F_ON ? "Save" : "Next", "+");
    }
} alarmEditScreen;

}  // namespace

Screen& SCR_ALARMS = alarmsScreen;
Screen& SCR_ALARM_EDIT = alarmEditScreen;
