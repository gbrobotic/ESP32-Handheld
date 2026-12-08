#ifndef HH_SIM
#include "web.h"
#include "web_assets.h"
#include "config.h"
#include "net.h"
#include "settings.h"
#include "timekeeper.h"
#include "tasks.h"
#include "habits.h"
#include "focus.h"
#include "timers.h"
#include "alarms.h"
#include "stats.h"
#include "food.h"
#include "plan.h"
#include "notes.h"
#include "transcribe.h"
#include "recorder.h"
#include "theme.h"
#include "events.h"
#include "power.h"
#include "buzzer.h"
#include "system.h"
#include "ui.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>

namespace {

WebServer server(80);
bool started = false;

// ---------------------------------------------------------------------------
//  JSON helpers
// ---------------------------------------------------------------------------
void jstr(String& s, const char* v)
{
    s += '"';
    for (const char* p = v; p && *p; p++) {
        char c = *p;
        if (c == '"' || c == '\\') { s += '\\'; s += c; }
        else if ((uint8_t)c < 0x20) {
            char b[8];
            snprintf(b, sizeof(b), "\\u%04x", (unsigned)(uint8_t)c);
            s += b;
        } else s += c;
    }
    s += '"';
}

void kstr(String& s, const char* k, const char* v, bool comma = true)
{
    s += '"'; s += k; s += "\":";
    jstr(s, v);
    if (comma) s += ',';
}

void knum(String& s, const char* k, long v, bool comma = true)
{
    s += '"'; s += k; s += "\":";
    s += v;
    if (comma) s += ',';
}

void kbool(String& s, const char* k, bool v, bool comma = true)
{
    s += '"'; s += k; s += "\":";
    s += v ? "true" : "false";
    if (comma) s += ',';
}

const char* modeName(net::Mode m)
{
    switch (m) {
        case net::ONLINE:     return "online";
        case net::CONNECTING: return "connecting";
        case net::SETUP_AP:   return "setup";
        default:              return "off";
    }
}

// "gsk_...9f2a" - never send the key itself back to the browser
void keyHint(char* out, size_t n)
{
    size_t l = strlen(stt.key);
    if (!l) { out[0] = 0; return; }
    if (l <= 8) { snprintf(out, n, "set"); return; }
    snprintf(out, n, "%.4s...%s", stt.key, stt.key + l - 4);
}

String stateJson()
{
    String s;
    s.reserve(6144);
    s += '{';
    knum(s, "rev", (long)events::revision());
    knum(s, "notesRev", (long)notes::revision());

    s += "\"device\":{";
    kstr(s, "name", BRAND_NAME);
    kstr(s, "fw", FW_VERSION);
    kstr(s, "chip", sys::chip());
    knum(s, "heap", (long)sys::freeHeap());
    knum(s, "psram", (long)sys::freePsram());
    knum(s, "uptime", (long)sys::uptimeSec());
    knum(s, "battery", power::batteryPercent());
    kbool(s, "powerSwitch", power::switchFitted());
    kbool(s, "buzzer", buzzer::fitted());
    kbool(s, "backlight", display::hasBacklight(), false);
    s += "},";

    // v4.1 power
    s += "\"power\":{";
    char volts[12];
    snprintf(volts, sizeof(volts), "%.2f", power::batteryVolts());
    kstr(s, "volts", volts);
    kstr(s, "charge", power::chargeText());
    knum(s, "leftOn", power::minutesLeft(true));
    knum(s, "leftOff", power::minutesLeft(false));
    char rate[12];
    snprintf(rate, sizeof(rate), "%.1f", power::drainPerHour());
    kstr(s, "drain", rate);
    knum(s, "wifiMode", settings.wifiMode);
    knum(s, "wifiEffective", cfg::wifiMode());
    knum(s, "wifiLeft", (long)net::onForSec());
    knum(s, "autoOff", cfg::autoOffIndex());
    kbool(s, "saver", settings.powerSaver);
    knum(s, "mah", BATTERY_MAH, false);
    s += "},";

    s += "\"net\":{";
    kstr(s, "mode", modeName(net::mode()));
    kstr(s, "ssid", net::ssid());
    kstr(s, "ip", net::ip());
    knum(s, "rssi", net::rssi());
    kstr(s, "host", net::hostname());
    kstr(s, "ap", net::apName(), false);
    s += "},";

    s += "\"time\":{";
    kbool(s, "valid", clk::valid());
    kbool(s, "ntp", clk::ntpSynced());
    knum(s, "epoch", (long)clk::now());
    kstr(s, "tz", settings.tz, false);
    s += "},";

    theme::apply();                                    // the finish on screen now (Auto follows the clock)
    bool paper = theme::paper();
    char accent[8];
    snprintf(accent, sizeof(accent), "#%06lX", (unsigned long)theme::accentRGB(settings.accent, paper));
    s += "\"settings\":{";
    knum(s, "accent", settings.accent);
    kstr(s, "accentHex", accent);
    knum(s, "finish", settings.finish);
    kstr(s, "finishNow", paper ? "paper" : "graphite");
    s += "\"accents\":[";
    for (int i = 0; i < theme::ACCENT_COUNT; i++) {
        char b[64];
        snprintf(b, sizeof(b), "%s{\"name\":\"%s\",\"hex\":\"#%06lX\"}", i ? "," : "", theme::ACCENT_NAMES[i],
                 (unsigned long)theme::accentRGB(i, paper));
        s += b;
    }
    s += "],";
    knum(s, "brightness", settings.brightness);
    knum(s, "sleep", settings.sleepIndex);
    kbool(s, "sounds", settings.sounds);
    kbool(s, "click", settings.keyClick);
    kbool(s, "h12", settings.use12h);
    knum(s, "focus", settings.focusMin);
    knum(s, "short", settings.shortBreakMin);
    knum(s, "long", settings.longBreakMin);
    knum(s, "cycle", settings.sessionsPerCycle);
    kbool(s, "autobreak", settings.autoBreak);
    kbool(s, "awake", settings.stayAwakeTiming);
    knum(s, "snooze", settings.snoozeMin, false);
    s += "},";

    char hint[24];
    keyHint(hint, sizeof(hint));
    s += "\"voice\":{";
    kbool(s, "mic", notes::micFitted());
    kbool(s, "storage", notes::storageOk());
    kbool(s, "configured", transcribe::configured());
    kstr(s, "url", stt.url);
    kstr(s, "model", stt.model);
    kstr(s, "lang", stt.lang);
    kbool(s, "hasKey", stt.key[0] != 0);
    kstr(s, "keyHint", hint);
    kbool(s, "commands", settings.voiceCommands);
    kbool(s, "keepAudio", settings.keepAudio);
    knum(s, "gain", settings.micGain);
    knum(s, "secondsLeft", (long)notes::secondsLeft());
    knum(s, "used", (long)notes::storageUsed());
    knum(s, "total", (long)notes::storageTotal());
    knum(s, "pending", notes::pendingCount());
    knum(s, "count", notes::count());
    knum(s, "max", MAX_NOTES);
    knum(s, "maxSeconds", MAX_NOTE_SECONDS);
    kbool(s, "recording", notes::recording());
    kstr(s, "test", notes::testStatus());
    kbool(s, "testOk", notes::testOk(), false);
    s += "},";

    s += "\"tasks\":[";
    for (int i = 0; i < tasks::count(); i++) {
        const Task& t = tasks::at(i);
        if (i) s += ',';
        s += '{';
        knum(s, "id", t.id);
        kstr(s, "name", t.name);
        kbool(s, "done", t.done);
        kbool(s, "star", t.starred, false);
        s += '}';
    }
    s += "],";
    knum(s, "maxTasks", MAX_TASKS);

    s += "\"habits\":[";
    for (int i = 0; i < habits::count(); i++) {
        const Habit& h = habits::at(i);
        if (i) s += ',';
        s += '{';
        knum(s, "id", h.id);
        kstr(s, "name", h.name);
        kbool(s, "done", habits::doneToday(i));
        knum(s, "streak", habits::currentStreak(i));
        knum(s, "best", h.best);
        s += "\"week\":[";
        for (int d = 6; d >= 0; d--) {
            s += habits::doneOn(i, d) ? '1' : '0';
            if (d) s += ',';
        }
        s += "]}";
    }
    s += "],";
    knum(s, "maxHabits", MAX_HABITS);

    // v4.2: week plan summary (the items themselves: GET /api/plan) and the card deck
    s += "\"plan\":{";
    knum(s, "count", plan::count());
    knum(s, "max", PLAN_MAX);
    knum(s, "today", plan::dueToday());
    knum(s, "day", (long)clk::today(), false);
    s += "},\"cards\":{\"all\":[";
    for (int i = 0; i < ui::allCardCount(); i++) {
        if (i) s += ',';
        jstr(s, ui::allCardName(i));
    }
    s += "],\"order\":[";
    {
        uint8_t ord[16];
        int n = ui::cardOrder(ord, 16);
        for (int i = 0; i < n; i++) { if (i) s += ','; s += (int)ord[i]; }
    }
    s += "]},";

    static const char* PH[] = {"focus", "short", "long"};
    static const char* ST[] = {"idle", "running", "paused"};
    s += "\"focus\":{";
    kstr(s, "phase", PH[focus::phase()]);
    kstr(s, "state", ST[focus::state()]);
    knum(s, "remaining", (long)((focus::remainingMs() + 999) / 1000));
    knum(s, "duration", (long)(focus::durationMs() / 1000));
    knum(s, "cycle", focus::sessionInCycle());
    knum(s, "perCycle", focus::sessionsPerCycle(), false);
    s += "},";

    s += "\"timer\":{";
    kstr(s, "state", ST[countdown::state()]);
    knum(s, "remaining", (long)((countdown::remainingMs() + 999) / 1000));
    knum(s, "duration", (long)(countdown::durationMs() / 1000), false);
    s += "},";

    s += "\"stopwatch\":{";
    kbool(s, "running", stopwatch::running());
    knum(s, "elapsed", (long)stopwatch::elapsedMs());
    s += "\"laps\":[";
    int laps = stopwatch::lapCount();
    int from = laps > MAX_LAPS ? laps - MAX_LAPS : 0;
    for (int i = from; i < laps; i++) {
        if (i != from) s += ',';
        s += (long)stopwatch::lapTime(i);
    }
    s += "]},";

    s += "\"alarms\":[";
    for (int i = 0; i < alarms::count(); i++) {
        const Alarm& a = alarms::at(i);
        if (i) s += ',';
        s += '{';
        knum(s, "i", i);
        knum(s, "h", a.hour);
        knum(s, "m", a.minute);
        knum(s, "days", a.days);
        kbool(s, "on", a.enabled);
        kstr(s, "label", a.label, false);
        s += '}';
    }
    s += "],";
    knum(s, "ringing", alarms::ringing() ? alarms::ringingIndex() : -1);
    kbool(s, "snoozed", alarms::snoozed());
    int ni;
    time_t nw;
    knum(s, "nextAlarm", alarms::next(ni, nw) ? (long)nw : 0);

    // v4.1 food
    {
        const FoodTargets& tg = food::targets();
        Nutrients td = food::today(), pl = food::planned();
        s += "\"food\":{";
        char b[96];
        snprintf(b, sizeof(b), "\"targets\":{\"kcal\":%u,\"p\":%u,\"c\":%u,\"f\":%u},", tg.kcal, tg.p, tg.c, tg.f);
        s += b;
        snprintf(b, sizeof(b), "\"today\":{\"kcal\":%ld,\"p10\":%ld,\"c10\":%ld,\"f10\":%ld},",
                 (long)td.kcal, (long)td.p10, (long)td.c10, (long)td.f10);
        s += b;
        snprintf(b, sizeof(b), "\"planned\":{\"kcal\":%ld,\"p10\":%ld,\"c10\":%ld,\"f10\":%ld},",
                 (long)pl.kcal, (long)pl.p10, (long)pl.c10, (long)pl.f10);
        s += b;
        s += "\"foods\":[";
        for (int i = 0; i < food::count(); i++) {
            const Food& f = food::at(i);
            if (i) s += ',';
            s += '{';
            knum(s, "id", f.id);
            kstr(s, "name", f.name);
            kstr(s, "unit", f.unit);
            knum(s, "kcal", f.kcal);
            knum(s, "p10", f.p10);
            knum(s, "c10", f.c10);
            knum(s, "f10", f.f10, false);
            s += '}';
        }
        s += "],\"plan\":[";
        for (int i = 0; i < food::planCount(); i++) {
            const FoodPlanItem& p = food::planAt(i);
            if (i) s += ',';
            s += '{';
            knum(s, "i", i);
            knum(s, "food", p.food);
            knum(s, "q", p.q);
            knum(s, "meal", p.meal);
            kbool(s, "eaten", food::planEaten(i), false);
            s += '}';
        }
        s += "],\"log\":[";
        for (int i = 0; i < food::logCount(); i++) {
            const FoodLogItem& e = food::logAt(i);
            if (i) s += ',';
            s += '{';
            knum(s, "i", i);
            knum(s, "food", e.food);
            knum(s, "q", e.q);
            knum(s, "plan", e.plan);
            knum(s, "min", e.minute);
            knum(s, "kcal", e.kcal);
            knum(s, "p10", e.p10);
            knum(s, "c10", e.c10);
            knum(s, "f10", e.f10, false);
            s += '}';
        }
        s += "],\"history\":[";
        for (int d = 6; d >= 0; d--) {
            Nutrients n = food::day(d);
            snprintf(b, sizeof(b), "{\"kcal\":%ld,\"p10\":%ld,\"c10\":%ld,\"f10\":%ld}%s",
                     (long)n.kcal, (long)n.p10, (long)n.c10, (long)n.f10, d ? "," : "");
            s += b;
        }
        snprintf(b, sizeof(b), "],\"max\":%d,\"planMax\":%d,\"logMax\":%d},", FOOD_MAX, FOOD_PLAN_MAX, FOOD_LOG_MAX);
        s += b;
    }

    s += "\"stats\":[";
    for (int d = 6; d >= 0; d--) {
        DayStat st = stats::get(d);
        s += '{';
        knum(s, "day", st.day);
        knum(s, "focus", st.focusMin);
        knum(s, "sessions", st.sessions);
        knum(s, "tasks", st.tasksDone);
        knum(s, "habits", habits::doneCountOn(d), false);
        s += '}';
        if (d) s += ',';
    }
    s += "]}";
    return s;
}

// ---------------------------------------------------------------------------
//  Request helpers
// ---------------------------------------------------------------------------
void sendState()
{
    net::keepAlive();                                  // v4.1: someone is using the web app
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", stateJson());
}

void sendError(int code, const char* msg)
{
    String s = "{\"error\":";
    jstr(s, msg);
    s += '}';
    server.send(code, "application/json", s);
}

String arg(const char* k) { return server.hasArg(k) ? server.arg(k) : String(); }
long   argInt(const char* k, long def = 0) { return server.hasArg(k) ? server.arg(k).toInt() : def; }
bool   argBool(const char* k) { String v = arg(k); return v == "1" || v == "true" || v == "on"; }

void touched(const char* toast = nullptr)
{
    power::wake();        // show the change on the device
    if (toast) events::post(EV_TOAST, toast);
}

// ---------------------------------------------------------------------------
//  Pages
// ---------------------------------------------------------------------------
void handleRoot()
{
    net::keepAlive();
    server.sendHeader("Content-Encoding", "gzip");
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html", (PGM_P)WEB_INDEX_GZ, WEB_INDEX_GZ_LEN);
}

void sendFont(int i)
{
    server.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
    server.send_P(200, "font/woff2", (PGM_P)WEB_FONTS[i].data, WEB_FONTS[i].len);
}

// ---------------------------------------------------------------------------
//  Lists, timers, alarms (same API as v2)
// ---------------------------------------------------------------------------
void handleTask()
{
    String op = arg("op");
    int idx = tasks::indexOf((uint16_t)argInt("id", -1));
    if (op == "add") {
        char name[NAME_LEN];
        txt::cleanName(name, sizeof(name), arg("name").c_str());
        if (!name[0]) return sendError(400, "Name is empty");
        if (tasks::add(name, argBool("star")) < 0) return sendError(409, "Task list is full");
        touched("Task added from the web");
    } else if (op == "clear") {
        tasks::clearDone();
        touched();
    } else {
        if (idx < 0) return sendError(404, "Task not found");
        if (op == "rename") {
            char name[NAME_LEN];
            txt::cleanName(name, sizeof(name), arg("name").c_str());
            if (!name[0]) return sendError(400, "Name is empty");
            tasks::rename(idx, name);
        }
        else if (op == "done")   tasks::setDone(idx, argBool("v"));
        else if (op == "toggle") tasks::toggle(idx);
        else if (op == "star")   tasks::setStarred(idx, argBool("v"));
        else if (op == "delete") tasks::remove(idx);
        else if (op == "move")   tasks::move(idx, argInt("dir") < 0 ? -1 : 1);
        else return sendError(400, "Unknown op");
        touched();
    }
    sendState();
}

void handleHabit()
{
    String op = arg("op");
    int idx = habits::indexOf((uint16_t)argInt("id", -1));
    if (op == "add") {
        char name[NAME_LEN];
        txt::cleanName(name, sizeof(name), arg("name").c_str());
        if (!name[0]) return sendError(400, "Name is empty");
        if (habits::add(name) < 0) return sendError(409, "Habit list is full");
        touched("Habit added from the web");
    } else {
        if (idx < 0) return sendError(404, "Habit not found");
        if (op == "rename") {
            char name[NAME_LEN];
            txt::cleanName(name, sizeof(name), arg("name").c_str());
            if (!name[0]) return sendError(400, "Name is empty");
            habits::rename(idx, name);
        }
        else if (op == "done")   { if (!habits::setToday(idx, argBool("v"))) return sendError(409, "The clock is not set yet"); }
        else if (op == "delete") habits::remove(idx);
        else if (op == "move")   habits::move(idx, argInt("dir") < 0 ? -1 : 1);
        else return sendError(400, "Unknown op");
        touched();
    }
    sendState();
}

void handleFocus()
{
    String op = arg("op");
    if (op == "start")       focus::start();
    else if (op == "pause")  focus::pause();
    else if (op == "toggle") focus::toggle();
    else if (op == "reset")  focus::reset();
    else if (op == "skip")   focus::skip();
    else if (op == "cycle")  focus::resetCycle();
    else return sendError(400, "Unknown op");
    touched();
    sendState();
}

void handleTimer()
{
    String op = arg("op");
    if (op == "start")      countdown::start();
    else if (op == "pause") countdown::pause();
    else if (op == "reset") countdown::reset();
    else if (op == "set")   { countdown::reset(); countdown::setDuration((uint32_t)argInt("sec", 300)); }
    else return sendError(400, "Unknown op");
    touched();
    sendState();
}

void handleStopwatch()
{
    String op = arg("op");
    if (op == "start")      stopwatch::start();
    else if (op == "stop")  stopwatch::stop();
    else if (op == "reset") stopwatch::reset();
    else if (op == "lap")   stopwatch::lap();
    else return sendError(400, "Unknown op");
    touched();
    sendState();
}

void handleAlarm()
{
    String op = arg("op");
    int i = (int)argInt("i", -1);
    if (op == "dismiss")     alarms::dismiss();
    else if (op == "snooze") alarms::snooze();
    else if (i < 0 || i >= alarms::count()) return sendError(404, "Alarm not found");
    else if (op == "on")     alarms::setEnabled(i, argBool("v"));
    else if (op == "set") {
        const Alarm& a = alarms::at(i);
        int h = (int)argInt("h", a.hour), m = (int)argInt("m", a.minute);
        if (h < 0 || h > 23 || m < 0 || m > 59) return sendError(400, "Invalid time");
        uint8_t days = server.hasArg("days") ? (uint8_t)argInt("days") : a.days;
        bool on = server.hasArg("on") ? argBool("on") : true;
        char label[LABEL_LEN];
        txt::cleanName(label, sizeof(label), server.hasArg("label") ? arg("label").c_str() : a.label);
        alarms::set(i, h, m, days, on, label);
    } else return sendError(400, "Unknown op");
    touched();
    sendState();
}

void handleSettings()
{
    auto u8 = [](const char* k, uint8_t& field, int lo, int hi) {
        if (!server.hasArg(k)) return;
        long v = server.arg(k).toInt();
        field = (uint8_t)(v < lo ? lo : (v > hi ? hi : v));
    };
    auto flag = [](const char* k, uint8_t& field) {
        if (server.hasArg(k)) field = argBool(k) ? 1 : 0;
    };
    u8("accent", settings.accent, 0, theme::ACCENT_COUNT - 1);
    u8("finish", settings.finish, 0, theme::FINISH_COUNT - 1);
    u8("brightness", settings.brightness, 5, 100);
    u8("sleep", settings.sleepIndex, 0, cfg::SLEEP_OPTION_COUNT - 1);
    u8("focus", settings.focusMin, 1, 120);
    u8("short", settings.shortBreakMin, 1, 60);
    u8("long", settings.longBreakMin, 1, 90);
    u8("cycle", settings.sessionsPerCycle, 2, 8);
    u8("snooze", settings.snoozeMin, 1, 30);
    u8("gain", settings.micGain, 1, 8);
    flag("sounds", settings.sounds);
    flag("click", settings.keyClick);
    flag("h12", settings.use12h);
    flag("autobreak", settings.autoBreak);
    flag("awake", settings.stayAwakeTiming);
    flag("commands", settings.voiceCommands);
    flag("keepAudio", settings.keepAudio);
    uint8_t wifiBefore = settings.wifiMode, saverBefore = settings.powerSaver;
    u8("wifiMode", settings.wifiMode, 0, cfg::WIFI_MODE_COUNT - 1);
    if (server.hasArg("autoOff")) {
        long v = argInt("autoOff", cfg::AUTO_OFF_DEFAULT);
        settings.autoOff = (uint8_t)((v < 0 ? 0 : (v >= cfg::AUTO_OFF_COUNT ? cfg::AUTO_OFF_COUNT - 1 : v)) + 1);
    }
    flag("saver", settings.powerSaver);
    if (wifiBefore != settings.wifiMode || saverBefore != settings.powerSaver) net::applyMode();
    if (server.hasArg("tz")) {
        String tz = arg("tz");
        if (tz.length() && tz.length() < sizeof(settings.tz)) {
            strncpy(settings.tz, tz.c_str(), sizeof(settings.tz) - 1);
            settings.tz[sizeof(settings.tz) - 1] = 0;
            clk::setTimezone(settings.tz);
        }
    }
    display::setBrightness(settings.brightness);
    focus::applySettings();
    cfg::save();
    touched();
    sendState();
}

void handleTime()
{
    long epoch = argInt("epoch", 0);
    if (epoch < 1704067200L) return sendError(400, "Invalid time");
    clk::setEpoch((time_t)epoch);
    sendState();
}

// ---------------------------------------------------------------------------
//  Wi-Fi
// ---------------------------------------------------------------------------
void handleWifi()
{
    String ssid = arg("ssid"), pass = arg("pass");
    if (!ssid.length() || ssid.length() > 32 || pass.length() > 64) return sendError(400, "Check the network name");
    if (pass.length() && pass.length() < 8) return sendError(400, "Wi-Fi passwords have 8 or more characters");
    sendState();                       // reply first: the connection may drop
    delay(50);
    net::setCredentials(ssid.c_str(), pass.c_str());
}

void handleScan()
{
    int n = WiFi.scanComplete();
    if (n == WIFI_SCAN_FAILED) {
        WiFi.scanNetworks(true);
        server.send(200, "application/json", "{\"scanning\":true,\"networks\":[]}");
        return;
    }
    if (n == WIFI_SCAN_RUNNING) {
        server.send(200, "application/json", "{\"scanning\":true,\"networks\":[]}");
        return;
    }
    String s = "{\"scanning\":false,\"networks\":[";
    int shown = 0;
    for (int i = 0; i < n && shown < 20; i++) {
        String name = WiFi.SSID(i);
        if (!name.length()) continue;
        bool dup = false;
        for (int k = 0; k < i; k++) if (WiFi.SSID(k) == name) { dup = true; break; }
        if (dup) continue;
        if (shown++) s += ',';
        s += '{';
        kstr(s, "ssid", name.c_str());
        knum(s, "rssi", WiFi.RSSI(i));
        kbool(s, "open", WiFi.encryptionType(i) == WIFI_AUTH_OPEN, false);
        s += '}';
    }
    s += "]}";
    WiFi.scanDelete();
    server.send(200, "application/json", s);
}

// ---------------------------------------------------------------------------
//  Voice notes
// ---------------------------------------------------------------------------
const char* kindName(uint8_t k) { return k == txt::K_TASK ? "task" : k == txt::K_HABIT ? "habit" : "note"; }

const char* stateName(uint8_t st)
{
    switch (st) {
        case NOTE_RECORDING: return "recording";
        case NOTE_PENDING:   return "pending";
        case NOTE_WORKING:   return "working";
        case NOTE_DONE:      return "done";
        default:             return "failed";
    }
}

// Streams every note with its transcript (chunked, so long lists don't need much RAM).
void handleNotes()
{
    server.sendHeader("Cache-Control", "no-store");
    server.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server.send(200, "application/json", "");
    String s = "{";
    knum(s, "rev", (long)notes::revision());
    s += "\"notes\":[";
    static char text[2048];
    for (int i = 0; i < notes::count(); i++) {
        const Note& no = notes::at(i);
        if (i) s += ',';
        s += '{';
        knum(s, "id", (long)no.id);
        knum(s, "created", (long)no.created);
        knum(s, "ms", (long)no.durationMs);
        knum(s, "audio", (long)no.audioBytes);
        kstr(s, "state", stateName(no.state));
        kstr(s, "kind", kindName(no.kind));
        knum(s, "link", no.linkId);
        kstr(s, "error", no.error);
        char status[48];
        kstr(s, "status", notes::statusText(no, status, sizeof(status)));
        text[0] = 0;
        if (no.state == NOTE_DONE) notes::readText(no.id, text, sizeof(text));
        kstr(s, "text", text, false);
        s += '}';
        if (s.length() > 1500) { server.sendContent(s); s = ""; }
    }
    s += "]}";
    server.sendContent(s);
    server.sendContent("");             // end of the chunked reply
}

// Serves a recording with a correct WAV header (the file on flash keeps a
// placeholder one). Supports Range requests - Safari needs them to play audio -
// and answers at most 256 KB per request so the device never stalls for long.
void handleNoteAudio()
{
    uint32_t id = (uint32_t)argInt("id", 0);
    int idx = notes::indexOf(id);
    if (idx < 0 || !notes::at(idx).audioBytes) return sendError(404, "No audio for this note");
    if (notes::at(idx).state == NOTE_RECORDING) return sendError(409, "Still recording");
    char p[72];
    notes::audioPath(id, p, sizeof(p));
    const char* rel = p + strlen("/littlefs");          // LittleFS paths are relative to its mount point
    File f = LittleFS.open(rel, "r");
    if (!f) return sendError(404, "Audio file missing");
    uint32_t size = (uint32_t)f.size();
    uint32_t pcm = size > 44 ? size - 44 : 0;
    uint32_t total = 44 + pcm;
    uint8_t hdr[44];
    recorder::makeHeader(hdr, pcm);

    uint32_t first = 0, last = total - 1;
    bool partial = false;
    String range = server.header("Range");
    if (range.startsWith("bytes=")) {
        int dash = range.indexOf('-');
        String a = range.substring(6, dash < 0 ? range.length() : dash);
        String b = dash < 0 ? String() : range.substring(dash + 1);
        if (a.length()) {
            first = (uint32_t)a.toInt();
            if (b.length()) last = (uint32_t)b.toInt();
        } else if (b.length()) {                         // "bytes=-500": the last 500 bytes
            uint32_t n = (uint32_t)b.toInt();
            first = n < total ? total - n : 0;
        }
        if (first >= total || (b.length() && a.length() && last < first)) {
            f.close();
            server.sendHeader("Content-Range", String("bytes */") + total);
            server.send(416, "text/plain", "");
            return;
        }
        if (last >= total) last = total - 1;
        // Players ask for "bytes=0-"; answering in 256 KB parts keeps the web
        // server responsive (the browser asks for the rest as it plays).
        if (last - first + 1 > 256 * 1024) last = first + 256 * 1024 - 1;
        partial = true;
    }
    char disp[64];
    snprintf(disp, sizeof(disp), "%s; filename=\"note-%lu.wav\"", argBool("download") ? "attachment" : "inline", (unsigned long)id);
    server.sendHeader("Content-Disposition", disp);
    server.sendHeader("Accept-Ranges", "bytes");
    server.sendHeader("Cache-Control", "max-age=3600");
    if (partial) {
        char cr[64];
        snprintf(cr, sizeof(cr), "bytes %lu-%lu/%lu", (unsigned long)first, (unsigned long)last, (unsigned long)total);
        server.sendHeader("Content-Range", cr);
    }
    server.setContentLength(last - first + 1);
    server.send(partial ? 206 : 200, "audio/wav", "");

    uint32_t pos = first;
    if (pos < 44) {                                      // the header part
        uint32_t end = last + 1 < 44 ? last + 1 : 44;
        server.sendContent((const char*)hdr + pos, end - pos);
        pos = end;
    }
    static uint8_t buf[2048];
    if (pos <= last) f.seek(pos);                        // file offset == WAV offset after the header
    while (pos <= last) {
        uint32_t want = last + 1 - pos;
        int n = f.read(buf, want < sizeof(buf) ? want : sizeof(buf));
        if (n <= 0) break;
        server.sendContent((const char*)buf, n);
        pos += n;
    }
    f.close();
}

void handleNote()
{
    String op = arg("op");
    uint32_t id = (uint32_t)argInt("id", 0);
    if (notes::indexOf(id) < 0) return sendError(404, "Note not found");
    bool ok = true;
    if (op == "delete")      ok = notes::remove(id);
    else if (op == "retry")  ok = notes::retry(id);
    else if (op == "task")   ok = notes::fileAs(id, txt::K_TASK);
    else if (op == "habit")  ok = notes::fileAs(id, txt::K_HABIT);
    else if (op == "text")   ok = notes::setText(id, arg("text").c_str());
    else return sendError(400, "Unknown op");
    if (!ok) return sendError(409, "Not possible right now");
    touched();
    sendState();
}

void handleVoice()
{
    if (server.hasArg("url")) {
        String u = arg("url");
        u.trim();
        if (u.length() && !u.startsWith("http://") && !u.startsWith("https://")) return sendError(400, "The URL must start with http:// or https://");
        if (u.length() >= sizeof(stt.url)) return sendError(400, "URL too long");
        strncpy(stt.url, u.c_str(), sizeof(stt.url) - 1);
        stt.url[sizeof(stt.url) - 1] = 0;
    }
    if (server.hasArg("key") && arg("key").length()) {
        String k = arg("key");
        k.trim();
        if (k.length() >= sizeof(stt.key)) return sendError(400, "API key too long");
        strncpy(stt.key, k.c_str(), sizeof(stt.key) - 1);
        stt.key[sizeof(stt.key) - 1] = 0;
    }
    if (argBool("clearKey")) stt.key[0] = 0;
    if (server.hasArg("model")) {
        String m = arg("model");
        m.trim();
        strncpy(stt.model, m.c_str(), sizeof(stt.model) - 1);
        stt.model[sizeof(stt.model) - 1] = 0;
    }
    if (server.hasArg("lang")) {
        String l = arg("lang");
        l.trim();
        strncpy(stt.lang, l.c_str(), sizeof(stt.lang) - 1);
        stt.lang[sizeof(stt.lang) - 1] = 0;
    }
    cfg::saveStt();
    if (argBool("test")) notes::testService();
    sendState();
}

// ---------------------------------------------------------------------------
//  Food (v4.1)
// ---------------------------------------------------------------------------
// grams as "12.5" -> 125 (tenths)
int tenths(const char* k)
{
    if (!server.hasArg(k)) return 0;
    float v = server.arg(k).toFloat();
    if (v < 0) v = 0;
    if (v > 6000) v = 6000;
    return (int)(v * 10.0f + 0.5f);
}

// quantity as "1.5" -> 6 (quarters)
int quarters(const char* k, int def)
{
    if (!server.hasArg(k)) return def;
    float v = server.arg(k).toFloat();
    int q = (int)(v * 4.0f + 0.5f);
    return q < 1 ? 1 : (q > 255 ? 255 : q);
}

void handleFood()
{
    String op = arg("op");
    if (op == "save") {
        int i = food::save((uint16_t)argInt("id", 0), arg("name").c_str(), arg("unit").c_str(), (int)argInt("kcal", 0),
                           tenths("p"), tenths("c"), tenths("f"));
        if (i < 0) return sendError(food::count() >= FOOD_MAX ? 409 : 400, food::count() >= FOOD_MAX ? "Food library is full" : "Name is empty");
    } else if (op == "delete") {
        if (!food::remove((uint16_t)argInt("id", 0))) return sendError(404, "Food not found");
    } else if (op == "move") {
        food::move(food::indexOf((uint16_t)argInt("id", 0)), argInt("dir") < 0 ? -1 : 1);
    } else if (op == "targets") {
        FoodTargets& t = food::targets();
        auto u16 = [](const char* k, uint16_t& f, int hi) { if (server.hasArg(k)) { long v = server.arg(k).toInt(); f = (uint16_t)(v < 0 ? 0 : (v > hi ? hi : v)); } };
        u16("kcal", t.kcal, 9999);
        u16("p", t.p, 999);
        u16("c", t.c, 999);
        u16("f", t.f, 999);
        food::saveTargets();
    } else if (op == "planadd") {
        if (!food::planAdd((uint16_t)argInt("food", 0), quarters("q", 4), (int)argInt("meal", 0))) return sendError(409, "Plan is full or food missing");
    } else if (op == "plandel") {
        if (!food::planRemove((int)argInt("i", -1))) return sendError(404, "Not in the plan");
    } else if (op == "planqty") {
        if (!food::planSetQty((int)argInt("i", -1), quarters("q", 4))) return sendError(404, "Not in the plan");
    } else if (op == "eat") {
        if (!food::eatPlan((int)argInt("i", -1), argBool("v"))) return sendError(409, "Could not log it (clock not set?)");
    } else if (op == "log") {
        if (!food::log((uint16_t)argInt("food", 0), quarters("q", 4))) return sendError(409, "Log is full or food missing");
    } else if (op == "unlog") {
        if (!food::unlog((int)argInt("i", -1))) return sendError(404, "Entry not found");
    } else if (op == "logqty") {
        if (!food::setLogQty((int)argInt("i", -1), quarters("q", 4))) return sendError(404, "Entry not found");
    } else {
        return sendError(400, "Unknown op");
    }
    touched();
    sendState();
}

// ---------------------------------------------------------------------------
//  System
// ---------------------------------------------------------------------------
void handleSystem()
{
    String op = arg("op");
    if (op == "restart")      { sendState(); sys::restart(); return; }
    else if (op == "factory") { sendState(); sys::factoryReset(); return; }
    else if (op == "find")    { touched("Here I am"); buzzer::play(buzzer::NOTIFY); }
    else if (op == "open")    { touched(); ui::openCard((int)argInt("card")); }
    else if (op == "wake")    { touched(); }
    else if (op == "sleep")   { power::sleepNow(); }
    else if (op == "cards") {                          // v4.2: "2,4,3" = the cards after Today, in order
        uint8_t ord[16];
        int n = 0;
        String v = arg("order");
        int from = 0;
        while (from < (int)v.length() && n < 16) {
            int comma = v.indexOf(',', from);
            if (comma < 0) comma = v.length();
            String part = v.substring(from, comma);
            part.trim();
            if (part.length()) ord[n++] = (uint8_t)part.toInt();
            from = comma + 1;
        }
        if (!ui::setCardOrder(ord, n)) return sendError(400, "Invalid card list");
        touched("Cards updated");
    }
    else return sendError(400, "Unknown op");
    sendState();
}

// ---------------------------------------------------------------------------
//  v4.2: week plan
// ---------------------------------------------------------------------------
void handlePlanGet()
{
    net::keepAlive();
    String s;
    s.reserve(256 + plan::count() * 80);
    s += "{\"today\":";
    s += (long)clk::today();
    s += ",\"items\":[";
    for (int i = 0; i < plan::count(); i++) {
        const PlanTask& p = plan::at(i);
        if (i) s += ',';
        s += '{';
        kstr(s, "name", p.name);
        knum(s, "day", (long)p.day);
        knum(s, "days", p.days);
        knum(s, "min", p.minute);
        kbool(s, "star", p.star, false);
        s += '}';
    }
    s += "]}";
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", s);
}

void handlePlan()
{
    String op = arg("op");
    if (op == "clear") {
        plan::clear();
        touched("Week plan cleared");
        return sendState();
    }
    if (op != "import") return sendError(400, "Unknown op");
    if (!clk::valid()) return sendError(409, "Set the device clock first (Device > Time)");
    PlanImport r;
    if (!plan::importText(arg("text").c_str(), r)) return sendError(500, r.note[0] ? r.note : "Import failed");
    char toast[56];
    snprintf(toast, sizeof(toast), "Plan: %d tasks, %d habits, %d alarms, %d foods", r.tasks, r.habits, r.alarms, r.foods);
    touched(toast);
    String s = "{\"import\":{";
    knum(s, "tasks", r.tasks);
    knum(s, "habits", r.habits);
    knum(s, "alarms", r.alarms);
    knum(s, "foods", r.foods);
    knum(s, "newFoods", r.newFoods);
    knum(s, "skipped", r.skipped);
    kstr(s, "note", r.note, false);
    s += "},\"state\":";
    s += stateJson();
    s += '}';
    server.send(200, "application/json", s);
}

void handleNotFound()
{
    // Captive portal: in setup mode every unknown address leads to the web app.
    if (net::mode() == net::SETUP_AP) {
        String url = String("http://") + net::ip() + "/";
        server.sendHeader("Location", url, true);
        server.send(302, "text/plain", "");
        return;
    }
    if (server.method() == HTTP_OPTIONS) { server.send(204); return; }
    server.send(404, "text/plain", "Not found");
}

}  // namespace

namespace web {

void begin()
{
    static const char* headers[] = {"Range"};
    server.collectHeaders(headers, 1);
    server.enableCORS(true);
    server.on("/", HTTP_GET, handleRoot);
    server.on("/index.html", HTTP_GET, handleRoot);
    for (int i = 0; i < WEB_FONT_COUNT; i++) server.on(WEB_FONTS[i].path, HTTP_GET, [i]() { sendFont(i); });
    server.on("/api/state", HTTP_GET, sendState);
    server.on("/api/task", HTTP_POST, handleTask);
    server.on("/api/habit", HTTP_POST, handleHabit);
    server.on("/api/focus", HTTP_POST, handleFocus);
    server.on("/api/timer", HTTP_POST, handleTimer);
    server.on("/api/stopwatch", HTTP_POST, handleStopwatch);
    server.on("/api/alarm", HTTP_POST, handleAlarm);
    server.on("/api/settings", HTTP_POST, handleSettings);
    server.on("/api/time", HTTP_POST, handleTime);
    server.on("/api/wifi", HTTP_POST, handleWifi);
    server.on("/api/wifi/scan", HTTP_GET, handleScan);
    server.on("/api/notes", HTTP_GET, handleNotes);
    server.on("/api/note/audio", HTTP_GET, handleNoteAudio);
    server.on("/api/note", HTTP_POST, handleNote);
    server.on("/api/voice", HTTP_POST, handleVoice);
    server.on("/api/system", HTTP_POST, handleSystem);
    server.on("/api/food", HTTP_POST, handleFood);
    server.on("/api/plan", HTTP_GET, handlePlanGet);
    server.on("/api/plan", HTTP_POST, handlePlan);
    server.onNotFound(handleNotFound);
    server.begin();
    started = true;
}

void update()
{
    if (started) server.handleClient();
}

}  // namespace web
#endif  // HH_SIM
