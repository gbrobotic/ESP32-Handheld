#include "system.h"
#include "storage.h"
#include "notes.h"
#include <Arduino.h>

namespace {
uint32_t restartAt = 0;
}

namespace sys {

uint32_t freeHeap()
{
#ifdef HH_SIM
    return 187432;
#else
    return ESP.getFreeHeap();
#endif
}

uint32_t freePsram()
{
#if defined(HH_SIM)
    return 7800000;
#elif defined(BOARD_HAS_PSRAM)
    return ESP.getFreePsram();
#else
    return 0;
#endif
}

uint32_t uptimeSec() { return millis() / 1000; }

const char* chip()
{
#ifdef HH_SIM
    return "ESP32-S3";
#else
    return ESP.getChipModel();
#endif
}

void restart()
{
    restartAt = millis() + 600;     // let the UI / web response go out first
    if (restartAt == 0) restartAt = 1;
}

void factoryReset()
{
    storage::wipe();
    notes::wipe();
    restart();
}

void update()
{
    if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
#ifndef HH_SIM
        ESP.restart();
#endif
        restartAt = 0;
    }
}

}  // namespace sys
