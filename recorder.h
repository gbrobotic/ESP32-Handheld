#pragma once
// Push-to-talk recorder: streams the microphone into a 16 kHz 16-bit mono WAV
// file from two background tasks, so the UI keeps running while you speak.
#include <stddef.h>
#include <stdint.h>

namespace recorder {

struct Result {
    bool     ok;
    uint32_t durationMs;
    uint32_t bytes;          // file size incl. header
    char     error[40];
};

bool start(const char* path, uint32_t maxMs);   // false if the mic could not start
void stop();                                    // ask the task to finish (returns at once)
bool active();                                  // recording or finalising
uint32_t elapsedMs();
uint8_t level();                                // 0..100
int  history(uint8_t* out, int n);              // recent levels, oldest first
bool finished(Result& out);                     // true once, after stop() has completed
void finishNow();                               // stop and wait (before power-off)

// Recordings are stored as a placeholder 44-byte header + raw PCM (the header is
// never rewritten). Build the real header for `dataBytes` of PCM when sending one.
void makeHeader(uint8_t* out44, uint32_t dataBytes);

}  // namespace recorder
