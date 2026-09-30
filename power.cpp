#include "power.h"
#include "config.h"
#include "display.h"
#include "input.h"
#include "settings.h"
#include <Arduino.h>

namespace {
uint32_t lastActive = 0;
float    vbat = 0;
uint32_t lastSample = 0;

float readVolts()
{
#ifdef HH_SIM
    return 3.95f;
#else
    if ((int)PIN_BATTERY < 0) return 0;
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(PIN_BATTERY);
    return (mv / 8.0f) / 1000.0f * BATTERY_DIVIDER;
#endif
}

int voltsToPercent(float v)
{
    // simple single-cell LiPo discharge curve
    static const float V[] = {3.30f, 3.50f, 3.62f, 3.70f, 3.77f, 3.84f, 3.92f, 4.00f, 4.08f, 4.20f};
    static const int   P[] = {0,     5,     12,    25,    40,    55,    68,    80,    90,    100};
    if (v <= V[0]) return 0;
    for (int i = 1; i < 10; i++) {
        if (v <= V[i]) return P[i - 1] + (int)((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
    }
    return 100;
}
}  // namespace

namespace power {

bool batteryFitted() { return (int)PIN_BATTERY >= 0; }

void begin()
{
    lastActive = millis();
    display::setBrightness(settings.brightness);
    if (batteryFitted()) vbat = readVolts();
}

void activity() { lastActive = millis(); }

void wake()
{
    lastActive = millis();
    if (display::sleeping()) display::sleep(false);
}

void sleepNow()
{
    display::sleep(true);
}

bool asleep() { return display::sleeping(); }

void update(bool keepAwake)
{
    uint32_t now = millis();
    uint32_t act = input::lastActivity();
    if ((int32_t)(act - lastActive) > 0) lastActive = act;
    if (keepAwake) lastActive = now;          // the timeout starts once keepAwake ends

    uint32_t timeout = cfg::sleepTimeoutMs();
    if (!display::sleeping() && timeout && now - lastActive > timeout) {
        sleepNow();
    }

    if (batteryFitted() && now - lastSample > 2000) {
        lastSample = now;
        float v = readVolts();
        vbat = vbat <= 0 ? v : vbat * 0.85f + v * 0.15f;   // smooth
    }
}

float batteryVolts() { return vbat; }

int batteryPercent()
{
    if (!batteryFitted()) return -1;
    return voltsToPercent(vbat);
}

}  // namespace power
