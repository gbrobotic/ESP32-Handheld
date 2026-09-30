#include "habits.h"
#include "storage.h"
#include "events.h"
#include "timekeeper.h"
#include <string.h>

namespace {
const char* KEY = "habits1";
const int32_t NEVER = -100000;

struct Blob {
    uint8_t  count;
    uint16_t nextId;
    Habit    items[MAX_HABITS];
} blob;

void persist()
{
    storage::save(KEY, &blob, sizeof(blob));
    events::changed();
}

bool valid(int i) { return i >= 0 && i < blob.count; }

void copyName(char* dst, const char* src)
{
    while (*src == ' ') src++;
    strncpy(dst, src, NAME_LEN - 1);
    dst[NAME_LEN - 1] = 0;
    for (int i = (int)strlen(dst) - 1; i >= 0 && dst[i] == ' '; i--) dst[i] = 0;
}

// Shift the history window so that bit 0 means "today".
void normalize(Habit& h, int32_t today)
{
    if (today == 0) return;                       // clock not set yet
    if (h.histDay == NEVER || h.histDay > today) {
        h.history = 0;
        h.histDay = today;
        return;
    }
    int32_t shift = today - h.histDay;
    h.history = shift >= 32 ? 0 : (h.history << shift);
    h.histDay = today;
}
}  // namespace

namespace habits {

void begin()
{
    memset(&blob, 0, sizeof(blob));
    blob.nextId = 1;
    if (storage::load(KEY, &blob, sizeof(blob))) {
        if (blob.count > MAX_HABITS) blob.count = MAX_HABITS;
        for (int i = 0; i < blob.count; i++) blob.items[i].name[NAME_LEN - 1] = 0;
        if (blob.nextId == 0) blob.nextId = 1;
    }
}

int count() { return blob.count; }

const Habit& at(int i)
{
    static Habit empty = {};
    return valid(i) ? blob.items[i] : empty;
}

int indexOf(uint16_t id)
{
    for (int i = 0; i < blob.count; i++)
        if (blob.items[i].id == id) return i;
    return -1;
}

int add(const char* name)
{
    if (!name || blob.count >= MAX_HABITS) return -1;
    Habit& h = blob.items[blob.count];
    memset(&h, 0, sizeof(h));
    copyName(h.name, name);
    if (!h.name[0]) return -1;
    h.id = blob.nextId++;
    if (blob.nextId == 0) blob.nextId = 1;
    h.lastDone = NEVER;
    h.histDay = NEVER;
    blob.count++;
    persist();
    return blob.count - 1;
}

bool rename(int i, const char* name)
{
    if (!valid(i) || !name) return false;
    char tmp[NAME_LEN];
    copyName(tmp, name);
    if (!tmp[0]) return false;
    memcpy(blob.items[i].name, tmp, NAME_LEN);
    persist();
    return true;
}

bool remove(int i)
{
    if (!valid(i)) return false;
    for (int k = i; k < blob.count - 1; k++) blob.items[k] = blob.items[k + 1];
    blob.count--;
    memset(&blob.items[blob.count], 0, sizeof(Habit));
    persist();
    return true;
}

bool move(int i, int delta)
{
    int j = i + delta;
    if (!valid(i) || !valid(j)) return false;
    Habit tmp = blob.items[i];
    blob.items[i] = blob.items[j];
    blob.items[j] = tmp;
    persist();
    return true;
}

bool doneOn(int i, int daysAgo)
{
    if (!valid(i) || daysAgo < 0 || daysAgo > 31) return false;
    const Habit& h = blob.items[i];
    int32_t today = clk::today();
    if (h.histDay == NEVER || today == 0) return false;
    int32_t bitDay = today - daysAgo;          // the day we ask about
    int32_t k = h.histDay - bitDay;            // bit index in the stored window
    if (k < 0 || k > 31) return false;
    return (h.history >> k) & 1u;
}

bool doneToday(int i) { return doneOn(i, 0); }

bool setToday(int i, bool done)
{
    if (!valid(i)) return false;
    int32_t today = clk::today();
    if (today == 0) {
        events::post(EV_TOAST, "Set the clock first");
        return false;
    }
    Habit& h = blob.items[i];
    normalize(h, today);
    bool was = h.history & 1u;
    if (was == done) return true;

    if (done) {
        h.history |= 1u;
        if (h.lastDone == today - 1) h.streak++;
        else                         h.streak = 1;
        h.lastDone = today;
        if (h.streak > h.best) h.best = h.streak;
    } else {
        h.history &= ~1u;
        bool yesterday = (h.history >> 1) & 1u;
        if (yesterday) {
            h.streak = h.streak > 0 ? h.streak - 1 : 0;
            h.lastDone = today - 1;
        } else {
            h.streak = 0;
            h.lastDone = NEVER;
            for (int k = 2; k < 32; k++)
                if ((h.history >> k) & 1u) { h.lastDone = today - k; break; }
        }
    }
    persist();
    return true;
}

bool toggleToday(int i) { return valid(i) && setToday(i, !doneToday(i)); }

int doneTodayCount()
{
    int n = 0;
    for (int i = 0; i < blob.count; i++) n += doneToday(i) ? 1 : 0;
    return n;
}

int currentStreak(int i)
{
    if (!valid(i)) return 0;
    const Habit& h = blob.items[i];
    int32_t today = clk::today();
    if (today == 0) return h.streak;
    return (h.lastDone >= today - 1) ? h.streak : 0;
}

int doneCountOn(int daysAgo)
{
    int n = 0;
    for (int i = 0; i < blob.count; i++) n += doneOn(i, daysAgo) ? 1 : 0;
    return n;
}

int bestStreak()
{
    int b = 0;
    for (int i = 0; i < blob.count; i++) {
        int s = currentStreak(i);
        if (s > b) b = s;
    }
    return b;
}

}  // namespace habits
