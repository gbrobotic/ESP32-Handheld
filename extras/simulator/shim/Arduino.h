#pragma once
// Minimal Arduino shim for the desktop simulator
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <string>
#include <algorithm>
#include <time.h>

extern uint32_t sim_ms;
inline uint32_t millis() { return sim_ms; }
inline void delay(uint32_t ms) { sim_ms += ms; }

class String {
    std::string s;
public:
    String() {}
    String(const char* c) : s(c ? c : "") {}
    String(const std::string& x) : s(x) {}
    const char* c_str() const { return s.c_str(); }
    unsigned length() const { return (unsigned)s.size(); }
    long toInt() const { return atol(s.c_str()); }
    bool operator==(const char* o) const { return s == o; }
    String& operator+=(const char* o) { s += o; return *this; }
    String& operator+=(char c) { s += c; return *this; }
};

struct SerialStub {
    void begin(int) {}
    void flush() {}
    template <class... A> void printf(const char* f, A... a) { ::printf(f, a...); }
    void println(const char* s) { ::puts(s); }
};
extern SerialStub Serial;

#define HIGH 1
#define LOW 0
#define INPUT 0x01
#define INPUT_PULLUP 0x05
#define INPUT_PULLDOWN 0x09
#define OUTPUT 0x03
using std::min;
using std::max;

// XIAO ESP32-S3 pin names (unused in the simulator)
static const uint8_t D0 = 1, D1 = 2, D2 = 3, D3 = 4, D4 = 5, D5 = 6, D6 = 43, D7 = 44, D8 = 7, D9 = 8, D10 = 9;
