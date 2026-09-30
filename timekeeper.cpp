#include "timekeeper.h"
#include "config.h"
#include "events.h"
#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>

#ifdef HH_SIM
time_t sim_epoch_base = 0;              // set by the simulator
#endif

namespace {
bool wasValid  = false;
bool ntpOk     = false;
bool manualSet = false;
const time_t MIN_VALID_EPOCH = 1704067200;   // 2024-01-01

const char* const WD_SHORT[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char* const WD_LONG[]  = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
const char* const MON_SHORT[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                 "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
}

namespace clk {

void begin(const char* tz)
{
#ifdef HH_SIM
    setenv("TZ", tz, 1);
    tzset();
#else
    configTzTime(tz, NTP_SERVER_1, NTP_SERVER_2);
#endif
}

void setTimezone(const char* tz)
{
    setenv("TZ", tz, 1);
    tzset();
    events::changed();
}

time_t now()
{
#ifdef HH_SIM
    return sim_epoch_base + (time_t)(millis() / 1000);
#else
    return time(nullptr);
#endif
}

bool valid() { return now() > MIN_VALID_EPOCH; }
bool ntpSynced() { return ntpOk; }

void update()
{
    bool v = valid();
    if (v && !wasValid) {
        wasValid = true;
        if (!manualSet) ntpOk = true;
        events::post(EV_TOAST, manualSet ? "Clock set" : "Time synced");
        events::changed();
    }
}

bool local(struct tm& out)
{
    if (!valid()) return false;
    time_t t = now();
    localtime_r(&t, &out);
    return true;
}

int32_t dayNumber(int y, int m, int d)
{
    // Howard Hinnant's days_from_civil
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (int32_t)doe - 719468;
}

int32_t today()
{
    struct tm t;
    if (!local(t)) return 0;
    return dayNumber(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
}

void setEpoch(time_t epoch)
{
    if (epoch < MIN_VALID_EPOCH) return;
#ifdef HH_SIM
    sim_epoch_base = epoch - (time_t)(millis() / 1000);
#else
    struct timeval tv = {epoch, 0};
    settimeofday(&tv, nullptr);
#endif
    if (!wasValid) manualSet = true;
    events::changed();
}

void formatHM(char* out, size_t n, int h, int m, bool h12, bool suffix)
{
    if (!h12) {
        snprintf(out, n, "%02d:%02d", h, m);
        return;
    }
    int hh = h % 12;
    if (hh == 0) hh = 12;
    if (suffix) snprintf(out, n, "%d:%02d %s", hh, m, h < 12 ? "AM" : "PM");
    else        snprintf(out, n, "%d:%02d", hh, m);
}

const char* weekdayShort(int w) { return WD_SHORT[(w % 7 + 7) % 7]; }
const char* weekdayLong(int w)  { return WD_LONG[(w % 7 + 7) % 7]; }
const char* monthShort(int m)   { return MON_SHORT[(m % 12 + 12) % 12]; }

}  // namespace clk
