#pragma once
// Frame-buffer helpers shared by the device and the desktop simulator:
// pushes only the rows that changed since the last frame, and can darken
// the whole frame (used behind dialogs).
#include <LovyanGFX.hpp>

namespace fb {

void attach(LGFX_Sprite* canvas, LovyanGFX* target);   // canvas: 16-bit (RGB565) or 8-bit (RGB332)
void present();                                         // push changed rows
void presentFull();                                     // push everything
void remember();                                        // target already shows the canvas (after a slide)
void darken(uint8_t keep);                              // scale all pixels by keep/256

}  // namespace fb
