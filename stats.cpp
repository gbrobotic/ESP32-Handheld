#include "stats.h"
#include "storage.h"
#include "timekeeper.h"
#include "events.h"
#include <string.h>

namespace {
const char* KEY = "stats1";
struct Blob { DayStat days[stats::DAYS]; } blob;

DayStat& todayRecord()
{
    int32_t t = clk::today();
    for (auto& d : blob.days)
        if (d.day == t) return d;
    // replace the oldest record
    int oldest = 0;
    for (int i = 1; i < stats::DAYS; i++)
        if (blob.days[i].day < blob.days[oldest].day) oldest = i;
    DayStat& d = blob.days[oldest];
    memset(&d, 0, sizeof(d));
    d.day = t;
    return d;
}

void persist()
{
    storage::save(KEY, &blob, sizeof(blob));
    events::changed();
}
}  // namespace

namespace stats {

void begin()
{
    memset(&blob, 0, sizeof(blob));
    for (int i = 0; i < DAYS; i++) blob.days[i].day = -1000 - i;
    storage::load(KEY, &blob, sizeof(blob));
}

void addFocus(uint16_t minutes, bool completed)
{
    if (minutes == 0 && !completed) return;
    DayStat& d = todayRecord();
    d.focusMin += minutes;
    if (completed && d.sessions < 255) d.sessions++;
    persist();
}

void taskDone(int delta)
{
    DayStat& d = todayRecord();
    int v = (int)d.tasksDone + delta;
    d.tasksDone = (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v));
    persist();
}

DayStat get(int daysAgo)
{
    int32_t want = clk::today() - daysAgo;
    for (auto& d : blob.days)
        if (d.day == want) return d;
    DayStat z;
    memset(&z, 0, sizeof(z));
    z.day = want;
    return z;
}

uint16_t weekFocusMinutes()
{
    uint32_t sum = 0;
    for (int i = 0; i < DAYS; i++) sum += get(i).focusMin;
    return (uint16_t)(sum > 65535 ? 65535 : sum);
}

void reset()
{
    memset(&blob, 0, sizeof(blob));
    for (int i = 0; i < DAYS; i++) blob.days[i].day = -1000 - i;
    persist();
}

}  // namespace stats
