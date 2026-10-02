#pragma once
// Reusable drawing helpers: type, numerals, the bookmark ribbon, rings, line
// icons, list rows, the status row and the three soft keys.
#include <stdint.h>
#include "display.h"
#include "theme.h"

enum Icon : uint8_t {
    ICON_MIC, ICON_CHECK, ICON_TASKS, ICON_FLAME, ICON_FOCUS, ICON_TIMER, ICON_STOPWATCH,
    ICON_BELL, ICON_CHART, ICON_GEAR, ICON_WIFI, ICON_STAR, ICON_UPLOAD, ICON_NOTE, ICON_ARROW,
};

enum Align : uint8_t { LEFT, CENTER, RIGHT };

namespace w {

// ---- type -------------------------------------------------------------------
// Text is UTF-8; the fonts carry ASCII plus · … — ’ •
int  textWidth(Gfx& g, const char* s, const lgfx::IFont* font);
void text(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a = LEFT, int maxW = 0);
void textAt(Gfx& g, const char* s, int x, int baseline, const lgfx::IFont* font, uint16_t color, Align a = LEFT, int maxW = 0);
int  wrap(Gfx& g, const char* s, int x, int y, int maxW, int lineH, int firstLine, int maxLines,
          const lgfx::IFont* font, uint16_t color);          // returns the total number of lines

// Mono caps labels (lower case is raised), letter-spaced by `tracking` px
int  labelWidth(Gfx& g, const char* text, int tracking = 1);
void label(Gfx& g, const char* text, int x, int cy, uint16_t color, Align a = LEFT, int tracking = 1);

// Numerals on a baseline. `tabular` gives every digit the same width, so
// running timers don't jitter.
int  numWidth(Gfx& g, const char* s, const lgfx::IFont* font, bool tabular = true);
void num(Gfx& g, const char* s, int x, int baseline, const lgfx::IFont* font, uint16_t color, Align a = CENTER,
         bool tabular = true);

void fmtClock(char* out, int n, uint32_t ms, bool roundUp = true);   // "25:00", "1:02:03"
void clockText(char* out, int n, int hour, int minute);              // "9:41" / "21:05" (12 h aware, no leading zero)

// Text with key glyphs: KEY_L "\x01" = ◀, KEY_C "\x02" = ● (accent), KEY_R "\x03" = ▶
#define KEY_L "\x01"
#define KEY_C "\x02"
#define KEY_R "\x03"
int  richWidth(Gfx& g, const char* s, const lgfx::IFont* font);
void rich(Gfx& g, const char* s, int x, int cy, const lgfx::IFont* font, uint16_t color, Align a = LEFT);

// ---- chrome -------------------------------------------------------------------
void statusBar(Gfx& g, bool showTime);
void ribbon(Gfx& g, int length = theme::RIB_H);
void header(Gfx& g, const char* title, const char* right = nullptr);
void rule(Gfx& g, int y, int x0 = theme::PAD, int x1 = theme::W - theme::PAD);
void softkeys(Gfx& g, const char* left, const char* center, const char* right);
void pager(Gfx& g, int count, int current, int cy);

// ---- parts --------------------------------------------------------------------
void icon(Gfx& g, Icon id, int cx, int cy, int size, uint16_t color, uint16_t bg = theme::BG);
void checkCircle(Gfx& g, int cx, int cy, int r, bool done, uint16_t bg);
void toggle(Gfx& g, int x, int cy, bool on);
void bar(Gfx& g, int x, int y, int w, int h, float progress, uint16_t fg, uint16_t track = theme::TRACK);
void selection(Gfx& g, int y, int h);                      // full-width row band with an accent edge
void scrollbar(Gfx& g, int x, int y, int h, int first, int visible, int total);
void waveform(Gfx& g, const uint8_t* levels, int n, int x, int cy, int w, int h, uint16_t color, uint16_t faint);
void arc(Gfx& g, int cx, int cy, float r, float width, float from, float to, uint16_t color);   // degrees, 0 = top, clockwise
void ring(Gfx& g, int cx, int cy, int r, float progress, uint16_t color);                     // track + progress + head
void dayLine(Gfx& g, int y, int x0, int x1);               // the day as a line, with "now" marked

}  // namespace w
