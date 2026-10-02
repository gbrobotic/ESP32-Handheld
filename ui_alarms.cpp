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

// "07:30" or "7:30" (12 h); returns the index of ':'
int timeText(char* out, size_t n, int h, int m)
{
    int hh = h;
    if (settings.use12h) { hh %= 12; if (!hh) hh = 12; }
    snprintf(out, n, settings.use12h ? "%d:%02d" : "%02d:%02d", hh, m);
    const char* c = strchr(out, ':');
    return c ? (int)(c - out) : 2;
}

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
        w::header(g, "ALARMS", right);

        int n = alarms::count();
        if (sel < first) first = sel;
        if (sel >= first + VISIBLE) first = sel - VISIBLE + 1;
        for (int row = 0; row < VISIBLE && first + row < n; row++) {
            int i = first + row;
            const Alarm& a = alarms::at(i);
            int y = TOP + 2 + row * ROW_H;
            bool s = i == sel;
            if (s) w::selection(g, PAD - 6, y, W - 2 * PAD + 12, ROW_H - 4);
            char tb[8];
            timeText(tb, sizeof(tb), a.hour, a.minute);
            w::text(g, tb, PAD + 2, y + 15, F_TITLEB, a.enabled ? TEXT : TEXT3);
            g.setFont(F_TITLEB);
            int tw = g.textWidth(tb);
            if (settings.use12h) w::label(g, a.hour < 12 ? "AM" : "PM", PAD + 6 + tw, y + 17, TEXT3, LEFT, 1);
            char days[24], sub[48];
            alarms::daysText(a.days, days, sizeof(days));
            if (a.label[0]) snprintf(sub, sizeof(sub), "%s  -  %s", a.label, days);
            else snprintf(sub, sizeof(sub), "%s", days);
            w::text(g, sub, PAD + 2, y + 31, F_LABEL, a.enabled ? TEXT2 : TEXT4, LEFT, W - 2 * PAD - 50);
            w::toggle(g, W - PAD - 32, y + (ROW_H - 4) / 2, a.enabled);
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
        snprintf(title, sizeof(title), "ALARM %d", editIdx + 1);
        w::header(g, title, field <= F_MIN ? (field == F_HOUR ? "HOUR" : "MINUTE") : nullptr);

        char tb[8];
        int colon = timeText(tb, sizeof(tb), draft.hour, draft.minute);
        uint16_t cols[8] = {0};
        uint16_t base = field <= F_MIN ? TEXT3 : TEXT;
        for (int i = 0; tb[i]; i++) {
            bool isHour = i < colon, isMin = i > colon;
            if ((field == F_HOUR && isHour) || (field == F_MIN && isMin)) cols[i] = accent();
            else cols[i] = base;
        }
        w::dots(g, tb, W / 2, 112, 8.0f, 3.0f, TEXT, DOT_OFF, CENTER, cols);
        if (settings.use12h) w::label(g, draft.hour < 12 ? "AM" : "PM", W / 2, 154, TEXT3, CENTER, 2);

        // repeat
        int ry = 172;
        bool rs = field == F_REPEAT;
        if (rs) w::selection(g, PAD - 6, ry, W - 2 * PAD + 12, 60);
        w::label(g, "REPEAT", PAD + 2, ry + 16, TEXT3, LEFT, 2);
        char days[24];
        alarms::daysText(draft.days, days, sizeof(days));
        w::text(g, days, W - PAD - 2, ry + 16, F_BODY, rs ? TEXT : TEXT2, RIGHT);
        static const char L[] = "MTWTFSS";
        for (int k = 0; k < 7; k++) {
            int day = (k + 1) % 7;                   // Monday first
            bool on = draft.days != alarms::DAYS_ONCE && ((draft.days >> day) & 1);
            int x = PAD + 14 + k * 30;
            char s[2] = {L[k], 0};
            if (on) g.fillSmoothCircle(x, ry + 42, 9, rs ? accent() : TEXT2);
            w::label(g, s, x, ry + 42, on ? BG : TEXT4, CENTER, 0);
        }

        // enabled
        int ey = 238;
        bool es = field == F_ON;
        if (es) w::selection(g, PAD - 6, ey, W - 2 * PAD + 12, 36);
        w::label(g, "ENABLED", PAD + 2, ey + 18, TEXT3, LEFT, 2);
        w::toggle(g, W - PAD - 32, ey + 18, draft.enabled);

        w::softkeys(g, "-", field == F_ON ? "Save" : "Next", "+");
    }
} alarmEditScreen;

}  // namespace

Screen& SCR_ALARMS = alarmsScreen;
Screen& SCR_ALARM_EDIT = alarmEditScreen;
