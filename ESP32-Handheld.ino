// ============================================================================
//  handheld v3 - a pocket productivity device with push-to-talk voice notes
//  Seeed XIAO ESP32-S3 · ST7789 240x320 · three keys · I2S / PDM microphone
//
//  Library: LovyanGFX (Library Manager). Everything else ships with the
//  ESP32 Arduino core (2.0.x or 3.x).
//  Board settings, wiring and the web API: README.md and docs/HARDWARE.md
// ============================================================================
#include "config.h"
#include "power.h"
#include "display.h"
#include "theme.h"
#include "widgets.h"
#include "input.h"
#include "buzzer.h"
#include "storage.h"
#include "settings.h"
#include "events.h"
#include "timekeeper.h"
#include "tasks.h"
#include "habits.h"
#include "focus.h"
#include "timers.h"
#include "alarms.h"
#include "stats.h"
#include "food.h"
#include "plan.h"
#include "notes.h"
#include "net.h"
#include "web.h"
#include "system.h"
#include "ui.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) && defined(ARDUINO_USB_CDC_ON_BOOT) && !ARDUINO_USB_CDC_ON_BOOT
#warning "USB CDC On Boot is disabled: Serial then uses GPIO43/44 (D6/D7), which the microphone uses. Enable Tools > USB CDC On Boot."
#endif

// The large numerals are drawn from glyphs on the stack: give loop() room.
SET_LOOP_TASK_STACK_SIZE(16 * 1024);

static void bootScreen()
{
    theme::apply();
    Gfx& g = display::gfx();
    g.setBaseColor(theme::BG);
    g.fillScreen(theme::BG);
    w::ribbon(g, 64);
    w::textAt(g, BRAND_NAME, 120, 172, F_TITLE, theme::TEXT, CENTER);
    w::label(g, "V" FW_VERSION, 120, 300, theme::TEXT4, CENTER, 2);
    display::presentFull();
}

void setup()
{
    power::earlyCheck();              // power switch OFF: go straight back to sleep (keeps charging)
    Serial.begin(115200);
#if !defined(HH_SIM) && defined(ARDUINO_USB_MODE) && ARDUINO_USB_MODE && defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
    Serial.setTxTimeoutMs(0);         // v4.1.1: on battery nobody reads the USB port - never wait for it
#endif
    storage::begin();
    cfg::begin();                     // settings first: the boot screen uses the accent colour
    display::begin();                 // early, so the frame buffer gets a large block of RAM
    if (!power::wokeFromDeepSleep()) bootScreen();   // waking from auto deep sleep: straight to the clock

    tasks::begin();
    habits::begin();
    alarms::begin();
    stats::begin();
    food::begin();
    plan::begin();
    if (storage::migrateFromV1()) events::post(EV_TOAST, "Imported your v1 data");
    notes::begin();

    input::begin();
    if (power::wokeFromDeepSleep()) {  // the key that woke the chip does nothing else
        input::update();
        input::suppress();
    }
    buzzer::begin();
    power::begin();
    power::onShutdown(notes::shutdown);
    clk::begin(settings.tz);
    net::begin();
    web::begin();
    ui::begin();
    if (!power::wokeFromDeepSleep()) buzzer::play(buzzer::STARTUP);
    Serial.printf("[boot] %s v%s ready, heap %u KB, PSRAM %u KB free\n", FW_NAME, FW_VERSION,
                  (unsigned)(sys::freeHeap() / 1024), (unsigned)(sys::freePsram() / 1024));
    Serial.printf("[boot] started by: %s%s\n", power::wakeReason(), power::wokeFromDeepSleep() ? " (from auto deep sleep)" : "");
}

void loop()
{
    input::update();
    if (power::asleep() && input::anyDown()) {
        Serial.println("[power] key -> screen on");
        power::wake();                // the key that wakes the screen does nothing else
        input::suppress();
    }

    clk::update();
    focus::update();
    countdown::update();
    alarms::update();
    food::update();
    plan::update();                   // v4.2: the day's planned tasks, reminders
    notes::update();
    buzzer::update();
    net::update();
    web::update();
    ui::update();
    power::update(ui::keepAwake());
    sys::update();
    power::idle();                    // v4.1: light sleep while the screen is off
}
