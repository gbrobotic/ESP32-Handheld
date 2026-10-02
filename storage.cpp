#include "storage.h"
#include "config.h"
#include "tasks.h"
#include "habits.h"
#include "alarms.h"
#include <Preferences.h>
#include <stdio.h>

namespace {
Preferences prefs;
const char* NS = "hh2";          // shared with firmware v2, so v2 data carries over
}

namespace storage {

void begin()
{
    prefs.begin(NS, false);
}

bool load(const char* key, void* data, size_t len)
{
    if (!prefs.isKey(key)) return false;
    if (prefs.getBytesLength(key) != len) return false;   // struct layout changed
    return prefs.getBytes(key, data, len) == len;
}

bool save(const char* key, const void* data, size_t len)
{
    return prefs.putBytes(key, data, len) == len;
}

bool getFlag(const char* key) { return prefs.getBool(key, false); }
void setFlag(const char* key, bool value) { prefs.putBool(key, value); }

void wipe()
{
    prefs.clear();
    setFlag("migrated", true);      // don't re-import v1 data after a factory reset
}

bool migrateFromV1()
{
    if (getFlag("migrated")) return false;
    setFlag("migrated", true);

    Preferences old;
    if (!old.begin("handheld", true)) return false;   // no v1 data on this device
    bool any = false;
    char key[20];

    for (int i = 0; i < 3; i++) {
        snprintf(key, sizeof(key), "todo%d_name", i);
        if (old.isKey(key)) {
            String name = old.getString(key, "");
            if (name.length()) {
                int idx = tasks::add(name.c_str());
                snprintf(key, sizeof(key), "todo%d", i);
                if (idx >= 0 && old.getBool(key, false)) tasks::setDone(idx, true);
                any = true;
            }
        }
        snprintf(key, sizeof(key), "habit%d_name", i);
        if (old.isKey(key)) {
            String name = old.getString(key, "");
            if (name.length()) {
                habits::add(name.c_str());
                any = true;
            }
        }
        char kh[16], km[16], ke[16];
        snprintf(kh, sizeof(kh), "alarm%d_h", i);
        snprintf(km, sizeof(km), "alarm%d_m", i);
        snprintf(ke, sizeof(ke), "alarm%d_e", i);
        if (old.isKey(kh)) {
            int h = old.getInt(kh, 7);
            int m = old.getInt(km, 0);
            bool e = old.getBool(ke, false);
            alarms::set(i, h, m, alarms::DAYS_DAILY, e, nullptr);
            any = true;
        }
    }
    old.end();
    return any;
}

}  // namespace storage
