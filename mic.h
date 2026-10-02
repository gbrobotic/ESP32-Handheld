#pragma once
// Microphone driver: I2S MEMS mic (INMP441 & co.) or the PDM mic on the
// XIAO ESP32-S3 Sense. Works with ESP32 Arduino core 2.x (legacy I2S driver)
// and 3.x (new I2S driver).
#include <stdint.h>

namespace mic {

bool fitted();                                        // MIC_TYPE != MIC_NONE
bool begin();                                         // start clocks (only while recording)
int  read(int32_t* out, int maxSamples, uint32_t timeoutMs);   // signed 24-bit samples, mono
void end();

}  // namespace mic
