#pragma once
// Reusable drawing helpers: dot-matrix numerals, dot rings, line icons,
// labels, list rows, the status bar and the three soft keys.
#include <stdint.h>
#include "display.h"
#include "theme.h"

enum Icon : uint8_t {
    ICON_MIC, ICON_CHECK, ICON_TASKS, ICON_FLAME, ICON_FOCUS, ICON_TIMER, ICON_STOPWATCH,
    ICON_BELL, ICON_CHART, ICON_GEAR, ICON_WIFI, ICON_STAR, ICON_UPLOAD, ICON_NOTE, ICON_ARROW,
};

enum Align : uint8_t { LEFT, CENTER, RIGHT };

namespace w {

// ---- dot matrix -----------------------------------------------------------
// 5x7 dot glyphs for 0-9 : . - / % A M P and space. `lit` may override the
// colour of individual characters (index -> colour, 0 = use `on`).
int  dotsWidth(const char* text, float pitch);
void dots(Gfx& g, const char* text, int x, int cy, float pitch, float r, uint16_t on,
          uint16_t off = theme::DOT_OFF, Align a = CENTER, const uint16_t* charColors = nullptr);
void dotRing(Gfx& g, int cx, int cy, int radius, int count, float lit, uint16_t on, uint16_t off, float dotR);

// ---- type -----------------------------------------------------------------
int  labelWidth(Gfx& g, const char* text, int tracking = 1);
void label(Gfx& g, const char* text, int x, int cy, uint16_t color, Align a = LEFT, int tracking = 1);
void text(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a = LEFT, int maxW = 0);
int  wrap(Gfx& g, const char* s, int x, int y, int maxW, int lineH, int firstLine, int maxLines,
          const lgfx::IFont* font, uint16_t color);          // returns the total number of lines
void fmtClock(char* out, int n, uint32_t ms, bool roundUp = true);   // "25:00", "1:02:03"

// Text with key glyphs: KEY_L "\x01" = ◀, KEY_C "\x02" = ● (accent), KEY_R "\x03" = ▶
#define KEY_L "\x01"
#define KEY_C "\x02"
#define KEY_R "\x03"
int  richWidth(Gfx& g, const char* s, const lgfx::IFont* font);
void rich(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a = LEFT);

// ---- chrome ---------------------------------------------------------------
void statusBar(Gfx& g, bool showTime);
void header(Gfx& g, const char* label, const char* right = nullptr);
void softkeys(Gfx& g, const char* left, const char* center, const char* right);
void pageDots(Gfx& g, int count, int current, int cy);

// ---- parts ----------------------------------------------------------------
void icon(Gfx& g, Icon id, int cx, int cy, int size, uint16_t color, uint16_t bg = theme::BG);
void checkCircle(Gfx& g, int cx, int cy, int r, bool done, uint16_t bg);
void toggle(Gfx& g, int x, int cy, bool on);
void bar(Gfx& g, int x, int y, int w, int h, float progress, uint16_t fg, uint16_t track = theme::TRACK);
void selection(Gfx& g, int x, int y, int w, int h);
void scrollbar(Gfx& g, int x, int y, int h, int first, int visible, int total);
void waveform(Gfx& g, const uint8_t* levels, int n, int x, int cy, int w, int h, uint16_t color);

}  // namespace w
