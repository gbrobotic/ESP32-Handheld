#include "widgets.h"
#include <Arduino.h>
#include "settings.h"
#include "timekeeper.h"
#include "net.h"
#include "alarms.h"
#include "focus.h"
#include "timers.h"
#include "power.h"
#include "notes.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace theme {

const uint16_t ACCENTS[ACCENT_COUNT] = {
    RGB565(0xFF, 0x5B, 0x1F),    // Signal
    RGB565(0xC8, 0xF0, 0x3C),    // Lime
    RGB565(0x5C, 0xCB, 0xFF),    // Ice
    RGB565(0xFF, 0x3D, 0x3D),    // Red
    RGB565(0x9B, 0x7C, 0xFF),    // Violet
    RGB565(0xF2, 0xF2, 0xF2),    // Mono
};
const uint32_t ACCENTS_RGB[ACCENT_COUNT] = {0xFF5B1F, 0xC8F03C, 0x5CCBFF, 0xFF3D3D, 0x9B7CFF, 0xF2F2F2};
const char* const ACCENT_NAMES[ACCENT_COUNT] = {"Signal", "Lime", "Ice", "Red", "Violet", "Mono"};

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

// ---------------------------------------------------------------------------
//  5x7 dot glyphs (bit 4 = left column)
// ---------------------------------------------------------------------------
struct Glyph { char c; uint8_t w; uint8_t rows[7]; };
const Glyph GLYPHS[] = {
    {'0', 5, {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'1', 5, {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', 5, {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
    {'3', 5, {0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}},
    {'4', 5, {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', 5, {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', 5, {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', 5, {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', 5, {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', 5, {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {':', 1, {0x00, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00}},
    {'.', 1, {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01}},
    {'-', 3, {0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00}},
    {'/', 5, {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10}},
    {'%', 5, {0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}},
    {'A', 5, {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'M', 5, {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'P', 5, {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {' ', 2, {0, 0, 0, 0, 0, 0, 0}},
};

const Glyph* glyph(char c)
{
    for (const Glyph& g : GLYPHS)
        if (g.c == c) return &g;
    return &GLYPHS[sizeof(GLYPHS) / sizeof(GLYPHS[0]) - 1];
}

inline int R(float v) { return (int)lroundf(v); }

void ln(Gfx& g, float x0, float y0, float x1, float y1, float r, uint16_t c)
{
    g.drawWideLine(R(x0), R(y0), R(x1), R(y1), r, c);
}

void ring(Gfx& g, int cx, int cy, float r, float stroke, uint16_t c)
{
    g.fillArc(cx, cy, R(r - stroke), R(r), 0, 360, c);
}

void chevron(Gfx& g, int cx, int cy, bool left, uint16_t c)
{
    if (left) g.fillTriangle(cx + 2, cy - 4, cx + 2, cy + 4, cx - 2, cy, c);
    else      g.fillTriangle(cx - 2, cy - 4, cx - 2, cy + 4, cx + 2, cy, c);
}

}  // namespace

namespace w {

// ===========================================================================
//  Dot matrix
// ===========================================================================
int dotsWidth(const char* text, float pitch)
{
    int cols = 0, n = 0;
    for (const char* p = text; *p; p++, n++) cols += glyph(*p)->w;
    if (n > 1) cols += n - 1;
    return R(cols * pitch);
}

void dots(Gfx& g, const char* text, int x, int cy, float pitch, float r, uint16_t on, uint16_t off, Align a,
          const uint16_t* charColors)
{
    int wd = dotsWidth(text, pitch);
    float x0 = a == LEFT ? x : a == CENTER ? x - wd / 2.0f : x - wd;
    float top = cy - 3 * pitch;
    int idx = 0;
    for (const char* p = text; *p; p++, idx++) {
        const Glyph* gl = glyph(*p);
        uint16_t col = (charColors && charColors[idx]) ? charColors[idx] : on;
        for (int c = 0; c < gl->w; c++) {
            for (int row = 0; row < 7; row++) {
                bool lit = (gl->rows[row] >> (gl->w - 1 - c)) & 1;
                if (!lit && (off == BG || *p == ' ')) continue;
                g.drawSpot(R(x0 + c * pitch + pitch / 2), R(top + row * pitch), r, lit ? col : off);
            }
        }
        x0 += (gl->w + 1) * pitch;
    }
}

void dotRing(Gfx& g, int cx, int cy, int radius, int count, float lit, uint16_t on, uint16_t off, float dotR)
{
    int n = (int)lroundf(lit * count);
    for (int i = 0; i < count; i++) {
        float a = (-90.0f + 360.0f * i / count) * (float)M_PI / 180.0f;
        g.drawSpot(R(cx + cosf(a) * radius), R(cy + sinf(a) * radius), dotR, i < n ? on : off);
    }
}

// ===========================================================================
//  Type
// ===========================================================================
int labelWidth(Gfx& g, const char* s, int tracking)
{
    g.setFont(F_LABEL);
    int wd = 0, n = 0;
    char ch[2] = {0, 0};
    for (const char* p = s; *p; p++, n++) {
        ch[0] = *p;
        wd += g.textWidth(ch);
    }
    return wd + (n > 1 ? (n - 1) * tracking : 0);
}

void label(Gfx& g, const char* s, int x, int cy, uint16_t color, Align a, int tracking)
{
    int wd = labelWidth(g, s, tracking);
    int cx = a == LEFT ? x : a == CENTER ? x - wd / 2 : x - wd;
    g.setFont(F_LABEL);
    g.setTextColor(color);
    g.setTextDatum(middle_left);
    char ch[2] = {0, 0};
    for (const char* p = s; *p; p++) {
        ch[0] = *p;
        g.drawString(ch, cx, cy + 1);
        cx += g.textWidth(ch) + tracking;
    }
}

void text(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a, int maxW)
{
    g.setFont(font);
    g.setTextColor(color);
    g.setTextDatum(a == LEFT ? middle_left : a == CENTER ? middle_center : middle_right);
    if (!maxW || g.textWidth(s) <= maxW) { g.drawString(s, x, cy); return; }
    char buf[96];
    int n = (int)strlen(s);
    if (n > (int)sizeof(buf) - 4) n = sizeof(buf) - 4;
    int ell = g.textWidth("...");
    while (n > 0) {
        memcpy(buf, s, n);
        buf[n] = 0;
        if (g.textWidth(buf) + ell <= maxW) break;
        n--;
    }
    while (n > 0 && buf[n - 1] == ' ') n--;
    strcpy(buf + n, "...");
    g.drawString(buf, x, cy);
}

int wrap(Gfx& g, const char* s, int x, int y, int maxW, int lineH, int firstLine, int maxLines,
         const lgfx::IFont* font, uint16_t color)
{
    g.setFont(font);
    g.setTextColor(color);
    g.setTextDatum(middle_left);
    char line[128];
    int lineNo = 0;
    const char* p = s;
    while (*p) {
        // take as many words as fit
        int len = 0, best = 0;
        const char* q = p;
        while (true) {
            while (*q && *q != ' ' && *q != '\n') q++;
            int cand = (int)(q - p);
            if (cand >= (int)sizeof(line)) cand = sizeof(line) - 1;
            memcpy(line, p, cand);
            line[cand] = 0;
            if (g.textWidth(line) > maxW && best > 0) break;
            best = cand;
            if (!*q || *q == '\n' || cand >= (int)sizeof(line) - 1) break;
            q++;
        }
        len = best;
        if (len == 0) {              // a single word wider than the line: hard cut
            while (p[len] && p[len] != '\n' && len < (int)sizeof(line) - 1) {
                line[len] = p[len];
                line[len + 1] = 0;
                if (g.textWidth(line) > maxW) break;
                len++;
            }
            if (!len) len = 1;
        }
        memcpy(line, p, len);
        line[len] = 0;
        if (lineNo >= firstLine && lineNo < firstLine + maxLines)
            g.drawString(line, x, y + (lineNo - firstLine) * lineH + lineH / 2);
        lineNo++;
        p += len;
        if (*p == '\n') p++;
        while (*p == ' ') p++;
    }
    return lineNo;
}

int richWidth(Gfx& g, const char* s, const lgfx::IFont* font)
{
    g.setFont(font);
    int wd = 0;
    char buf[2] = {0, 0};
    for (const char* p = s; *p; p++) {
        if (*p >= 1 && *p <= 3) { wd += 12; continue; }
        buf[0] = *p;
        wd += g.textWidth(buf);
    }
    return wd;
}

void rich(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a)
{
    int wd = richWidth(g, s, font);
    int cx = a == LEFT ? x : a == CENTER ? x - wd / 2 : x - wd;
    g.setFont(font);
    g.setTextColor(color);
    g.setTextDatum(middle_left);
    char run[96];
    int rl = 0;
    auto flush = [&]() {
        if (!rl) return;
        run[rl] = 0;
        g.drawString(run, cx, cy);
        cx += g.textWidth(run);
        rl = 0;
    };
    for (const char* p = s; *p; p++) {
        if (*p >= 1 && *p <= 3) {
            flush();
            int mx = cx + 6;
            if (*p == 1) chevron(g, mx, cy, true, color);
            else if (*p == 3) chevron(g, mx, cy, false, color);
            else g.fillSmoothCircle(mx, cy, 4, accent());
            cx += 12;
            continue;
        }
        if (rl < (int)sizeof(run) - 1) run[rl++] = *p;
    }
    flush();
}

void fmtClock(char* out, int n, uint32_t ms, bool roundUp)
{
    uint32_t s = roundUp ? (ms + 999) / 1000 : ms / 1000;
    uint32_t h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    if (h) snprintf(out, n, "%lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)sec);
    else   snprintf(out, n, "%02lu:%02lu", (unsigned long)m, (unsigned long)sec);
}

// ===========================================================================
//  Chrome
// ===========================================================================
void statusBar(Gfx& g, bool showTime)
{
    const int cy = 11;
    if (showTime) {
        char buf[16];
        struct tm t;
        if (clk::local(t)) clk::formatHM(buf, sizeof(buf), t.tm_hour, t.tm_min, settings.use12h, false);
        else strcpy(buf, "--:--");
        text(g, buf, PAD, cy, F_LABEL, TEXT2);
    }
    int x = W - PAD;
    int pct = power::batteryPercent();
    if (pct >= 0) {
        uint16_t c = pct <= 15 ? RED : TEXT3;
        g.drawRoundRect(x - 17, cy - 4, 15, 9, 2, c);
        g.fillRect(x - 2, cy - 2, 2, 5, c);
        int fw = (11 * pct + 50) / 100;
        if (fw > 0) g.fillRect(x - 15, cy - 2, fw, 5, c);
        x -= 24;
    }
    net::Mode m = net::mode();
    if (m == net::SETUP_AP) {
        label(g, "SETUP", x, cy, AMBER, RIGHT);
        x -= labelWidth(g, "SETUP") + 8;
    } else {
        int bars = m == net::ONLINE ? net::signalBars() : 0;
        int lit = bars >= 4 ? 3 : bars >= 2 ? 2 : bars >= 1 ? 1 : 0;
        if (m == net::ONLINE && lit == 0) lit = 1;
        for (int i = 0; i < 3; i++) {
            int bh = 3 + i * 3;
            uint16_t c = (m == net::ONLINE && i < lit) ? TEXT2 : TEXT4;
            if (m == net::CONNECTING) c = (i <= (int)((millis() / 350) % 3)) ? TEXT3 : TEXT4;
            g.fillRect(x - 11 + i * 4, cy + 4 - bh, 2, bh, c);
        }
        x -= 18;
    }
    int pending = notes::pendingCount();
    if (pending) {
        char b[8];
        snprintf(b, sizeof(b), "%d", pending);
        label(g, b, x, cy, TEXT3, RIGHT, 0);
        x -= labelWidth(g, b, 0) + 2;
        icon(g, ICON_UPLOAD, x - 4, cy, 11, TEXT3);
        x -= 14;
    }
    if (alarms::enabledCount() > 0 || alarms::snoozed()) {
        icon(g, ICON_BELL, x - 5, cy, 11, alarms::snoozed() ? AMBER : TEXT3);
        x -= 15;
    }
    bool running = focus::state() == focus::RUNNING || countdown::state() == countdown::RUNNING || stopwatch::running();
    if (running) g.fillSmoothCircle(x - 3, cy, 3, accent());
}

void header(Gfx& g, const char* lbl, const char* right)
{
    g.fillSmoothCircle(PAD + 2, HEAD_Y, 3, accent());
    label(g, lbl, PAD + 12, HEAD_Y, TEXT2, LEFT, 2);
    if (right && *right) label(g, right, W - PAD, HEAD_Y, TEXT3, RIGHT, 1);
}

void softkeys(Gfx& g, const char* left, const char* center, const char* right)
{
    const int cy = KEYS_Y;
    if (left && *left) {
        chevron(g, PAD + 2, cy, true, TEXT3);
        label(g, left, PAD + 10, cy, TEXT3, LEFT, 1);
    }
    if (right && *right) {
        chevron(g, W - PAD - 2, cy, false, TEXT3);
        label(g, right, W - PAD - 10, cy, TEXT3, RIGHT, 1);
    }
    if (center && *center) {
        int wd = labelWidth(g, center, 1) + 10;
        int x = W / 2 - wd / 2;
        g.fillSmoothCircle(x + 3, cy, 3, accent());
        label(g, center, x + 10, cy, TEXT2, LEFT, 1);
    }
}

void pageDots(Gfx& g, int count, int current, int cy)
{
    const int gap = 10;
    int x0 = W / 2 - (count - 1) * gap / 2;
    for (int i = 0; i < count; i++) {
        int x = x0 + i * gap;
        if (i == current) g.fillSmoothRoundRect(x - 6, cy - 2, 12, 4, 2, accent());
        else g.fillSmoothCircle(x, cy, 2, TEXT4);
    }
}

// ===========================================================================
//  Icons (24 px grid, scaled to `size`)
// ===========================================================================
void icon(Gfx& g, Icon id, int cx, int cy, int size, uint16_t c, uint16_t bg)
{
    const float k = size / 24.0f;
    const float sw = size >= 20 ? 1.1f * k + 0.35f : 0.9f;     // stroke half-width
    switch (id) {
    case ICON_MIC: {
        int w2 = R(4.5f * k), top = cy - R(10 * k), h = R(13 * k);
        g.fillSmoothRoundRect(cx - w2, top, 2 * w2 + 1, h, w2, c);
        if (size >= 18) g.fillSmoothRoundRect(cx - w2 + R(2 * sw), top + R(2 * sw), 2 * w2 + 1 - R(4 * sw), h - R(4 * sw),
                                              w2 - R(2 * sw) > 0 ? w2 - R(2 * sw) : 1, bg);
        g.fillArc(cx, cy - R(1 * k), R(7.5f * k - sw), R(7.5f * k + sw), 0, 180, c);
        ln(g, cx, cy + 6.5f * k, cx, cy + 10 * k, sw, c);
        ln(g, cx - 4 * k, cy + 10.5f * k, cx + 4 * k, cy + 10.5f * k, sw, c);
        break;
    }
    case ICON_CHECK:
        ln(g, cx - 6 * k, cy + 0.5f * k, cx - 2 * k, cy + 4.5f * k, sw * 1.2f, c);
        ln(g, cx - 2 * k, cy + 4.5f * k, cx + 6.5f * k, cy - 5 * k, sw * 1.2f, c);
        break;
    case ICON_TASKS: {
        int s = R(18 * k);
        g.fillSmoothRoundRect(cx - s / 2, cy - s / 2, s, s, R(5 * k), c);
        int t = R(2 * sw);
        g.fillSmoothRoundRect(cx - s / 2 + t, cy - s / 2 + t, s - 2 * t, s - 2 * t, R(5 * k) - t > 0 ? R(5 * k) - t : 1, bg);
        ln(g, cx - 4.5f * k, cy + 0.5f * k, cx - 1.5f * k, cy + 3.5f * k, sw, c);
        ln(g, cx - 1.5f * k, cy + 3.5f * k, cx + 5 * k, cy - 4 * k, sw, c);
        break;
    }
    case ICON_FLAME:
        g.fillSmoothCircle(cx, cy + R(4 * k), R(7 * k), c);
        g.fillTriangle(cx - R(6.8f * k), cy + R(2.5f * k), cx + R(6.8f * k), cy + R(2.5f * k), cx + R(1.5f * k), cy - R(11 * k), c);
        g.fillSmoothCircle(cx, cy + R(6 * k), R(3 * k), bg);
        break;
    case ICON_FOCUS:
        ring(g, cx, cy, 10 * k, 2 * sw, c);
        ring(g, cx, cy, 5.5f * k, 2 * sw, c);
        g.fillSmoothCircle(cx, cy, R(1.6f * k) > 0 ? R(1.6f * k) : 1, c);
        break;
    case ICON_TIMER: {
        float hw = 6.5f * k, hh = 9.5f * k;
        ln(g, cx - hw - 1.5f * k, cy - hh, cx + hw + 1.5f * k, cy - hh, sw, c);
        ln(g, cx - hw - 1.5f * k, cy + hh, cx + hw + 1.5f * k, cy + hh, sw, c);
        ln(g, cx - hw, cy - hh, cx + hw * 0.1f, cy, sw, c);
        ln(g, cx + hw, cy - hh, cx - hw * 0.1f, cy, sw, c);
        ln(g, cx - hw, cy + hh, cx + hw * 0.1f, cy, sw, c);
        ln(g, cx + hw, cy + hh, cx - hw * 0.1f, cy, sw, c);
        g.fillTriangle(cx - R(hw * 0.7f), cy + R(hh) - 1, cx + R(hw * 0.7f), cy + R(hh) - 1, cx, cy + R(3 * k), c);
        break;
    }
    case ICON_STOPWATCH:
        ring(g, cx, cy + R(2 * k), 9 * k, 2 * sw, c);
        ln(g, cx - 2.5f * k, cy - 10.5f * k, cx + 2.5f * k, cy - 10.5f * k, sw, c);
        ln(g, cx, cy + 2 * k, cx + 3 * k, cy - 2.5f * k, sw, c);
        break;
    case ICON_BELL: {
        int top = cy - R(8 * k);
        g.fillSmoothCircle(cx, top + R(6 * k), R(6.5f * k), c);
        g.fillRect(cx - R(6.5f * k), top + R(6 * k), R(13 * k) + 1, R(8 * k), c);
        g.fillSmoothRoundRect(cx - R(9.5f * k), cy + R(5 * k), R(19 * k) + 1, R(3 * k) > 1 ? R(3 * k) : 2, 1, c);
        g.fillSmoothCircle(cx, cy + R(10 * k), R(2.2f * k) > 0 ? R(2.2f * k) : 1, c);
        break;
    }
    case ICON_CHART: {
        int bw = R(4 * k) > 1 ? R(4 * k) : 2, gap = R(3 * k) > 0 ? R(3 * k) : 1, base = cy + R(9 * k);
        int hts[3] = {R(8 * k), R(14 * k), R(18 * k)};
        int x = cx - (3 * bw + 2 * gap) / 2;
        for (int i = 0; i < 3; i++) {
            g.fillSmoothRoundRect(x, base - hts[i], bw, hts[i], 1, c);
            x += bw + gap;
        }
        break;
    }
    case ICON_GEAR:
        for (int i = 0; i < 8; i++) {
            float a = i * (float)M_PI / 4.0f;
            ln(g, cx + cosf(a) * 6.5f * k, cy + sinf(a) * 6.5f * k, cx + cosf(a) * 10 * k, cy + sinf(a) * 10 * k, 2.2f * k, c);
        }
        g.fillSmoothCircle(cx, cy, R(7.5f * k), c);
        g.fillSmoothCircle(cx, cy, R(3.4f * k), bg);
        break;
    case ICON_WIFI: {
        int by = cy + R(7 * k);
        g.fillArc(cx, by, R(15 * k), R(15 * k + 2 * sw), 225, 315, c);
        g.fillArc(cx, by, R(9 * k), R(9 * k + 2 * sw), 225, 315, c);
        g.fillSmoothCircle(cx, by - R(1.5f * k), R(2.5f * k) > 0 ? R(2.5f * k) : 1, c);
        break;
    }
    case ICON_STAR: {
        float ro = 10 * k, ri = 4.2f * k;
        for (int i = 0; i < 5; i++) {
            float a0 = -M_PI / 2 + i * 2 * M_PI / 5, a1 = a0 + M_PI / 5, a2 = a0 - M_PI / 5;
            g.fillTriangle(cx, cy, R(cx + cosf(a0) * ro), R(cy + sinf(a0) * ro), R(cx + cosf(a1) * ri), R(cy + sinf(a1) * ri), c);
            g.fillTriangle(cx, cy, R(cx + cosf(a0) * ro), R(cy + sinf(a0) * ro), R(cx + cosf(a2) * ri), R(cy + sinf(a2) * ri), c);
        }
        break;
    }
    case ICON_UPLOAD:
        ln(g, cx, cy - 7 * k, cx, cy + 5 * k, sw, c);
        ln(g, cx, cy - 7 * k, cx - 5 * k, cy - 2 * k, sw, c);
        ln(g, cx, cy - 7 * k, cx + 5 * k, cy - 2 * k, sw, c);
        ln(g, cx - 7 * k, cy + 9 * k, cx + 7 * k, cy + 9 * k, sw, c);
        break;
    case ICON_NOTE:
        ln(g, cx - 8 * k, cy - 6 * k, cx + 8 * k, cy - 6 * k, sw, c);
        ln(g, cx - 8 * k, cy, cx + 8 * k, cy, sw, c);
        ln(g, cx - 8 * k, cy + 6 * k, cx + 2 * k, cy + 6 * k, sw, c);
        break;
    case ICON_ARROW:
        ln(g, cx - 7 * k, cy, cx + 7 * k, cy, sw, c);
        ln(g, cx + 7 * k, cy, cx + 2 * k, cy - 5 * k, sw, c);
        ln(g, cx + 7 * k, cy, cx + 2 * k, cy + 5 * k, sw, c);
        break;
    }
}

// ===========================================================================
//  Parts
// ===========================================================================
void checkCircle(Gfx& g, int cx, int cy, int r, bool done, uint16_t bg)
{
    if (done) {
        g.fillSmoothCircle(cx, cy, r, accent());
        icon(g, ICON_CHECK, cx, cy, r * 2 - 1, BG, accent());
    } else {
        g.fillSmoothCircle(cx, cy, r, TEXT3);
        g.fillSmoothCircle(cx, cy, r - 2, bg);
    }
}

void toggle(Gfx& g, int x, int cy, bool on)
{
    g.fillSmoothRoundRect(x, cy - 8, 30, 16, 8, on ? accent() : SURF2);
    g.fillSmoothCircle(on ? x + 22 : x + 8, cy, 5, on ? BG : TEXT3);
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

void selection(Gfx& g, int x, int y, int wd, int h)
{
    g.fillSmoothRoundRect(x, y, wd, h, 10, SURF2);
}

void scrollbar(Gfx& g, int x, int y, int h, int first, int visible, int total)
{
    if (total <= visible) return;
    g.fillSmoothRoundRect(x, y, 2, h, 1, TRACK);
    int th = h * visible / total;
    if (th < 12) th = 12;
    int ty = y + (h - th) * first / (total - visible);
    g.fillSmoothRoundRect(x, ty, 2, th, 1, TEXT3);
}

void waveform(Gfx& g, const uint8_t* lv, int n, int x, int cy, int wd, int h, uint16_t color)
{
    if (n <= 0) return;
    float step = (float)wd / n;
    for (int i = 0; i < n; i++) {
        int bh = 2 + lv[i] * (h - 2) / 100;
        int bx = x + (int)(i * step + step / 2);
        uint16_t c = i >= n - 3 ? color : mix(color, BG, (uint8_t)(90 - 90 * i / n));
        g.fillSmoothRoundRect(bx - 1, cy - bh / 2, 3, bh, 1, c);
    }
}

}  // namespace w
