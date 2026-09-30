#pragma once
// Colours, fonts and layout constants shared by every screen.
#include <LovyanGFX.hpp>
#include <stdint.h>

#if defined(LGFX_VERSION_MAJOR) && \
    (LGFX_VERSION_MAJOR * 10000 + LGFX_VERSION_MINOR * 100 + LGFX_VERSION_PATCH) < 10116
#error "LovyanGFX is too old: update it to 1.1.16 or newer (Sketch > Include Library > Manage Libraries)"
#endif

#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))

namespace theme {

// Surfaces
constexpr uint16_t BG      = RGB565(0x0B, 0x0E, 0x12);
constexpr uint16_t SURF    = RGB565(0x16, 0x1B, 0x22);
constexpr uint16_t SURF2   = RGB565(0x22, 0x2A, 0x34);
constexpr uint16_t LINE    = RGB565(0x2C, 0x35, 0x40);
constexpr uint16_t TRACK   = RGB565(0x1E, 0x25, 0x2E);

// Text
constexpr uint16_t TEXT    = RGB565(0xF2, 0xF5, 0xF8);
constexpr uint16_t TEXT2   = RGB565(0x9A, 0xA4, 0xB2);
constexpr uint16_t TEXT3   = RGB565(0x5C, 0x66, 0x73);

// Status
constexpr uint16_t GREEN   = RGB565(0x4F, 0xE3, 0xA0);
constexpr uint16_t AMBER   = RGB565(0xF7, 0xC3, 0x5F);
constexpr uint16_t RED     = RGB565(0xFF, 0x5C, 0x6C);

// App colours
constexpr uint16_t SKY     = RGB565(0x62, 0xC8, 0xFF);
constexpr uint16_t ORANGE  = RGB565(0xFF, 0x9A, 0x4D);
constexpr uint16_t ROSE    = RGB565(0xFF, 0x6F, 0x91);
constexpr uint16_t VIOLET  = RGB565(0xA7, 0x8B, 0xFA);
constexpr uint16_t TEAL    = RGB565(0x3D, 0xD6, 0xD0);
constexpr uint16_t BLUE    = RGB565(0x5B, 0x9C, 0xFF);
constexpr uint16_t GREY    = RGB565(0x9A, 0xA4, 0xB2);

constexpr int ACCENT_COUNT = 6;
extern const uint16_t ACCENTS[ACCENT_COUNT];
extern const char* const ACCENT_NAMES[ACCENT_COUNT];

uint16_t accent();                                  // user-selected accent
uint16_t mix(uint16_t a, uint16_t b, uint8_t t);    // t=0 -> a, t=255 -> b
inline uint16_t dim(uint16_t c, uint8_t amount = 150) { return mix(c, BG, amount); }

// Layout
constexpr int W        = 240;
constexpr int H        = 320;
constexpr int PAD      = 14;
constexpr int STATUS_H = 22;
constexpr int HEADER_Y = 28;
constexpr int CONTENT_Y = 66;
constexpr int FOOTER_Y = 298;

}  // namespace theme

// Fonts (all built into LovyanGFX)
#define F_TINY   (&fonts::Font2)
#define F_SMALL  (&fonts::FreeSans9pt7b)
#define F_SMALLB (&fonts::FreeSansBold9pt7b)
#define F_MED    (&fonts::FreeSans12pt7b)
#define F_MEDB   (&fonts::FreeSansBold12pt7b)
#define F_BIGB   (&fonts::FreeSansBold18pt7b)
#define F_HUGEB  (&fonts::FreeSansBold24pt7b)
#define F_CLOCK  (&fonts::DejaVu56)
#define F_CLOCKXL (&fonts::DejaVu72)
#define F_THIN24 (&fonts::DejaVu24)
#define F_THIN40 (&fonts::DejaVu40)
