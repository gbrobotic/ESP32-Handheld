#include "settings.h"
#include "config.h"
#include "storage.h"
#include "events.h"
#include <string.h>

Settings settings;

namespace {
const char* KEY = "settings1";
}

namespace cfg {

const uint16_t SLEEP_OPTIONS[SLEEP_OPTION_COUNT] = {0, 15, 30, 60, 120, 300, 600};

void defaults()
{
    memset(&settings, 0, sizeof(settings));
    settings.accent           = 0;
    settings.brightness       = 80;
    settings.sleepIndex       = 3;      // 1 minute
    settings.sounds           = 1;
    settings.keyClick         = 0;
    settings.use12h           = 0;
    settings.watchface        = 0;
    settings.focusMin         = 25;
    settings.shortBreakMin    = 5;
    settings.longBreakMin     = 15;
    settings.sessionsPerCycle = 4;
    settings.autoBreak        = 1;
    settings.snoozeMin        = 5;
    settings.stayAwakeTiming  = 1;
    settings.timerSec         = 5 * 60;
    strncpy(settings.tz, TZ_DEFAULT, sizeof(settings.tz) - 1);
    strncpy(settings.wifiSsid, WIFI_DEFAULT_SSID, sizeof(settings.wifiSsid) - 1);
    strncpy(settings.wifiPass, WIFI_DEFAULT_PASS, sizeof(settings.wifiPass) - 1);
}

void begin()
{
    defaults();
    Settings loaded;
    if (storage::load(KEY, &loaded, sizeof(loaded))) {
        settings = loaded;
        // make sure strings are terminated even if the blob is damaged
        settings.tz[sizeof(settings.tz) - 1] = 0;
        settings.wifiSsid[sizeof(settings.wifiSsid) - 1] = 0;
        settings.wifiPass[sizeof(settings.wifiPass) - 1] = 0;
        if (settings.sleepIndex >= SLEEP_OPTION_COUNT) settings.sleepIndex = 3;
        if (settings.focusMin < 1) settings.focusMin = 25;
        if (settings.shortBreakMin < 1) settings.shortBreakMin = 5;
        if (settings.longBreakMin < 1) settings.longBreakMin = 15;
        if (settings.sessionsPerCycle < 2) settings.sessionsPerCycle = 4;
        if (settings.snoozeMin < 1) settings.snoozeMin = 5;
        if (settings.brightness < 5) settings.brightness = 5;
        if (settings.timerSec == 0) settings.timerSec = 300;
        if (!settings.tz[0]) strncpy(settings.tz, TZ_DEFAULT, sizeof(settings.tz) - 1);
    }
}

void save()
{
    storage::save(KEY, &settings, sizeof(settings));
    events::changed();
}

uint32_t sleepTimeoutMs()
{
    return (uint32_t)SLEEP_OPTIONS[settings.sleepIndex % SLEEP_OPTION_COUNT] * 1000UL;
}

}  // namespace cfg
