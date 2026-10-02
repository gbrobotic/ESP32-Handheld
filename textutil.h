#pragma once
// Text helpers shared by the models, the UI and the web API.
#include <stddef.h>
#include <stdint.h>

namespace txt {

// Trim, collapse white space, drop control characters and cut to n-1 bytes
// without splitting a UTF-8 character (prefers a word boundary).
void cleanName(char* out, size_t n, const char* in);

// UTF-8 -> printable ASCII for the device fonts (curly quotes, dashes and
// accented Latin letters are mapped; other scripts become '?').
void foldAscii(char* out, size_t n, const char* utf8);
bool hasPrintable(const char* s);            // any letter or digit?

// Voice command parsing ------------------------------------------------------
enum Kind : uint8_t { K_NOTE = 0, K_TASK = 1, K_HABIT = 2 };

// "Task: buy M3 screws"   -> K_TASK,  body "Buy M3 screws"
// "New habit read daily"  -> K_HABIT, body "Read daily"
// anything else           -> hint (K_NOTE when recorded outside Tasks/Habits)
Kind parseCommand(const char* text, Kind hint, char* body, size_t n);

}  // namespace txt
