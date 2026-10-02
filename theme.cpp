#include "theme.h"
#include "settings.h"
#include "timekeeper.h"
#include "fonts_data.h"
#include <time.h>

namespace theme {

const char* const FINISH_NAMES[FINISH_COUNT] = {"Auto", "Paper", "Graphite"};
const char* const ACCENT_NAMES[ACCENT_COUNT] = {"Signature", "Crimson", "Ochre", "Moss", "Cobalt", "Ink"};

uint16_t BG, SURF, SURF2, LINE, TRACK, TEXT, TEXT2, TEXT3, TEXT4, MARK, AMBER, RED;

namespace {

struct Palette { uint32_t bg, surf, surf2, line, track, text, text2, text3, text4, amber, red; };
//                          bg        surf      surf2     line      track     text      text2     text3     text4     amber     red
const Palette PAPER    = {0xEEEAE2, 0xE3DED4, 0xD8D2C6, 0xD0CABE, 0xDAD4C9, 0x1B1A17, 0x55524B, 0x8A857C, 0xB8B2A7, 0xA86300, 0xC2361D};
const Palette GRAPHITE = {0x121211, 0x1E1E1C, 0x2A2A27, 0x302F2C, 0x282725, 0xECE8DF, 0xA9A59C, 0x77746C, 0x4A4844, 0xF2B544, 0xFF5A4D};

// "Signature" is vermilion on Paper and amber on Graphite
const uint32_t ACC_PAPER[ACCENT_COUNT]    = {0xD94A26, 0xB8323F, 0x9C6B12, 0x4C7A2E, 0x2F5BD0, 0x1B1A17};
const uint32_t ACC_GRAPHITE[ACCENT_COUNT] = {0xF2A63C, 0xFF6F72, 0xE8C46A, 0xA8D36E, 0x86A7FF, 0xECE8DF};

uint16_t c565(uint32_t rgb) { return RGB565((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF); }

bool isPaper = false;
bool ready = false;

// ---- fonts -------------------------------------------------------------------
// Slots 0-3 are shared; 4-8 are Paper's FT_TITLE..FT_HERO, 9-13 Graphite's.
struct FontData { const uint8_t* data; size_t len; uint8_t cap; };
#define FD(n) {FONT_##n, sizeof(FONT_##n), FONT_##n##_CAP}
const FontData DATA[] = {
    FD(LABEL), FD(SMALL), FD(BODY), FD(BODY_M),
    FD(P_TITLE), FD(P_GREET), FD(P_NUM_M), FD(P_NUM_L), FD(P_HERO),
    FD(G_TITLE), FD(G_GREET), FD(G_NUM_M), FD(G_NUM_L), FD(G_HERO),
};
#undef FD
constexpr int SLOTS = sizeof(DATA) / sizeof(DATA[0]);
static_assert(SLOTS == FT_TITLE + 2 * (FT_COUNT - FT_TITLE), "font table does not match FontId");

lgfx::VLWfont        vlw[SLOTS];
lgfx::PointerWrapper src[SLOTS];
uint8_t              state[SLOTS];          // 0 not loaded, 1 ready, 2 failed

}  // namespace

bool paper() { return isPaper; }

uint32_t accentRGB(int i, bool p)
{
    i = (i % ACCENT_COUNT + ACCENT_COUNT) % ACCENT_COUNT;
    return p ? ACC_PAPER[i] : ACC_GRAPHITE[i];
}

uint16_t accent() { return c565(accentRGB(settings.accent, isPaper)); }

uint16_t mix(uint16_t a, uint16_t b, uint8_t t)
{
    int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
    int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
    int r = ar + ((br - ar) * t + 127) / 255;
    int g = ag + ((bg - ag) * t + 127) / 255;
    int bl = ab + ((bb - ab) * t + 127) / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

bool apply()
{
    bool p;
    switch (settings.finish) {
        case FINISH_PAPER:    p = true; break;
        case FINISH_GRAPHITE: p = false; break;
        default: {
            struct tm t;
            p = clk::local(t) && t.tm_hour >= 7 && t.tm_hour < 19;     // unknown time: Graphite
        }
    }
    bool changed = !ready || p != isPaper;
    ready = true;
    isPaper = p;
    const Palette& q = p ? PAPER : GRAPHITE;
    BG = c565(q.bg);       SURF = c565(q.surf);   SURF2 = c565(q.surf2);
    LINE = c565(q.line);   TRACK = c565(q.track);
    TEXT = c565(q.text);   TEXT2 = c565(q.text2); TEXT3 = c565(q.text3); TEXT4 = c565(q.text4);
    AMBER = c565(q.amber); RED = c565(q.red);
    MARK = p ? TEXT : accent();
    return changed;
}

const lgfx::IFont* font(FontId id)
{
    if (!ready) apply();
    int slot = id < FT_TITLE ? id : (isPaper ? id : id + (FT_COUNT - FT_TITLE));
    if (slot < 0 || slot >= SLOTS) return &fonts::Font2;
    if (state[slot] == 0) {
        src[slot].set(DATA[slot].data, DATA[slot].len);
        state[slot] = vlw[slot].loadFont(&src[slot]) ? 1 : 2;
    }
    return state[slot] == 1 ? (const lgfx::IFont*)&vlw[slot] : (const lgfx::IFont*)&fonts::Font2;
}

int capHeight(const lgfx::IFont* f)
{
    for (int i = 0; i < SLOTS; i++)
        if (f == (const lgfx::IFont*)&vlw[i]) return DATA[i].cap;
    return 7;
}

}  // namespace theme
