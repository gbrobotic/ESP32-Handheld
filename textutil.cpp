#include "textutil.h"
#include <ctype.h>
#include <string.h>

namespace {

// Length of the UTF-8 sequence that starts with byte c (1 for invalid bytes).
int seqLen(uint8_t c)
{
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

uint32_t decode(const char* s, int& len)
{
    const uint8_t* p = (const uint8_t*)s;
    len = seqLen(p[0]);
    if (len == 1) return p[0];
    uint32_t cp = p[0] & (0x7F >> len);
    for (int i = 1; i < len; i++) {
        if ((p[i] & 0xC0) != 0x80) { len = 1; return 0xFFFD; }
        cp = (cp << 6) | (p[i] & 0x3F);
    }
    return cp;
}

// Latin-1 supplement (U+00C0..U+00FF) -> base letter
const char LATIN1[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";

bool isWordChar(char c) { return isalnum((unsigned char)c) || c == '\'' || c == '-' || (uint8_t)c >= 0x80; }

// Does `text` start with the words of `prefix` (case-insensitive, any
// punctuation between words)? Returns the offset just after the last word.
int matchWords(const char* text, const char* prefix)
{
    const char* t = text;
    const char* p = prefix;
    while (*p) {
        while (*t && !isWordChar(*t)) t++;               // skip spaces / punctuation in the text
        const char* w = p;
        while (*p && *p != ' ') p++;                      // one prefix word [w, p)
        size_t wl = (size_t)(p - w);
        for (size_t i = 0; i < wl; i++, t++)
            if (!*t || tolower((unsigned char)*t) != w[i]) return -1;
        if (isWordChar(*t)) return -1;                    // prefix word is only part of a longer word
        while (*p == ' ') p++;
    }
    return (int)(t - text);
}

const char* const TASK_WORDS[] = {
    "add a task to", "add a task", "add task to", "add task", "new task", "create a task", "create task",
    "remind me to", "reminder to", "don't forget to", "dont forget to", "i need to", "i have to",
    "to-do", "to do", "todo", "task", nullptr};
const char* const HABIT_WORDS[] = {
    "add a habit of", "add a habit", "add habit", "new habit", "start a habit of", "start the habit of",
    "create a habit", "habit", "every day", nullptr};
const char* const NOTE_WORDS[] = {"note to self", "note", "idea", nullptr};

int longest(const char* text, const char* const* list)
{
    int best = -1;
    for (int i = 0; list[i]; i++) {
        int m = matchWords(text, list[i]);
        if (m > best) best = m;
    }
    return best;
}

}  // namespace

namespace txt {

void cleanName(char* out, size_t n, const char* in)
{
    if (!out || n == 0) return;
    size_t o = 0;
    bool space = false;
    if (in) {
        for (const char* p = in; *p; p++) {
            uint8_t c = (uint8_t)*p;
            if (c < 0x20 || c == 0x7F || c == ' ') { space = o > 0; continue; }
            int l = seqLen(c);
            if (space) {
                if (o + 1 >= n) break;
                out[o++] = ' ';
                space = false;
            }
            if (o + (size_t)l >= n) break;
            int k = 0;
            for (; k < l && p[k]; k++) out[o++] = p[k];
            if (k < l) break;                     // the string ends inside this character
            p += l - 1;
        }
    }
    out[o] = 0;
}

void foldAscii(char* out, size_t n, const char* s)
{
    if (!out || n == 0) return;
    size_t o = 0;
    bool unknownRun = false;
    while (s && *s && o + 1 < n) {
        int len;
        uint32_t cp = decode(s, len);
        s += len;
        char c = 0;
        const char* multi = nullptr;
        if (cp >= 0x20 && cp < 0x7F) c = (char)cp;
        else if (cp == '\n' || cp == '\t' || cp == '\r' || cp == 0xA0 || cp == 0x2009 || cp == 0x202F) c = ' ';
        else if (cp == 0x2018 || cp == 0x2019 || cp == 0x2032) c = '\'';
        else if (cp == 0x201C || cp == 0x201D || cp == 0x2033) c = '"';
        else if (cp == 0x2013 || cp == 0x2014 || cp == 0x2212) c = '-';
        else if (cp == 0x2026) multi = "...";
        else if (cp == 0x20B9) multi = "Rs";
        else if (cp == 0x20AC) multi = "EUR";
        else if (cp == 0xB0) multi = "deg";
        else if (cp >= 0xC0 && cp <= 0xFF) c = LATIN1[cp - 0xC0];
        if (multi) {
            for (const char* m = multi; *m && o + 1 < n; m++) out[o++] = *m;
            unknownRun = false;
            continue;
        }
        if (!c) {
            if (!unknownRun) out[o++] = '?';
            unknownRun = true;
            continue;
        }
        unknownRun = false;
        out[o++] = c;
    }
    out[o] = 0;
}

bool hasPrintable(const char* s)
{
    for (; s && *s; s++)
        if (isalnum((unsigned char)*s)) return true;
    return false;
}

Kind parseCommand(const char* text, Kind hint, char* body, size_t n)
{
    if (!body || n == 0) return hint;
    body[0] = 0;
    if (!text) return K_NOTE;
    while (*text && !isWordChar(*text)) text++;

    int t = longest(text, TASK_WORDS);
    int h = longest(text, HABIT_WORDS);
    int no = longest(text, NOTE_WORDS);
    Kind kind = hint;
    int cut = 0;
    if (t > 0 && t >= h && t >= no) { kind = K_TASK; cut = t; }
    else if (h > 0 && h >= no)      { kind = K_HABIT; cut = h; }
    else if (no > 0)                { kind = K_NOTE; cut = 0; }   // keep the note's words as spoken

    const char* b = text + cut;
    while (*b && (*b == ' ' || *b == ',' || *b == ':' || *b == '.' || *b == ';' || *b == '-')) b++;
    cleanName(body, n, b);

    if (kind != K_NOTE) {
        // tidy a task / habit name: no trailing full stop, capital first letter
        size_t l = strlen(body);
        while (l && (body[l - 1] == '.' || body[l - 1] == '!' || body[l - 1] == ' ')) body[--l] = 0;
        if (body[0] >= 'a' && body[0] <= 'z') body[0] = (char)(body[0] - 'a' + 'A');
        if (!hasPrintable(body)) { kind = K_NOTE; cleanName(body, n, text); }
    }
    return kind;
}

}  // namespace txt
