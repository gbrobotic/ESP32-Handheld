#include "widgets.h"
#include <Arduino.h>
#include "settings.h"
#include "timekeeper.h"
#include "net.h"
#include "alarms.h"
#include "focus.h"
#include "timers.h"
#include "power.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace theme {

const uint16_t ACCENTS[ACCENT_COUNT] = {SKY, GREEN, VIOLET, AMBER, ROSE, ORANGE};
const char* const ACCENT_NAMES[ACCENT_COUNT] = {"Sky", "Mint", "Violet", "Amber", "Rose", "Orange"};

uint16_t accent() { return ACCENTS[settings.accent % ACCENT_COUNT]; }

uint16_t mix(uint16_t a, uint16_t b, uint8_t t)
{
    int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
    int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
    int r = ar + ((br - ar) * t) / 255;
    int g = ag + ((bg - ag) * t) / 255;
    int bl = ab + ((bb - ab) * t) / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

}  // namespace theme

namespace {

inline int S(float v, float k) { return (int)lroundf(v * k); }

void line(Gfx& g, float x0, float y0, float x1, float y1, float r, uint16_t c)
{
    g.drawWideLine((int)lroundf(x0), (int)lroundf(y0), (int)lroundf(x1), (int)lroundf(y1), r, c);
}

void tri(Gfx& g, int cx, int cy, int s, bool left, uint16_t c)
{
    if (left) g.fillTriangle(cx + s / 2, cy - s, cx + s / 2, cy + s, cx - s / 2 - 1, cy, c);
    else      g.fillTriangle(cx - s / 2, cy - s, cx - s / 2, cy + s, cx + s / 2 + 1, cy, c);
}

void house(Gfx& g, int cx, int cy, uint16_t c)
{
    g.fillTriangle(cx - 5, cy - 1, cx + 5, cy - 1, cx, cy - 6, c);
    g.fillRect(cx - 4, cy - 1, 8, 6, c);
}

}  // namespace

namespace w {

// ---------------------------------------------------------------------------
//  Icons (designed on a 24 px grid, scaled to `size`)
// ---------------------------------------------------------------------------
void icon(Gfx& g, Icon id, int cx, int cy, int size, uint16_t c, uint16_t bg)
{
    const float k = size / 24.0f;
    switch (id) {
    case ICON_TASKS: {
        int s = S(18, k), r = S(5, k);
        g.fillSmoothRoundRect(cx - s / 2, cy - s / 2, s, s, r, c);
        int t = S(2.6f, k);
        g.fillSmoothRoundRect(cx - s / 2 + t, cy - s / 2 + t, s - 2 * t, s - 2 * t, r > t ? r - t : 1, bg);
        line(g, cx - 5 * k, cy + 0.5f * k, cx - 1.5f * k, cy + 4 * k, 1.5f * k, c);
        line(g, cx - 1.5f * k, cy + 4 * k, cx + 5.5f * k, cy - 4.5f * k, 1.5f * k, c);
        break;
    }
    case ICON_HABITS: {   // flame
        g.fillSmoothCircle(cx, cy + S(4, k), S(7, k), c);
        g.fillTriangle(cx - S(6.8f, k), cy + S(2.5f, k), cx + S(6.8f, k), cy + S(2.5f, k), cx + S(1.5f, k), cy - S(11, k), c);
        g.fillTriangle(cx - S(6.8f, k), cy + S(3, k), cx - S(1, k), cy - S(3, k), cx - S(6, k), cy - S(5, k), c);
        g.fillSmoothCircle(cx, cy + S(6, k), S(3.2f, k), bg);
        g.fillTriangle(cx - S(3.1f, k), cy + S(5.5f, k), cx + S(3.1f, k), cy + S(5.5f, k), cx + S(0.5f, k), cy - S(1, k), bg);
        break;
    }
    case ICON_FOCUS: {    // target
        g.fillSmoothCircle(cx, cy, S(11, k), c);
        g.fillSmoothCircle(cx, cy, S(8.5f, k), bg);
        g.fillSmoothCircle(cx, cy, S(6, k), c);
        g.fillSmoothCircle(cx, cy, S(3.5f, k), bg);
        g.fillSmoothCircle(cx, cy, S(1.8f, k), c);
        break;
    }
    case ICON_TIMER: {    // hourglass
        int hw = S(7.5f, k), hh = S(10, k);
        g.fillSmoothRoundRect(cx - hw - S(1.5f, k), cy - hh - S(2, k), 2 * hw + S(3, k), S(3, k), S(1, k), c);
        g.fillSmoothRoundRect(cx - hw - S(1.5f, k), cy + hh - S(1, k), 2 * hw + S(3, k), S(3, k), S(1, k), c);
        line(g, cx - hw, cy - hh, cx + hw * 0.15f, cy, 1.2f * k, c);
        line(g, cx + hw, cy - hh, cx - hw * 0.15f, cy, 1.2f * k, c);
        line(g, cx - hw, cy + hh, cx + hw * 0.15f, cy, 1.2f * k, c);
        line(g, cx + hw, cy + hh, cx - hw * 0.15f, cy, 1.2f * k, c);
        g.fillTriangle(cx - hw + S(1.5f, k), cy + hh - S(1, k), cx + hw - S(1.5f, k), cy + hh - S(1, k), cx, cy + S(3, k), c);
        g.fillTriangle(cx - S(3.5f, k), cy - S(5.5f, k), cx + S(3.5f, k), cy - S(5.5f, k), cx, cy - S(1.5f, k), c);
        break;
    }
    case ICON_STOPWATCH: {
        int r = S(9.5f, k), oy = S(2.5f, k);
        g.fillSmoothCircle(cx, cy + oy, r, c);
        g.fillSmoothCircle(cx, cy + oy, r - S(2.4f, k), bg);
        g.fillSmoothRoundRect(cx - S(3, k), cy - S(11.5f, k), S(6, k), S(3, k), S(1, k), c);
        line(g, cx + 6.5f * k, cy - 6.5f * k, cx + 8.5f * k, cy - 8.5f * k, 1.3f * k, c);
        line(g, cx, cy + oy, cx + 3.5f * k, cy + oy - 4.5f * k, 1.3f * k, c);
        g.fillSmoothCircle(cx, cy + oy, S(1.7f, k), c);
        break;
    }
    case ICON_ALARM: {    // bell
        int top = cy - S(8, k);
        g.fillSmoothCircle(cx, top + S(6, k), S(7, k), c);
        g.fillRect(cx - S(7, k), top + S(6, k), S(14, k) + 1, S(8, k), c);
        g.fillSmoothRoundRect(cx - S(10, k), cy + S(5, k), S(20, k) + 1, S(3.2f, k), S(1.5f, k), c);
        g.fillSmoothCircle(cx, cy + S(10.5f, k), S(2.4f, k), c);
        g.fillSmoothCircle(cx, top - S(1, k), S(1.8f, k), c);
        break;
    }
    case ICON_STATS: {
        int bw = S(5, k), gap = S(2.5f, k), base = cy + S(10, k);
        int hts[3] = {S(9, k), S(15, k), S(20, k)};
        int x = cx - (3 * bw + 2 * gap) / 2;
        for (int i = 0; i < 3; i++) {
            g.fillSmoothRoundRect(x, base - hts[i], bw, hts[i], S(1.5f, k), c);
            x += bw + gap;
        }
        break;
    }
    case ICON_SETTINGS: { // gear
        for (int i = 0; i < 8; i++) {
            float a = i * (float)M_PI / 4.0f;
            line(g, cx + cosf(a) * 7 * k, cy + sinf(a) * 7 * k, cx + cosf(a) * 10.5f * k, cy + sinf(a) * 10.5f * k, 2.4f * k, c);
        }
        g.fillSmoothCircle(cx, cy, S(8, k), c);
        g.fillSmoothCircle(cx, cy, S(3.6f, k), bg);
        break;
    }
    case ICON_DEVICE:
    case ICON_WIFI: {
        int by = cy + S(7, k);
        g.fillArc(cx, by, S(16, k), S(19.5f, k), 225, 315, c);
        g.fillArc(cx, by, S(9, k), S(12.5f, k), 225, 315, c);
        g.fillSmoothCircle(cx, by - S(1.5f, k), S(3, k), c);
        break;
    }
    case ICON_CHECK:
        line(g, cx - 5 * k, cy + 0.5f * k, cx - 1.5f * k, cy + 4 * k, 1.6f * k, c);
        line(g, cx - 1.5f * k, cy + 4 * k, cx + 5.5f * k, cy - 4.5f * k, 1.6f * k, c);
        break;
    case ICON_STAR: {
        float ro = 10 * k, ri = 4.2f * k;
        for (int i = 0; i < 5; i++) {
            float a0 = -M_PI / 2 + i * 2 * M_PI / 5;
            float a1 = a0 + M_PI / 5;
            float a2 = a0 - M_PI / 5;
            g.fillTriangle(cx, cy, cx + cosf(a0) * ro, cy + sinf(a0) * ro, cx + cosf(a1) * ri, cy + sinf(a1) * ri, c);
            g.fillTriangle(cx, cy, cx + cosf(a0) * ro, cy + sinf(a0) * ro, cx + cosf(a2) * ri, cy + sinf(a2) * ri, c);
        }
        break;
    }
    case ICON_PLAY:
        g.fillTriangle(cx - S(5, k), cy - S(8, k), cx - S(5, k), cy + S(8, k), cx + S(8, k), cy, c);
        break;
    case ICON_PAUSE:
        g.fillSmoothRoundRect(cx - S(7, k), cy - S(8, k), S(5, k), S(16, k), S(1.5f, k), c);
        g.fillSmoothRoundRect(cx + S(2, k), cy - S(8, k), S(5, k), S(16, k), S(1.5f, k), c);
        break;
    case ICON_LOCK:
        g.fillSmoothRoundRect(cx - S(8, k), cy - S(2, k), S(16, k), S(12, k), S(2, k), c);
        g.fillArc(cx, cy - S(2, k), S(4, k), S(6.5f, k), 180, 360, c);
        g.fillRect(cx - S(6.5f, k), cy - S(3, k), S(2.5f, k), S(2, k), c);
        g.fillRect(cx + S(4, k), cy - S(3, k), S(2.5f, k), S(2, k), c);
        break;
    }
}

// ---------------------------------------------------------------------------
//  Status bar
// ---------------------------------------------------------------------------
void statusBar(Gfx& g, bool showClock)
{
    g.setTextDatum(middle_left);
    g.setFont(F_SMALLB);
    g.setTextColor(TEXT);
    struct tm t;
    if (showClock) {
        char buf[16];
        if (clk::local(t)) clk::formatHM(buf, sizeof(buf), t.tm_hour, t.tm_min, settings.use12h, false);
        else strcpy(buf, "--:--");
        g.drawString(buf, PAD, 11);
    }

    int x = W - PAD;   // draw right-to-left
    // battery
    int pct = power::batteryPercent();
    if (pct >= 0) {
        uint16_t col = pct <= 15 ? RED : (pct <= 30 ? AMBER : TEXT2);
        g.drawRoundRect(x - 22, 6, 20, 11, 3, col);
        g.fillRect(x - 2, 9, 2, 5, col);
        int fw = (16 * pct + 50) / 100;
        if (fw > 0) g.fillRoundRect(x - 20, 8, fw, 7, 1, col);
        x -= 30;
    }
    // wifi
    net::Mode m = net::mode();
    if (m == net::SETUP_AP) {
        g.setFont(F_TINY);
        int cw = g.textWidth("SETUP") + 10;
        g.fillSmoothRoundRect(x - cw, 3, cw, 16, 8, dim(AMBER, 170));
        g.setTextColor(AMBER);
        g.setTextDatum(middle_center);
        g.drawString("SETUP", x - cw / 2, 11);
        x -= cw + 8;
    } else {
        int bars = m == net::ONLINE ? net::signalBars() : 0;
        for (int i = 0; i < 4; i++) {
            int bh = 3 + i * 3;
            uint16_t col = (m == net::ONLINE && i < bars) ? TEXT : TEXT3;
            if (m == net::CONNECTING) col = (i <= (int)((millis() / 350) % 4)) ? TEXT2 : TEXT3;
            g.fillRect(x - 16 + i * 4, 17 - bh, 3, bh, col);
        }
        x -= 26;
    }
    // alarm bell
    if (alarms::enabledCount() > 0 || alarms::snoozed()) {
        icon(g, ICON_ALARM, x - 6, 11, 12, alarms::snoozed() ? AMBER : TEXT2, BG);
        x -= 18;
    }
    // running activities
    if (focus::state() == focus::RUNNING) {
        g.fillSmoothCircle(x - 4, 11, 4, focus::phase() == focus::FOCUS ? ROSE : GREEN);
        x -= 14;
    }
    if (countdown::state() == countdown::RUNNING) {
        g.fillSmoothCircle(x - 4, 11, 4, AMBER);
        x -= 14;
    }
    if (stopwatch::running()) {
        g.fillSmoothCircle(x - 4, 11, 4, GREEN);
        x -= 14;
    }
}

void header(Gfx& g, const char* title, const char* right, uint16_t rightColor)
{
    g.setFont(F_MEDB);
    g.setTextColor(TEXT);
    g.setTextDatum(middle_left);
    g.drawString(title, PAD, HEADER_Y + 16);
    if (right) {
        g.setFont(F_SMALL);
        g.setTextColor(rightColor);
        g.setTextDatum(middle_right);
        g.drawString(right, W - PAD, HEADER_Y + 17);
    }
}

// ---------------------------------------------------------------------------
//  Footer with key hints
// ---------------------------------------------------------------------------
static int keyChipWidth(Gfx& g, HintKey k)
{
    g.setFont(F_TINY);
    switch (k) {
        case HK_LR:        return 30;
        case HK_LEFT:
        case HK_RIGHT:     return 18;
        case HK_OK:        return g.textWidth("OK") + 10;
        case HK_HOLD_OK:   return g.textWidth("HOLD OK") + 10;
        case HK_HOME:      return 20;
        case HK_HOLD_HOME: return g.textWidth("HOLD") + 22;
    }
    return 20;
}

static void keyChip(Gfx& g, HintKey k, int x, int cy)
{
    int wdt = keyChipWidth(g, k);
    g.fillSmoothRoundRect(x, cy - 8, wdt, 16, 5, SURF2);
    g.setFont(F_TINY);
    g.setTextColor(TEXT2);
    g.setTextDatum(middle_center);
    switch (k) {
        case HK_LR:
            tri(g, x + 9, cy, 4, true, TEXT2);
            tri(g, x + wdt - 9, cy, 4, false, TEXT2);
            break;
        case HK_LEFT:  tri(g, x + wdt / 2, cy, 4, true, TEXT2); break;
        case HK_RIGHT: tri(g, x + wdt / 2, cy, 4, false, TEXT2); break;
        case HK_OK:      g.drawString("OK", x + wdt / 2, cy + 1); break;
        case HK_HOLD_OK: g.drawString("HOLD OK", x + wdt / 2, cy + 1); break;
        case HK_HOME:    house(g, x + wdt / 2, cy + 1, TEXT2); break;
        case HK_HOLD_HOME:
            g.setTextDatum(middle_left);
            g.drawString("HOLD", x + 5, cy + 1);
            house(g, x + wdt - 9, cy + 1, TEXT2);
            break;
    }
}

void footer(Gfx& g, std::initializer_list<Hint> hints)
{
    const int cy = FOOTER_Y + 11;
    const int n = (int)hints.size();
    if (n == 0) return;
    const Hint* hs = hints.begin();
    g.setFont(F_TINY);

    // Fit into the screen width: first tighten the gaps, then drop the
    // label next to the arrow keys (the arrows speak for themselves).
    int gapKey = 4, gapHint = 10;
    bool dropArrowLabel = false;
    auto measure = [&]() {
        int t = 0;
        for (int i = 0; i < n; i++) {
            bool noLabel = dropArrowLabel && hs[i].key == HK_LR;
            t += keyChipWidth(g, hs[i].key) + (noLabel ? 0 : gapKey + g.textWidth(hs[i].label)) + gapHint;
        }
        return t - gapHint;
    };
    int total = measure();
    if (total > W - 8) { gapHint = 7; gapKey = 3; total = measure(); }
    if (total > W - 8) { dropArrowLabel = true; total = measure(); }

    int x = (W - total) / 2;
    if (x < 2) x = 2;
    for (int i = 0; i < n; i++) {
        keyChip(g, hs[i].key, x, cy);
        x += keyChipWidth(g, hs[i].key);
        if (dropArrowLabel && hs[i].key == HK_LR) { x += gapHint; continue; }
        x += gapKey;
        g.setFont(F_TINY);
        g.setTextColor(TEXT3);
        g.setTextDatum(middle_left);
        g.drawString(hs[i].label, x, cy + 1);
        x += g.textWidth(hs[i].label) + gapHint;
    }
}

// ---------------------------------------------------------------------------
//  Primitives
// ---------------------------------------------------------------------------
void ring(Gfx& g, int cx, int cy, int r, int thick, float p, uint16_t fg, uint16_t track)
{
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    g.fillArc(cx, cy, r - thick, r, 0, 360, track);
    if (p <= 0.001f) return;
    float a0 = -90.0f, a1 = -90.0f + 360.0f * p;
    g.fillArc(cx, cy, r - thick, r, a0, a1, fg);
    float rm = r - thick / 2.0f;
    float cr = thick / 2.0f;
    float ra0 = a0 * (float)M_PI / 180.0f, ra1 = a1 * (float)M_PI / 180.0f;
    g.fillSmoothCircle((int)lroundf(cx + cosf(ra0) * rm), (int)lroundf(cy + sinf(ra0) * rm), (int)cr, fg);
    g.fillSmoothCircle((int)lroundf(cx + cosf(ra1) * rm), (int)lroundf(cy + sinf(ra1) * rm), (int)cr, fg);
}

void bar(Gfx& g, int x, int y, int wd, int h, float p, uint16_t fg, uint16_t track)
{
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    g.fillSmoothRoundRect(x, y, wd, h, h / 2, track);
    int fw = (int)(wd * p);
    if (fw >= h) g.fillSmoothRoundRect(x, y, fw, h, h / 2, fg);
    else if (fw > 0) g.fillSmoothCircle(x + h / 2, y + h / 2, h / 2, fg);
}

void checkCircle(Gfx& g, int cx, int cy, int r, bool done, uint16_t color, uint16_t bg)
{
    if (done) {
        g.fillSmoothCircle(cx, cy, r, color);
        icon(g, ICON_CHECK, cx, cy, r * 2 - 2, bg, color);
    } else {
        g.fillSmoothCircle(cx, cy, r, TEXT3);
        g.fillSmoothCircle(cx, cy, r - 2, bg);
    }
}

void toggle(Gfx& g, int x, int y, bool on, uint16_t onColor)
{
    g.fillSmoothRoundRect(x, y, 36, 20, 10, on ? onColor : SURF2);
    g.fillSmoothCircle(on ? x + 26 : x + 10, y + 10, 7, on ? BG : TEXT3);
}

void scrollbar(Gfx& g, int x, int y, int h, int first, int visible, int total)
{
    if (total <= visible) return;
    g.fillSmoothRoundRect(x, y, 3, h, 1, TRACK);
    int th = h * visible / total;
    if (th < 12) th = 12;
    int ty = y + (h - th) * first / (total - visible);
    g.fillSmoothRoundRect(x, ty, 3, th, 1, TEXT3);
}

void selection(Gfx& g, int x, int y, int wd, int h, uint16_t acc)
{
    g.fillSmoothRoundRect(x, y, wd, h, 10, SURF2);
    g.fillSmoothRoundRect(x + 5, y + h / 2 - 8, 3, 16, 1, acc);
}

int chip(Gfx& g, int x, int y, const char* text, uint16_t bg, uint16_t fg, const lgfx::IFont* font)
{
    g.setFont(font);
    int wd = g.textWidth(text) + 14;
    int h = g.fontHeight() + 4;
    g.fillSmoothRoundRect(x, y, wd, h, h / 2, bg);
    g.setTextColor(fg);
    g.setTextDatum(middle_center);
    g.drawString(text, x + wd / 2, y + h / 2 + 1);
    return wd;
}

void textFit(Gfx& g, const char* text, int x, int y, int maxW)
{
    if (g.textWidth(text) <= maxW) { g.drawString(text, x, y); return; }
    char buf[64];
    int n = (int)strlen(text);
    if (n > (int)sizeof(buf) - 4) n = sizeof(buf) - 4;
    int dots = g.textWidth("...");
    while (n > 0) {
        memcpy(buf, text, n);
        buf[n] = 0;
        if (g.textWidth(buf) + dots <= maxW) break;
        n--;
    }
    while (n > 0 && buf[n - 1] == ' ') n--;
    strcpy(buf + n, "...");
    g.drawString(buf, x, y);
}

void centerText(Gfx& g, const char* text, int cx, int cy, const lgfx::IFont* font, uint16_t color, uint16_t)
{
    g.setFont(font);
    g.setTextColor(color);
    g.setTextDatum(middle_center);
    g.drawString(text, cx, cy);
}

void fmtDuration(char* out, int n, uint32_t ms, bool roundUp)
{
    uint32_t s = roundUp ? (ms + 999) / 1000 : ms / 1000;
    uint32_t h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    if (h) snprintf(out, n, "%lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)sec);
    else   snprintf(out, n, "%02lu:%02lu", (unsigned long)m, (unsigned long)sec);
}

}  // namespace w
