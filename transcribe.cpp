#include "transcribe.h"
#include "config.h"
#include "settings.h"
#include "recorder.h"
#include <Arduino.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---------------------------------------------------------------------------
//  JSON string extraction (shared by the device and the simulator)
// ---------------------------------------------------------------------------
namespace {

void putUtf8(char*& o, uint32_t cp)
{
    if (cp < 0x80) { *o++ = (char)cp; }
    else if (cp < 0x800) { *o++ = (char)(0xC0 | (cp >> 6)); *o++ = (char)(0x80 | (cp & 0x3F)); }
    else if (cp < 0x10000) {
        *o++ = (char)(0xE0 | (cp >> 12)); *o++ = (char)(0x80 | ((cp >> 6) & 0x3F)); *o++ = (char)(0x80 | (cp & 0x3F));
    } else {
        *o++ = (char)(0xF0 | (cp >> 18)); *o++ = (char)(0x80 | ((cp >> 12) & 0x3F));
        *o++ = (char)(0x80 | ((cp >> 6) & 0x3F)); *o++ = (char)(0x80 | (cp & 0x3F));
    }
}

uint32_t hex4(const char* p)
{
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) {
        char c = p[i];
        v <<= 4;
        if (c >= '0' && c <= '9') v |= c - '0';
        else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10;
        else return 0xFFFD;
    }
    return v;
}

// Returns a malloc'd, decoded copy of the JSON string value of `key`, or nullptr.
char* jsonString(const char* json, const char* key)
{
    if (!json) return nullptr;
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    for (const char* p = strstr(json, pat); p; p = strstr(p + 1, pat)) {
        const char* q = p + strlen(pat);
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') q++;
        if (*q != ':') continue;
        q++;
        while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') q++;
        if (*q != '"') continue;
        q++;
        size_t cap = strlen(q) + 1;
        char* out = (char*)malloc(cap);
        if (!out) return nullptr;
        char* o = out;
        while (*q && *q != '"') {
            if (*q != '\\') { *o++ = *q++; continue; }
            q++;
            switch (*q) {
                case 'n': *o++ = '\n'; q++; break;
                case 't': *o++ = '\t'; q++; break;
                case 'r': q++; break;
                case 'b': case 'f': q++; break;
                case 'u': {
                    if (strlen(q) < 5) { q += strlen(q); break; }
                    uint32_t cp = hex4(q + 1);
                    q += 5;
                    if (cp >= 0xD800 && cp < 0xDC00 && q[0] == '\\' && q[1] == 'u') {
                        uint32_t lo = hex4(q + 2);
                        if (lo >= 0xDC00 && lo < 0xE000) {
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                            q += 6;
                        }
                    }
                    putUtf8(o, cp);
                    break;
                }
                case 0: break;
                default: *o++ = *q++; break;      // \" \\ \/
            }
        }
        *o = 0;
        // trim white space Whisper likes to add at the start
        char* s = out;
        while (*s == ' ' || *s == '\n') s++;
        if (s != out) memmove(out, s, strlen(s) + 1);
        return out;
    }
    return nullptr;
}

void setError(transcribe::Result& r, const char* msg)
{
    strncpy(r.error, msg, sizeof(r.error) - 1);
    r.error[sizeof(r.error) - 1] = 0;
}

void resultFromBody(transcribe::Result& r, int http, const char* body)
{
    r.http = http;
    if (http == 200) {
        r.text = jsonString(body, "text");
        r.ok = r.text != nullptr;
        if (!r.ok) setError(r, "Unexpected reply from server");
        return;
    }
    r.ok = false;
    r.retry = http == 0 || http == 408 || http == 429 || http >= 500;
    char* msg = jsonString(body, "message");
    if (http == 401 || http == 403) setError(r, "API key rejected");
    else if (http == 404)           setError(r, "Wrong URL (404)");
    else if (http == 413)           setError(r, "Recording too large");
    else if (http == 429)           setError(r, "Rate limited - will retry");
    else if (msg && *msg)           setError(r, msg);
    else {
        char b[40];
        snprintf(b, sizeof(b), "Server error %d", http);
        setError(r, b);
    }
    free(msg);
}

}  // namespace

namespace transcribe {

bool configured()
{
    if (!stt.url[0]) return false;
    if (!strncmp(stt.url, "https://", 8)) return stt.key[0] != 0;   // cloud services need a key
    return !strncmp(stt.url, "http://", 7);
}

}  // namespace transcribe

// ===========================================================================
#ifndef HH_SIM
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

namespace {

struct Job {
    uint32_t  id;
    char      path[72];
    SttConfig cfg;            // snapshot: the web app may change the settings during an upload
};

QueueHandle_t     jobs = nullptr;
QueueHandle_t     results = nullptr;
TaskHandle_t      worker = nullptr;
volatile uint32_t workingId = 0;

bool parseUrl(const char* url, bool& tls, char* host, size_t hn, uint16_t& port, char* path, size_t pn)
{
    const char* p = url;
    if (!strncmp(p, "https://", 8)) { tls = true; p += 8; port = 443; }
    else if (!strncmp(p, "http://", 7)) { tls = false; p += 7; port = 80; }
    else return false;
    const char* slash = strchr(p, '/');
    const char* hostEnd = slash ? slash : p + strlen(p);
    const char* colon = (const char*)memchr(p, ':', hostEnd - p);
    size_t hl = (size_t)((colon ? colon : hostEnd) - p);
    if (!hl || hl >= hn) return false;
    memcpy(host, p, hl);
    host[hl] = 0;
    if (colon) port = (uint16_t)atoi(colon + 1);
    snprintf(path, pn, "%s", slash ? slash : "/");
    return true;
}

bool expired(uint32_t deadline) { return (int32_t)(millis() - deadline) > 0; }

bool writeAll(Client& c, const uint8_t* d, size_t n, uint32_t deadline)
{
    while (n) {
        if (expired(deadline) || !c.connected()) return false;
        size_t w = c.write(d, n);
        if (!w) { delay(5); continue; }
        d += w;
        n -= w;
    }
    return true;
}

int readByte(Client& c, uint32_t deadline)
{
    while (!c.available()) {
        if (!c.connected() || expired(deadline)) return -1;
        delay(3);
    }
    return c.read();
}

bool readLine(Client& c, String& line, uint32_t deadline)
{
    line = "";
    for (;;) {
        int ch = readByte(c, deadline);
        if (ch < 0) return line.length() > 0;
        if (ch == '\n') return true;
        if (ch != '\r') line += (char)ch;
        if (line.length() > 2048) return true;
    }
}

void run(const Job& job, transcribe::Result& r)
{
    r.id = job.id;
    bool tls = false;
    char host[80], path[96];
    uint16_t port = 0;
    const SttConfig& stt = job.cfg;
    if (!parseUrl(stt.url, tls, host, sizeof(host), port, path, sizeof(path))) {
        setError(r, "Bad transcription URL");
        return;
    }
    FILE* f = fopen(job.path, "rb");
    if (!f) { setError(r, "Audio file missing"); return; }
    fseek(f, 0, SEEK_END);
    long fileSize = ftell(f);
    uint32_t pcm = fileSize > 44 ? (uint32_t)fileSize - 44 : 0;
    fseek(f, 44, SEEK_SET);                       // skip the placeholder header
    uint8_t wavHeader[44];
    recorder::makeHeader(wavHeader, pcm);         // the real one, built from the file size

    Client* c;
    WiFiClientSecure* sc = nullptr;
    WiFiClient* pc = nullptr;
    if (tls) {
        sc = new WiFiClientSecure();
        sc->setInsecure();            // encrypted, server certificate not pinned (see README)
        c = sc;
    } else {
        pc = new WiFiClient();
        c = pc;
    }

    uint32_t deadline = millis() + 30000 + pcm / 20;     // 30 s + 1 s per 20 KB uploaded
    r.retry = true;
    if (!c->connect(host, port)) {
        setError(r, "Can't reach the server");
        fclose(f);
        delete sc;
        delete pc;
        return;
    }

    char boundary[40];
    snprintf(boundary, sizeof(boundary), "----handheld%08lx", (unsigned long)(millis() ^ (job.id * 2654435761u)));
    String head;
    head.reserve(512);
    head += "--"; head += boundary;
    head += "\r\nContent-Disposition: form-data; name=\"model\"\r\n\r\n"; head += stt.model; head += "\r\n";
    if (stt.lang[0]) {
        head += "--"; head += boundary;
        head += "\r\nContent-Disposition: form-data; name=\"language\"\r\n\r\n"; head += stt.lang; head += "\r\n";
    }
    head += "--"; head += boundary;
    head += "\r\nContent-Disposition: form-data; name=\"response_format\"\r\n\r\njson\r\n";
    head += "--"; head += boundary;
    head += "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"note.wav\"\r\nContent-Type: audio/wav\r\n\r\n";
    String tail = String("\r\n--") + boundary + "--\r\n";

    String req;
    req.reserve(512);
    req += "POST "; req += path; req += " HTTP/1.1\r\nHost: "; req += host;
    if ((tls && port != 443) || (!tls && port != 80)) { req += ":"; req += port; }
    req += "\r\nUser-Agent: " FW_NAME "/" FW_VERSION "\r\nAccept: application/json\r\n";
    if (stt.key[0]) { req += "Authorization: Bearer "; req += stt.key; req += "\r\n"; }
    req += "Content-Type: multipart/form-data; boundary="; req += boundary;
    req += "\r\nContent-Length: "; req += (unsigned long)(head.length() + 44 + pcm + tail.length());
    req += "\r\nConnection: close\r\n\r\n";

    bool ok = writeAll(*c, (const uint8_t*)req.c_str(), req.length(), deadline) &&
              writeAll(*c, (const uint8_t*)head.c_str(), head.length(), deadline) &&
              writeAll(*c, wavHeader, sizeof(wavHeader), deadline);
    static uint8_t buf[2048];
    uint32_t left = pcm;
    while (ok && left) {
        size_t n = fread(buf, 1, left < sizeof(buf) ? left : sizeof(buf), f);
        if (!n) { ok = false; break; }            // file shrank: Content-Length would be wrong
        ok = writeAll(*c, buf, n, deadline);
        left -= n;
    }
    fclose(f);
    if (ok) ok = writeAll(*c, (const uint8_t*)tail.c_str(), tail.length(), deadline);
    if (!ok) {
        setError(r, "Upload interrupted");
        c->stop();
        delete sc;
        delete pc;
        return;
    }

    // ---- response
    String line;
    int http = 0;
    if (readLine(*c, line, deadline)) {
        int sp = line.indexOf(' ');
        if (sp > 0) http = line.substring(sp + 1).toInt();
    }
    long contentLength = -1;
    bool chunked = false;
    while (readLine(*c, line, deadline) && line.length()) {
        String l = line;
        l.toLowerCase();
        if (l.startsWith("content-length:")) contentLength = l.substring(15).toInt();
        if (l.startsWith("transfer-encoding:") && l.indexOf("chunked") > 0) chunked = true;
    }
    String body;
    body.reserve(1024);
    const size_t CAP = 32768;
    if (chunked) {
        while (readLine(*c, line, deadline)) {
            long n = strtol(line.c_str(), nullptr, 16);
            if (n <= 0) break;
            for (long i = 0; i < n; i++) {
                int ch = readByte(*c, deadline);
                if (ch < 0) break;
                if (body.length() < CAP) body += (char)ch;
            }
            readLine(*c, line, deadline);      // CRLF after the chunk
        }
    } else {
        for (long i = 0; contentLength < 0 || i < contentLength; i++) {
            int ch = readByte(*c, deadline);
            if (ch < 0) break;
            if (body.length() < CAP) body += (char)ch;
        }
    }
    c->stop();
    delete sc;
    delete pc;
    resultFromBody(r, http, body.c_str());
    if (http == 0) setError(r, "No reply from server");
}

void workerTask(void*)
{
    static Job job;
    for (;;) {
        if (xQueueReceive(jobs, &job, portMAX_DELAY) != pdTRUE) continue;
        transcribe::Result r = {};
        run(job, r);
        xQueueSend(results, &r, portMAX_DELAY);
    }
}

}  // namespace

namespace transcribe {

bool submit(uint32_t id, const char* wavPath)
{
    if (workingId) return false;
    if (!worker) {
        jobs = xQueueCreate(1, sizeof(Job));
        results = xQueueCreate(1, sizeof(Result));
        xTaskCreatePinnedToCore(workerTask, "stt", 10240, nullptr, 1, &worker, 0);
        if (!worker) return false;
    }
    static Job j;                                  // large: keep it off the caller's stack
    j.id = id;
    strncpy(j.path, wavPath, sizeof(j.path) - 1);
    j.path[sizeof(j.path) - 1] = 0;
    j.cfg = stt;
    workingId = id;
    if (xQueueSend(jobs, &j, 0) != pdTRUE) { workingId = 0; return false; }
    return true;
}

bool busy() { return workingId != 0; }
uint32_t currentId() { return workingId; }

bool poll(Result& out)
{
    if (!results || xQueueReceive(results, &out, 0) != pdTRUE) return false;
    workingId = 0;
    return true;
}

}  // namespace transcribe

// ===========================================================================
#else   // simulator: canned transcripts, parsed through the real JSON decoder

namespace {
uint32_t simId = 0, simAt = 0;
char     simQueue[4][200];
int      simCount = 0;
}

namespace transcribe {

void simQueueText(const char* text)
{
    if (simCount < 4) {
        strncpy(simQueue[simCount], text, sizeof(simQueue[0]) - 1);
        simQueue[simCount][sizeof(simQueue[0]) - 1] = 0;
        simCount++;
    }
}

bool submit(uint32_t id, const char*)
{
    if (simId) return false;
    simId = id;
    simAt = millis() + 900;
    return true;
}

bool busy() { return simId != 0; }
uint32_t currentId() { return simId; }

bool poll(Result& out)
{
    if (!simId || (int32_t)(millis() - simAt) < 0) return false;
    memset(&out, 0, sizeof(out));
    out.id = simId;
    simId = 0;
    char json[320] = "{\"error\":{\"message\":\"sim\"}}";
    int http = 500;
    if (simCount) {
        snprintf(json, sizeof(json), "{\"text\":\" %s\",\"x_groq\":{\"id\":\"req_1\"}}", simQueue[0]);
        memmove(simQueue[0], simQueue[1], sizeof(simQueue[0]) * 3);
        simCount--;
        http = 200;
    }
    resultFromBody(out, http, json);
    return true;
}

}  // namespace transcribe
#endif
