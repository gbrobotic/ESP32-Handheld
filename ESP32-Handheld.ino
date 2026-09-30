// ============================================================================
//  Handheld v2 — productivity handheld for Seeed XIAO ESP32-S3
//  ST7789 240x320 · 4 buttons · buzzer · Wi-Fi dashboard
//
//  Libraries: LovyanGFX (Library Manager). Everything else ships with the
//  ESP32 Arduino core (2.0.x or 3.x).
//  See README.md for wiring, board settings and the web API.
// ============================================================================
#include "config.h"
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
#include "power.h"
#include "net.h"
#include "web.h"
#include "system.h"
#include "ui.h"

#if defined(CONFIG_IDF_TARGET_ESP32S3) && defined(ARDUINO_USB_CDC_ON_BOOT) && !ARDUINO_USB_CDC_ON_BOOT
#warning "USB CDC On Boot is disabled: Serial then uses GPIO43/44, which are the HOME button (D6) and buzzer (D7). Enable Tools > USB CDC On Boot."
#endif

static void bootScreen()
{
    Gfx& g = display::gfx();
    g.fillScreen(theme::BG);
    g.fillSmoothCircle(120, 136, 40, theme::SURF);
    w::ring(g, 120, 136, 40, 6, 0.75f, theme::SKY, theme::SURF2);
    w::icon(g, ICON_CHECK, 120, 136, 34, theme::TEXT, theme::SURF);
    w::centerText(g, FW_NAME, 120, 206, F_MEDB, theme::TEXT, theme::BG);
    w::centerText(g, "v" FW_VERSION, 120, 232, F_TINY, theme::TEXT3, theme::BG);
    display::presentFull();
}

void setup()
{
    Serial.begin(115200);
    display::begin();                 // first, so the frame buffer gets a big block of RAM
    bootScreen();

    storage::begin();
    cfg::begin();
    tasks::begin();
    habits::begin();
    alarms::begin();
    stats::begin();
    if (storage::migrateFromV1()) events::post(EV_TOAST, "Imported your v1 data");

    input::begin();
    buzzer::begin();
    power::begin();
    clk::begin(settings.tz);
    net::begin();
    web::begin();
    ui::begin();
    buzzer::play(buzzer::STARTUP);
    Serial.printf("[boot] %s v%s ready, free heap %u\n", FW_NAME, FW_VERSION, (unsigned)sys::freeHeap());
}

void loop()
{
    input::update();
    if (power::asleep() && input::anyDown()) {
        power::wake();                // the key that wakes the screen does nothing else
        input::suppress();
    }

    clk::update();
    focus::update();
    countdown::update();
    alarms::update();
    buzzer::update();
    net::update();
    web::update();
    ui::update();
    power::update(ui::keepAwake());
    sys::update();
    delay(1);
}
