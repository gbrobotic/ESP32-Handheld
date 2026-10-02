#include "framebuf.h"

namespace {

LGFX_Sprite* cv = nullptr;
LovyanGFX*   dst = nullptr;
int          W = 0, H = 0, bytesPerRow = 0;
bool         eightBit = false;
uint32_t*    rowHash = nullptr;

inline const uint8_t* row(int y) { return (const uint8_t*)cv->getBuffer() + (size_t)y * bytesPerRow; }

uint32_t hashRow(int y)
{
    // FNV-style over 32-bit words (rows are 4-byte aligned for 240 px wide
    // frames). The extra shift-xor carries changes in a word's top bits down
    // again: plain FNV lets two such changes cancel, and a row with tiny
    // anti-aliasing changes would then not be redrawn.
    const uint32_t* w = reinterpret_cast<const uint32_t*>(row(y));
    uint32_t h = 2166136261u;
    for (int i = 0; i < bytesPerRow / 4; i++) {
        h ^= w[i];
        h *= 16777619u;
        h ^= h >> 15;
    }
    return h;
}

void pushRows(int y0, int y1)
{
    if (eightBit) dst->pushImage(0, y0, W, y1 - y0, reinterpret_cast<const lgfx::rgb332_t*>(row(y0)));
    else          dst->pushImage(0, y0, W, y1 - y0, reinterpret_cast<const lgfx::swap565_t*>(row(y0)));
}

}  // namespace

namespace fb {

void attach(LGFX_Sprite* canvas, LovyanGFX* target)
{
    cv = canvas;
    dst = target;
    W = canvas->width();
    H = canvas->height();
    eightBit = canvas->getColorDepth() == 8;
    bytesPerRow = W * (eightBit ? 1 : 2);
    delete[] rowHash;
    rowHash = new uint32_t[H];
    for (int y = 0; y < H; y++) rowHash[y] = 0x9E3779B9u;   // "unknown": forces the first push
}

void present()
{
    if (!cv || !dst) return;
    dst->startWrite();
    int band = -1;
    for (int y = 0; y < H; y++) {
        uint32_t h = hashRow(y);
        bool changed = h != rowHash[y];
        rowHash[y] = h;
        if (changed && band < 0) band = y;
        if (!changed && band >= 0) { pushRows(band, y); band = -1; }
    }
    if (band >= 0) pushRows(band, H);
    dst->endWrite();
}

void remember()
{
    if (!cv) return;
    for (int y = 0; y < H; y++) rowHash[y] = hashRow(y);
}

void presentFull()
{
    if (!cv || !dst) return;
    remember();
    dst->startWrite();
    pushRows(0, H);
    dst->endWrite();
}

void darken(uint8_t keep)
{
    if (!cv) return;
    size_t n = (size_t)W * H;
    if (eightBit) {
        uint8_t* p = (uint8_t*)cv->getBuffer();
        for (size_t i = 0; i < n; i++) {
            uint8_t c = p[i];
            uint32_t r = ((c >> 5) & 7) * keep >> 8, g = ((c >> 2) & 7) * keep >> 8, b = (c & 3) * keep >> 8;
            p[i] = (uint8_t)((r << 5) | (g << 2) | b);
        }
        return;
    }
    uint16_t* p = (uint16_t*)cv->getBuffer();
    for (size_t i = 0; i < n; i++) {
        uint16_t c = (uint16_t)((p[i] >> 8) | (p[i] << 8));        // stored byte-swapped
        uint32_t r = ((c >> 11) & 0x1F) * keep >> 8;
        uint32_t g = ((c >> 5) & 0x3F) * keep >> 8;
        uint32_t b = (c & 0x1F) * keep >> 8;
        c = (uint16_t)((r << 11) | (g << 5) | b);
        p[i] = (uint16_t)((c >> 8) | (c << 8));
    }
}

}  // namespace fb
