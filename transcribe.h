#pragma once
// Speech-to-text client for any OpenAI-compatible /audio/transcriptions
// endpoint (Groq, OpenAI, or a Whisper server on your own PC). The upload
// runs in a background task; results are picked up with poll().
#include <stddef.h>
#include <stdint.h>

namespace transcribe {

struct Result {
    uint32_t id;
    bool     ok;
    bool     retry;          // worth trying again later (network, rate limit, 5xx)
    int      http;           // HTTP status (0 = no connection)
    char*    text;           // malloc'd UTF-8 transcript (caller frees), nullptr on error
    char     error[48];
};

bool configured();                                   // URL (and key for https) set
bool submit(uint32_t id, const char* wavPath);       // false if a job is running
bool busy();
uint32_t currentId();                                // note being transcribed (0 = none)
bool poll(Result& out);

#ifdef HH_SIM
void simQueueText(const char* text);                 // next fake transcript
#endif

}  // namespace transcribe
