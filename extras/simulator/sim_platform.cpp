// Desktop implementations of the hardware modules (display, Wi-Fi)
#include "display.h"
#include "framebuf.h"
#include "net.h"
#include "settings.h"
#include <Arduino.h>
#include <cstdio>
#include <cstdlib>

uint32_t sim_ms = 0;
SerialStub Serial;

// ---------------------------------------------------------------------------
//  Display: the canvas is pushed to a second sprite that stands in for the
//  LCD, using the same changed-rows code as the device.
// ---------------------------------------------------------------------------
namespace {
LGFX_Sprite canvas;
LGFX_Sprite panel;
bool asleep = false;
}

namespace display {

bool begin()
{
    const char* d = getenv("SIM_DEPTH");
    canvas.setColorDepth(d ? atoi(d) : 16);
    panel.setColorDepth(16);
    bool ok = canvas.createSprite(W, H) != nullptr && panel.createSprite(W, H) != nullptr;
    panel.fillScreen(0xF81F);
    fb::attach(&canvas, &panel);
    return ok;
}
Gfx& gfx() { return canvas; }
bool buffered() { return true; }
void present() { if (!asleep) fb::present(); }
void presentFull() { if (!asleep) fb::presentFull(); }
void slide(int) { presentFull(); }
void darken(uint8_t keep) { fb::darken(keep); }
void sleep(bool on) { asleep = on; if (!on) presentFull(); }
bool sleeping() { return asleep; }
void setBrightness(uint8_t) {}
bool hasBacklight() { return false; }
void release() { asleep = true; }

}  // namespace display

// The simulated panel must show exactly what the canvas holds.
int sim_verify_panel()
{
    int diff = 0;
    int tol = canvas.getColorDepth() == 8 ? 12 : 0;      // RGB332 -> RGB565 rounding
    for (int y = 0; y < display::H; y++)
        for (int x = 0; x < display::W; x++) {
            auto a = canvas.readPixelRGB(x, y), b = panel.readPixelRGB(x, y);
            if (abs(a.R8() - b.R8()) > tol || abs(a.G8() - b.G8()) > tol || abs(a.B8() - b.B8()) > tol) {
                if (diff < 6) printf("  diff at %d,%d canvas %02x%02x%02x panel %02x%02x%02x\n", x, y, a.R8(), a.G8(), a.B8(), b.R8(), b.G8(), b.B8());
                diff++;
            }
        }
    return diff;
}

void sim_save(const char* path)
{
    size_t len = 0;
    void* png = panel.createPng(&len, 0, 0, display::W, display::H);
    if (!png) { printf("PNG encode failed\n"); return; }
    FILE* f = fopen(path, "wb");
    if (f) { fwrite(png, 1, len, f); fclose(f); }
    free(png);
}

// ---------------------------------------------------------------------------
//  Wi-Fi
// ---------------------------------------------------------------------------
net::Mode sim_net_mode = net::ONLINE;

namespace net {
void begin() {}
void update() {}
Mode mode() { return sim_net_mode; }
bool online() { return sim_net_mode == ONLINE; }
bool webReady() { return sim_net_mode == ONLINE || sim_net_mode == SETUP_AP; }
const char* ip() { return sim_net_mode == SETUP_AP ? "192.168.4.1" : "192.168.1.42"; }
const char* ssid() { return settings.wifiSsid; }
const char* apName() { return "handheld-7F3A"; }
const char* apPass() { return "handheld"; }
const char* hostname() { return "handheld"; }
int rssi() { return -58; }
int signalBars() { return 3; }
uint8_t apClients() { return 0; }
void setCredentials(const char*, const char*) {}
void startSetupAP() { sim_net_mode = SETUP_AP; }
uint32_t sim_wifi_lease_ms = 0;
void request(uint32_t seconds, bool) { sim_wifi_lease_ms = seconds * 1000; }
void keepAlive() { request(300, true); }
bool radioOn() { return sim_net_mode != OFF; }
uint32_t onForSec() { return sim_wifi_lease_ms / 1000; }
void applyMode() {}
}  // namespace net
