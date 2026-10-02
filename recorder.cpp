#include "recorder.h"
#include "config.h"
#include "mic.h"
#include "settings.h"
#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// File format: a 44-byte WAV header written ONCE at the start (sizes left at
// zero), then raw 16 kHz 16-bit mono PCM appended. The header is never patched
// afterwards: LittleFS would have to copy the whole file to change its first
// block. Readers (upload, web playback) send a correct header built from the
// file size with recorder::makeHeader().

namespace {

constexpr int HIST = 64;
volatile uint8_t  curLevel = 0;
volatile uint32_t samplesWritten = 0;
uint8_t           hist[HIST];
volatile int      histHead = 0;

void pushLevel(int32_t peak16)
{
    // peak (0..32767) -> 0..100 on a 54 dB scale
    float db = peak16 > 0 ? 20.0f * log10f(peak16 / 32767.0f) : -90.0f;
    int lv = (int)((db + 54.0f) * (100.0f / 54.0f));
    lv = lv < 0 ? 0 : (lv > 100 ? 100 : lv);
    curLevel = (uint8_t)lv;
    hist[histHead % HIST] = (uint8_t)lv;
    histHead = histHead + 1;
}

void resetMeters()
{
    curLevel = 0;
    samplesWritten = 0;
    histHead = 0;
    memset(hist, 0, sizeof(hist));
}

}  // namespace

namespace recorder {

void makeHeader(uint8_t* h, uint32_t dataBytes)
{
    auto u32 = [&](int o, uint32_t v) { h[o] = v; h[o + 1] = v >> 8; h[o + 2] = v >> 16; h[o + 3] = v >> 24; };
    auto u16 = [&](int o, uint16_t v) { h[o] = v; h[o + 1] = v >> 8; };
    memcpy(h, "RIFF", 4);
    u32(4, 36 + dataBytes);
    memcpy(h + 8, "WAVEfmt ", 8);
    u32(16, 16);
    u16(20, 1);                        // PCM
    u16(22, 1);                        // mono
    u32(24, MIC_SAMPLE_RATE);
    u32(28, MIC_SAMPLE_RATE * 2);
    u16(32, 2);
    u16(34, 16);
    memcpy(h + 36, "data", 4);
    u32(40, dataBytes);
}

}  // namespace recorder

// ===========================================================================
#ifndef HH_SIM
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/stream_buffer.h>
#include <esp_heap_caps.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {

// Two tasks: the reader keeps the I2S DMA drained (high priority) and pushes
// samples into a ring buffer; the writer empties it into the file. A slow
// flash write therefore never makes the microphone overflow.
TaskHandle_t         writerTask = nullptr;
TaskHandle_t         readerTask = nullptr;
QueueHandle_t        results = nullptr;
StreamBufferHandle_t ring = nullptr;
StaticStreamBuffer_t ringStruct;
uint8_t*             ringStore = nullptr;

volatile bool     reqStop = false;
volatile bool     busy = false;
volatile bool     readerDone = true;
volatile bool     micFailed = false;
volatile uint32_t dropped = 0;
char              filePath[72];
uint32_t          maxSamples = 0;

const int GAIN[9] = {1, 2, 4, 6, 8, 12, 16, 24, 32};

void recLed(bool on)
{
    constexpr int pin = PIN_REC_LED;
    if (pin < 0) return;
    pinMode(pin, OUTPUT);
    digitalWrite(pin, (on ^ (REC_LED_ACTIVE_LOW != 0)) ? HIGH : LOW);
}

bool ensureRing()
{
    if (ring) return true;
    size_t size = 0;
#if defined(BOARD_HAS_PSRAM)
    if (psramFound()) {
        size = 128 * 1024;                     // 4 s of audio
        ringStore = (uint8_t*)heap_caps_malloc(size + 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
#endif
    if (!ringStore) {
        size = 32 * 1024;                      // 1 s of audio
        ringStore = (uint8_t*)heap_caps_malloc(size + 1, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    }
    if (!ringStore) return false;
    ring = xStreamBufferCreateStatic(size, 1, ringStore, &ringStruct);
    return ring != nullptr;
}

void readerFn(void*)
{
    static int32_t in[256];
    static int16_t out[256];
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (!mic::begin()) {
            micFailed = true;
            readerDone = true;                 // the writer polls this flag
            continue;
        }
        recLed(true);
        int gain = GAIN[settings.micGain <= 8 ? settings.micGain : 4];
        float xPrev = 0, yPrev = 0;
        uint32_t skip = MIC_SAMPLE_RATE / 8;   // drop the first 125 ms (mic start-up)
        int emptyReads = 0;
        while (!reqStop && samplesWritten < maxSamples) {
            int n = mic::read(in, 256, 100);
            if (n <= 0) {
                if (++emptyReads > 20) break;  // the mic stopped delivering
                continue;
            }
            emptyReads = 0;
            int32_t peak = 0;
            int m = 0;
            for (int i = 0; i < n; i++) {
                float x = (float)in[i];
                float y = x - xPrev + 0.995f * yPrev;    // DC blocker
                xPrev = x;
                yPrev = y;
                if (skip) { skip--; continue; }
                int32_t s = (int32_t)(y * gain) >> 8;
                if (s > 32767) s = 32767;
                if (s < -32768) s = -32768;
                out[m++] = (int16_t)s;
                int32_t a = s < 0 ? -s : s;
                if (a > peak) peak = a;
            }
            if (!m) continue;
            size_t sent = xStreamBufferSend(ring, out, m * 2, 0);
            if (sent < (size_t)m * 2) dropped = dropped + (m * 2 - sent) / 2;
            samplesWritten = samplesWritten + sent / 2;
            pushLevel(peak);
        }
        mic::end();
        recLed(false);
        readerDone = true;                     // the writer polls this flag (no notification:
    }                                          // a late one would start a ghost recording)
}

void record()
{
    recorder::Result r = {};
    FILE* f = fopen(filePath, "wb");
    if (!f) {
        strcpy(r.error, "Cannot create file");
        xQueueOverwrite(results, &r);
        busy = false;
        return;
    }
    static char fbuf[8192];
    setvbuf(f, fbuf, _IOFBF, sizeof(fbuf));
    uint8_t h[44];
    recorder::makeHeader(h, 0);                 // sizes are filled in by readers, never here
    fwrite(h, 1, sizeof(h), f);

    xStreamBufferReset(ring);
    dropped = 0;
    micFailed = false;
    readerDone = false;
    xTaskNotifyGive(readerTask);

    static uint8_t chunk[4096];
    bool writeError = false;
    uint32_t lastSync = millis();
    for (;;) {
        size_t n = xStreamBufferReceive(ring, chunk, sizeof(chunk), pdMS_TO_TICKS(50));
        if (n && !writeError && fwrite(chunk, 1, n, f) != n) {
            writeError = true;                  // storage full: stop the mic, drain and discard
            reqStop = true;
        }
        if (!writeError && millis() - lastSync > 3000) {
            fflush(f);                          // commit what we have, so a power cut keeps it
            fsync(fileno(f));
            lastSync = millis();
        }
        if (readerDone && xStreamBufferIsEmpty(ring)) break;
    }

    if (fclose(f) != 0) writeError = true;
    struct stat st;
    uint32_t size = stat(filePath, &st) == 0 ? (uint32_t)st.st_size : 0;
    uint32_t data = size > 44 ? size - 44 : 0;
    if (micFailed) {
        remove(filePath);
        strcpy(r.error, "Microphone did not start");
        data = 0;
    } else if (writeError) {
        strcpy(r.error, "Storage full");
    }
    r.ok = data > 0;
    r.durationMs = (uint64_t)data / 2 * 1000 / MIC_SAMPLE_RATE;
    r.bytes = data ? size : 0;
    if (dropped) Serial.printf("[rec] %lu samples dropped (storage too slow)\n", (unsigned long)dropped);
    xQueueOverwrite(results, &r);
    busy = false;
}

void writerFn(void*)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        record();
    }
}

}  // namespace

namespace recorder {

bool start(const char* path, uint32_t maxMs)
{
    if (!mic::fitted() || busy) return false;
    if (!ensureRing()) return false;
    if (!writerTask) {
        results = xQueueCreate(1, sizeof(Result));
        xTaskCreatePinnedToCore(writerFn, "rec-write", 6144, nullptr, 3, &writerTask, 0);
        xTaskCreatePinnedToCore(readerFn, "rec-mic", 4096, nullptr, 10, &readerTask, 1);
        if (!writerTask || !readerTask) return false;
    }
    Result stale;
    xQueueReceive(results, &stale, 0);
    strncpy(filePath, path, sizeof(filePath) - 1);
    filePath[sizeof(filePath) - 1] = 0;
    maxSamples = (uint64_t)maxMs * MIC_SAMPLE_RATE / 1000;
    resetMeters();
    reqStop = false;
    busy = true;
    xTaskNotifyGive(writerTask);
    return true;
}

void stop() { reqStop = true; }
bool active() { return busy; }
uint32_t elapsedMs() { return (uint64_t)samplesWritten * 1000 / MIC_SAMPLE_RATE; }

bool finished(Result& out)
{
    return results && xQueueReceive(results, &out, 0) == pdTRUE;
}

void finishNow()
{
    reqStop = true;
    for (int i = 0; i < 500 && busy; i++) vTaskDelay(pdMS_TO_TICKS(10));
}

}  // namespace recorder

// ===========================================================================
#else   // desktop simulator: no audio hardware, writes a short silent WAV

namespace {
bool     simActive = false;
bool     simDone = false;
uint32_t simStart = 0, simMax = 0;
char     simPath[128];
recorder::Result simResult;
}

namespace recorder {

bool start(const char* path, uint32_t maxMs)
{
    if (simActive) return false;
    strncpy(simPath, path, sizeof(simPath) - 1);
    simPath[sizeof(simPath) - 1] = 0;
    simStart = millis();
    simMax = maxMs;
    simActive = true;
    simDone = false;
    resetMeters();
    return true;
}

uint32_t elapsedMs()
{
    if (!simActive) return 0;
    uint32_t e = millis() - simStart;
    return e > simMax ? simMax : e;
}

bool active() { return simActive; }

void stop()
{
    if (!simActive) return;
    uint32_t ms = elapsedMs();
    FILE* f = fopen(simPath, "wb");
    uint32_t data = ms * MIC_SAMPLE_RATE / 1000 * 2;
    memset(&simResult, 0, sizeof(simResult));
    if (f) {
        uint8_t h[44];
        makeHeader(h, 0);
        fwrite(h, 1, sizeof(h), f);
        static const int16_t zero[256] = {};
        for (uint32_t w = 0; w < data; w += sizeof(zero))
            fwrite(zero, 1, (data - w) < sizeof(zero) ? (data - w) : sizeof(zero), f);
        fclose(f);
        simResult.ok = data > 0;
    } else {
        strcpy(simResult.error, "Cannot create file");
    }
    simResult.durationMs = ms;
    simResult.bytes = data + 44;
    simActive = false;
    simDone = true;
}

uint8_t simLevelFor(uint32_t t)
{
    float v = 0.55f + 0.3f * sinf(t / 90.0f) * sinf(t / 23.0f) + 0.15f * sinf(t / 7.0f);
    int lv = (int)(v * 100);
    return (uint8_t)(lv < 0 ? 0 : (lv > 100 ? 100 : lv));
}

bool finished(Result& out)
{
    if (simActive) {                     // keep the meters moving
        uint32_t e = elapsedMs();
        int want = (int)(e / 16);
        while (histHead < want) pushLevel((int32_t)(simLevelFor(histHead * 16) / 100.0f * 12000));
        if (e >= simMax) stop();
    }
    if (!simDone) return false;
    simDone = false;
    out = simResult;
    return true;
}

void finishNow() { stop(); }

}  // namespace recorder
#endif

// ===========================================================================
namespace recorder {

uint8_t level() { return curLevel; }

int history(uint8_t* out, int n)
{
    int head = histHead;
    int avail = head < HIST ? head : HIST;
    if (n > avail) n = avail;
    for (int i = 0; i < n; i++) out[i] = hist[(head - n + i) % HIST];
    return n;
}

}  // namespace recorder
