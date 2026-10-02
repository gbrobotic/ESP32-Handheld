#include "events.h"
#include <string.h>

namespace {
constexpr int QUEUE_LEN = 10;
Event    queue[QUEUE_LEN];
int      head = 0, tail = 0;
uint32_t rev = 1;
}

namespace events {

void post(EventKind kind, const char* text)
{
    // Collapse repeated "changed" events that are already waiting.
    if (kind == EV_CHANGED) {
        for (int i = tail; i != head; i = (i + 1) % QUEUE_LEN)
            if (queue[i].kind == EV_CHANGED) return;
    }
    int next = (head + 1) % QUEUE_LEN;
    if (next == tail) tail = (tail + 1) % QUEUE_LEN;   // drop oldest when full
    Event& e = queue[head];
    e.kind = kind;
    e.text[0] = 0;
    if (text) {
        strncpy(e.text, text, sizeof(e.text) - 1);
        e.text[sizeof(e.text) - 1] = 0;
    }
    head = next;
}

bool pop(Event& out)
{
    if (tail == head) return false;
    out = queue[tail];
    tail = (tail + 1) % QUEUE_LEN;
    return true;
}

void changed()
{
    rev++;
    post(EV_CHANGED);
}

uint32_t revision() { return rev; }

}  // namespace events
