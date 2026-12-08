#include "plan.h"
#include "storage.h"
#include "events.h"
#include "tasks.h"
#include "habits.h"
#include "alarms.h"
#include "food.h"
#include "settings.h"
#include "timekeeper.h"
#include "textutil.h"
#include <Arduino.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

namespace {
const char* KEY_PLAN  = "plan1";
const char* KEY_STATE = "plnst1";

struct Blob {
    uint8_t  count;
    PlanTask items[PLAN_MAX];
} blob;

// tasks the plan put on the list (so it can tidy them up and remind)
struct Made {
    uint16_t task;        // Task::id
    int16_t  minute;      // reminder time, -1 = none
    int32_t  day;         // the day it was put on the list for
};
struct State {
    int32_t lastDay;      // day the list was last filled for
    uint8_t madeCount;
    Made    made[MAX_TASKS];
} st;

int      lastMinute = -1;
int32_t  lastMinuteDay = 0;
uint32_t lastCheck = 0;
uint16_t remindId = 0;
time_t   snoozeAt = 0;
uint16_t snoozeId = 0;

void savePlan()  { storage::save(KEY_PLAN, &blob, sizeof(blob)); events::changed(); }
void saveState() { storage::save(KEY_STATE, &st, sizeof(st)); }

int wdayOf(int32_t day) { return (int)(((day % 7) + 7 + 4) % 7); }    // day 0 (1970-01-01) was a Thursday

bool ieq(const char* a, const char* b)
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return false;
    return *a == *b;
}

int taskByName(const char* name)
{
    for (int i = 0; i < tasks::count(); i++)
        if (ieq(tasks::at(i).name, name)) return i;
    return -1;
}

void listName(char* out, size_t n, const PlanTask& p)
{
    if (p.minute < 0) { txt::cleanName(out, n, p.name); return; }
    char hm[12], full[NAME_LEN + 16];
    clk::formatHM(hm, sizeof(hm), p.minute / 60, p.minute % 60, settings.use12h, true);
    snprintf(full, sizeof(full), "%s %s", hm, p.name);
    txt::cleanName(out, n, full);
}

void forgetMissing()
{
    int w = 0;
    for (int r = 0; r < st.madeCount; r++) {
        if (tasks::indexOf(st.made[r].task) < 0) continue;
        st.made[w++] = st.made[r];
    }
    st.madeCount = (uint8_t)w;
}

bool tracked(uint16_t id)
{
    for (int i = 0; i < st.madeCount; i++)
        if (st.made[i].task == id) return true;
    return false;
}

// Put `day`'s plan tasks on the list: timed ones by time, then the rest.
int fill(int32_t day)
{
    int wday = wdayOf(day), added = 0, full = 0;
    int order[PLAN_MAX], n = 0;
    for (int i = 0; i < blob.count; i++)
        if (plan::dueOn(blob.items[i], day, wday)) order[n++] = i;
    for (int a = 1; a < n; a++) {                       // stable insertion sort by time, untimed last
        int v = order[a], b = a - 1;
        auto key = [](const PlanTask& p) { return p.minute < 0 ? 100000 : (int)p.minute; };
        while (b >= 0 && key(blob.items[order[b]]) > key(blob.items[v])) { order[b + 1] = order[b]; b--; }
        order[b + 1] = v;
    }
    for (int k = 0; k < n; k++) {
        const PlanTask& p = blob.items[order[k]];
        char name[NAME_LEN];
        listName(name, sizeof(name), p);
        if (!name[0]) continue;
        int idx = taskByName(name);
        if (idx < 0) {
            idx = tasks::add(name, p.star);
            if (idx < 0) { full++; continue; }
            added++;
        }
        uint16_t id = tasks::at(idx).id;
        if (!tracked(id) && st.madeCount < MAX_TASKS) st.made[st.madeCount++] = {id, p.minute, day};
        else
            for (int i = 0; i < st.madeCount; i++)
                if (st.made[i].task == id) { st.made[i].day = day; st.made[i].minute = p.minute; }
    }
    if (full) {
        char b[56];
        snprintf(b, sizeof(b), "Task list full: %d plan task%s left out", full, full == 1 ? "" : "s");
        events::post(EV_TOAST, b);
    }
    return added;
}

void newDay(int32_t today)
{
    forgetMissing();
    // finished plan tasks from earlier days leave the list
    for (int i = st.madeCount - 1; i >= 0; i--) {
        int idx = tasks::indexOf(st.made[i].task);
        if (idx >= 0 && tasks::at(idx).done && st.made[i].day < today) tasks::remove(idx);
    }
    forgetMissing();
    // one-off plan items in the past are done with
    int w = 0;
    for (int r = 0; r < blob.count; r++) {
        if (blob.items[r].day && blob.items[r].day < today) continue;
        if (w != r) blob.items[w] = blob.items[r];
        w++;
    }
    if (w != blob.count) { blob.count = (uint8_t)w; savePlan(); }
    fill(today);
    st.lastDay = today;
    saveState();
}

void remind(uint16_t id)
{
    int idx = tasks::indexOf(id);
    if (idx < 0 || tasks::at(idx).done) return;
    remindId = id;
    events::post(EV_REMINDER, tasks::at(idx).name);
}

// ---- import -------------------------------------------------------------------
// One item per line, fields separated by TAB (the web app writes this after
// checking the plan; see web/index.html, planWire()):
//   R  replaceTasks replaceHabits replaceAlarms replaceFood    (0 = add, 1 = replace)
//   T  day days minute star name       day: day number or 0, days: bit0 = Sunday
//   H  name
//   A  hour minute days label
//   F  meal q kcal p10 c10 f10 unit name     kcal -1 = must already be in the food library
constexpr int MAXF = 10;

int split(char* line, char* f[MAXF])
{
    int n = 0;
    f[n++] = line;
    for (char* p = line; *p && n < MAXF; p++)
        if (*p == '\t') { *p = 0; f[n++] = p + 1; }
    return n;
}

void problem(PlanImport& r, const char* msg, const char* what)
{
    r.skipped++;
    if (!r.note[0]) snprintf(r.note, sizeof(r.note), "%s: %.40s", msg, what ? what : "");
}

int findFood(const char* name)
{
    char clean[FOOD_NAME_LEN];
    txt::cleanName(clean, sizeof(clean), name);
    for (int i = 0; i < food::count(); i++)
        if (ieq(food::at(i).name, clean) || ieq(food::at(i).name, name)) return i;
    return -1;
}

}  // namespace

namespace plan {

void begin()
{
    memset(&blob, 0, sizeof(blob));
    memset(&st, 0, sizeof(st));
    if (storage::load(KEY_PLAN, &blob, sizeof(blob))) {
        if (blob.count > PLAN_MAX) blob.count = PLAN_MAX;
        for (int i = 0; i < blob.count; i++) blob.items[i].name[NAME_LEN - 1] = 0;
    } else {
        memset(&blob, 0, sizeof(blob));
    }
    if (!storage::load(KEY_STATE, &st, sizeof(st))) memset(&st, 0, sizeof(st));
    if (st.madeCount > MAX_TASKS) st.madeCount = 0;
    lastMinute = -1;
    remindId = snoozeId = 0;
    snoozeAt = 0;
}

int count() { return blob.count; }

const PlanTask& at(int i)
{
    static PlanTask empty = {};
    return i >= 0 && i < blob.count ? blob.items[i] : empty;
}

bool dueOn(const PlanTask& t, int32_t day, int wday)
{
    if (t.day) return t.day == day;
    return (t.days >> wday) & 1;
}

int dueToday()
{
    int32_t d = clk::today();
    if (!d) return 0;
    int n = 0;
    for (int i = 0; i < blob.count; i++) n += dueOn(blob.items[i], d, wdayOf(d)) ? 1 : 0;
    return n;
}

void update()
{
    uint32_t ms = millis();
    if (lastCheck && ms - lastCheck < 1000) return;
    lastCheck = ms ? ms : 1;
    if (!clk::valid()) return;
    int32_t today = clk::today();
    if (!today) return;
    if (today != st.lastDay) newDay(today);

    struct tm t;
    if (!clk::local(t)) return;
    int minute = t.tm_hour * 60 + t.tm_min;
    if (minute != lastMinute || today != lastMinuteDay) {
        lastMinute = minute;
        lastMinuteDay = today;
        for (int i = 0; i < st.madeCount; i++)
            if (st.made[i].day == today && st.made[i].minute == minute) { remind(st.made[i].task); break; }
    }
    if (snoozeAt && clk::now() >= snoozeAt) {
        snoozeAt = 0;
        remind(snoozeId);
    }
}

void clear()
{
    forgetMissing();
    for (int i = st.madeCount - 1; i >= 0; i--) {
        int idx = tasks::indexOf(st.made[i].task);
        if (idx >= 0 && !tasks::at(idx).done) tasks::remove(idx);
    }
    forgetMissing();
    blob.count = 0;
    savePlan();
    saveState();
}

bool importText(const char* text, PlanImport& r)
{
    memset(&r, 0, sizeof(r));
    if (!text) return false;
    size_t len = strlen(text);
    char* buf = (char*)malloc(len + 1);
    if (!buf) { snprintf(r.note, sizeof(r.note), "Out of memory"); return false; }
    memcpy(buf, text, len + 1);

    bool rep[4] = {false, false, false, false};
    int have[4] = {0, 0, 0, 0};                    // lines per section: T H A F
    char* lines[200];
    int nl = 0;
    for (char* p = buf; p && *p && nl < 200;) {
        char* e = strchr(p, '\n');
        if (e) *e = 0;
        size_t l = strlen(p);
        if (l && p[l - 1] == '\r') p[l - 1] = 0;
        if (*p) lines[nl++] = p;
        p = e ? e + 1 : nullptr;
    }
    for (int i = 0; i < nl; i++) {
        char c = lines[i][0];
        if (lines[i][1] != '\t' && lines[i][1] != 0) continue;
        if (c == 'T') have[0]++;
        else if (c == 'H') have[1]++;
        else if (c == 'A') have[2]++;
        else if (c == 'F') have[3]++;
        else if (c == 'R') {
            char tmp[32];
            strncpy(tmp, lines[i], sizeof(tmp) - 1);
            tmp[sizeof(tmp) - 1] = 0;
            char* f[MAXF];
            int n = split(tmp, f);
            for (int k = 0; k < 4 && k + 1 < n; k++) rep[k] = atoi(f[k + 1]) != 0;
        }
    }
    int32_t today = clk::today();

    // ---- tasks ------------------------------------------------------------------
    if (have[0]) {
        if (rep[0]) clear();
        for (int i = 0; i < nl; i++) {
            if (lines[i][0] != 'T' || lines[i][1] != '\t') continue;
            char* f[MAXF];
            if (split(lines[i], f) < 6) { problem(r, "Bad task line", lines[i]); continue; }
            PlanTask p = {};
            txt::cleanName(p.name, sizeof(p.name), f[5]);
            p.day = atol(f[1]);
            p.days = (uint8_t)(atoi(f[2]) & 0x7F);
            int m = atoi(f[3]);
            p.minute = (int16_t)(m >= 0 && m < 1440 ? m : -1);
            p.star = atoi(f[4]) ? 1 : 0;
            if (!p.name[0] || (!p.day && !p.days)) { problem(r, "Task without a name or day", f[5]); continue; }
            if (p.day && today && p.day < today) { problem(r, "Task date is in the past", p.name); continue; }
            bool dup = false;                                 // pasting the same plan twice adds nothing
            for (int k = 0; k < blob.count && !dup; k++) {
                const PlanTask& o = blob.items[k];
                dup = o.day == p.day && o.days == p.days && o.minute == p.minute && ieq(o.name, p.name);
            }
            if (dup) continue;
            if (blob.count >= PLAN_MAX) { problem(r, "Plan is full", p.name); continue; }
            blob.items[blob.count++] = p;
            r.tasks++;
        }
        savePlan();
        if (today) {
            forgetMissing();
            fill(today);
            st.lastDay = today;
        }
        saveState();
    }

    // ---- habits -----------------------------------------------------------------
    if (have[1]) {
        if (rep[1]) {
            for (int h = habits::count() - 1; h >= 0; h--) {
                bool keep = false;
                for (int i = 0; i < nl && !keep; i++) {
                    if (lines[i][0] != 'H' || lines[i][1] != '\t') continue;
                    char clean[NAME_LEN];
                    txt::cleanName(clean, sizeof(clean), lines[i] + 2);
                    keep = ieq(clean, habits::at(h).name);
                }
                if (!keep) habits::remove(h);
            }
        }
        for (int i = 0; i < nl; i++) {
            if (lines[i][0] != 'H' || lines[i][1] != '\t') continue;
            char clean[NAME_LEN];
            txt::cleanName(clean, sizeof(clean), lines[i] + 2);
            if (!clean[0]) continue;
            bool exists = false;
            for (int h = 0; h < habits::count(); h++) exists = exists || ieq(clean, habits::at(h).name);
            if (exists) continue;                            // keeps its streak
            if (habits::add(clean) < 0) { problem(r, "Habit list is full", clean); continue; }
            r.habits++;
        }
    }

    // ---- alarms -----------------------------------------------------------------
    if (have[2]) {
        int slot = 0;
        for (int i = 0; i < nl; i++) {
            if (lines[i][0] != 'A' || lines[i][1] != '\t') continue;
            char* f[MAXF];
            if (split(lines[i], f) < 5) { problem(r, "Bad alarm line", lines[i]); continue; }
            int h = atoi(f[1]), m = atoi(f[2]);
            uint8_t days = (uint8_t)(atoi(f[3]) & 0x7F);
            char label[LABEL_LEN];
            txt::cleanName(label, sizeof(label), f[4]);
            if (h < 0 || h > 23 || m < 0 || m > 59) { problem(r, "Bad alarm time", f[4]); continue; }
            if (!rep[2]) while (slot < alarms::count() && alarms::at(slot).enabled) slot++;
            if (slot >= alarms::count()) { problem(r, "All alarms are in use", label); continue; }
            alarms::set(slot++, h, m, days, true, label);
            r.alarms++;
        }
        if (rep[2])
            for (; slot < alarms::count(); slot++) alarms::setEnabled(slot, false);
    }

    // ---- food plan ----------------------------------------------------------------
    if (have[3]) {
        if (rep[3]) while (food::planCount() > 0) food::planRemove(food::planCount() - 1);
        for (int i = 0; i < nl; i++) {
            if (lines[i][0] != 'F' || lines[i][1] != '\t') continue;
            char* f[MAXF];
            if (split(lines[i], f) < 9) { problem(r, "Bad food line", lines[i]); continue; }
            int meal = atoi(f[1]), q = atoi(f[2]), kcal = atoi(f[3]);
            if (meal < 0 || meal > 3) meal = 0;
            if (q < 1) q = 4;
            if (q > 99) q = 99;
            int idx = findFood(f[8]);
            if (idx < 0) {
                if (kcal < 0) { problem(r, "Food not in your library (add kcal)", f[8]); continue; }
                idx = food::save(0, f[8], f[7][0] ? f[7] : "serving", kcal, atoi(f[4]), atoi(f[5]), atoi(f[6]));
                if (idx < 0) { problem(r, "Food library is full", f[8]); continue; }
                r.newFoods++;
            }
            if (!food::planAdd(food::at(idx).id, q, meal)) { problem(r, "Food plan is full", f[8]); continue; }
            r.foods++;
        }
    }

    free(buf);
    events::changed();
    return true;
}

bool nextReminder(time_t& when)
{
    if (!clk::valid()) return false;
    struct tm t;
    if (!clk::local(t)) return false;
    time_t now = clk::now();
    int32_t today = clk::today();
    time_t midnight = now - (t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec);
    bool found = false;
    time_t best = 0;
    auto consider = [&](time_t w) {
        if (w > now + 30 && (!found || w < best)) { best = w; found = true; }
    };
    // today: tasks on the list that are not done yet
    for (int i = 0; i < st.madeCount; i++) {
        if (st.made[i].day != today || st.made[i].minute < 0) continue;
        int idx = tasks::indexOf(st.made[i].task);
        if (idx < 0 || tasks::at(idx).done) continue;
        consider(midnight + st.made[i].minute * 60);
    }
    // tomorrow: straight from the plan (the list is filled when the day starts)
    for (int i = 0; i < blob.count; i++) {
        const PlanTask& p = blob.items[i];
        if (p.minute >= 0 && dueOn(p, today + 1, wdayOf(today + 1))) consider(midnight + 86400 + p.minute * 60);
    }
    if (snoozeAt) consider(snoozeAt);
    if (found) when = best;
    return found;
}

uint16_t reminderTask() { return remindId; }

void snooze(int minutes)
{
    if (!remindId) return;
    snoozeId = remindId;
    snoozeAt = clk::now() + (time_t)minutes * 60;
}

}  // namespace plan
