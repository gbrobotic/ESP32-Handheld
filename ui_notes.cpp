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
    static constexpr int ROW_H = 51, VISIBLE = 4;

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
        w::header(g, "Notes", right);

        if (!n) {
            bool mic = notes::micFitted();
            w::arc(g, W / 2, 124, 40, 1.0f, 0, 360, LINE);
            g.fillSmoothCircle(W / 2, 124, 28, mic ? accent() : SURF2);
            w::icon(g, ICON_MIC, W / 2, 125, 28, mic ? BG : TEXT3, mic ? accent() : SURF2);
            if (mic) {
                w::rich(g, "Hold " KEY_C " and speak", W / 2, 192, F_GREET, TEXT, CENTER);
                w::text(g, "Let go to save. Transcripts", W / 2, 222, F_BODY, TEXT3, CENTER);
                w::text(g, "appear here and on the web.", W / 2, 242, F_BODY, TEXT3, CENTER);
            } else {
                w::text(g, "No microphone fitted", W / 2, 192, F_GREET, TEXT2, CENTER);
                w::text(g, "See MIC_TYPE in config.h", W / 2, 222, F_BODY, TEXT3, CENTER);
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
            int y = TOP + row * ROW_H;
            bool s = i == sel;
            if (s) w::selection(g, y, ROW_H - 1);
            char when[24], dur[12], meta[40];
            clk::formatWhen(when, sizeof(when), no.created, settings.use12h);
            durationText(dur, sizeof(dur), no.durationMs);
            snprintf(meta, sizeof(meta), "%s \xC2\xB7 %s", when, dur);
            w::label(g, meta, PAD, y + 15, TEXT3, LEFT, 1);
            tag(g, no, W - PAD, y + 15);
            char status[48];
            const char* line = no.state == NOTE_DONE ? no.title : notes::statusText(no, status, sizeof(status));
            uint16_t c = no.state == NOTE_DONE ? TEXT : TEXT3;
            w::text(g, line, PAD, y + 34, F_BODY, c, LEFT, W - 2 * PAD - 4);
            if (!s && i + 1 != sel && row + 1 < VISIBLE && i + 1 < n) w::rule(g, y + ROW_H - 1);
        }
        w::scrollbar(g, W - 4, TOP + 2, VISIBLE * ROW_H - 4, first, VISIBLE, n);

        char foot[32];
        uint32_t left = notes::secondsLeft();
        snprintf(foot, sizeof(foot), "%lu:%02lu OF RECORDING LEFT", (unsigned long)(left / 60), (unsigned long)(left % 60));
        if (notes::micFitted()) w::label(g, foot, W / 2, 278, left < 60 ? AMBER : TEXT4, CENTER, 1);
        w::softkeys(g, "Back", "Open", "More");
    }
} notesScreen;

// ===========================================================================
//  One note
// ===========================================================================
class NoteScreen : public Screen
{
    static constexpr int TEXT_Y = 88, LINE_H = 21, LINES = 9;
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
            w::header(g, "Note");
            w::text(g, "This note was deleted", W / 2, 150, F_GREET, TEXT3, CENTER);
            w::softkeys(g, "Back", nullptr, nullptr);
            return;
        }
        const Note& no = notes::at(idx);
        load(no);
        char when[24];
        clk::formatWhen(when, sizeof(when), no.created, settings.use12h);
        w::header(g, "Note", when);

        char dur[12], meta[48];
        durationText(dur, sizeof(dur), no.durationMs);
        const char* kind = no.kind == txt::K_TASK ? " \xC2\xB7 ADDED AS TASK" : no.kind == txt::K_HABIT ? " \xC2\xB7 ADDED AS HABIT" : "";
        snprintf(meta, sizeof(meta), "%s%s", dur, kind);
        w::label(g, meta, PAD, 76, no.kind != txt::K_NOTE ? accent() : TEXT3, LEFT, 1);

        if (no.state != NOTE_DONE) {
            char status[48];
            notes::statusText(no, status, sizeof(status));
            bool working = no.state == NOTE_WORKING;
            if (working) {
                float a = (millis() % 1000) / 1000.0f * 360.0f;
                w::arc(g, W / 2, 152, 20, 1.0f, 0, 360, LINE);
                w::arc(g, W / 2, 152, 20, 2.5f, a, a + 90, accent());
            } else {
                w::icon(g, no.state == NOTE_FAILED ? ICON_UPLOAD : ICON_NOTE, W / 2, 152, 26, TEXT3);
            }
            w::wrap(g, status, PAD, 184, W - 2 * PAD, 21, 0, 2, F_BODY, working ? TEXT : TEXT2);
            if (no.state == NOTE_FAILED || (no.state == NOTE_PENDING && !transcribe::configured()))
                w::text(g, "Settings: web app > Device > Voice", PAD, 250, F_SMALL, TEXT3, LEFT);
            w::softkeys(g, "Back", "Actions", nullptr);
            return;
        }

        const char* body = folded[0] ? folded : no.title;
        totalLines = w::wrap(g, body, PAD, TEXT_Y, W - 2 * PAD - 6, LINE_H, scroll, LINES, F_BODY, TEXT);
        if (totalLines > LINES) w::scrollbar(g, W - 4, TEXT_Y, LINES * LINE_H, scroll, LINES, totalLines);
        w::softkeys(g, "Back", "Actions", totalLines > LINES + scroll ? "More" : nullptr);
    }
} noteScreen;

}  // namespace

Screen& SCR_NOTES = notesScreen;
Screen& SCR_NOTE = noteScreen;
