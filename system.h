#pragma once
#include <stdint.h>

namespace sys {

uint32_t freeHeap();
uint32_t uptimeSec();
const char* chip();
void restart();          // restarts after the current frame is shown
void factoryReset();     // wipes all data, then restarts
void update();           // handles deferred restart

}  // namespace sys
