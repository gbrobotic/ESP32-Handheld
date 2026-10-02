#pragma once
// Design language: black screen, grey type, one accent colour, dot-matrix
// numerals. Colours, fonts and layout constants shared by every screen.
#include <LovyanGFX.hpp>
#include <stdint.h>

#if defined(LGFX_VERSION_MAJOR) && \
    (LGFX_VERSION_MAJOR * 10000 + LGFX_VERSION_MINOR * 100 + LGFX_VERSION_PATCH) < 10116
#error "LovyanGFX is too old: update it to 1.1.16 or newer (Sketch > Include Library > Manage Libraries)"
#endif

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

namespace theme {

// Surfaces
constexpr uint16_t BG      = RGB565(0x00, 0x00, 0x00);
constexpr uint16_t SURF    = RGB565(0x10, 0x11, 0x13);
constexpr uint16_t SURF2   = RGB565(0x1C, 0x1D, 0x20);
constexpr uint16_t LINE    = RGB565(0x26, 0x27, 0x2B);
constexpr uint16_t TRACK   = RGB565(0x1A, 0x1B, 0x1E);
constexpr uint16_t DOT_OFF = RGB565(0x17, 0x18, 0x1B);   // unlit dot-matrix cells

// Type
constexpr uint16_t TEXT    = RGB565(0xF2, 0xF2, 0xF2);
constexpr uint16_t TEXT2   = RGB565(0x9C, 0x9D, 0xA3);
constexpr uint16_t TEXT3   = RGB565(0x5E, 0x5F, 0x66);
constexpr uint16_t TEXT4   = RGB565(0x34, 0x35, 0x3A);

// Rarely used status colours
constexpr uint16_t AMBER   = RGB565(0xF5, 0xB5, 0x44);
constexpr uint16_t RED     = RGB565(0xFF, 0x4D, 0x4D);

constexpr int ACCENT_COUNT = 6;
extern const uint16_t ACCENTS[ACCENT_COUNT];
extern const uint32_t ACCENTS_RGB[ACCENT_COUNT];      // for the web dashboard
extern const char* const ACCENT_NAMES[ACCENT_COUNT];

uint16_t accent();                                    // the user's accent
uint16_t mix(uint16_t a, uint16_t b, uint8_t t);      // t=0 -> a, t=255 -> b
inline uint16_t dim(uint16_t c, uint8_t amount = 150) { return mix(c, BG, amount); }

// Layout
constexpr int W        = 240;
constexpr int H        = 320;
constexpr int PAD      = 16;
constexpr int STATUS_H = 20;
constexpr int HEAD_Y   = 40;      // centre line of the screen label
constexpr int TOP      = 60;      // content starts here
constexpr int KEYS_Y   = 306;     // centre line of the soft-key bar
constexpr int BOTTOM   = 288;     // content ends here

}  // namespace theme

// Fonts (all built into LovyanGFX)
#define F_LABEL  (&fonts::Font2)                  // small caps labels (tracked)
#define F_BODY   (&fonts::FreeSans9pt7b)
#define F_BODYB  (&fonts::FreeSansBold9pt7b)
#define F_TITLE  (&fonts::FreeSans12pt7b)
#define F_TITLEB (&fonts::FreeSansBold12pt7b)
#define F_BIG    (&fonts::FreeSansBold18pt7b)
