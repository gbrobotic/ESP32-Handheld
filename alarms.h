#pragma once
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include "config.h"

// days: bit0 = Sunday ... bit6 = Saturday. 0 = ring once (then disables itself)
struct Alarm {
    uint8_t hour;
    uint8_t minute;
    uint8_t days;
    uint8_t enabled;
    char    label[LABEL_LEN];
};

namespace alarms {

constexpr uint8_t DAYS_ONCE     = 0x00;
constexpr uint8_t DAYS_DAILY    = 0x7F;
constexpr uint8_t DAYS_WEEKDAYS = 0x3E;
constexpr uint8_t DAYS_WEEKENDS = 0x41;

void begin();
void update();                               // call from loop()

int  count();                                // always MAX_ALARMS slots
const Alarm& at(int index);
int  enabledCount();

bool set(int index, int hour, int minute, uint8_t days, bool enabled, const char* label);
bool setEnabled(int index, bool enabled);
bool setTime(int index, int hour, int minute);
bool setDays(int index, uint8_t days);
bool setLabel(int index, const char* label);

bool ringing();
int  ringingIndex();
uint32_t ringingForMs();
void dismiss();
void snooze();
bool snoozed();
time_t snoozeUntil();

bool next(int& index, time_t& when);         // next scheduled ring
const char* daysText(uint8_t days, char* buf, size_t n);

}  // namespace alarms
