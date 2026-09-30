#pragma once
// Reusable drawing helpers: icons, rings, list rows, status bar, key hints.
#include <initializer_list>
#include <stdint.h>
#include "display.h"
#include "theme.h"

enum Icon : uint8_t {
    ICON_TASKS, ICON_HABITS, ICON_FOCUS, ICON_TIMER, ICON_STOPWATCH,
    ICON_ALARM, ICON_STATS, ICON_SETTINGS, ICON_DEVICE,
    ICON_WIFI, ICON_CHECK, ICON_STAR, ICON_PLAY, ICON_PAUSE, ICON_LOCK,
};

// Footer key hints
enum HintKey : uint8_t { HK_LR, HK_OK, HK_HOLD_OK, HK_HOME, HK_HOLD_HOME, HK_LEFT, HK_RIGHT };
struct Hint { HintKey key; const char* label; };

namespace w {

void icon(Gfx& g, Icon id, int cx, int cy, int size, uint16_t color, uint16_t bg = theme::BG);

void statusBar(Gfx& g, bool showClock = true);
void header(Gfx& g, const char* title, const char* right = nullptr, uint16_t rightColor = theme::TEXT2);
void footer(Gfx& g, std::initializer_list<Hint> hints);

void ring(Gfx& g, int cx, int cy, int r, int thick, float progress, uint16_t fg, uint16_t track = theme::TRACK);
void bar(Gfx& g, int x, int y, int w, int h, float progress, uint16_t fg, uint16_t track = theme::TRACK);
void checkCircle(Gfx& g, int cx, int cy, int r, bool done, uint16_t color, uint16_t bg);
void toggle(Gfx& g, int x, int y, bool on, uint16_t onColor);
void scrollbar(Gfx& g, int x, int y, int h, int first, int visible, int total);
void selection(Gfx& g, int x, int y, int w, int h, uint16_t accent);   // selected row background
int  chip(Gfx& g, int x, int y, const char* text, uint16_t bg, uint16_t fg, const lgfx::IFont* font = F_TINY);

// Draw text clipped to maxW with "..." if needed. Uses the current datum.
void textFit(Gfx& g, const char* text, int x, int y, int maxW);
void centerText(Gfx& g, const char* text, int cx, int cy, const lgfx::IFont* font, uint16_t color, uint16_t bg);

// "25:00", "1:02:03" (h:mm:ss) - from milliseconds, rounded up
void fmtDuration(char* out, int n, uint32_t ms, bool roundUp = true);

}  // namespace w
