#pragma once
// Voice notes: hold ● to record, the audio is saved to flash, transcribed in
// the background when Wi-Fi is available, and (optionally) filed as a task or
// a habit when it starts with "task ..." / "habit ...".
#include <stddef.h>
#include <stdint.h>
#include "config.h"
#include "textutil.h"

enum NoteState : uint8_t {
    NOTE_RECORDING = 0,   // being recorded right now
    NOTE_PENDING,         // saved, waiting for transcription
    NOTE_WORKING,         // upload / transcription in progress
    NOTE_DONE,            // transcript available
    NOTE_FAILED,          // last attempt failed
};

struct Note {
    uint32_t id;
    uint32_t created;       // epoch seconds (0 if the clock was not set)
    uint32_t durationMs;
    uint32_t audioBytes;    // 0 once the audio has been deleted
    uint32_t retryAt;       // millis() of the next automatic retry
    uint8_t  state;         // NoteState
    uint8_t  kind;          // txt::Kind it was filed as
    uint8_t  hint;          // screen it was recorded on (txt::Kind)
    uint8_t  attempts;
    uint16_t linkId;        // task / habit id created from it (0 = none)
    uint16_t textLen;
    char     title[NOTE_TITLE_LEN];   // ASCII preview for the device
    char     error[40];
};

namespace notes {

void begin();
void update();                      // call from loop(): finishes recordings, schedules transcription
void wipe();                        // delete every note (factory reset)
bool storageOk();

bool micFitted();
const char* startRecording(txt::Kind hint);   // nullptr = started, else a short error message
void stopRecording(bool discard = false);
bool recording();                   // recording or finalising
uint32_t recordingMs();
uint8_t  level();
int      levelHistory(uint8_t* out, int n);
void     shutdown();                // finish a recording before power-off

int  count();                       // newest first: at(0) is the latest note
const Note& at(int i);
int  indexOf(uint32_t id);
bool readText(uint32_t id, char* out, size_t n);
bool setText(uint32_t id, const char* text);  // edit a transcript (web)
bool remove(uint32_t id);
bool retry(uint32_t id);
bool fileAs(uint32_t id, txt::Kind kind);     // make a task / habit from the transcript
int  pendingCount();                // waiting for / in transcription
bool busy(uint32_t id);             // recording or transcribing right now
int  countToday();

const char* audioPath(uint32_t id, char* buf, size_t n);
const char* textPath(uint32_t id, char* buf, size_t n);
uint32_t storageUsed();
uint32_t storageTotal();
uint32_t secondsLeft();             // recording time that still fits
uint32_t revision();                // bumps whenever notes change (web polling)
const char* statusText(const Note& n, char* buf, size_t len);   // "Waiting for Wi-Fi", ...

// Upload a short silent clip to check the transcription settings (web: Device > Voice > Test).
bool testService();
const char* testStatus();           // "" before the first test, "Testing...", then the result
bool testOk();

}  // namespace notes
