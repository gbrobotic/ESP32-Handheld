#pragma once
// Persistent key/value storage on top of ESP32 NVS (Preferences).
// Every model stores one fixed-size struct ("blob") under its own key.
// Voice notes live in the LittleFS partition instead (see notes.cpp).
#include <stddef.h>
#include <stdint.h>

namespace storage {

void begin();
bool load(const char* key, void* data, size_t len);        // false if missing or size changed
bool save(const char* key, const void* data, size_t len);
bool getFlag(const char* key);
void setFlag(const char* key, bool value);
void wipe();                                                 // factory reset (all settings + lists)

// Imports tasks, habits and alarms saved by firmware v1 (namespace "handheld").
// Runs only once; returns true when something was imported.
bool migrateFromV1();

}  // namespace storage
