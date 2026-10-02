#pragma once
// Design language "Folio": two finishes that share one layout.
//   Paper    - warm ivory, ink type, serif numerals, a vermilion bookmark
//   Graphite - warm charcoal, ivory type, thin numerals, an amber bookmark
// Auto picks Paper by day and Graphite at night. Every screen draws with the
// palette and fonts below, so a finish change restyles the whole device.
#include <LovyanGFX.hpp>
#include <stdint.h>

#if defined(LGFX_VERSION_MAJOR) && \
    (LGFX_VERSION_MAJOR * 10000 + LGFX_VERSION_MINOR * 100 + LGFX_VERSION_PATCH) < 10116
#error "LovyanGFX is too old: update it to 1.1.16 or newer (Sketch > Include Library > Manage Libraries)"
#endif

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

namespace theme {

// ---- finish ----------------------------------------------------------------
enum Finish : uint8_t { FINISH_AUTO, FINISH_PAPER, FINISH_GRAPHITE, FINISH_COUNT };
extern const char* const FINISH_NAMES[FINISH_COUNT];

bool apply();            // pick the palette for settings.finish (Auto follows the clock); true if it changed
bool paper();            // the Paper finish is showing

// ---- palette of the finish on screen (set by apply()) -----------------------
extern uint16_t BG;      // page
extern uint16_t SURF;    // selected row, sheets
extern uint16_t SURF2;   // pressed / stronger fill
extern uint16_t LINE;    // hairlines
extern uint16_t TRACK;   // empty part of bars and rings
extern uint16_t TEXT;    // primary type (ink)
extern uint16_t TEXT2;   // secondary
extern uint16_t TEXT3;   // tertiary, labels
extern uint16_t TEXT4;   // faint, disabled
extern uint16_t MARK;    // filled "done" marks: ink on Paper, the accent on Graphite
extern uint16_t AMBER;   // warnings
extern uint16_t RED;     // destructive

constexpr int ACCENT_COUNT = 6;
extern const char* const ACCENT_NAMES[ACCENT_COUNT];
uint32_t accentRGB(int index, bool paperFinish);      // 0xRRGGBB, for the web app
uint16_t accent();                                    // the user's accent in this finish
uint16_t mix(uint16_t a, uint16_t b, uint8_t t);      // t=0 -> a, t=255 -> b
inline uint16_t dim(uint16_t c, uint8_t amount = 150) { return mix(c, BG, amount); }

// ---- type --------------------------------------------------------------------
enum FontId : uint8_t {
    FT_LABEL,     // mono caps: labels, meta, soft keys
    FT_SMALL,     // small sans
    FT_BODY,      // sans 15 px
    FT_BODY_M,    // sans 15 px medium
    FT_TITLE,     // screen titles (serif on Paper)
    FT_GREET,     // greeting, empty states (serif italic on Paper)
    FT_NUM_M,     // numbers in rows and stats
    FT_NUM_L,     // timers
    FT_HERO,      // the clock on Today
    FT_COUNT
};
const lgfx::IFont* font(FontId id);
int capHeight(const lgfx::IFont* f);     // height of a capital (or a digit) in px

// ---- layout ------------------------------------------------------------------
constexpr int W        = 240;
constexpr int H        = 320;
constexpr int PAD      = 16;
constexpr int STATUS_Y = 12;      // centre line of the status row
constexpr int HEAD_Y   = 52;      // baseline of a screen title
constexpr int RULE_Y   = 62;      // hairline under the title
constexpr int TOP      = 66;      // content starts here
constexpr int BOTTOM   = 286;     // content ends here
constexpr int KEYS_Y   = 306;     // centre line of the soft-key row

// The bookmark ribbon, top right: the brand mark (it grows while recording)
constexpr int RIB_X    = 206;
constexpr int RIB_W    = 14;
constexpr int RIB_H    = 24;

}  // namespace theme

#define F_LABEL  (theme::font(theme::FT_LABEL))
#define F_SMALL  (theme::font(theme::FT_SMALL))
#define F_BODY   (theme::font(theme::FT_BODY))
#define F_BODYB  (theme::font(theme::FT_BODY_M))
#define F_TITLE  (theme::font(theme::FT_TITLE))
#define F_GREET  (theme::font(theme::FT_GREET))
#define F_NUM    (theme::font(theme::FT_NUM_M))
#define F_NUML   (theme::font(theme::FT_NUM_L))
#define F_HERO   (theme::font(theme::FT_HERO))
