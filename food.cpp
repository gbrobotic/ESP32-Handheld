#include "food.h"
#include "storage.h"
#include "events.h"
#include "textutil.h"
#include "timekeeper.h"
#include <stdio.h>
#include <string.h>

namespace {
const char* KEY_LIB  = "food1";
const char* KEY_PLAN = "foodp1";
const char* KEY_LOG  = "foodl1";

struct Lib {
    uint8_t     count;
    uint16_t    nextId;
    Food        items[FOOD_MAX];
    FoodTargets targets;
} lib;

struct Plan {
    uint8_t      count;
    FoodPlanItem items[FOOD_PLAN_MAX];
} plan;

struct DayTotal {
    int32_t day;                       // day number, 0 = empty
    int32_t kcal, p10, c10, f10;
};

struct Log {
    int32_t     day;                   // day the log belongs to (0 = clock unknown)
    uint8_t     count;
    FoodLogItem items[FOOD_LOG_MAX];
    DayTotal    hist[FOOD_HIST_DAYS];  // [0] = yesterday
} lg;

void saveLib()  { storage::save(KEY_LIB, &lib, sizeof(lib)); events::changed(); }
void savePlan() { storage::save(KEY_PLAN, &plan, sizeof(plan)); events::changed(); }
void saveLog()  { storage::save(KEY_LOG, &lg, sizeof(lg)); events::changed(); }

int clampQ(int q) { return q < 1 ? 1 : (q > 255 ? 255 : q); }

int minuteNow()
{
    struct tm t;
    return clk::local(t) ? t.tm_hour * 60 + t.tm_min : 0;
}

void snapshot(FoodLogItem& e)
{
    const Food* f = food::byId(e.food);
    if (!f) return;
    Nutrients n = food::of(*f, e.q);
    e.kcal = (uint16_t)(n.kcal > 65535 ? 65535 : n.kcal);
    e.p10 = (uint16_t)(n.p10 > 65535 ? 65535 : n.p10);
    e.c10 = (uint16_t)(n.c10 > 65535 ? 65535 : n.c10);
    e.f10 = (uint16_t)(n.f10 > 65535 ? 65535 : n.f10);
}

Nutrients logTotal()
{
    Nutrients n = {0, 0, 0, 0};
    for (int i = 0; i < lg.count; i++) {
        n.kcal += lg.items[i].kcal;
        n.p10 += lg.items[i].p10;
        n.c10 += lg.items[i].c10;
        n.f10 += lg.items[i].f10;
    }
    return n;
}

// Midnight: today's totals move into the history and the log starts empty.
void rollover()
{
    int32_t today = clk::today();
    if (!today) return;                                   // clock not set yet
    if (lg.day == today) return;
    if (lg.day && lg.day < today) {
        int gap = (int)(today - lg.day);                  // 1 = yesterday
        Nutrients n = logTotal();
        for (int i = FOOD_HIST_DAYS - 1; i >= 0; i--) {
            int from = i - gap;
            if (from >= 0) lg.hist[i] = lg.hist[from];
            else memset(&lg.hist[i], 0, sizeof(DayTotal));
        }
        if (gap - 1 < FOOD_HIST_DAYS && gap >= 1) {
            DayTotal& d = lg.hist[gap - 1];
            d.day = lg.day;
            d.kcal = n.kcal; d.p10 = n.p10; d.c10 = n.c10; d.f10 = n.f10;
        }
    }
    lg.day = today;
    lg.count = 0;
    saveLog();
}
}  // namespace

namespace food {

const char* const MEAL_NAMES[4] = {"Breakfast", "Lunch", "Snack", "Dinner"};

void begin()
{
    memset(&lib, 0, sizeof(lib));
    lib.nextId = 1;
    lib.targets = {2000, 60, 250, 65};
    if (storage::load(KEY_LIB, &lib, sizeof(lib))) {
        if (lib.count > FOOD_MAX) lib.count = FOOD_MAX;
        for (int i = 0; i < lib.count; i++) {
            lib.items[i].name[FOOD_NAME_LEN - 1] = 0;
            lib.items[i].unit[FOOD_UNIT_LEN - 1] = 0;
        }
        if (!lib.nextId) lib.nextId = 1;
    }
    memset(&plan, 0, sizeof(plan));
    if (storage::load(KEY_PLAN, &plan, sizeof(plan)) && plan.count > FOOD_PLAN_MAX) plan.count = FOOD_PLAN_MAX;
    memset(&lg, 0, sizeof(lg));
    if (storage::load(KEY_LOG, &lg, sizeof(lg)) && lg.count > FOOD_LOG_MAX) lg.count = FOOD_LOG_MAX;
    rollover();
}

void update()
{
    static uint32_t last = 0;
    uint32_t now = (uint32_t)clk::now();
    if (now == last) return;
    last = now;
    rollover();
}

// ---- library -------------------------------------------------------------------
int count() { return lib.count; }

const Food& at(int i)
{
    static Food empty = {};
    return i >= 0 && i < lib.count ? lib.items[i] : empty;
}

int indexOf(uint16_t id)
{
    for (int i = 0; i < lib.count; i++)
        if (lib.items[i].id == id) return i;
    return -1;
}

const Food* byId(uint16_t id)
{
    int i = indexOf(id);
    return i < 0 ? nullptr : &lib.items[i];
}

int save(uint16_t id, const char* name, const char* unit, int kcal, int p10, int c10, int f10)
{
    char nm[FOOD_NAME_LEN], un[FOOD_UNIT_LEN];
    txt::cleanName(nm, sizeof(nm), name ? name : "");
    txt::cleanName(un, sizeof(un), unit ? unit : "");
    if (!nm[0]) return -1;
    if (!un[0]) snprintf(un, sizeof(un), "serving");
    int i = id ? indexOf(id) : -1;
    if (i < 0) {
        if (lib.count >= FOOD_MAX) return -1;
        i = lib.count++;
        memset(&lib.items[i], 0, sizeof(Food));
        lib.items[i].id = lib.nextId++;
        if (!lib.nextId) lib.nextId = 1;
    }
    Food& f = lib.items[i];
    memcpy(f.name, nm, sizeof(nm));
    memcpy(f.unit, un, sizeof(un));
    auto c16 = [](int v) { return (uint16_t)(v < 0 ? 0 : (v > 65535 ? 65535 : v)); };
    f.kcal = c16(kcal);
    f.p10 = c16(p10);
    f.c10 = c16(c10);
    f.f10 = c16(f10);
    saveLib();
    return i;
}

bool remove(uint16_t id)
{
    int i = indexOf(id);
    if (i < 0) return false;
    memmove(&lib.items[i], &lib.items[i + 1], (lib.count - i - 1) * sizeof(Food));
    lib.count--;
    for (int p = plan.count - 1; p >= 0; p--)
        if (plan.items[p].food == id) planRemove(p);
    saveLib();
    return true;
}

bool move(int i, int dir)
{
    int j = i + dir;
    if (i < 0 || i >= lib.count || j < 0 || j >= lib.count) return false;
    Food t = lib.items[i];
    lib.items[i] = lib.items[j];
    lib.items[j] = t;
    saveLib();
    return true;
}

// ---- plan --------------------------------------------------------------------------
int planCount() { return plan.count; }

const FoodPlanItem& planAt(int i)
{
    static FoodPlanItem empty = {};
    return i >= 0 && i < plan.count ? plan.items[i] : empty;
}

bool planAdd(uint16_t id, int q, int meal)
{
    if (plan.count >= FOOD_PLAN_MAX || !byId(id)) return false;
    // keep the plan in meal order
    uint8_t m = (uint8_t)(meal < 0 ? 0 : (meal > 3 ? 3 : meal));
    int at = plan.count;
    while (at > 0 && plan.items[at - 1].meal > m) at--;
    memmove(&plan.items[at + 1], &plan.items[at], (plan.count - at) * sizeof(FoodPlanItem));
    plan.items[at] = {id, (uint8_t)clampQ(q), m};
    plan.count++;
    for (int k = 0; k < lg.count; k++)
        if (lg.items[k].plan >= at) lg.items[k].plan++;
    savePlan();
    saveLog();
    return true;
}

bool planRemove(int i)
{
    if (i < 0 || i >= plan.count) return false;
    memmove(&plan.items[i], &plan.items[i + 1], (plan.count - i - 1) * sizeof(FoodPlanItem));
    plan.count--;
    for (int k = 0; k < lg.count; k++) {
        if (lg.items[k].plan == i) lg.items[k].plan = -1;
        else if (lg.items[k].plan > i) lg.items[k].plan--;
    }
    savePlan();
    saveLog();
    return true;
}

bool planSetQty(int i, int q)
{
    if (i < 0 || i >= plan.count) return false;
    plan.items[i].q = (uint8_t)clampQ(q);
    savePlan();
    return true;
}

bool planEaten(int i)
{
    for (int k = 0; k < lg.count; k++)
        if (lg.items[k].plan == i) return true;
    return false;
}

bool eatPlan(int i, bool eaten)
{
    if (i < 0 || i >= plan.count) return false;
    if (eaten == planEaten(i)) return true;
    if (eaten) return log(plan.items[i].food, plan.items[i].q, i);
    for (int k = 0; k < lg.count; k++)
        if (lg.items[k].plan == i) return unlog(k);
    return false;
}

// ---- log ------------------------------------------------------------------------
int logCount() { return lg.count; }

const FoodLogItem& logAt(int i)
{
    static FoodLogItem empty = {};
    return i >= 0 && i < lg.count ? lg.items[i] : empty;
}

bool log(uint16_t id, int q, int planIdx)
{
    rollover();
    if (lg.count >= FOOD_LOG_MAX || !byId(id)) return false;
    FoodLogItem& e = lg.items[lg.count];
    memset(&e, 0, sizeof(e));
    e.food = id;
    e.q = (uint8_t)clampQ(q);
    e.plan = (int8_t)(planIdx >= 0 && planIdx < plan.count ? planIdx : -1);
    e.minute = (uint16_t)minuteNow();
    snapshot(e);
    lg.count++;
    saveLog();
    return true;
}

bool unlog(int i)
{
    if (i < 0 || i >= lg.count) return false;
    memmove(&lg.items[i], &lg.items[i + 1], (lg.count - i - 1) * sizeof(FoodLogItem));
    lg.count--;
    saveLog();
    return true;
}

bool setLogQty(int i, int q)
{
    if (i < 0 || i >= lg.count) return false;
    FoodLogItem& e = lg.items[i];
    int nq = clampQ(q);
    if (byId(e.food)) {
        e.q = (uint8_t)nq;
        snapshot(e);
    } else if (e.q) {                                     // food deleted: scale the snapshot
        e.kcal = (uint16_t)(e.kcal * nq / e.q);
        e.p10 = (uint16_t)(e.p10 * nq / e.q);
        e.c10 = (uint16_t)(e.c10 * nq / e.q);
        e.f10 = (uint16_t)(e.f10 * nq / e.q);
        e.q = (uint8_t)nq;
    }
    saveLog();
    return true;
}

// ---- numbers ----------------------------------------------------------------------
Nutrients of(const Food& f, int q)
{
    Nutrients n;
    n.kcal = ((int32_t)f.kcal * q + 2) / 4;
    n.p10 = ((int32_t)f.p10 * q + 2) / 4;
    n.c10 = ((int32_t)f.c10 * q + 2) / 4;
    n.f10 = ((int32_t)f.f10 * q + 2) / 4;
    return n;
}

Nutrients today() { return logTotal(); }

Nutrients planned()
{
    Nutrients n = {0, 0, 0, 0};
    for (int i = 0; i < plan.count; i++) {
        const Food* f = byId(plan.items[i].food);
        if (!f) continue;
        Nutrients a = of(*f, plan.items[i].q);
        n.kcal += a.kcal; n.p10 += a.p10; n.c10 += a.c10; n.f10 += a.f10;
    }
    return n;
}

Nutrients day(int daysAgo)
{
    if (daysAgo <= 0) return logTotal();
    Nutrients n = {0, 0, 0, 0};
    int32_t want = clk::today() - daysAgo;
    for (int i = 0; i < FOOD_HIST_DAYS; i++)
        if (lg.hist[i].day && lg.hist[i].day == want) {
            n.kcal = lg.hist[i].kcal; n.p10 = lg.hist[i].p10; n.c10 = lg.hist[i].c10; n.f10 = lg.hist[i].f10;
        }
    return n;
}

int kcalOn(int daysAgo) { return (int)day(daysAgo).kcal; }

FoodTargets& targets() { return lib.targets; }
void saveTargets() { saveLib(); }

void qtyText(char* out, size_t n, int q)
{
    int whole = q / 4, frac = q % 4;
    if (!frac) snprintf(out, n, "%d", whole);
    else if (frac == 2) snprintf(out, n, "%d.5", whole);
    else snprintf(out, n, "%d.%s", whole, frac == 1 ? "25" : "75");
}

void amountText(char* out, size_t n, int q, const Food& f)
{
    char a[12];
    qtyText(a, sizeof(a), q);
    snprintf(out, n, "%s %s", a, f.unit);
}

}  // namespace food
