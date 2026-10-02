// Voice notes: list + transcript view
//   list:   ◀ ▶ move   ● open      hold ▶ actions   hold ● record   hold ◀ back
//   note:   ◀ ▶ scroll ● actions                    hold ● record   hold ◀ back
#include "ui.h"
#include "widgets.h"
#include "notes.h"
#include "transcribe.h"
#include "settings.h"
#include "timekeeper.h"
#include "net.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

using namespace theme;

namespace {

int      sel = 0, first = 0;
uint32_t openId = 0;          // note shown in the detail view
int      scroll = 0;

// ---------------------------------------------------------------------------
//  Actions (shared by the list and the detail view)
// ---------------------------------------------------------------------------
enum Action : uint8_t { A_TASK, A_HABIT, A_RETRY, A_DELETE };
Action      actions[4];
const char* actionNames[4];
int         actionCount = 0;
uint32_t    actionId = 0;

void onDelete(int yes)
{
    if (!yes) return;
    if (notes::remove(actionId)) {
        ui::toast("Note deleted");
        if (&ui::current() == &SCR_NOTE) ui::back();
    } else {
        ui::toast("Busy - try again in a moment");
    }
}

void onAction(int c)
{
    if (c < 0 || c >= actionCount) return;
    switch (actions[c]) {
        case A_TASK:
            if (!notes::fileAs(actionId, txt::K_TASK)) ui::toast("Could not make a task");
            break;
        case A_HABIT:
            if (!notes::fileAs(actionId, txt::K_HABIT)) ui::toast("Could not make a habit");
            break;
        case A_RETRY:
            if (notes::retry(actionId)) ui::toast(net::online() ? "Transcribing again" : "Queued for Wi-Fi");
            break;
        case A_DELETE:
            ui::confirm("Delete note?", "The recording and its transcript will be erased.", onDelete);
            break;
    }
}

void openActions(const Note& no)
{
    actionId = no.id;
    actionCount = 0;
    auto add = [](Action a, const char* name) { actions[actionCount] = a; actionNames[actionCount] = name; actionCount++; };
    if (no.state == NOTE_DONE && no.textLen) {
        if (!(no.kind == txt::K_TASK && no.linkId)) add(A_TASK, "Make it a task");
        if (!(no.kind == txt::K_HABIT && no.linkId)) add(A_HABIT, "Make it a habit");
    }
    if (no.audioBytes && (no.state == NOTE_FAILED || no.state == NOTE_PENDING || no.state == NOTE_DONE))
        add(A_RETRY, no.state == NOTE_DONE ? "Transcribe again" : "Transcribe now");
    add(A_DELETE, "Delete");
    char when[24];
    clk::formatWhen(when, sizeof(when), no.created, settings.use12h);
    static char title[32];
    snprintf(title, sizeof(title), "NOTE  %s", when);
    for (char* p = title; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
    ui::menu(title, actionNames, actionCount, onAction);
}

void durationText(char* out, size_t n, uint32_t ms)
{
    uint32_t s = (ms + 500) / 1000;
    snprintf(out, n, "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
}

// A small right-aligned state tag: TASK / HABIT / WAITING / ...
void tag(Gfx& g, const Note& no, int x, int cy)
{
    const char* t = nullptr;
    uint16_t c = TEXT3;
    switch (no.state) {
        case NOTE_RECORDING: t = "REC"; c = RED; break;
        case NOTE_WORKING:   t = "TRANSCRIBING"; c = accent(); break;
        case NOTE_PENDING:   t = transcribe::configured() ? (net::online() ? "QUEUED" : "OFFLINE") : "NO SERVICE"; break;
        case NOTE_FAILED:    t = "FAILED"; c = AMBER; break;
        default:
            if (no.kind == txt::K_TASK) { t = "TASK"; c = accent(); }
            else if (no.kind == txt::K_HABIT) { t = "HABIT"; c = accent(); }
            break;
    }
    if (t) w::label(g, t, x, cy, c, RIGHT, 1);
}

// ===========================================================================
//  List
// ===========================================================================
class NotesScreen : public Screen
{
    static constexpr int ROW_H = 50, VISIBLE = 4;

public:
    uint16_t refreshMs() override { return notes::pendingCount() ? 300 : 1000; }

    bool key(const KeyEvent& e) override
    {
        int n = notes::count();
        if (!n) return false;
        if (e.is(KEY_PREV)) { if (sel > 0) sel--; else ui::edgeHint(); return true; }
        if (e.is(KEY_NEXT)) { if (sel < n - 1) sel++; return true; }
        if (e.is(KEY_SELECT)) {
            openId = notes::at(sel).id;
            ui::open(SCR_NOTE);
            return true;
        }
        if (e.is(KEY_NEXT, LONG_PRESS)) { openActions(notes::at(sel)); return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        int n = notes::count();
        char right[24] = "";
        if (n) snprintf(right, sizeof(right), "%d", n);
        w::header(g, "NOTES", right);

        if (!n) {
            bool mic = notes::micFitted();
            g.fillArc(W / 2, 122, 33, 35, 0, 360, TEXT4);
            g.fillSmoothCircle(W / 2, 122, 26, mic ? accent() : SURF2);
            w::icon(g, ICON_MIC, W / 2, 123, 26, mic ? BG : TEXT3, mic ? accent() : SURF2);
            if (mic) {
                w::rich(g, "Hold " KEY_C " and speak", W / 2, 182, F_TITLE, TEXT, CENTER);
                w::text(g, "Let go to save. Transcripts", W / 2, 214, F_BODY, TEXT3, CENTER);
                w::text(g, "appear here and on the web.", W / 2, 234, F_BODY, TEXT3, CENTER);
            } else {
                w::text(g, "No microphone fitted", W / 2, 182, F_TITLE, TEXT2, CENTER);
                w::text(g, "See MIC_TYPE in config.h", W / 2, 214, F_BODY, TEXT3, CENTER);
            }
            w::softkeys(g, "Back", nullptr, nullptr);
            return;
        }

        if (sel >= n) sel = n - 1;
        if (sel < first) first = sel;
        if (sel >= first + VISIBLE) first = sel - VISIBLE + 1;
        for (int row = 0; row < VISIBLE && first + row < n; row++) {
            int i = first + row;
            const Note& no = notes::at(i);
            int y = TOP + 2 + row * ROW_H;
            bool s = i == sel;
            if (s) w::selection(g, PAD - 6, y, W - 2 * PAD + 12, ROW_H - 4);
            char when[24], dur[12], meta[40];
            clk::formatWhen(when, sizeof(when), no.created, settings.use12h);
            durationText(dur, sizeof(dur), no.durationMs);
            snprintf(meta, sizeof(meta), "%s  %s", when, dur);
            for (char* p = meta; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
            w::label(g, meta, PAD + 2, y + 13, TEXT3, LEFT, 1);
            tag(g, no, W - PAD - 2, y + 13);
            char status[48];
            const char* line = no.state == NOTE_DONE ? no.title : notes::statusText(no, status, sizeof(status));
            uint16_t c = no.state == NOTE_DONE ? (s ? TEXT : TEXT2) : TEXT3;
            w::text(g, line, PAD + 2, y + 32, F_BODY, c, LEFT, W - 2 * PAD - 6);
        }
        w::scrollbar(g, W - 5, TOP + 2, VISIBLE * ROW_H - 4, first, VISIBLE, n);

        char foot[32];
        uint32_t left = notes::secondsLeft();
        snprintf(foot, sizeof(foot), "%lu:%02lu OF RECORDING LEFT", (unsigned long)(left / 60), (unsigned long)(left % 60));
        if (notes::micFitted()) w::label(g, foot, W / 2, BOTTOM - 4, left < 60 ? AMBER : TEXT4, CENTER, 1);
        w::softkeys(g, "Back", "Open", "More");
    }
} notesScreen;

// ===========================================================================
//  One note
// ===========================================================================
class NoteScreen : public Screen
{
    static constexpr int TEXT_Y = 92, LINE_H = 21, LINES = 9;
    char     raw[1200];
    char     folded[1200];
    uint32_t loadedId = 0;
    uint16_t loadedLen = 0;
    uint8_t  loadedState = 255;
    int      totalLines = 0;

    void load(const Note& no)
    {
        if (loadedId == no.id && loadedLen == no.textLen && loadedState == no.state) return;
        loadedId = no.id;
        loadedLen = no.textLen;
        loadedState = no.state;
        folded[0] = 0;
        if (no.state == NOTE_DONE && notes::readText(no.id, raw, sizeof(raw))) txt::foldAscii(folded, sizeof(folded), raw);
        totalLines = 0;
    }

public:
    Screen* parent() override { return &SCR_NOTES; }
    void enter() override { scroll = 0; loadedId = 0; }
    uint16_t refreshMs() override { return 500; }

    bool key(const KeyEvent& e) override
    {
        int idx = notes::indexOf(openId);
        if (idx < 0) return false;
        const Note& no = notes::at(idx);
        if (e.is(KEY_PREV)) {
            if (scroll > 0) scroll = scroll >= 3 ? scroll - 3 : 0;
            else ui::edgeHint();
            return true;
        }
        if (e.is(KEY_NEXT)) {
            if (scroll + LINES < totalLines) scroll += 3;
            return true;
        }
        if (e.is(KEY_SELECT) || e.is(KEY_NEXT, LONG_PRESS)) { openActions(no); return true; }
        return false;
    }

    void draw(Gfx& g) override
    {
        int idx = notes::indexOf(openId);
        if (idx < 0) {
            w::header(g, "NOTE");
            w::text(g, "This note was deleted", W / 2, 150, F_BODY, TEXT3, CENTER);
            w::softkeys(g, "Back", nullptr, nullptr);
            return;
        }
        const Note& no = notes::at(idx);
        load(no);
        char when[24];
        clk::formatWhen(when, sizeof(when), no.created, settings.use12h);
        for (char* p = when; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;
        w::header(g, "NOTE", when);

        char dur[12], meta[48];
        durationText(dur, sizeof(dur), no.durationMs);
        const char* kind = no.kind == txt::K_TASK ? "  -  ADDED AS TASK" : no.kind == txt::K_HABIT ? "  -  ADDED AS HABIT" : "";
        snprintf(meta, sizeof(meta), "%s%s", dur, kind);
        w::label(g, meta, PAD, 68, no.kind != txt::K_NOTE ? accent() : TEXT3, LEFT, 1);

        if (no.state != NOTE_DONE) {
            char status[48];
            notes::statusText(no, status, sizeof(status));
            bool working = no.state == NOTE_WORKING;
            if (working) {
                float a = (millis() % 1000) / 1000.0f * 360.0f;
                g.fillArc(W / 2, 150, 18, 21, a, a + 100, accent());
                g.fillArc(W / 2, 150, 18, 21, a + 100, a + 360, TEXT4);
            } else {
                w::icon(g, no.state == NOTE_FAILED ? ICON_UPLOAD : ICON_NOTE, W / 2, 150, 26, TEXT3);
            }
            w::wrap(g, status, PAD + 10, 184, W - 2 * PAD - 20, 20, 0, 2, F_BODY, working ? TEXT : TEXT2);
            if (no.state == NOTE_FAILED || (no.state == NOTE_PENDING && !transcribe::configured()))
                w::text(g, "Settings: web app > Device > Voice", W / 2, 244, F_LABEL, TEXT3, CENTER);
            w::softkeys(g, "Back", "Actions", nullptr);
            return;
        }

        const char* body = folded[0] ? folded : no.title;
        totalLines = w::wrap(g, body, PAD, TEXT_Y - LINE_H / 2, W - 2 * PAD - 8, LINE_H, scroll, LINES, F_BODY, TEXT);
        if (totalLines > LINES) w::scrollbar(g, W - 5, TEXT_Y - 8, LINES * LINE_H, scroll, LINES, totalLines);
        w::softkeys(g, "Back", "Actions", totalLines > LINES + scroll ? "More" : nullptr);
    }
} noteScreen;

}  // namespace

Screen& SCR_NOTES = notesScreen;
Screen& SCR_NOTE = noteScreen;
