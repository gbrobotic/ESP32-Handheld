#include "alarms.h"
#include "storage.h"
#include "events.h"
#include "settings.h"
#include "timekeeper.h"
#include <Arduino.h>
#include <string.h>
#include <stdio.h>

namespace {
const char* KEY = "alarms1";
const uint32_t RING_TIMEOUT_MS = 2UL * 60UL * 1000UL;   // auto-snooze after 2 minutes
const uint8_t  MAX_AUTO_SNOOZE = 3;

struct Blob { Alarm items[MAX_ALARMS]; } blob;

int32_t  lastFired[MAX_ALARMS];
time_t   lastCheck    = 0;
bool     isRinging    = false;
int      ringIdx      = -1;
uint32_t ringStarted  = 0;
bool     snoozeActive = false;
int      snoozeIdx    = -1;
time_t   snoozeAt     = 0;
uint8_t  autoSnoozes  = 0;

bool valid(int i) { return i >= 0 && i < MAX_ALARMS; }

void persist()
{
    storage::save(KEY, &blob, sizeof(blob));
    events::changed();
}

void startRinging(int i)
{
    isRinging = true;
    ringIdx = i;
    ringStarted = millis();
    events::changed();
}
}  // namespace

namespace alarms {

void begin()
{
    memset(&blob, 0, sizeof(blob));
    const uint8_t defH[] = {7, 9, 13, 18, 22};
    for (int i = 0; i < MAX_ALARMS; i++) {
        blob.items[i].hour = defH[i % 5];
        blob.items[i].minute = 0;
        blob.items[i].days = DAYS_DAILY;
        blob.items[i].enabled = 0;
        lastFired[i] = 0;
    }
    if (storage::load(KEY, &blob, sizeof(blob))) {
        for (auto& a : blob.items) {
            a.label[LABEL_LEN - 1] = 0;
            if (a.hour > 23) a.hour = 0;
            if (a.minute > 59) a.minute = 0;
            a.days &= 0x7F;
        }
    }
}

int count() { return MAX_ALARMS; }

const Alarm& at(int i)
{
    static Alarm empty = {};
    return valid(i) ? blob.items[i] : empty;
}

int enabledCount()
{
    int n = 0;
    for (auto& a : blob.items) n += a.enabled ? 1 : 0;
    return n;
}

bool set(int i, int h, int m, uint8_t days, bool en, const char* label)
{
    if (!valid(i)) return false;
    Alarm& a = blob.items[i];
    uint8_t nh = (uint8_t)((h % 24 + 24) % 24);
    uint8_t nm = (uint8_t)((m % 60 + 60) % 60);
    if (nh != a.hour || nm != a.minute) lastFired[i] = 0;   // new time may ring again today
    a.hour = nh;
    a.minute = nm;
    a.days = days & 0x7F;
    a.enabled = en ? 1 : 0;
    if (label) {
        strncpy(a.label, label, LABEL_LEN - 1);
        a.label[LABEL_LEN - 1] = 0;
    }
    persist();
    return true;
}

bool setEnabled(int i, bool en)
{
    if (!valid(i)) return false;
    blob.items[i].enabled = en ? 1 : 0;
    if (!en && snoozeActive && snoozeIdx == i) snoozeActive = false;
    persist();
    return true;
}

bool setTime(int i, int h, int m)
{
    if (!valid(i)) return false;
    const Alarm& a = blob.items[i];
    return set(i, h, m, a.days, a.enabled, nullptr);
}

bool setDays(int i, uint8_t d)
{
    if (!valid(i)) return false;
    blob.items[i].days = d & 0x7F;
    persist();
    return true;
}

bool setLabel(int i, const char* label)
{
    if (!valid(i) || !label) return false;
    strncpy(blob.items[i].label, label, LABEL_LEN - 1);
    blob.items[i].label[LABEL_LEN - 1] = 0;
    persist();
    return true;
}

void update()
{
    if (isRinging && millis() - ringStarted > RING_TIMEOUT_MS) {
        if (autoSnoozes < MAX_AUTO_SNOOZE) { autoSnoozes++; snooze(); }
        else dismiss();
    }

    if (!clk::valid()) return;
    time_t now = clk::now();
    if (now == lastCheck) return;
    lastCheck = now;

    if (snoozeActive && now >= snoozeAt && !isRinging) {
        snoozeActive = false;
        startRinging(snoozeIdx);
    }

    struct tm t;
    localtime_r(&now, &t);
    int32_t today = clk::dayNumber(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);

    for (int i = 0; i < MAX_ALARMS; i++) {
        Alarm& a = blob.items[i];
        if (!a.enabled || lastFired[i] == today) continue;
        if (a.hour != t.tm_hour || a.minute != t.tm_min) continue;
        if (a.days != DAYS_ONCE && !(a.days & (1 << t.tm_wday))) continue;
        lastFired[i] = today;
        if (a.days == DAYS_ONCE) {
            a.enabled = 0;
            persist();
        }
        autoSnoozes = 0;
        startRinging(i);
    }
}

bool ringing() { return isRinging; }
int ringingIndex() { return ringIdx; }
uint32_t ringingForMs() { return isRinging ? millis() - ringStarted : 0; }

void dismiss()
{
    isRinging = false;
    snoozeActive = false;
    autoSnoozes = 0;
    events::changed();
}

void snooze()
{
    if (!isRinging) return;
    isRinging = false;
    snoozeActive = true;
    snoozeIdx = ringIdx;
    uint8_t m = settings.snoozeMin ? settings.snoozeMin : 5;
    snoozeAt = clk::now() + (time_t)m * 60;
    events::changed();
}

bool snoozed() { return snoozeActive; }
time_t snoozeUntil() { return snoozeAt; }

bool next(int& index, time_t& when)
{
    index = -1;
    when = 0;
    struct tm base;
    if (!clk::local(base)) return false;
    time_t now = clk::now();
    for (int i = 0; i < MAX_ALARMS; i++) {
        const Alarm& a = blob.items[i];
        if (!a.enabled) continue;
        for (int d = 0; d < 8; d++) {
            int wd = (base.tm_wday + d) % 7;
            if (a.days != DAYS_ONCE && !(a.days & (1 << wd))) continue;
            struct tm c = base;
            c.tm_mday += d;
            c.tm_hour = a.hour;
            c.tm_min = a.minute;
            c.tm_sec = 0;
            c.tm_isdst = -1;
            time_t ts = mktime(&c);
            if (ts <= now) continue;
            if (index < 0 || ts < when) { index = i; when = ts; }
            break;
        }
    }
    return index >= 0;
}

const char* daysText(uint8_t days, char* buf, size_t n)
{
    days &= 0x7F;
    if (days == DAYS_ONCE)     { snprintf(buf, n, "Once"); return buf; }
    if (days == DAYS_DAILY)    { snprintf(buf, n, "Every day"); return buf; }
    if (days == DAYS_WEEKDAYS) { snprintf(buf, n, "Weekdays"); return buf; }
    if (days == DAYS_WEEKENDS) { snprintf(buf, n, "Weekends"); return buf; }
    static const char* const L[] = {"Su", "Mo", "Tu", "We", "Th", "Fr", "Sa"};
    size_t p = 0;
    buf[0] = 0;
    // Monday first reads more naturally
    for (int k = 1; k <= 7 && p + 4 < n; k++) {
        int d = k % 7;
        if (days & (1 << d)) {
            if (p) buf[p++] = ' ';
            buf[p++] = L[d][0];
            buf[p++] = L[d][1];
        }
    }
    buf[p] = 0;
    return buf;
}

}  // namespace alarms
