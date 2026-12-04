#include "settings.h"
#include "config.h"
#include "storage.h"
#include "events.h"
#include <string.h>

Settings  settings;
SttConfig stt;

namespace {
const char* KEY    = "settings3";
const char* KEY_V2 = "settings1";
const char* KEY_STT = "stt1";

// Layout used by firmware v2 - imported once so Wi-Fi, time zone and timer
// preferences carry over.
struct SettingsV2 {
    uint8_t accent, brightness, sleepIndex, sounds, keyClick, use12h, watchface;
    uint8_t focusMin, shortBreakMin, longBreakMin, sessionsPerCycle, autoBreak, snoozeMin, stayAwakeTiming;
    uint16_t timerSec;
    char tz[40];
    char wifiSsid[33];
    char wifiPass[65];
};

void copyStr(char* dst, const char* src, size_t n)
{
    strncpy(dst, src ? src : "", n - 1);
    dst[n - 1] = 0;
}

void sanitize()
{
    settings.tz[sizeof(settings.tz) - 1] = 0;
    settings.wifiSsid[sizeof(settings.wifiSsid) - 1] = 0;
    settings.wifiPass[sizeof(settings.wifiPass) - 1] = 0;
    if (settings.sleepIndex >= cfg::SLEEP_OPTION_COUNT) settings.sleepIndex = 3;
    if (settings.focusMin < 1) settings.focusMin = 25;
    if (settings.shortBreakMin < 1) settings.shortBreakMin = 5;
    if (settings.longBreakMin < 1) settings.longBreakMin = 15;
    if (settings.sessionsPerCycle < 2) settings.sessionsPerCycle = 4;
    if (settings.snoozeMin < 1) settings.snoozeMin = 5;
    if (settings.brightness < 5) settings.brightness = 5;
    if (settings.timerSec == 0) settings.timerSec = 300;
    if (settings.micGain < 1 || settings.micGain > 8) settings.micGain = 4;
    if (settings.finish > 2) settings.finish = 0;
    if (settings.accent > 5) settings.accent = 0;
    if (!settings.tz[0]) copyStr(settings.tz, TZ_DEFAULT, sizeof(settings.tz));
    if (settings.wifiMode >= cfg::WIFI_MODE_COUNT) settings.wifiMode = cfg::WIFI_SMART;
    if (settings.autoOff == 0 || settings.autoOff > cfg::AUTO_OFF_COUNT) settings.autoOff = cfg::AUTO_OFF_DEFAULT + 1;
    if (settings.powerSaver > 1) settings.powerSaver = 0;
}
}  // namespace

namespace cfg {

const uint16_t SLEEP_OPTIONS[SLEEP_OPTION_COUNT] = {0, 15, 30, 60, 120, 300, 600};
const char* const WIFI_MODE_NAMES[WIFI_MODE_COUNT] = {"Smart", "Always on", "Manual"};
const uint8_t AUTO_OFF_OPTIONS[AUTO_OFF_COUNT] = {0, 5, 15, 30, 60, 120};

void defaults()
{
    memset(&settings, 0, sizeof(settings));
    settings.accent           = 0;
    settings.brightness       = 80;
    settings.sleepIndex       = 3;      // 1 minute
    settings.sounds           = 1;
    settings.keyClick         = 0;
    settings.use12h           = 0;
    settings.focusMin         = 25;
    settings.shortBreakMin    = 5;
    settings.longBreakMin     = 15;
    settings.sessionsPerCycle = 4;
    settings.autoBreak        = 1;
    settings.snoozeMin        = 5;
    settings.stayAwakeTiming  = 1;
    settings.voiceCommands    = 1;
    settings.keepAudio        = 1;
    settings.micGain          = 4;
    settings.timerSec         = 5 * 60;
    settings.wifiMode         = WIFI_SMART;
    settings.autoOff          = AUTO_OFF_DEFAULT + 1;
    settings.powerSaver       = 0;
    copyStr(settings.tz, TZ_DEFAULT, sizeof(settings.tz));
    copyStr(settings.wifiSsid, WIFI_DEFAULT_SSID, sizeof(settings.wifiSsid));
    copyStr(settings.wifiPass, WIFI_DEFAULT_PASS, sizeof(settings.wifiPass));

    memset(&stt, 0, sizeof(stt));
    copyStr(stt.url, STT_DEFAULT_URL, sizeof(stt.url));
    copyStr(stt.model, STT_DEFAULT_MODEL, sizeof(stt.model));
    copyStr(stt.lang, STT_DEFAULT_LANG, sizeof(stt.lang));
}

void begin()
{
    defaults();
    Settings loaded;
    SettingsV2 old;
    if (storage::load(KEY, &loaded, sizeof(loaded))) {
        settings = loaded;
    } else if (storage::load(KEY_V2, &old, sizeof(old))) {
        // carry over what still exists in v3
        settings.sleepIndex       = old.sleepIndex;
        settings.sounds           = old.sounds;
        settings.keyClick         = old.keyClick;
        settings.use12h           = old.use12h;
        settings.focusMin         = old.focusMin;
        settings.shortBreakMin    = old.shortBreakMin;
        settings.longBreakMin     = old.longBreakMin;
        settings.sessionsPerCycle = old.sessionsPerCycle;
        settings.autoBreak        = old.autoBreak;
        settings.snoozeMin        = old.snoozeMin;
        settings.stayAwakeTiming  = old.stayAwakeTiming;
        settings.brightness       = old.brightness;
        settings.timerSec         = old.timerSec;
        copyStr(settings.tz, old.tz, sizeof(settings.tz));
        copyStr(settings.wifiSsid, old.wifiSsid, sizeof(settings.wifiSsid));
        copyStr(settings.wifiPass, old.wifiPass, sizeof(settings.wifiPass));
        storage::save(KEY, &settings, sizeof(settings));
    }
    sanitize();

    SttConfig s;
    if (storage::load(KEY_STT, &s, sizeof(s))) {
        stt = s;
        stt.url[sizeof(stt.url) - 1] = 0;
        stt.key[sizeof(stt.key) - 1] = 0;
        stt.model[sizeof(stt.model) - 1] = 0;
        stt.lang[sizeof(stt.lang) - 1] = 0;
    }
}

void save()
{
    storage::save(KEY, &settings, sizeof(settings));
    events::changed();
}

void saveStt()
{
    storage::save(KEY_STT, &stt, sizeof(stt));
    events::changed();
}

uint32_t sleepTimeoutMs()
{
    uint32_t ms = (uint32_t)SLEEP_OPTIONS[settings.sleepIndex % SLEEP_OPTION_COUNT] * 1000UL;
    if (settings.powerSaver && (ms == 0 || ms > 15000)) ms = 15000;
    return ms;
}

int autoOffIndex()
{
    int i = (int)settings.autoOff - 1;
    return i < 0 || i >= AUTO_OFF_COUNT ? AUTO_OFF_DEFAULT : i;
}

uint32_t autoOffMs()
{
    uint32_t min = AUTO_OFF_OPTIONS[autoOffIndex()];
    if (settings.powerSaver && (min == 0 || min > 5)) min = 5;
    return min * 60000UL;
}

WifiMode wifiMode()
{
    if (settings.powerSaver) return WIFI_MANUAL;
    return settings.wifiMode < WIFI_MODE_COUNT ? (WifiMode)settings.wifiMode : WIFI_SMART;
}

}  // namespace cfg
