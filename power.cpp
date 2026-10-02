#include "power.h"
#include "config.h"
#include "display.h"
#include "input.h"
#include "settings.h"
#include "buzzer.h"
#include <Arduino.h>
#ifndef HH_SIM
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#endif

namespace {
constexpr int SENSE_PIN   = PIN_POWER_SENSE;
constexpr int BATTERY_PIN = PIN_BATTERY;
#if BUTTONS_LADDER
constexpr int WAKE_KEY_PIN = PIN_BTN_LADDER;     // wakes with ◀ (0 V)
#else
constexpr int WAKE_KEY_PIN = PIN_BTN_SELECT;     // wakes with ●
#endif

uint32_t lastActive = 0;
float    vbat = 0;
uint32_t lastSample = 0;
uint32_t switchOffSince = 0;
power::Hook hooks[4];
int      hookCount = 0;

float readVolts()
{
#ifdef HH_SIM
    return 3.95f;
#else
    if (BATTERY_PIN < 0) return 0;
    uint32_t mv = 0;
    for (int i = 0; i < 8; i++) mv += analogReadMilliVolts(BATTERY_PIN);
    return (mv / 8.0f) / 1000.0f * BATTERY_DIVIDER;
#endif
}

int voltsToPercent(float v)
{
    // simple single-cell LiPo discharge curve
    static const float V[] = {3.30f, 3.50f, 3.62f, 3.70f, 3.77f, 3.84f, 3.92f, 4.00f, 4.08f, 4.20f};
    static const int   P[] = {0,     5,     12,    25,    40,    55,    68,    80,    90,    100};
    if (v <= V[0]) return 0;
    for (int i = 1; i < 10; i++)
        if (v <= V[i]) return P[i - 1] + (int)((v - V[i - 1]) / (V[i] - V[i - 1]) * (P[i] - P[i - 1]));
    return 100;
}

constexpr int SENSE_ON = POWER_SENSE_ON_LEVEL;       // level that means "switch ON"

bool switchIsOff()
{
#ifdef HH_SIM
    return false;
#else
    return SENSE_PIN >= 0 && digitalRead(SENSE_PIN) != SENSE_ON;
#endif
}

#ifndef HH_SIM
void senseInput()
{
    // Pull the pin towards OFF so a disconnected rail reads as "off".
    pinMode(SENSE_PIN, SENSE_ON == HIGH ? INPUT_PULLDOWN : INPUT_PULLUP);
}

// Deep sleep until `wakePin` reaches `level` (the chip then boots from setup()).
[[noreturn]] void deepSleep(int wakePin, int level)
{
    Serial.flush();
    if (level == HIGH) { rtc_gpio_pulldown_en((gpio_num_t)wakePin); rtc_gpio_pullup_dis((gpio_num_t)wakePin); }
    else               { rtc_gpio_pullup_en((gpio_num_t)wakePin);   rtc_gpio_pulldown_dis((gpio_num_t)wakePin); }
    esp_sleep_enable_ext0_wakeup((gpio_num_t)wakePin, level);
    esp_deep_sleep_start();
    while (true) {}
}
#endif
}  // namespace

namespace power {

bool switchFitted() { return SENSE_PIN >= 0; }
bool batteryFitted() { return BATTERY_PIN >= 0; }

void earlyCheck()
{
#ifndef HH_SIM
    if (SENSE_PIN < 0) return;
    senseInput();
    delay(5);
    if (switchIsOff()) {
        // Switch is OFF: the display has no power. Sleep straight away; the
        // battery keeps charging from USB while we sleep.
        deepSleep(SENSE_PIN, SENSE_ON);
    }
#endif
}

void begin()
{
    lastActive = millis();
    display::setBrightness(settings.brightness);
    if (batteryFitted()) vbat = readVolts();
#ifndef HH_SIM
    if (SENSE_PIN >= 0) senseInput();
#endif
}

void onShutdown(Hook h)
{
    if (hookCount < 4) hooks[hookCount++] = h;
}

void activity() { lastActive = millis(); }

void wake()
{
    lastActive = millis();
    if (display::sleeping()) display::sleep(false);
}

void sleepNow() { display::sleep(true); }

bool asleep() { return display::sleeping(); }

void powerOff()
{
    for (int i = 0; i < hookCount; i++) hooks[i]();
    buzzer::stop();
#ifndef HH_SIM
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    bool panelPowered = !switchIsOff();
    if (panelPowered) display::sleep(true);       // soft off: at least blank the panel
    display::release();
    if (SENSE_PIN >= 0 && !panelPowered) deepSleep(SENSE_PIN, SENSE_ON);
    // Soft power-off (no switch fitted): wait until the keys are released,
    // then sleep until the wake key is pressed.
    uint32_t t0 = millis();
    while (input::anyDown() && millis() - t0 < 4000) delay(10);
    delay(50);
    deepSleep(WAKE_KEY_PIN, LOW);
#endif
}

void update(bool keepAwake)
{
    uint32_t now = millis();

    if (switchFitted()) {
        if (switchIsOff()) {
            if (!switchOffSince) switchOffSince = now ? now : 1;
            else if (now - switchOffSince > 60) powerOff();
        } else {
            switchOffSince = 0;
        }
    }

    uint32_t act = input::lastActivity();
    if ((int32_t)(act - lastActive) > 0) lastActive = act;
    if (keepAwake) lastActive = now;          // the timeout starts once keepAwake ends

    uint32_t timeout = cfg::sleepTimeoutMs();
    if (!display::sleeping() && timeout && now - lastActive > timeout) sleepNow();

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
