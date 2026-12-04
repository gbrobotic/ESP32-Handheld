#pragma once
// Food log (v4.1): a library of foods with nutrition per unit (added from the
// web app), a daily plan ("what I mean to eat"), today's log and 7 days of
// totals. Quantities are in quarter units (q = 4 means 1 roti / 1 cup / ...).
#include <stdint.h>
#include <stddef.h>

constexpr int FOOD_MAX       = 48;
constexpr int FOOD_NAME_LEN  = 24;      // incl. terminator
constexpr int FOOD_UNIT_LEN  = 12;
constexpr int FOOD_PLAN_MAX  = 20;
constexpr int FOOD_LOG_MAX   = 40;
constexpr int FOOD_HIST_DAYS = 7;

struct Food {
    uint16_t id;
    char     name[FOOD_NAME_LEN];
    char     unit[FOOD_UNIT_LEN];      // "roti", "cup", "100 g", "piece"
    uint16_t kcal;                     // per unit
    uint16_t p10, c10, f10;            // protein / carbs / fat per unit, 0.1 g
};

struct FoodPlanItem {
    uint16_t food;                     // Food::id
    uint8_t  q;                        // quarter units
    uint8_t  meal;                     // 0 breakfast, 1 lunch, 2 snack, 3 dinner
};

struct FoodLogItem {
    uint16_t food;
    uint8_t  q;
    int8_t   plan;                     // plan index it ticks off, -1 = extra
    uint16_t minute;                   // minute of the day it was eaten
    uint16_t kcal, p10, c10, f10;      // snapshot for this amount (survives library edits)
};

struct Nutrients {
    int32_t kcal;
    int32_t p10, c10, f10;
};

struct FoodTargets {
    uint16_t kcal;
    uint16_t p, c, f;                  // grams
};

namespace food {

extern const char* const MEAL_NAMES[4];

void begin();
void update();                         // rolls the day over at midnight

// library
int  count();
const Food& at(int i);
int  indexOf(uint16_t id);
const Food* byId(uint16_t id);
int  save(uint16_t id, const char* name, const char* unit, int kcal, int p10, int c10, int f10);   // id 0 = new; returns index or -1
bool remove(uint16_t id);
bool move(int i, int dir);

// plan
int  planCount();
const FoodPlanItem& planAt(int i);
bool planAdd(uint16_t food, int q, int meal);
bool planRemove(int i);
bool planSetQty(int i, int q);
bool planEaten(int i);                 // logged today
bool eatPlan(int i, bool eaten);       // tick / untick (logs the planned amount)

// today's log
int  logCount();
const FoodLogItem& logAt(int i);
bool log(uint16_t food, int q, int plan = -1);
bool unlog(int i);
bool setLogQty(int i, int q);

// numbers
Nutrients of(const Food& f, int q);
Nutrients today();
Nutrients planned();
Nutrients day(int daysAgo);            // 0 = today (from the log), 1..7 history
int  kcalOn(int daysAgo);
FoodTargets& targets();
void saveTargets();

void qtyText(char* out, size_t n, int q);          // "1", "1.5", "0.25"
void amountText(char* out, size_t n, int q, const Food& f);   // "1.5 roti"

}  // namespace food
