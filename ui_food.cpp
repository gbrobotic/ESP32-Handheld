// Food (v4.1): today's plan and log, add from the library, amounts.
//   Food      ◀ ▶ move   ● eat / add   hold ▶ options   hold ◀ back
//   Add food  ◀ ▶ move   ● choose
//   Amount    ◀ ▶ less / more (hold to repeat)   ● save
// Also the Food and Battery cards for the home deck.
#include "ui.h"
#include "widgets.h"
#include "food.h"
#include "power.h"
#include "net.h"
#include "settings.h"
#include "buzzer.h"
#include "timekeeper.h"
#include "config.h"
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

void kcalText(char* out, size_t n, int32_t kcal) { snprintf(out, n, "%ld kcal", (long)kcal); }

// "42/60 g" from tenths of a gram
void gramsText(char* out, size_t n, int32_t g10, int target)
{
    if (target > 0) snprintf(out, n, "%ld/%d g", (long)((g10 + 5) / 10), target);
    else snprintf(out, n, "%ld g", (long)((g10 + 5) / 10));
}

void macroRow(Gfx& g, int cy, const char* label, int32_t g10, int target, uint16_t col)
{
    w::label(g, label, PAD, cy, TEXT3, LEFT, 1);
    char v[20];
    gramsText(v, sizeof(v), g10, target);
    w::text(g, v, W - PAD, cy, F_SMALL, TEXT2, RIGHT);
    float p = target > 0 ? (float)g10 / (target * 10.0f) : 0;
    w::bar(g, PAD + 62, cy - 2, 92, 4, p, p > 1.05f ? AMBER : col);
}

void webHint(Gfx& g, int cy)
{
    char url[40];
    snprintf(url, sizeof(url), "%s.local", net::hostname());
    w::text(g, "Add foods in the web app", W / 2, cy, F_BODY, TEXT3, CENTER);
    w::text(g, url, W / 2, cy + 22, F_BODY, TEXT2, CENTER);
}

// ===========================================================================
//  Amount editor (shared)
// ===========================================================================
enum QtyMode : uint8_t { Q_LOG_NEW, Q_LOG_EDIT, Q_PLAN_EAT_AS, Q_PLAN_EDIT };
QtyMode  qMode = Q_LOG_NEW;
uint16_t qFood = 0;
int      qIndex = -1;
int      qVal = 4;

int stepUp(int q)   { return q < 4 ? q + 1 : q + 2; }       // 0.25 steps below 1, then 0.5
int stepDown(int q) { return q <= 4 ? (q > 1 ? q - 1 : 1) : q - 2; }

void openQty(QtyMode m, uint16_t foodId, int index, int q);

// ===========================================================================
//  Food (plan + log)
// ===========================================================================
enum RowKind : uint8_t { R_ADD, R_PLAN, R_EXTRA };
struct Row { RowKind kind; int index; };

int foodSel = 0, foodFirst = 0;
Row rowsBuf[1 + FOOD_PLAN_MAX + FOOD_LOG_MAX];
int rowCount = 0;

void buildRows()
{
    rowCount = 0;
    rowsBuf[rowCount++] = {R_ADD, -1};
    for (int i = 0; i < food::planCount(); i++) rowsBuf[rowCount++] = {R_PLAN, i};
    for (int i = 0; i < food::logCount(); i++)
        if (food::logAt(i).plan < 0) rowsBuf[rowCount++] = {R_EXTRA, i};
    if (foodSel >= rowCount) foodSel = rowCount - 1;
    if (foodSel < 0) foodSel = 0;
}

const char* const PLAN_MENU[]  = {"Ate a different amount", "Change planned amount", "Remove from plan"};
const char* const EXTRA_MENU[] = {"Change amount", "Delete"};
int menuIndex = -1;

void onPlanMenu(int c)
{
    const FoodPlanItem& p = food::planAt(menuIndex);
    if (c == 0) openQty(Q_PLAN_EAT_AS, p.food, menuIndex, p.q);
    if (c == 1) openQty(Q_PLAN_EDIT, p.food, menuIndex, p.q);
    if (c == 2 && food::planRemove(menuIndex)) ui::toast("Removed from plan");
}

void onExtraDelete(int yes)
{
    if (yes && food::unlog(menuIndex)) ui::toast("Deleted");
}

void onExtraMenu(int c)
{
    const FoodLogItem& e = food::logAt(menuIndex);
    if (c == 0) openQty(Q_LOG_EDIT, e.food, menuIndex, e.q);
    if (c == 1) {
        const Food* f = food::byId(e.food);
        ui::confirm("Delete entry?", f ? f->name : "This food", onExtraDelete);
    }
}

class FoodScreen : public Screen
{
    static constexpr int ROW_H = 44, VISIBLE = 5;

    void keepVisible()
    {
        if (foodSel < foodFirst) foodFirst = foodSel;
        if (foodSel >= foodFirst + VISIBLE) foodFirst = foodSel - VISIBLE + 1;
        if (foodFirst > rowCount - VISIBLE) foodFirst = rowCount - VISIBLE;
        if (foodFirst < 0) foodFirst = 0;
    }

public:
    bool allowTalk() override { return false; }
    void enter() override { buildRows(); }

    bool key(const KeyEvent& e) override
    {
        buildRows();
        if (e.is(KEY_PREV)) { if (foodSel > 0) foodSel--; else ui::edgeHint(); return true; }
        if (e.is(KEY_NEXT)) { if (foodSel < rowCount - 1) foodSel++; return true; }
        const Row& r = rowsBuf[foodSel];
        if (e.is(KEY_SELECT)) {
            if (r.kind == R_ADD) {
                if (food::count()) ui::open(SCR_FOOD_PICK);
                else ui::toast("Add foods in the web app first");
            } else if (r.kind == R_PLAN) {
                bool now = !food::planEaten(r.index);
                food::eatPlan(r.index, now);
                if (now) buzzer::play(buzzer::SUCCESS);
            } else {
                menuIndex = r.index;
                const Food* f = food::byId(food::logAt(r.index).food);
                ui::menu(f ? f->name : "Entry", EXTRA_MENU, 2, onExtraMenu);
            }
            return true;
        }
        if (e.is(KEY_NEXT, LONG_PRESS)) {
            menuIndex = r.index;
            if (r.kind == R_PLAN) {
                const Food* f = food::byId(food::planAt(r.index).food);
                ui::menu(f ? f->name : "Plan", PLAN_MENU, 3, onPlanMenu);
            } else if (r.kind == R_EXTRA) {
                const Food* f = food::byId(food::logAt(r.index).food);
                ui::menu(f ? f->name : "Entry", EXTRA_MENU, 2, onExtraMenu);
            }
            return true;
        }
        return false;
    }

    void draw(Gfx& g) override
    {
        buildRows();
        Nutrients t = food::today();
        char right[24];
        snprintf(right, sizeof(right), "%ld / %u KCAL", (long)t.kcal, food::targets().kcal);
        w::header(g, "Food", right);
        if (!food::count() && rowCount == 1) {
            w::arc(g, W / 2, 118, 30, 1.0f, 0, 360, LINE);
            w::icon(g, ICON_CHECK, W / 2, 118, 22, TEXT2);
            w::text(g, "No foods yet", W / 2, 176, F_GREET, TEXT, CENTER);
            webHint(g, 210);
            w::softkeys(g, "Back", nullptr, nullptr);
            return;
        }
        keepVisible();
        for (int row = 0; row < VISIBLE && foodFirst + row < rowCount; row++) {
            int i = foodFirst + row;
            const Row& r = rowsBuf[i];
            int y = TOP + row * ROW_H, cy = y + ROW_H / 2;
            bool s = i == foodSel;
            uint16_t bg = s ? SURF : BG;
            if (s) w::selection(g, y, ROW_H - 1);
            if (r.kind == R_ADD) {
                g.fillSmoothCircle(PAD + 9, cy, 9, accent());
                g.fillRect(PAD + 5, cy - 1, 9, 2, bg);
                g.fillRect(PAD + 8, cy - 4, 2, 9, bg);
                w::text(g, "Add food", PAD + 30, cy, F_BODYB, TEXT);
                char b[24];
                snprintf(b, sizeof(b), "%d IN LIBRARY", food::count());
                w::label(g, b, W - PAD, cy, TEXT3, RIGHT, 1);
                continue;
            }
            uint16_t foodId;
            int q;
            bool done;
            char meta[48], amt[24], kc[16];
            if (r.kind == R_PLAN) {
                const FoodPlanItem& p = food::planAt(r.index);
                foodId = p.food;
                q = p.q;
                done = food::planEaten(r.index);
                const Food* f = food::byId(foodId);
                if (f) food::amountText(amt, sizeof(amt), q, *f); else snprintf(amt, sizeof(amt), "-");
                kcalText(kc, sizeof(kc), f ? food::of(*f, q).kcal : 0);
                snprintf(meta, sizeof(meta), "%s \xC2\xB7 %s \xC2\xB7 %s", food::MEAL_NAMES[p.meal & 3], amt, kc);
                w::checkCircle(g, PAD + 9, cy, 9, done, bg);
            } else {
                const FoodLogItem& e = food::logAt(r.index);
                foodId = e.food;
                done = true;
                const Food* f = food::byId(foodId);
                if (f) food::amountText(amt, sizeof(amt), e.q, *f); else food::qtyText(amt, sizeof(amt), e.q);
                char tm[10];
                w::clockText(tm, sizeof(tm), e.minute / 60, e.minute % 60);
                snprintf(meta, sizeof(meta), "Extra \xC2\xB7 %s \xC2\xB7 %u kcal \xC2\xB7 %s", amt, e.kcal, tm);
                g.fillSmoothCircle(PAD + 9, cy, 4, MARK);
            }
            const Food* f = food::byId(foodId);
            w::text(g, f ? f->name : "(deleted food)", PAD + 30, cy - 9, F_BODY, done && r.kind == R_PLAN ? TEXT3 : TEXT, LEFT, W - 2 * PAD - 34);
            w::text(g, meta, PAD + 30, cy + 10, F_SMALL, TEXT3, LEFT, W - 2 * PAD - 34);
        }
        w::scrollbar(g, W - 4, TOP + 2, VISIBLE * ROW_H - 4, foodFirst, VISIBLE, rowCount);
        const Row& r = rowsBuf[foodSel];
        const char* c = r.kind == R_ADD ? "Add" : r.kind == R_PLAN ? (food::planEaten(r.index) ? "Undo" : "Ate it") : "Edit";
        w::softkeys(g, "Back", c, r.kind == R_ADD ? nullptr : "More");
    }
} foodScreen;

// ===========================================================================
//  Add food: pick from the library
// ===========================================================================
int pickSel = 0, pickFirst = 0;

class FoodPickScreen : public Screen
{
    static constexpr int ROW_H = 40, VISIBLE = 5;

public:
    Screen* parent() override { return &SCR_FOOD; }
    bool allowTalk() override { return false; }

    bool key(const KeyEvent& e) override
    {
        int n = food::count();
        if (!n) return false;
        if (e.is(KEY_PREV)) { if (pickSel > 0) pickSel--; else ui::edgeHint(); return true; }
        if (e.is(KEY_NEXT)) { if (pickSel < n - 1) pickSel++; return true; }
        if (e.is(KEY_SELECT)) { openQty(Q_LOG_NEW, food::at(pickSel).id, -1, 4); return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        int n = food::count();
        char right[16];
        snprintf(right, sizeof(right), "%d FOODS", n);
        w::header(g, "Add food", right);
        if (!n) { webHint(g, 160); w::softkeys(g, "Back", nullptr, nullptr); return; }
        if (pickSel >= n) pickSel = n - 1;
        if (pickSel < pickFirst) pickFirst = pickSel;
        if (pickSel >= pickFirst + VISIBLE) pickFirst = pickSel - VISIBLE + 1;
        for (int row = 0; row < VISIBLE && pickFirst + row < n; row++) {
            int i = pickFirst + row;
            const Food& f = food::at(i);
            int y = TOP + row * ROW_H, cy = y + ROW_H / 2;
            if (i == pickSel) w::selection(g, y, ROW_H - 1);
            w::text(g, f.name, PAD, cy - 8, F_BODY, TEXT, LEFT, W - 2 * PAD - 70);
            char per[32];
            snprintf(per, sizeof(per), "per %s", f.unit);
            w::text(g, per, PAD, cy + 10, F_SMALL, TEXT3, LEFT, W - 2 * PAD - 70);
            char kc[16];
            snprintf(kc, sizeof(kc), "%u", f.kcal);
            w::num(g, kc, W - PAD - 30, cy + 5, F_NUM, TEXT2, RIGHT, false);
            w::label(g, "KCAL", W - PAD, cy, TEXT3, RIGHT, 1);
        }
        w::scrollbar(g, W - 4, TOP + 2, VISIBLE * ROW_H - 4, pickFirst, VISIBLE, n);
        w::softkeys(g, "Back", "Choose", nullptr);
    }
} foodPickScreen;

// ===========================================================================
//  Amount
// ===========================================================================
class FoodQtyScreen : public Screen
{
public:
    Screen* parent() override { return &SCR_FOOD; }
    bool arrowRepeat() override { return true; }
    bool allowTalk() override { return false; }

    bool key(const KeyEvent& e) override
    {
        if (e.step(KEY_PREV)) { qVal = stepDown(qVal); return true; }
        if (e.step(KEY_NEXT)) { qVal = stepUp(qVal); if (qVal > 255) qVal = 255; return true; }
        if (!e.is(KEY_SELECT)) return false;
        const Food* f = food::byId(qFood);
        bool ok = false;
        switch (qMode) {
            case Q_LOG_NEW:     ok = food::log(qFood, qVal); break;
            case Q_LOG_EDIT:    ok = food::setLogQty(qIndex, qVal); break;
            case Q_PLAN_EAT_AS: food::eatPlan(qIndex, false); ok = food::log(qFood, qVal, qIndex); break;
            case Q_PLAN_EDIT:   ok = food::planSetQty(qIndex, qVal); break;
        }
        if (ok && f) {
            char amt[24], b[56];
            food::amountText(amt, sizeof(amt), qVal, *f);
            if (qMode == Q_PLAN_EDIT) snprintf(b, sizeof(b), "Plan: %s", amt);
            else snprintf(b, sizeof(b), "%s \xC2\xB7 %ld kcal", amt, (long)food::of(*f, qVal).kcal);
            ui::toast(b);
            if (qMode != Q_PLAN_EDIT) buzzer::play(buzzer::SUCCESS);
        } else if (!ok) {
            ui::toast(qMode == Q_LOG_NEW ? "Today's log is full" : "Could not save");
        }
        ui::back();
        return true;
    }

    void draw(Gfx& g) override
    {
        const Food* f = food::byId(qFood);
        static const char* const TITLES[] = {"How much?", "Change amount", "Ate how much?", "Planned amount"};
        w::header(g, TITLES[qMode]);
        if (!f) { w::softkeys(g, "Back", nullptr, nullptr); return; }
        w::text(g, f->name, W / 2, 92, F_BODYB, TEXT, CENTER, W - 2 * PAD);
        char q[12];
        food::qtyText(q, sizeof(q), qVal);
        w::num(g, q, W / 2, 158, F_NUML, accent(), CENTER, false);
        w::label(g, f->unit, W / 2, 178, TEXT2, CENTER, 2);
        w::rich(g, KEY_L "  less          more  " KEY_R, W / 2, 202, F_LABEL, TEXT4, CENTER);
        Nutrients n = food::of(*f, qVal);
        w::rule(g, 218);
        const char* labels[4] = {"KCAL", "PROTEIN", "CARBS", "FAT"};
        char v[4][16];
        snprintf(v[0], sizeof(v[0]), "%ld", (long)n.kcal);
        snprintf(v[1], sizeof(v[1]), "%ld g", (long)((n.p10 + 5) / 10));
        snprintf(v[2], sizeof(v[2]), "%ld g", (long)((n.c10 + 5) / 10));
        snprintf(v[3], sizeof(v[3]), "%ld g", (long)((n.f10 + 5) / 10));
        static const int XS[4] = {PAD, PAD + 46, PAD + 116, PAD + 176};
        for (int i = 0; i < 4; i++) {
            int x = XS[i];
            w::label(g, labels[i], x, 236, TEXT3, LEFT, 1);
            w::text(g, v[i], x, 258, F_BODYB, i == 0 ? TEXT : TEXT2, LEFT);
        }
        w::softkeys(g, "-", qMode == Q_PLAN_EDIT ? "Save" : "Add", "+");
    }
} foodQtyScreen;

void openQty(QtyMode m, uint16_t foodId, int index, int q)
{
    qMode = m;
    qFood = foodId;
    qIndex = index;
    qVal = q > 0 ? q : 4;
    ui::open(SCR_FOOD_QTY);
}

}  // namespace

Screen& SCR_FOOD = foodScreen;
Screen& SCR_FOOD_PICK = foodPickScreen;
Screen& SCR_FOOD_QTY = foodQtyScreen;

// ===========================================================================
//  Cards
// ===========================================================================
namespace cards {

void food(Gfx& g)
{
    const FoodTargets& tg = ::food::targets();
    Nutrients t = ::food::today();
    int eaten = 0;
    for (int i = 0; i < ::food::planCount(); i++) eaten += ::food::planEaten(i) ? 1 : 0;
    char right[20];
    if (::food::planCount()) snprintf(right, sizeof(right), "PLAN %d/%d", eaten, ::food::planCount());
    else right[0] = 0;
    w::header(g, "Food", right);
    if (!::food::count()) {
        w::text(g, "No foods yet", W / 2, 140, F_GREET, TEXT, CENTER);
        webHint(g, 178);
        return;
    }
    const int cx = W / 2, cy = 142, r = 56;
    float p = tg.kcal ? (float)t.kcal / tg.kcal : 0;
    w::ring(g, cx, cy, r, p > 1 ? 1 : p, p > 1.05f ? AMBER : accent());
    char k[12];
    snprintf(k, sizeof(k), "%ld", (long)t.kcal);
    w::num(g, k, cx, cy + theme::capHeight(F_NUM) / 2 - 8, F_NUM, TEXT, CENTER);
    char of[20];
    snprintf(of, sizeof(of), "OF %u KCAL", tg.kcal);
    w::label(g, of, cx, cy + 20, TEXT3, CENTER, 1);
    macroRow(g, 226, "PROTEIN", t.p10, tg.p, accent());
    macroRow(g, 248, "CARBS", t.c10, tg.c, TEXT2);
    macroRow(g, 270, "FAT", t.f10, tg.f, TEXT2);
}

void battery(Gfx& g)
{
    w::header(g, "Battery", power::batteryFitted() ? power::chargeText() : "");
    if (!power::batteryFitted()) {
        w::text(g, "No battery monitor", W / 2, 150, F_GREET, TEXT2, CENTER);
        return;
    }
    int pct = power::batteryPercent();
    power::Charge c = power::chargeState();
    uint16_t col = power::low() ? RED : (c == power::BAT_CHARGING ? accent() : TEXT);
    const int cx = W / 2, cy = 132, r = 50;
    w::ring(g, cx, cy, r, pct / 100.0f, power::low() ? RED : accent());
    char b[16];
    snprintf(b, sizeof(b), "%d", pct);
    int nw = w::numWidth(g, b, F_NUML);
    w::num(g, b, cx - 6, cy + theme::capHeight(F_NUML) / 2 - 2, F_NUML, col, CENTER);
    w::label(g, "%", cx + nw / 2 - 2, cy - 8, TEXT3, LEFT, 0);

    struct RowT { const char* k; char v[32]; };
    RowT rows[4];
    snprintf(rows[0].v, sizeof(rows[0].v), "%.2f V", power::batteryVolts());
    rows[0].k = "VOLTAGE";
    auto left = [](char* out, size_t n, int mins) {
        if (mins < 0) snprintf(out, n, "-");
        else if (mins >= 48 * 60) snprintf(out, n, "~%d days", mins / (24 * 60));
        else snprintf(out, n, "~%dh %02dm", mins / 60, mins % 60);
    };
    rows[1].k = "SCREEN ON";
    left(rows[1].v, sizeof(rows[1].v), power::minutesLeft(true));
    rows[2].k = "SCREEN OFF";
    left(rows[2].v, sizeof(rows[2].v), power::minutesLeft(false));
    rows[3].k = "WI-FI";
    uint32_t on = net::onForSec();
    if (net::radioOn() && on) snprintf(rows[3].v, sizeof(rows[3].v), "On \xC2\xB7 %lu min left", (unsigned long)((on + 59) / 60));
    else snprintf(rows[3].v, sizeof(rows[3].v), "%s%s", net::radioOn() ? "On \xC2\xB7 " : "Off \xC2\xB7 ",
                  cfg::WIFI_MODE_NAMES[cfg::wifiMode()]);
    for (int i = 0; i < 4; i++) {
        int y = 204 + i * 20;
        w::label(g, rows[i].k, PAD, y, TEXT3, LEFT, 1);
        w::text(g, rows[i].v, W - PAD, y, F_SMALL, TEXT2, RIGHT, 130);
    }
    float rate = power::drainPerHour();
    char hint[40];
    if (settings.powerSaver) snprintf(hint, sizeof(hint), "POWER SAVER ON \xC2\xB7 " KEY_C " SETTINGS");
    else if (rate > 0) snprintf(hint, sizeof(hint), "%.1f%%/H MEASURED \xC2\xB7 " KEY_C " SETTINGS", rate);
    else snprintf(hint, sizeof(hint), KEY_C " POWER SETTINGS");
    w::rich(g, hint, W / 2, 284, F_LABEL, settings.powerSaver ? accent() : TEXT3, CENTER);
}

}  // namespace cards
