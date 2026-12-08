#include "widgets.h"
#include <Arduino.h>
#include <string.h>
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

namespace {

inline int R(float v) { return (int)lroundf(v); }

void ln(Gfx& g, float x0, float y0, float x1, float y1, float r, uint16_t c)
{
    g.drawWideLine(R(x0), R(y0), R(x1), R(y1), r, c);
}

void circleStroke(Gfx& g, int cx, int cy, float r, float stroke, uint16_t c)
{
    g.fillArc(cx, cy, R(r - stroke), R(r), 0, 360, c);
}

void chevron(Gfx& g, int cx, int cy, bool left, int size, uint16_t c)
{
    float h = size / 2.0f, d = size / 3.5f;
    float tip = left ? cx - d : cx + d, back = left ? cx + d : cx - d;
    g.drawWideLine(R(back), R(cy - h), R(tip), cy, 0.7f, c);
    g.drawWideLine(R(tip), cy, R(back), R(cy + h), 0.7f, c);
}

// Bytes in the UTF-8 sequence starting at p
int u8len(const char* p)
{
    uint8_t c = (uint8_t)*p;
    if (c < 0x80) return 1;
    if ((c >> 5) == 6) return 2;
    if ((c >> 4) == 14) return 3;
    if ((c >> 3) == 30) return 4;
    return 1;
}

// Copies one UTF-8 character into out (NUL-terminated); returns its length
int u8char(const char* p, char* out)
{
    int n = u8len(p);
    for (int i = 0; i < n; i++) {
        if (!p[i]) { n = i; break; }
        out[i] = p[i];
    }
    out[n] = 0;
    return n ? n : 1;
}

void blend(Gfx& g, int x, int y, uint16_t c, float a)
{
    if (a <= 0.01f) return;
    if (a >= 0.99f || !display::buffered()) { if (a > 0.45f) g.drawPixel(x, y, c); return; }
    g.drawPixel(x, y, mix(g.readPixel(x, y), c, (uint8_t)(a * 255.0f)));
}

int baselineFor(const lgfx::IFont* f, int cy) { return cy + (capHeight(f) + 1) / 2; }

uint8_t baseDatum(Align a)
{
    return a == LEFT ? baseline_left : a == CENTER ? baseline_center : baseline_right;
}

}  // namespace

namespace w {

// ===========================================================================
//  Type
// ===========================================================================
int textWidth(Gfx& g, const char* s, const lgfx::IFont* font)
{
    g.setFont(font);
    return g.textWidth(s);
}

void textAt(Gfx& g, const char* s, int x, int baseline, const lgfx::IFont* font, uint16_t color, Align a, int maxW)
{
    g.setFont(font);
    g.setTextColor(color);
    g.setTextDatum(baseDatum(a));
    if (!maxW || g.textWidth(s) <= maxW) { g.drawString(s, x, baseline); return; }
    // too wide: cut at a character boundary and end with an ellipsis
    char buf[112];
    int n = (int)strlen(s);
    if (n > (int)sizeof(buf) - 4) n = sizeof(buf) - 4;
    memcpy(buf, s, n);
    buf[n] = 0;
    static const char ELL[] = "\xE2\x80\xA6";      // …
    int ell = g.textWidth(ELL);
    while (n > 0) {
        while (n > 0 && ((uint8_t)buf[n] & 0xC0) == 0x80) n--;      // keep whole characters
        buf[n] = 0;
        if (g.textWidth(buf) + ell <= maxW) break;
        n--;
    }
    while (n > 0 && buf[n - 1] == ' ') n--;
    strcpy(buf + n, ELL);
    g.drawString(buf, x, baseline);
}

void text(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a, int maxW)
{
    textAt(g, s, x, baselineFor(font, cy), font, color, a, maxW);
}

int wrap(Gfx& g, const char* s, int x, int y, int maxW, int lineH, int firstLine, int maxLines,
         const lgfx::IFont* font, uint16_t color)
{
    g.setFont(font);
    g.setTextColor(color);
    g.setTextDatum(baseline_left);
    const int base = (lineH + capHeight(font) + 1) / 2;       // baseline inside each line box
    char line[128];
    int lineNo = 0;
    const char* p = s;
    while (*p) {
        // take as many words as fit
        int best = 0;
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
        int len = best;
        memcpy(line, p, len);
        line[len] = 0;
        if (len == 0 || g.textWidth(line) > maxW) {        // one word wider than the line: hard cut
            len = 0;
            while (p[len] && p[len] != '\n' && len < (int)sizeof(line) - 5) {
                int cl = u8len(p + len);
                for (int k = 1; k < cl; k++) if (!p[len + k]) { cl = k; break; }   // cut-off sequence at the end
                memcpy(line, p, len + cl);
                line[len + cl] = 0;
                if (g.textWidth(line) > maxW && len > 0) break;
                len += cl;
            }
            if (!len) len = 1;
        }
        memcpy(line, p, len);
        line[len] = 0;
        if (lineNo >= firstLine && lineNo < firstLine + maxLines)
            g.drawString(line, x, y + (lineNo - firstLine) * lineH + base);
        lineNo++;
        p += len;
        if (*p == '\n') p++;
        while (*p == ' ') p++;
    }
    return lineNo;
}

// Mono ':' and '.' sit in a full-width cell; labels tuck them in so "09:41" reads as a time
inline bool narrow(char c) { return c == ':' || c == '.'; }
constexpr int NARROW = 3;

int labelWidth(Gfx& g, const char* s, int tracking)
{
    g.setFont(F_LABEL);
    int wd = 0, n = 0;
    char ch[5];
    for (const char* p = s; *p; n++) {
        p += u8char(p, ch);
        if (ch[0] >= 'a' && ch[0] <= 'z') ch[0] -= 32;
        wd += narrow(ch[0]) ? NARROW : g.textWidth(ch);
    }
    return wd + (n > 1 ? (n - 1) * tracking : 0);
}

void label(Gfx& g, const char* s, int x, int cy, uint16_t color, Align a, int tracking)
{
    int wd = labelWidth(g, s, tracking);
    int cx = a == LEFT ? x : a == CENTER ? x - wd / 2 : x - wd;
    g.setFont(F_LABEL);
    g.setTextColor(color);
    g.setTextDatum(baseline_left);
    int base = baselineFor(F_LABEL, cy);
    char ch[5];
    for (const char* p = s; *p;) {
        p += u8char(p, ch);
        if (ch[0] >= 'a' && ch[0] <= 'z') ch[0] -= 32;
        if (narrow(ch[0])) {
            int cw = g.textWidth(ch);
            g.drawString(ch, cx - (cw - NARROW) / 2, base);
            cx += NARROW + tracking;
            continue;
        }
        g.drawString(ch, cx, base);
        cx += g.textWidth(ch) + tracking;
    }
}

int numWidth(Gfx& g, const char* s, const lgfx::IFont* font, bool tabular)
{
    g.setFont(font);
    if (!tabular) return g.textWidth(s);
    int digit = g.textWidth("0"), wd = 0;
    char ch[5];
    for (const char* p = s; *p;) {
        p += u8char(p, ch);
        wd += (ch[0] >= '0' && ch[0] <= '9') ? digit : g.textWidth(ch);
    }
    return wd;
}

void num(Gfx& g, const char* s, int x, int baseline, const lgfx::IFont* font, uint16_t color, Align a, bool tabular)
{
    if (!tabular) { textAt(g, s, x, baseline, font, color, a); return; }
    int wd = numWidth(g, s, font, true);
    int cx = a == LEFT ? x : a == CENTER ? x - wd / 2 : x - wd;
    g.setFont(font);
    g.setTextColor(color);
    g.setTextDatum(baseline_center);
    int digit = g.textWidth("0");
    char ch[5];
    for (const char* p = s; *p;) {
        p += u8char(p, ch);
        int cw = (ch[0] >= '0' && ch[0] <= '9') ? digit : g.textWidth(ch);
        g.drawString(ch, cx + cw / 2, baseline);
        cx += cw;
    }
}

void fmtClock(char* out, int n, uint32_t ms, bool roundUp)
{
    uint32_t s = roundUp ? (ms + 999) / 1000 : ms / 1000;
    uint32_t h = s / 3600, m = (s / 60) % 60, sec = s % 60;
    if (h) snprintf(out, n, "%lu:%02lu:%02lu", (unsigned long)h, (unsigned long)m, (unsigned long)sec);
    else   snprintf(out, n, "%02lu:%02lu", (unsigned long)m, (unsigned long)sec);
}

void clockText(char* out, int n, int hour, int minute)
{
    int hh = hour;
    if (settings.use12h) { hh %= 12; if (!hh) hh = 12; }
    snprintf(out, n, "%d:%02d", hh, minute);
}

int richWidth(Gfx& g, const char* s, const lgfx::IFont* font)
{
    g.setFont(font);
    int wd = 0;
    char ch[5];
    for (const char* p = s; *p;) {
        if (*p >= 1 && *p <= 3) { wd += 12; p++; continue; }
        p += u8char(p, ch);
        wd += g.textWidth(ch);
    }
    return wd;
}

void rich(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a)
{
    int wd = richWidth(g, s, font);
    int cx = a == LEFT ? x : a == CENTER ? x - wd / 2 : x - wd;
    int base = baselineFor(font, cy);
    int cap = capHeight(font);
    char run[112];
    int rl = 0;
    auto flush = [&]() {
        if (!rl) return;
        run[rl] = 0;
        g.setFont(font);
        g.setTextColor(color);
        g.setTextDatum(baseline_left);
        g.drawString(run, cx, base);
        cx += g.textWidth(run);
        rl = 0;
    };
    for (const char* p = s; *p; p++) {
        if (*p >= 1 && *p <= 3) {
            flush();
            int mx = cx + 6, my = base - cap / 2;
            if (*p == 1) chevron(g, mx, my, true, cap > 9 ? 9 : 7, color);
            else if (*p == 3) chevron(g, mx, my, false, cap > 9 ? 9 : 7, color);
            else g.fillSmoothCircle(mx, my, cap > 9 ? 4 : 3, accent());
            cx += 12;
            continue;
        }
        if (rl < (int)sizeof(run) - 1) run[rl++] = *p;
    }
    flush();
}

// ===========================================================================
//  Chrome
// ===========================================================================
void ribbon(Gfx& g, int length)
{
    const int x = RIB_X, wd = RIB_W, notch = 6;
    uint16_t c = accent();
    if (length < notch + 2) length = notch + 2;
    g.fillRect(x, 0, wd, length - notch, c);
    int mid = x + wd / 2;
    g.fillTriangle(x, length - notch, mid, length - notch, x, length, c);
    g.fillTriangle(mid, length - notch, x + wd - 1, length - notch, x + wd - 1, length, c);
    g.drawWideLine(x, length, mid, length - notch, 0.5f, c);           // soften the notch
    g.drawWideLine(x + wd - 1, length, mid, length - notch, 0.5f, c);
}

void statusBar(Gfx& g, bool showTime)
{
    const int cy = STATUS_Y;
    if (showTime) {
        char buf[16];
        struct tm t;
        if (clk::local(t)) {
            clockText(buf, sizeof(buf), t.tm_hour, t.tm_min);
            if (settings.use12h) strcat(buf, t.tm_hour < 12 ? " AM" : " PM");
        } else {
            strcpy(buf, "--:--");
        }
        text(g, buf, PAD, cy, F_SMALL, TEXT2);
    }
    int x = RIB_X - 10;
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
            g.fillRect(x - 10 + i * 4, cy + 4 - bh, 2, bh, c);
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

void rule(Gfx& g, int y, int x0, int x1)
{
    g.drawFastHLine(x0, y, x1 - x0, LINE);
}

void header(Gfx& g, const char* title, const char* right)
{
    int rw = (right && *right) ? labelWidth(g, right) + 12 : 0;
    textAt(g, title, PAD, HEAD_Y, F_TITLE, TEXT, LEFT, W - 2 * PAD - rw);
    if (rw) label(g, right, W - PAD, HEAD_Y - (capHeight(F_LABEL) + 1) / 2, TEXT3, RIGHT);
    rule(g, RULE_Y);
}

void softkeys(Gfx& g, const char* left, const char* center, const char* right)
{
    // v4.2: Back and More need a HOLD of the key (a tap moves the selection),
    // so they read "HOLD BACK" / "HOLD MORE", with "HOLD" dimmed and no chevron.
    const bool holdL = left && !strcmp(left, "Back");
    const bool holdR = right && !strcmp(right, "More");
    const int cy = KEYS_Y;
    rule(g, 290, 0, W);
    if (left && *left) {
        if (holdL) {
            label(g, "Hold", PAD, cy, TEXT4, LEFT, 1);
            label(g, "Back", PAD + labelWidth(g, "Hold ", 1), cy, TEXT2, LEFT, 1);
        } else {
            chevron(g, PAD + 2, cy, true, 7, TEXT3);
            label(g, left, PAD + 11, cy, TEXT2, LEFT, 1);
        }
    }
    if (right && *right) {
        if (holdR) {
            label(g, "More", W - PAD, cy, TEXT2, RIGHT, 1);
            label(g, "Hold", W - PAD - labelWidth(g, " More", 1), cy, TEXT4, RIGHT, 1);
        } else {
            chevron(g, W - PAD - 2, cy, false, 7, TEXT3);
            label(g, right, W - PAD - 11, cy, TEXT2, RIGHT, 1);
        }
    }
    if (center && *center) {
        int wd = labelWidth(g, center, 1) + 11;
        int x = W / 2 - wd / 2;
        g.fillSmoothCircle(x + 3, cy, 3, accent());
        label(g, center, x + 11, cy, TEXT, LEFT, 1);
    }
}

void pager(Gfx& g, int count, int current, int cy)
{
    const int dash = 6, cur = 16, gap = 4;
    int total = (count - 1) * (dash + gap) + cur;
    int x = W / 2 - total / 2;
    for (int i = 0; i < count; i++) {
        int wd = i == current ? cur : dash;
        g.fillRect(x, cy - 1, wd, 2, i == current ? TEXT : TEXT4);
        x += wd + gap;
    }
}

// ===========================================================================
//  Icons (24 px grid, scaled to `size`)
// ===========================================================================
void icon(Gfx& g, Icon id, int cx, int cy, int size, uint16_t c, uint16_t bg)
{
    const float k = size / 24.0f;
    const float sw = size >= 20 ? 1.0f * k + 0.3f : 0.85f;     // stroke half-width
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
        circleStroke(g, cx, cy, 10 * k, 2 * sw, c);
        circleStroke(g, cx, cy, 5.5f * k, 2 * sw, c);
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
        circleStroke(g, cx, cy + R(2 * k), 9 * k, 2 * sw, c);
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
        g.fillSmoothCircle(cx, cy, r, MARK);
        icon(g, ICON_CHECK, cx, cy, r * 2 - 2, bg, MARK);
    } else {
        arc(g, cx, cy, r - 0.5f, 1.1f, 0, 360, TEXT3);
    }
}

void toggle(Gfx& g, int x, int cy, bool on)
{
    g.fillSmoothRoundRect(x, cy - 8, 30, 16, 8, on ? MARK : TRACK);
    g.fillSmoothCircle(on ? x + 22 : x + 8, cy, 5, on ? BG : TEXT3);
}

void bar(Gfx& g, int x, int y, int wd, int h, float p, uint16_t fg, uint16_t track)
{
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    g.fillRect(x, y, wd, h, track);
    int fw = (int)(wd * p + 0.5f);
    if (fw > 0) g.fillRect(x, y, fw, h, fg);
}

void selection(Gfx& g, int y, int h)
{
    g.fillRect(0, y, W, h, SURF);
    g.fillRect(0, y, 3, h, accent());
}

void scrollbar(Gfx& g, int x, int y, int h, int first, int visible, int total)
{
    if (total <= visible) return;
    g.fillRect(x, y, 2, h, LINE);
    int th = h * visible / total;
    if (th < 12) th = 12;
    int ty = y + (h - th) * first / (total - visible);
    g.fillRect(x, ty, 2, th, TEXT3);
}

void waveform(Gfx& g, const uint8_t* lv, int n, int x, int cy, int wd, int h, uint16_t color, uint16_t faint)
{
    if (n <= 0) return;
    float step = (float)wd / n;
    for (int i = 0; i < n; i++) {
        int bh = 2 + lv[i] * (h - 2) / 100;
        int bx = x + (int)(i * step + step / 2);
        uint8_t age = (uint8_t)(n > 1 ? 200 - 200 * i / (n - 1) : 0);        // older bars fade
        g.fillRect(bx, cy - bh / 2, 2, bh, mix(color, faint, age));
    }
}

void arc(Gfx& g, int cx, int cy, float r, float width, float from, float to, uint16_t color)
{
    if (to <= from) return;
    bool full = to - from >= 359.9f;
    float half = width / 2.0f;
    float rin = r - half - 1.0f, rout = r + half + 1.0f;
    if (rin < 0) rin = 0;
    int y0 = (int)floorf(cy - rout), y1 = (int)ceilf(cy + rout);
    for (int y = y0; y <= y1; y++) {
        float dy = y - cy;
        float o2 = rout * rout - dy * dy;
        if (o2 < 0) continue;
        float xo = sqrtf(o2);
        float i2 = rin * rin - dy * dy;
        float xi = i2 > 0 ? sqrtf(i2) : 0;
        for (int side = 0; side < 2; side++) {
            int xa = side ? (int)floorf(cx + xi) : (int)floorf(cx - xo);
            int xb = side ? (int)ceilf(cx + xo) : (int)ceilf(cx - xi);
            if (!side && xi == 0) xb = (int)ceilf(cx + xo);          // the row crosses the hole: one span
            if (side && xi == 0) break;
            for (int x = xa; x <= xb; x++) {
                float dx = x - cx;
                float d = sqrtf(dx * dx + dy * dy);
                float cov = half + 0.5f - fabsf(d - r);
                if (cov <= 0) continue;
                if (cov > 1) cov = 1;
                if (!full) {
                    float a = atan2f(dx, -dy) * 57.29578f;           // 0 at the top, clockwise
                    if (a < 0) a += 360.0f;
                    float f = from, t = to;
                    while (f >= 360.0f) { f -= 360.0f; t -= 360.0f; }
                    if (!((a >= f && a <= t) || (a + 360.0f >= f && a + 360.0f <= t))) continue;
                }
                blend(g, x, y, color, cov);
            }
        }
    }
    if (!full) {                                                     // round caps
        for (float a : {from, to}) {
            float rad = a * 0.0174533f;
            float px = cx + sinf(rad) * r, py = cy - cosf(rad) * r;
            g.drawSpot(R(px), R(py), half, color);
        }
    }
}

void ring(Gfx& g, int cx, int cy, int r, float p, uint16_t color)
{
    if (p < 0) p = 0;
    if (p > 1) p = 1;
    arc(g, cx, cy, r, 1.0f, 0, 360, LINE);
    if (p > 0.001f) arc(g, cx, cy, r, 3.0f, 0, 360.0f * p, color);
    float rad = 360.0f * p * 0.0174533f;
    g.fillSmoothCircle(R(cx + sinf(rad) * r), R(cy - cosf(rad) * r), 4, color);
}

void dayLine(Gfx& g, int y, int x0, int x1)
{
    rule(g, y, x0, x1);
    for (int h = 6; h <= 24; h += 3) {
        int x = x0 + (x1 - x0) * (h - 6) / 18;
        int th = (h % 6 == 0) ? 4 : 2;
        g.drawFastVLine(x, y - th, th, TEXT4);
    }
    struct tm t;
    if (!clk::local(t)) return;
    float f = (t.tm_hour + t.tm_min / 60.0f - 6.0f) / 18.0f;
    if (f < 0) f = 0;
    if (f > 1) f = 1;
    int xn = x0 + (int)((x1 - x0) * f);
    g.drawFastHLine(x0, y, xn - x0, TEXT2);
    g.fillSmoothCircle(xn, y, 3, accent());
}

}  // namespace w
