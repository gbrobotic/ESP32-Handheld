#include "tasks.h"
#include "storage.h"
#include "events.h"
#include "stats.h"
#include <string.h>

namespace {
const char* KEY = "tasks1";

struct Blob {
    uint8_t  count;
    uint16_t nextId;
    Task     items[MAX_TASKS];
} blob;

void persist()
{
    storage::save(KEY, &blob, sizeof(blob));
    events::changed();
}

void copyName(char* dst, const char* src)
{
    // skip leading spaces
    while (*src == ' ') src++;
    strncpy(dst, src, NAME_LEN - 1);
    dst[NAME_LEN - 1] = 0;
    // trim trailing spaces
    for (int i = (int)strlen(dst) - 1; i >= 0 && dst[i] == ' '; i--) dst[i] = 0;
}

bool valid(int i) { return i >= 0 && i < blob.count; }
}  // namespace

namespace tasks {

void begin()
{
    memset(&blob, 0, sizeof(blob));
    blob.nextId = 1;
    if (storage::load(KEY, &blob, sizeof(blob))) {
        if (blob.count > MAX_TASKS) blob.count = MAX_TASKS;
        for (int i = 0; i < blob.count; i++) blob.items[i].name[NAME_LEN - 1] = 0;
        if (blob.nextId == 0) blob.nextId = 1;
    }
}

int count() { return blob.count; }

int doneCount()
{
    int n = 0;
    for (int i = 0; i < blob.count; i++) n += blob.items[i].done ? 1 : 0;
    return n;
}

const Task& at(int i)
{
    static Task empty = {};
    return valid(i) ? blob.items[i] : empty;
}

int indexOf(uint16_t id)
{
    for (int i = 0; i < blob.count; i++)
        if (blob.items[i].id == id) return i;
    return -1;
}

int add(const char* name, bool starred)
{
    if (!name || blob.count >= MAX_TASKS) return -1;
    Task& t = blob.items[blob.count];
    memset(&t, 0, sizeof(t));
    copyName(t.name, name);
    if (!t.name[0]) return -1;
    t.id = blob.nextId++;
    if (blob.nextId == 0) blob.nextId = 1;
    t.starred = starred ? 1 : 0;
    blob.count++;
    persist();
    return blob.count - 1;
}

bool rename(int i, const char* name)
{
    if (!valid(i) || !name) return false;
    char tmp[NAME_LEN];
    copyName(tmp, name);
    if (!tmp[0]) return false;
    memcpy(blob.items[i].name, tmp, NAME_LEN);
    persist();
    return true;
}

bool setDone(int i, bool done)
{
    if (!valid(i)) return false;
    if ((bool)blob.items[i].done == done) return true;
    blob.items[i].done = done ? 1 : 0;
    stats::taskDone(done ? 1 : -1);
    persist();
    return true;
}

bool toggle(int i) { return valid(i) && setDone(i, !blob.items[i].done); }

bool setStarred(int i, bool s)
{
    if (!valid(i)) return false;
    blob.items[i].starred = s ? 1 : 0;
    persist();
    return true;
}

bool remove(int i)
{
    if (!valid(i)) return false;
    for (int k = i; k < blob.count - 1; k++) blob.items[k] = blob.items[k + 1];
    blob.count--;
    memset(&blob.items[blob.count], 0, sizeof(Task));
    persist();
    return true;
}

bool move(int i, int delta)
{
    int j = i + delta;
    if (!valid(i) || !valid(j)) return false;
    Task tmp = blob.items[i];
    blob.items[i] = blob.items[j];
    blob.items[j] = tmp;
    persist();
    return true;
}

int clearDone()
{
    int w = 0, removed = 0;
    for (int r = 0; r < blob.count; r++) {
        if (blob.items[r].done) { removed++; continue; }
        if (w != r) blob.items[w] = blob.items[r];
        w++;
    }
    for (int k = w; k < blob.count; k++) memset(&blob.items[k], 0, sizeof(Task));
    blob.count = w;
    if (removed) persist();
    return removed;
}

}  // namespace tasks
