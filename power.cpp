#include "power.h"
#include "config.h"
#include "display.h"
#include "input.h"
#include "settings.h"
#include "buzzer.h"
#include "events.h"
#include "focus.h"
#include "timers.h"
#include "alarms.h"
#include "notes.h"
#include "transcribe.h"
#include "timekeeper.h"
#include "net.h"
#include "plan.h"
#include <Arduino.h>
#ifndef HH_SIM
#include <WiFi.h>
#include <esp_sleep.h>
#include <driver/rtc_io.h>
#endif

// ----------------------------------------------------------------------------
//  Power states (v4.1)
//
//    ON          screen on, CPU at CPU_MHZ_ACTIVE
//    SCREEN OFF  panel asleep, CPU at CPU_MHZ_IDLE and in light sleep between
//                key checks (every LIGHT_SLEEP_MS) whenever Wi-Fi is off
//    DEEP SLEEP  after Settings > Power > "Deep sleep after" with the screen
//                off and nothing running. Wakes on the 0 V key (◀), on the
//                slide switch, or 25 s before the next alarm. ~1 s boot.
//    OFF         slide switch OFF: deep sleep, display rail cut (~20 uA)
// ----------------------------------------------------------------------------

namespace {
constexpr int SENSE_PIN   = PIN_POWER_SENSE;
constexpr int BATTERY_PIN = PIN_BATTERY;
#if BUTTONS_LADDER
constexpr int WAKE_KEY_PIN = PIN_BTN_LADDER;     // wakes with the 0 V key (◀)
#else
constexpr int WAKE_KEY_PIN = PIN_BTN_SELECT;     // wakes with ●
#endif

uint32_t lastActive = 0;
float    vbat = 0;
uint32_t lastSample = 0;
uint32_t switchOffSince = 0;
uint32_t screenOffAt = 0;        // millis() when the panel went to sleep, 0 = on
uint32_t emptySince = 0;
bool     lowWarned = false;
int      cpuMhz = 0;
bool     wokeAuto = false;
const char* reason = "power on";
power::Hook hooks[4];
int      hookCount = 0;

// battery history: one sample a minute, 64 minutes
constexpr int HIST = 64;
float    hist[HIST];
int      histCount = 0, histHead = 0;
uint32_t lastHist = 0;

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

// volts `minutes` ago (or the oldest sample), NAN-free: returns false without data
bool histAgo(int minutes, float& out)
{
    if (histCount < 2) return false;
    int back = minutes < histCount - 1 ? minutes : histCount - 1;
    int idx = (histHead - 1 - back + HIST * 2) % HIST;
    out = hist[idx];
    return true;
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

void setCpu(int mhz)
{
    if (mhz == cpuMhz) return;
    cpuMhz = mhz;
#ifndef HH_SIM
    setCpuFrequencyMhz(mhz);
#endif
}

#ifndef HH_SIM
void senseInput()
{
    // Pull the pin towards OFF so a disconnected rail reads as "off".
    pinMode(SENSE_PIN, SENSE_ON == HIGH ? INPUT_PULLDOWN : INPUT_PULLUP);
}

void rtcPull(int pin, bool up)
{
    if (up) { rtc_gpio_pullup_en((gpio_num_t)pin); rtc_gpio_pulldown_dis((gpio_num_t)pin); }
    else    { rtc_gpio_pulldown_en((gpio_num_t)pin); rtc_gpio_pullup_dis((gpio_num_t)pin); }
}

// v4.1.1: never call Serial.flush() before sleeping. On the ESP32-S3 the USB
// serial port's flush() waits FOREVER when no computer is reading it, so on
// battery the device hung on its way into deep sleep: screen dark, keys and the
// switch ignored, only RESET brought it back. A short pause is enough for a
// connected Serial Monitor to get the last line.
void serialSettle()
{
    delay(20);
}

// Also wake when the slide switch is flicked OFF: the chip boots, sees the
// switch is off and sleeps again until it is switched ON (earlyCheck).
void wakeOnSwitchOff()
{
    if (SENSE_PIN < 0) return;
    rtcPull(SENSE_PIN, SENSE_ON != HIGH);      // pull towards OFF (as senseInput does)
    esp_sleep_enable_ext1_wakeup(1ULL << SENSE_PIN,
        (esp_sleep_ext1_wakeup_mode_t)(SENSE_ON == HIGH ? 0 : 1));   // 0 = level LOW, 1 = level HIGH
}

// Deep sleep until `wakePin` reaches `level` (the chip then boots from setup()).
[[noreturn]] void deepSleep(int wakePin, int level)
{
    serialSettle();
    rtcPull(wakePin, level == LOW);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)wakePin, level);
    esp_deep_sleep_start();
    while (true) {}
}

RTC_DATA_ATTR uint8_t rtcAutoSleep = 0;          // set before an automatic deep sleep
#endif

void runHooks()
{
    for (int i = 0; i < hookCount; i++) hooks[i]();
    buzzer::stop();
}

// Automatic deep sleep: the panel stays powered (switch ON) but asleep.
void autoDeepSleep(bool forAlarm)
{
    Serial.printf("[power] deep sleep (screen off %lu s)\n", (unsigned long)(power::screenOffForMs() / 1000));
    runHooks();
#ifdef HH_SIM
    (void)forAlarm;
    display::sleep(true);
#else
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    display::sleep(true);
    display::release();
    // 1) the 0 V key (◀ on the ladder)
    rtcPull(WAKE_KEY_PIN, true);
    esp_sleep_enable_ext0_wakeup((gpio_num_t)WAKE_KEY_PIN, LOW);
    // 2) the slide switch going OFF: boot, see it is off, sleep until it is ON
    wakeOnSwitchOff();
    // 3) the next alarm (boot takes ~1 s; wake 25 s early to be safe)
    int ai;
    time_t when = 0, rem;
    bool wakeAt = forAlarm && alarms::next(ai, when);
    if (forAlarm && plan::nextReminder(rem) && (!wakeAt || rem < when)) { when = rem; wakeAt = true; }   // v4.2
    if (wakeAt) {
        int64_t s = (int64_t)(when - clk::now()) - 25;
        if (s < 5) s = 5;
        esp_sleep_enable_timer_wakeup((uint64_t)s * 1000000ULL);
    }
    rtcAutoSleep = 1;
    serialSettle();                            // not Serial.flush(): it hangs on battery (see above)
    esp_deep_sleep_start();
#endif
}
}  // namespace

namespace power {

bool switchFitted() { return SENSE_PIN >= 0; }
bool batteryFitted() { return BATTERY_PIN >= 0; }

void earlyCheck()
{
#ifndef HH_SIM
    esp_sleep_wakeup_cause_t cause = esp_sleep_get_wakeup_cause();
    wokeAuto = rtcAutoSleep != 0 && cause != ESP_SLEEP_WAKEUP_UNDEFINED;
    rtcAutoSleep = 0;
    reason = cause == ESP_SLEEP_WAKEUP_EXT0 ? "key" : cause == ESP_SLEEP_WAKEUP_EXT1 ? "switch"
           : cause == ESP_SLEEP_WAKEUP_TIMER ? "alarm" : "power on";
    if (cause != ESP_SLEEP_WAKEUP_UNDEFINED) {
        // hand the wake pins back from the RTC domain (their sleep pull-ups
        // would otherwise shift the button-ladder voltages)
        rtc_gpio_pullup_dis((gpio_num_t)WAKE_KEY_PIN);
        rtc_gpio_pulldown_dis((gpio_num_t)WAKE_KEY_PIN);
        rtc_gpio_deinit((gpio_num_t)WAKE_KEY_PIN);
        if (SENSE_PIN >= 0) {
            rtc_gpio_pullup_dis((gpio_num_t)SENSE_PIN);
            rtc_gpio_pulldown_dis((gpio_num_t)SENSE_PIN);
            rtc_gpio_deinit((gpio_num_t)SENSE_PIN);
        }
    }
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

bool wokeFromDeepSleep() { return wokeAuto; }
const char* wakeReason() { return reason; }

void begin()
{
    lastActive = millis();
    display::setBrightness(settings.brightness);
    if (batteryFitted()) vbat = readVolts();
    setCpu(settings.powerSaver ? CPU_MHZ_IDLE : CPU_MHZ_ACTIVE);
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
    screenOffAt = 0;
    setCpu(settings.powerSaver ? CPU_MHZ_IDLE : CPU_MHZ_ACTIVE);
}

void sleepNow()
{
    display::sleep(true);
    if (!screenOffAt) screenOffAt = millis() ? millis() : 1;
    setCpu(CPU_MHZ_IDLE);
}

bool asleep() { return display::sleeping(); }

uint32_t screenOffForMs() { return screenOffAt ? millis() - screenOffAt : 0; }

bool deepSleepAllowed()
{
    return focus::state() == focus::IDLE && countdown::state() == countdown::IDLE && !stopwatch::running()
        && !alarms::ringing() && !alarms::snoozed() && !notes::recording() && !transcribe::busy();
}

void powerOff()
{
    runHooks();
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
    wakeOnSwitchOff();                         // v4.1.1: switch OFF -> ON also turns it back on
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
    if (display::sleeping() && !screenOffAt) screenOffAt = now ? now : 1;     // slept from elsewhere
    if (!display::sleeping() && screenOffAt) { screenOffAt = 0; setCpu(settings.powerSaver ? CPU_MHZ_IDLE : CPU_MHZ_ACTIVE); }

    // ---- automatic deep sleep -------------------------------------------------
    uint32_t autoOff = ENABLE_DEEP_SLEEP ? cfg::autoOffMs() : 0;
#if POWER_DEBUG && !defined(HH_SIM) && BUTTONS_LADDER
    static uint32_t lastDbg = 0;
    if (screenOffAt && now - lastDbg > 2000) {
        lastDbg = now;
        Serial.printf("[power] screen off %lus, ladder %d mV, wifi %s, deep sleep in %lds\n",
                      (unsigned long)((now - screenOffAt) / 1000), (int)analogReadMilliVolts(PIN_BTN_LADDER),
                      net::radioOn() ? "on" : "off",
                      autoOff ? (long)((int32_t)(autoOff - (now - screenOffAt)) / 1000) : -1L);
    }
#endif
    if (autoOff && screenOffAt && now - screenOffAt > autoOff && !keepAwake && deepSleepAllowed()) {
        autoDeepSleep(true);
        screenOffAt = now;                     // simulator: stay "asleep"
    }

    // ---- battery ------------------------------------------------------------------
    if (batteryFitted() && now - lastSample > 2000) {
        lastSample = now;
        float v = readVolts();
        vbat = vbat <= 0 ? v : vbat * 0.85f + v * 0.15f;   // smooth
        if (!lastHist || now - lastHist >= 60000) {
            lastHist = now;
            hist[histHead] = vbat;
            histHead = (histHead + 1) % HIST;
            if (histCount < HIST) histCount++;
        }
        bool charging = chargeState() == BAT_CHARGING || chargeState() == BAT_FULL;
        if (!charging && batteryPercent() <= BATTERY_LOW_PCT && !lowWarned) {
            lowWarned = true;
            char b[48];
            snprintf(b, sizeof(b), "Battery low \xC2\xB7 %d%%", batteryPercent());
            events::post(EV_TOAST, b);
        }
        if (batteryPercent() > BATTERY_LOW_PCT + 5) lowWarned = false;
        // empty: protect the cell (the BMS cuts off much lower)
        if (!charging && vbat > 2.5f && vbat < BATTERY_EMPTY_V) {
            if (!emptySince) emptySince = now ? now : 1;
            else if (now - emptySince > 20000) {
                Serial.println("[power] battery empty - deep sleep");
                autoDeepSleep(false);
                emptySince = 0;
            }
        } else {
            emptySince = 0;
        }
    }
}

void idle()
{
#ifndef HH_SIM
    // Light sleep only with the screen off, Wi-Fi off and nothing making sound
    // or recording. The USB serial port drops while asleep, so skip it while a
    // computer has the port open.
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
    bool usbTerminal = (bool)Serial;        // core 3.x: true only while a serial monitor is open
#else
    bool usbTerminal = false;               // core 2.x cannot tell; the serial monitor drops while asleep
#endif
    if (ENABLE_LIGHT_SLEEP && display::sleeping() && !net::radioOn() && !buzzer::busy() && !notes::recording()
        && !alarms::ringing() && !usbTerminal) {
        esp_sleep_enable_timer_wakeup((uint64_t)LIGHT_SLEEP_MS * 1000ULL);
        esp_light_sleep_start();
        return;
    }
#endif
    delay(1);
}

float batteryVolts() { return vbat; }

int batteryPercent()
{
    if (!batteryFitted()) return -1;
    return voltsToPercent(vbat);
}

Charge chargeState()
{
    if (!batteryFitted()) return BAT_UNKNOWN;
    float old;
    if (!histAgo(8, old)) return vbat >= 4.15f ? BAT_FULL : BAT_UNKNOWN;
    float d = vbat - old;
    if (d > 0.015f) return vbat >= 4.15f ? BAT_FULL : BAT_CHARGING;
    if (vbat >= 4.17f && d > -0.004f) return BAT_FULL;            // on USB, topped up
    return BAT_DISCHARGING;
}

const char* chargeText()
{
    switch (chargeState()) {
        case BAT_CHARGING:    return "Charging";
        case BAT_FULL:        return "Full";
        case BAT_DISCHARGING: return "On battery";
        default:              return "Measuring...";
    }
}

float drainPerHour()
{
    if (!batteryFitted() || chargeState() != BAT_DISCHARGING) return -1;
    float old;
    if (histCount < 21 || !histAgo(HIST, old)) return -1;           // at least 20 minutes
    int minutes = histCount - 1;
    int drop = voltsToPercent(old) - batteryPercent();
    if (drop < 2) return -1;
    return drop * 60.0f / minutes;
}

int minutesLeft(bool screenOn)
{
    if (!batteryFitted()) return -1;
    Charge c = chargeState();
    if (c == BAT_CHARGING) return -1;
    float pct = (float)batteryPercent();
    float rate = drainPerHour();
    if (rate > 0 && screenOn == !display::sleeping()) return (int)(pct / rate * 60.0f);   // measured, current mode
    float mA = screenOn ? I_SCREEN_ON_MA : I_STANDBY_MA;
    if (net::radioOn()) mA += I_WIFI_MA;
    if (settings.powerSaver && screenOn) mA -= 8;
    return (int)(pct / 100.0f * BATTERY_MAH / mA * 60.0f);
}

bool low()
{
    if (!batteryFitted()) return false;
    Charge c = chargeState();
    return c != BAT_CHARGING && c != BAT_FULL && batteryPercent() <= BATTERY_LOW_PCT;
}

}  // namespace power
