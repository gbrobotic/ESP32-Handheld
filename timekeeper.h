#pragma once
// Wall-clock time: NTP sync, time zone, day numbers and formatting helpers.
#include <stddef.h>
#include <stdint.h>
#include <time.h>

namespace clk {

void begin(const char* tz);
void setTimezone(const char* tz);
void update();                          // call from loop()

bool   valid();                         // true once NTP (or the browser) set the clock
bool   ntpSynced();
time_t now();
bool   local(struct tm& out);           // false while the clock is not set
int32_t today();                        // local day number (days since 1970-01-01), 0 if unknown
int32_t dayNumber(int year, int month, int day);   // month 1..12
void   setEpoch(time_t epoch);          // manual set (e.g. from the web dashboard)

// "07:05" / "7:05" + optional " AM"
void formatHM(char* out, size_t n, int hour, int minute, bool h12, bool suffix = true);
// "Today 07:05", "Yesterday 21:10", "Mon 12 Sep"
void formatWhen(char* out, size_t n, time_t t, bool h12);

const char* weekdayShort(int wday);     // 0 = Sunday
const char* weekdayLong(int wday);
const char* monthShort(int mon);        // 0 = January

}  // namespace clk
