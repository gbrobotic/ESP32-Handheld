#pragma once
#include <stdint.h>

struct DayStat {
    int32_t  day;          // local day number
    uint16_t focusMin;     // minutes of focus
    uint8_t  sessions;     // completed focus sessions
    uint8_t  tasksDone;    // tasks ticked off that day
};

namespace stats {

constexpr int DAYS = 7;

void begin();
void addFocus(uint16_t minutes, bool completedSession);
void taskDone(int delta);
DayStat get(int daysAgo);       // 0 = today; zeroed record if nothing was logged
uint16_t weekFocusMinutes();
void reset();

}  // namespace stats
