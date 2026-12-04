#ifndef HH_SIM
#include "display.h"
#include "config.h"
#include "framebuf.h"
#include <Arduino.h>
#include <driver/gpio.h>

constexpr int BL_PIN = PIN_TFT_BL;      // int, so "-1 = tied to 3V3" compares cleanly

// ---------------------------------------------------------------------------
//  Panel definition
// ---------------------------------------------------------------------------
class LGFX : public lgfx::LGFX_Device
{
    lgfx::Panel_ST7789 _panel;
    lgfx::Bus_SPI      _bus;
    lgfx::Light_PWM    _light;

public:
    LGFX()
    {
        {
            auto cfg = _bus.config();
            cfg.spi_host    = SPI2_HOST;
            cfg.spi_mode    = 0;
            cfg.freq_write  = TFT_SPI_HZ;
            cfg.freq_read   = 16000000;
            cfg.pin_sclk    = PIN_TFT_SCLK;
            cfg.pin_mosi    = PIN_TFT_MOSI;
            cfg.pin_miso    = -1;
            cfg.pin_dc      = PIN_TFT_DC;
            cfg.dma_channel = SPI_DMA_CH_AUTO;
            _bus.config(cfg);
            _panel.setBus(&_bus);
        }
        {
            auto cfg = _panel.config();
            cfg.pin_cs       = PIN_TFT_CS;
            cfg.pin_rst      = PIN_TFT_RST;
            cfg.panel_width  = 240;
            cfg.panel_height = 320;
            cfg.offset_x     = 0;
            cfg.offset_y     = 0;
            cfg.readable     = false;
            cfg.invert       = TFT_INVERT;
            cfg.rgb_order    = TFT_RGB_ORDER;
            cfg.bus_shared   = false;
            _panel.config(cfg);
        }
        if (BL_PIN >= 0) {
            auto cfg = _light.config();
            cfg.pin_bl      = BL_PIN;
            cfg.invert      = false;
            cfg.freq        = 12000;
            cfg.pwm_channel = 7;
            _light.config(cfg);
            _panel.setLight(&_light);
        }
        setPanel(&_panel);
    }
};

namespace {
LGFX         lcd;
LGFX_Sprite  canvas(&lcd);
bool         hasCanvas = false;
bool         asleep    = false;
uint8_t      brightnessPct = 80;

void applyBrightness()
{
    if (BL_PIN < 0) return;
    lcd.setBrightness(asleep ? 0 : (uint8_t)(brightnessPct * 255 / 100));
}

bool tryCanvas(int depth, bool psram)
{
    canvas.deleteSprite();
    canvas.setColorDepth(depth);
    canvas.setPsram(psram);
    return canvas.createSprite(display::W, display::H) != nullptr;
}
}  // namespace

namespace display {

bool begin()
{
    lcd.init();
    lcd.setRotation(DISPLAY_FLIP ? 2 : 0);
    lcd.fillScreen(TFT_BLACK);
    applyBrightness();

    // Full-colour frame buffer (150 KB). PSRAM is strongly recommended
    // (Tools > PSRAM > OPI PSRAM): voice notes need the internal RAM for HTTPS.
    bool psram = false;
#if defined(BOARD_HAS_PSRAM)
    psram = psramFound();
#endif
    const char* mode = "none";
    if (psram && tryCanvas(16, true))       { hasCanvas = true; mode = "16-bit PSRAM"; }
    else if (tryCanvas(16, false))          { hasCanvas = true; mode = "16-bit internal RAM"; }
    else if (tryCanvas(8, false))           { hasCanvas = true; mode = "8-bit internal RAM (reduced colours)"; }
    Serial.printf("[display] frame buffer: %s\n", hasCanvas ? mode : "NONE - drawing directly (flicker)");
    if (hasCanvas) fb::attach(&canvas, &lcd);
    return hasCanvas;
}

Gfx& gfx() { return hasCanvas ? (Gfx&)canvas : (Gfx&)lcd; }
bool buffered() { return hasCanvas; }

void present()
{
    if (hasCanvas && !asleep) fb::present();
}

void presentFull()
{
    if (hasCanvas && !asleep) fb::presentFull();
}

void slide(int dir)
{
    if (!hasCanvas || asleep || dir == 0) { presentFull(); return; }
    static const float STEPS[] = {0.45f, 0.74f, 0.90f, 0.97f, 1.0f};   // ease-out
    for (float t : STEPS) {
        int dx = (int)((1.0f - t) * W) * (dir > 0 ? 1 : -1);
        canvas.pushSprite(&lcd, dx, 0);
    }
    fb::remember();
}

void darken(uint8_t keep)
{
    if (hasCanvas) fb::darken(keep);
}

void sleep(bool on)
{
    if (on == asleep) return;
    if (on) {
        lcd.fillScreen(TFT_BLACK);
        asleep = true;
        applyBrightness();
        lcd.sleep();
    } else {
        lcd.wakeup();
        asleep = false;
        presentFull();
        applyBrightness();
    }
}

bool sleeping() { return asleep; }
bool hasBacklight() { return BL_PIN >= 0; }

void setBrightness(uint8_t pct)
{
    brightnessPct = pct < 5 ? 5 : (pct > 100 ? 100 : pct);
    applyBrightness();
}

void release()
{
    // Float the SPI / control pins so an unpowered panel is not fed through them.
    const int pins[] = {PIN_TFT_SCLK, PIN_TFT_MOSI, PIN_TFT_DC, PIN_TFT_CS, PIN_TFT_BL};
    for (int p : pins) {
        if (p < 0) continue;
        gpio_reset_pin((gpio_num_t)p);
        gpio_set_direction((gpio_num_t)p, GPIO_MODE_DISABLE);
        gpio_pullup_dis((gpio_num_t)p);
        gpio_pulldown_dis((gpio_num_t)p);
    }
    asleep = true;
}

}  // namespace display
#endif  // HH_SIM
