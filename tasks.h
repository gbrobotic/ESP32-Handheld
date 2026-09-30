#pragma once
#include <stdint.h>
#include "config.h"

struct Task {
    char     name[NAME_LEN];
    uint16_t id;          // stable id used by the web API
    uint8_t  done;
    uint8_t  starred;     // "important" flag, shown first-class on the device
};

namespace tasks {

void begin();                          // load from storage
int  count();
int  doneCount();
const Task& at(int index);
int  indexOf(uint16_t id);             // -1 if not found

int  add(const char* name, bool starred = false);   // returns index, -1 when full
bool rename(int index, const char* name);
bool setDone(int index, bool done);
bool toggle(int index);
bool setStarred(int index, bool starred);
bool remove(int index);
bool move(int index, int delta);       // reorder
int  clearDone();                      // returns number removed

}  // namespace tasks
