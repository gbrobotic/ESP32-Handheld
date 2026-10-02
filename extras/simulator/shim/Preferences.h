#pragma once
// In-memory stand-in for the ESP32 Preferences (NVS) library
#include <map>
#include <string>
#include <vector>
#include "Arduino.h"

class Preferences {
    static std::map<std::string, std::map<std::string, std::vector<uint8_t>>>& db()
    {
        static std::map<std::string, std::map<std::string, std::vector<uint8_t>>> d;
        return d;
    }
    std::string ns;

public:
    bool begin(const char* n, bool readOnly = false)
    {
        if (readOnly && !db().count(n)) return false;
        ns = n;
        db()[ns];
        return true;
    }
    void end() {}
    bool isKey(const char* k) { return db()[ns].count(k) > 0; }
    size_t getBytesLength(const char* k) { return isKey(k) ? db()[ns][k].size() : 0; }
    size_t getBytes(const char* k, void* buf, size_t n)
    {
        if (!isKey(k)) return 0;
        auto& v = db()[ns][k];
        size_t c = std::min(n, v.size());
        memcpy(buf, v.data(), c);
        return c;
    }
    size_t putBytes(const char* k, const void* buf, size_t n)
    {
        auto& v = db()[ns][k];
        v.assign((const uint8_t*)buf, (const uint8_t*)buf + n);
        return n;
    }
    bool getBool(const char* k, bool def = false) { return isKey(k) ? db()[ns][k][0] != 0 : def; }
    size_t putBool(const char* k, bool v) { uint8_t b = v; return putBytes(k, &b, 1); }
    int getInt(const char* k, int def = 0)
    {
        if (!isKey(k)) return def;
        int v;
        memcpy(&v, db()[ns][k].data(), 4);
        return v;
    }
    size_t putInt(const char* k, int v) { return putBytes(k, &v, 4); }
    String getString(const char* k, const char* def = "")
    {
        if (!isKey(k)) return String(def);
        auto& v = db()[ns][k];
        return String(std::string(v.begin(), v.end()));
    }
    size_t putString(const char* k, const char* s) { return putBytes(k, s, strlen(s)); }
    bool clear() { db()[ns].clear(); return true; }
    bool remove(const char* k) { return db()[ns].erase(k) > 0; }
};
