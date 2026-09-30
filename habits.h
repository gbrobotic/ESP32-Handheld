#pragma once
#include <stdint.h>
#include "config.h"

struct Habit {
    char     name[NAME_LEN];
    uint16_t id;
    uint16_t streak;      // consecutive days up to lastDone
    uint16_t best;        // best streak ever
    int32_t  lastDone;    // day number of the last completion
    int32_t  histDay;     // day number that bit 0 of `history` refers to
    uint32_t history;     // bit k = done on (histDay - k)
};

namespace habits {

void begin();
int  count();
const Habit& at(int index);
int  indexOf(uint16_t id);

int  add(const char* name);
bool rename(int index, const char* name);
bool remove(int index);
bool move(int index, int delta);

bool doneToday(int index);
bool setToday(int index, bool done);
bool toggleToday(int index);
int  doneTodayCount();

int  currentStreak(int index);           // 0 if the streak is broken
bool doneOn(int index, int daysAgo);     // history lookup (0 = today, max 31)
int  doneCountOn(int daysAgo);           // how many habits were done that day
int  bestStreak();                       // best current streak across habits

}  // namespace habits
