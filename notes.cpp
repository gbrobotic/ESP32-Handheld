#include "notes.h"
#include "recorder.h"
#include "transcribe.h"
#include "mic.h"
#include "events.h"
#include "settings.h"
#include "timekeeper.h"
#include "tasks.h"
#include "habits.h"
#include "net.h"
#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef HH_SIM
#include <sys/stat.h>
#define FS_ROOT "simfs"
#else
#include <LittleFS.h>
#define FS_ROOT "/littlefs"
#endif

namespace {

const uint32_t MAGIC        = 0x4E4F5445;      // "NOTE"
const uint16_t VERSION      = 1;
const uint32_t BYTES_PER_S  = MIC_SAMPLE_RATE * 2;
const uint32_t RESERVE      = 96 * 1024;       // keep free for the file system itself
const uint32_t MIN_RECORD_S = 5;
const uint32_t MIN_NOTE_MS  = 700;

struct Header { uint32_t magic; uint16_t version; uint16_t count; uint32_t nextId; };

Note     items[MAX_NOTES];     // oldest first
int      n = 0;
uint32_t nextId = 1;
uint32_t rev = 1;
bool     mounted = false;
bool     discardReq = false;
bool     warnedSetup = false;

const char* INDEX_PATH = FS_ROOT "/notes.idx";
const char* TMP_PATH   = FS_ROOT "/notes.tmp";
const char* TEST_PATH  = FS_ROOT "/test.wav";
const uint32_t TEST_ID = 0xFFFFFFF0u;
char     testMsg[56] = "";
bool     testGood = false;

Note* find(uint32_t id)
{
    for (int i = 0; i < n; i++)
        if (items[i].id == id) return &items[i];
    return nullptr;
}

void changed()
{
    rev++;
    events::changed();
}

void saveIndex()
{
    if (!mounted) return;
    FILE* f = fopen(TMP_PATH, "wb");
    if (!f) return;
    Header h = {MAGIC, VERSION, (uint16_t)n, nextId};
    bool ok = fwrite(&h, sizeof(h), 1, f) == 1;
    if (n) ok = ok && fwrite(items, sizeof(Note), n, f) == (size_t)n;
    fclose(f);
    if (ok) {
        ::remove(INDEX_PATH);
        rename(TMP_PATH, INDEX_PATH);
    }
}

long fileSize(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long s = ftell(f);
    fclose(f);
    return s;
}

// A recording cut short by a power loss keeps whatever was synced to flash
// (the recorder syncs every few seconds). Recover its length from the file size.
bool recoverAudio(Note& no)
{
    char p[72];
    notes::audioPath(no.id, p, sizeof(p));
    long s = fileSize(p);
    uint32_t data = s > 44 ? (uint32_t)s - 44 : 0;
    no.durationMs = (uint32_t)((uint64_t)data / 2 * 1000 / MIC_SAMPLE_RATE);
    no.audioBytes = data ? (uint32_t)s : 0;
    return no.durationMs >= MIN_NOTE_MS;
}

void removeAt(int i);

void loadIndex()
{
    n = 0;
    nextId = 1;
    FILE* f = fopen(INDEX_PATH, "rb");
    if (!f) return;
    Header h;
    if (fread(&h, sizeof(h), 1, f) == 1 && h.magic == MAGIC && h.version == VERSION && h.count <= MAX_NOTES) {
        n = (int)fread(items, sizeof(Note), h.count, f);
        nextId = h.nextId ? h.nextId : 1;
    }
    fclose(f);
    bool fixed = false;
    for (int i = 0; i < n; i++) {
        Note& no = items[i];
        no.title[NOTE_TITLE_LEN - 1] = 0;
        no.error[sizeof(no.error) - 1] = 0;
        if (no.id >= nextId) nextId = no.id + 1;
        no.retryAt = 0;
        if (no.state == NOTE_RECORDING) {
            fixed = true;
            if (recoverAudio(no)) no.state = NOTE_PENDING;
            else { removeAt(i); i--; continue; }       // nothing usable was saved
        }
        if (no.state == NOTE_WORKING) { no.state = NOTE_PENDING; fixed = true; }
        if (no.state == NOTE_PENDING && !no.audioBytes) {   // audio lost: can never be transcribed
            no.state = NOTE_FAILED;
            no.attempts = 99;
            strcpy(no.error, "Recording was lost");
            fixed = true;
        }
    }
    if (fixed) saveIndex();
}

void deleteFiles(uint32_t id)
{
    char p[72];
    ::remove(notes::audioPath(id, p, sizeof(p)));
    ::remove(notes::textPath(id, p, sizeof(p)));
}

void removeAt(int i)
{
    deleteFiles(items[i].id);
    for (int k = i; k < n - 1; k++) items[k] = items[k + 1];
    n--;
}

uint32_t freeBytes()
{
    uint32_t t = notes::storageTotal(), u = notes::storageUsed();
    return t > u + RESERVE ? t - u - RESERVE : 0;
}

// Make room by deleting the audio (not the transcript) of the oldest transcribed notes.
void freeAudio(uint32_t want)
{
    for (int i = 0; i < n && freeBytes() < want; i++) {
        Note& no = items[i];
        if (no.state != NOTE_DONE || !no.audioBytes) continue;
        char p[72];
        ::remove(notes::audioPath(no.id, p, sizeof(p)));
        no.audioBytes = 0;
    }
}

void setTitle(Note& no, const char* utf8)
{
    txt::foldAscii(no.title, sizeof(no.title), utf8);
    if (!txt::hasPrintable(no.title)) strcpy(no.title, utf8 && *utf8 ? "(open the web app to read)" : "(no speech)");
}

bool writeText(uint32_t id, const char* text)
{
    char p[72];
    FILE* f = fopen(notes::textPath(id, p, sizeof(p)), "wb");
    if (!f) return false;
    size_t l = strlen(text);
    bool ok = fwrite(text, 1, l, f) == l;
    fclose(f);
    return ok;
}

// Create the task / habit a transcript asks for. Returns the kind it became.
txt::Kind fileNote(Note& no, const char* text, txt::Kind want, bool forced)
{
    char body[NAME_LEN + 24];
    txt::Kind k = txt::parseCommand(text, want, body, sizeof(body));
    if (forced && k != want) {
        // e.g. "Note: call Rahul" made into a task by hand: use the whole text
        txt::cleanName(body, sizeof(body), text);
        size_t l = strlen(body);
        while (l && (body[l - 1] == '.' || body[l - 1] == ' ')) body[--l] = 0;
        if (body[0] >= 'a' && body[0] <= 'z') body[0] = (char)(body[0] - 'a' + 'A');
        k = want;
    }
    if (k == txt::K_NOTE) return txt::K_NOTE;
    if (!txt::hasPrintable(body)) return txt::K_NOTE;
    char msg[64];
    if (k == txt::K_TASK) {
        int idx = tasks::add(body);
        if (idx < 0) { events::post(EV_TOAST, "Task list is full"); return txt::K_NOTE; }
        no.linkId = tasks::at(idx).id;
        snprintf(msg, sizeof(msg), "Task added: %s", tasks::at(idx).name);
    } else {
        int idx = habits::add(body);
        if (idx < 0) { events::post(EV_TOAST, "Habit list is full"); return txt::K_NOTE; }
        no.linkId = habits::at(idx).id;
        snprintf(msg, sizeof(msg), "Habit added: %s", habits::at(idx).name);
    }
    no.kind = k;
    setTitle(no, body);
    char folded[56];
    txt::foldAscii(folded, sizeof(folded), msg);
    events::post(EV_NOTE_FILED, folded);
    return k;
}

void finishRecording(const recorder::Result& r)
{
    if (!n || items[n - 1].state != NOTE_RECORDING) return;
    Note& no = items[n - 1];
    bool keep = r.ok && !discardReq && r.durationMs >= MIN_NOTE_MS;
    if (!keep) {
        const char* why = discardReq ? "Recording discarded"
                        : !r.ok ? (r.error[0] ? r.error : "Recording failed")
                        : "Too short - keep holding while you speak";
        removeAt(n - 1);
        saveIndex();
        changed();
        events::post(EV_TOAST, why);
        discardReq = false;
        return;
    }
    no.state = NOTE_PENDING;
    no.durationMs = r.durationMs;
    no.audioBytes = r.bytes;
    saveIndex();
    changed();
    if (!transcribe::configured() && !warnedSetup) {
        warnedSetup = true;
        events::post(EV_TOAST, "Saved. Set up transcription on the web");
    } else {
        events::post(EV_TOAST, net::online() ? "Saved - transcribing" : "Saved - will transcribe on Wi-Fi");
    }
}

void applyResult(transcribe::Result& r)
{
    Note* no = find(r.id);
    if (!no) { free(r.text); return; }
    if (r.ok) {
        const char* text = r.text ? r.text : "";
        writeText(no->id, text);
        no->textLen = (uint16_t)strlen(text);
        no->state = NOTE_DONE;
        no->error[0] = 0;
        no->kind = txt::K_NOTE;
        setTitle(*no, text);
        if (settings.voiceCommands && *text) fileNote(*no, text, (txt::Kind)no->hint, false);
        if (!settings.keepAudio) {
            char p[72];
            ::remove(notes::audioPath(no->id, p, sizeof(p)));
            no->audioBytes = 0;
        }
    } else {
        no->state = NOTE_FAILED;
        strncpy(no->error, r.error, sizeof(no->error) - 1);
        no->error[sizeof(no->error) - 1] = 0;
        if (r.retry && no->attempts < 4) no->retryAt = millis() + 20000UL * no->attempts;
        else no->attempts = 99;
        if (no->attempts == 1 || no->attempts == 99) {
            char msg[72];
            snprintf(msg, sizeof(msg), "Transcription: %s", r.error);
            events::post(EV_TOAST, msg);
        }
    }
    free(r.text);
    saveIndex();
    changed();
}

void schedule()
{
    if (transcribe::busy() || !transcribe::configured() || !net::online()) return;
    uint32_t now = millis();
    for (int i = 0; i < n; i++) {
        Note& no = items[i];
        bool due = no.state == NOTE_PENDING ||
                   (no.state == NOTE_FAILED && no.attempts < 4 && (int32_t)(now - no.retryAt) >= 0);
        if (!due || !no.audioBytes) continue;
        char p[72];
        if (!transcribe::submit(no.id, notes::audioPath(no.id, p, sizeof(p)))) return;
        no.state = NOTE_WORKING;
        no.attempts++;
        changed();
        return;
    }
}

}  // namespace

namespace notes {

const char* audioPath(uint32_t id, char* buf, size_t len) { snprintf(buf, len, FS_ROOT "/n%lu.wav", (unsigned long)id); return buf; }
const char* textPath(uint32_t id, char* buf, size_t len)  { snprintf(buf, len, FS_ROOT "/n%lu.txt", (unsigned long)id); return buf; }

void begin()
{
#ifdef HH_SIM
    mkdir(FS_ROOT, 0755);
    mounted = true;
#else
    mounted = LittleFS.begin(true);
    if (!mounted) Serial.println("[notes] LittleFS mount failed - voice notes disabled");
#endif
    if (mounted) loadIndex();
    Serial.printf("[notes] %d notes, %lu KB free\n", n, (unsigned long)(freeBytes() / 1024));
}

bool storageOk() { return mounted; }
bool micFitted() { return mic::fitted(); }

uint32_t storageTotal()
{
#ifdef HH_SIM
    return 2944 * 1024;
#else
    return mounted ? (uint32_t)LittleFS.totalBytes() : 0;
#endif
}

uint32_t storageUsed()
{
#ifdef HH_SIM
    uint32_t u = 16 * 1024;
    for (int i = 0; i < n; i++) u += items[i].audioBytes + items[i].textLen + 8192;
    return u;
#else
    return mounted ? (uint32_t)LittleFS.usedBytes() : 0;
#endif
}

uint32_t secondsLeft() { return freeBytes() / BYTES_PER_S; }

const char* startRecording(txt::Kind hint)
{
    if (!mic::fitted()) return "No microphone fitted";
    if (!mounted) return "Storage error";
    if (recorder::active()) return "Already recording";
    if (n >= MAX_NOTES) return "Notes full - delete some";
    freeAudio(MIN_RECORD_S * BYTES_PER_S * 4);
    uint32_t avail = freeBytes();
    if (avail < MIN_RECORD_S * BYTES_PER_S) return "Storage full";
    uint32_t maxMs = (uint32_t)((uint64_t)avail * 1000 / BYTES_PER_S);
    if (maxMs > MAX_NOTE_SECONDS * 1000UL) maxMs = MAX_NOTE_SECONDS * 1000UL;

    Note& no = items[n];
    memset(&no, 0, sizeof(no));
    no.id = nextId++;
    no.created = clk::valid() ? (uint32_t)clk::now() : 0;
    no.state = NOTE_RECORDING;
    no.hint = (uint8_t)hint;
    char p[72];
    if (!recorder::start(audioPath(no.id, p, sizeof(p)), maxMs)) return "Microphone error";
    n++;
    discardReq = false;
    saveIndex();
    changed();
    return nullptr;
}

void stopRecording(bool discard)
{
    if (!recorder::active()) return;
    discardReq = discard;
    recorder::stop();
}

bool recording() { return recorder::active(); }
uint32_t recordingMs() { return recorder::elapsedMs(); }
uint8_t level() { return recorder::level(); }
int levelHistory(uint8_t* out, int len) { return recorder::history(out, len); }

void shutdown()
{
    if (recorder::active()) {
        recorder::finishNow();
        recorder::Result r;
        if (recorder::finished(r)) finishRecording(r);
    }
    saveIndex();
}

void update()
{
    recorder::Result r;
    if (recorder::finished(r)) finishRecording(r);
    transcribe::Result t;
    if (transcribe::poll(t)) {
        if (t.id == TEST_ID) {
            testGood = t.ok;
            if (t.ok) snprintf(testMsg, sizeof(testMsg), "Works - the service answered");
            else snprintf(testMsg, sizeof(testMsg), "%s", t.error[0] ? t.error : "Failed");
            free(t.text);
            ::remove(TEST_PATH);
            changed();
        } else {
            applyResult(t);
        }
    }
    schedule();
}

bool testService()
{
    testGood = false;
    if (!mounted) { snprintf(testMsg, sizeof(testMsg), "Storage error"); return false; }
    if (!transcribe::configured()) { snprintf(testMsg, sizeof(testMsg), "Enter a URL (and an API key for https)"); return false; }
    if (!net::online()) { snprintf(testMsg, sizeof(testMsg), "Connect the device to Wi-Fi first"); return false; }
    if (transcribe::busy()) { snprintf(testMsg, sizeof(testMsg), "Busy with a note - try again"); return false; }
    FILE* f = fopen(TEST_PATH, "wb");
    if (!f) { snprintf(testMsg, sizeof(testMsg), "Storage error"); return false; }
    // 0.6 s of very quiet noise, 16 kHz mono 16-bit
    const uint32_t samples = MIC_SAMPLE_RATE * 6 / 10, data = samples * 2;
    uint8_t h[44] = {'R', 'I', 'F', 'F'};
    auto u32 = [&](int o, uint32_t v) { h[o] = v; h[o + 1] = v >> 8; h[o + 2] = v >> 16; h[o + 3] = v >> 24; };
    u32(4, 36 + data);
    memcpy(h + 8, "WAVEfmt ", 8);
    u32(16, 16);
    h[20] = 1; h[22] = 1;
    u32(24, MIC_SAMPLE_RATE);
    u32(28, MIC_SAMPLE_RATE * 2);
    h[32] = 2; h[34] = 16;
    memcpy(h + 36, "data", 4);
    u32(40, data);
    fwrite(h, 1, 44, f);
    uint32_t seed = 12345;
    for (uint32_t i = 0; i < samples; i++) {
        seed = seed * 1103515245u + 12345u;
        int16_t v = (int16_t)((int32_t)(seed >> 16) % 40 - 20);
        fwrite(&v, 2, 1, f);
    }
    fclose(f);
    if (!transcribe::submit(TEST_ID, TEST_PATH)) { snprintf(testMsg, sizeof(testMsg), "Busy - try again"); return false; }
    snprintf(testMsg, sizeof(testMsg), "Testing...");
    changed();
    return true;
}

const char* testStatus() { return testMsg; }
bool testOk() { return testGood; }

int count() { return n; }

const Note& at(int i)
{
    static Note empty = {};
    return (i >= 0 && i < n) ? items[n - 1 - i] : empty;
}

int indexOf(uint32_t id)
{
    for (int i = 0; i < n; i++)
        if (items[n - 1 - i].id == id) return i;
    return -1;
}

bool readText(uint32_t id, char* out, size_t len)
{
    if (!len) return false;
    out[0] = 0;
    char p[72];
    FILE* f = fopen(textPath(id, p, sizeof(p)), "rb");
    if (!f) return false;
    size_t r = fread(out, 1, len - 1, f);
    fclose(f);
    out[r] = 0;
    return true;
}

bool setText(uint32_t id, const char* text)
{
    Note* no = find(id);
    if (!no || busy(id) || !text) return false;
    if (!writeText(id, text)) return false;
    no->textLen = (uint16_t)strlen(text);
    if (no->state != NOTE_DONE) { no->state = NOTE_DONE; no->error[0] = 0; }
    if (no->kind == txt::K_NOTE) setTitle(*no, text);
    saveIndex();
    changed();
    return true;
}

bool remove(uint32_t id)
{
    for (int i = 0; i < n; i++) {
        if (items[i].id != id) continue;
        if (busy(id)) return false;
        removeAt(i);
        saveIndex();
        changed();
        return true;
    }
    return false;
}

bool retry(uint32_t id)
{
    Note* no = find(id);
    if (!no || busy(id) || !no->audioBytes) return false;
    no->state = NOTE_PENDING;
    no->attempts = 0;
    no->retryAt = 0;
    no->error[0] = 0;
    saveIndex();
    changed();
    return true;
}

bool fileAs(uint32_t id, txt::Kind kind)
{
    Note* no = find(id);
    if (!no || no->state != NOTE_DONE || kind == txt::K_NOTE) return false;
    if (no->kind == kind && no->linkId) return false;             // already done
    static char text[1024];
    if (!readText(id, text, sizeof(text)) || !text[0]) return false;
    if (fileNote(*no, text, kind, true) != kind) return false;
    saveIndex();
    changed();
    return true;
}

bool busy(uint32_t id)
{
    Note* no = find(id);
    if (!no) return false;
    return no->state == NOTE_RECORDING || transcribe::currentId() == id;
}

int pendingCount()
{
    int c = 0;
    for (int i = 0; i < n; i++) {
        uint8_t s = items[i].state;
        if (s == NOTE_PENDING || s == NOTE_WORKING || (s == NOTE_FAILED && items[i].attempts < 4)) c++;
    }
    return c;
}

int countToday()
{
    struct tm t;
    if (!clk::local(t)) return 0;
    int32_t today = clk::today();
    int c = 0;
    for (int i = 0; i < n; i++) {
        if (!items[i].created) continue;
        time_t ct = items[i].created;
        struct tm a;
        localtime_r(&ct, &a);
        if (clk::dayNumber(a.tm_year + 1900, a.tm_mon + 1, a.tm_mday) == today) c++;
    }
    return c;
}

uint32_t revision() { return rev; }

const char* statusText(const Note& no, char* buf, size_t len)
{
    switch (no.state) {
        case NOTE_RECORDING: snprintf(buf, len, "Recording..."); break;
        case NOTE_WORKING:   snprintf(buf, len, "Transcribing..."); break;
        case NOTE_PENDING:
            if (!no.audioBytes)                 snprintf(buf, len, "No audio");
            else if (!transcribe::configured()) snprintf(buf, len, "Set up transcription on the web");
            else if (!net::online())            snprintf(buf, len, "Waiting for Wi-Fi");
            else                                snprintf(buf, len, "Queued");
            break;
        case NOTE_FAILED:    snprintf(buf, len, "%s", no.error[0] ? no.error : "Failed"); break;
        default:             buf[0] = 0; break;
    }
    return buf;
}

void wipe()
{
    for (int i = 0; i < n; i++) deleteFiles(items[i].id);
    n = 0;
    nextId = 1;
    ::remove(INDEX_PATH);
    changed();
}

}  // namespace notes
