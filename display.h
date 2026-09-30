#pragma once
// Display driver + off-screen frame buffer.
//
// All screens draw into a full-frame sprite (canvas). present() compares a
// hash of every row with the previous frame and only sends the rows that
// changed to the panel, so updates are flicker-free and fast.
#include <LovyanGFX.hpp>

using Gfx = LovyanGFX;

namespace display {

constexpr int W = 240;
constexpr int H = 320;

bool begin();                 // call first in setup() so the frame buffer gets RAM
Gfx& gfx();                   // drawing target for the current frame
bool buffered();              // false = no RAM for a frame buffer (drawing goes straight to the panel)

void present();               // push changed rows
void presentFull();           // push everything
void slide(int dir);          // animated push: +1 = new screen enters from the right, -1 = from the left

void darken(uint8_t keep);    // scale every pixel of the frame by keep/256 (modal backdrop)

void sleep(bool on);
bool sleeping();
void setBrightness(uint8_t percent);

}  // namespace display
