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
#include "events.h"
#include "power.h"
#include "buzzer.h"
#include "system.h"
#include "ui.h"
#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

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

String stateJson()
{
    String s;
    s.reserve(4096);
    s += '{';
    knum(s, "rev", (long)events::revision());

    s += "\"device\":{";
    kstr(s, "name", FW_NAME);
    kstr(s, "fw", FW_VERSION);
    kstr(s, "chip", sys::chip());
    knum(s, "heap", (long)sys::freeHeap());
    knum(s, "uptime", (long)sys::uptimeSec());
    knum(s, "battery", power::batteryPercent(), false);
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

    s += "\"settings\":{";
    knum(s, "accent", settings.accent);
    knum(s, "brightness", settings.brightness);
    kbool(s, "hasBacklight", (int)PIN_TFT_BL >= 0);
    knum(s, "sleep", settings.sleepIndex);
    kbool(s, "sounds", settings.sounds);
    kbool(s, "click", settings.keyClick);
    kbool(s, "h12", settings.use12h);
    knum(s, "face", settings.watchface);
    knum(s, "focus", settings.focusMin);
    knum(s, "short", settings.shortBreakMin);
    knum(s, "long", settings.longBreakMin);
    knum(s, "cycle", settings.sessionsPerCycle);
    kbool(s, "autobreak", settings.autoBreak);
    kbool(s, "awake", settings.stayAwakeTiming);
    knum(s, "snooze", settings.snoozeMin, false);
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
//  Handlers
// ---------------------------------------------------------------------------
void handleRoot()
{
    server.sendHeader("Content-Encoding", "gzip");
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html", (PGM_P)WEB_INDEX_GZ, WEB_INDEX_GZ_LEN);
}

void handleTask()
{
    String op = arg("op");
    int idx = tasks::indexOf((uint16_t)argInt("id", -1));
    if (op == "add") {
        String name = arg("name");
        if (!name.length()) return sendError(400, "Name is empty");
        if (tasks::add(name.c_str(), argBool("star")) < 0) return sendError(409, "Task list is full");
        touched("Task added from web");
    } else if (op == "clear") {
        tasks::clearDone();
        touched();
    } else {
        if (idx < 0) return sendError(404, "Task not found");
        if (op == "rename")      tasks::rename(idx, arg("name").c_str());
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
        String name = arg("name");
        if (!name.length()) return sendError(400, "Name is empty");
        if (habits::add(name.c_str()) < 0) return sendError(409, "Habit list is full");
        touched("Habit added from web");
    } else {
        if (idx < 0) return sendError(404, "Habit not found");
        if (op == "rename")      habits::rename(idx, arg("name").c_str());
        else if (op == "done")   { if (!habits::setToday(idx, argBool("v"))) return sendError(409, "Clock not set yet"); }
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
        String label = server.hasArg("label") ? arg("label") : String(a.label);
        alarms::set(i, h, m, days, on, label.c_str());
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
    u8("accent", settings.accent, 0, 5);
    u8("brightness", settings.brightness, 5, 100);
    u8("sleep", settings.sleepIndex, 0, cfg::SLEEP_OPTION_COUNT - 1);
    u8("face", settings.watchface, 0, 2);
    u8("focus", settings.focusMin, 1, 120);
    u8("short", settings.shortBreakMin, 1, 60);
    u8("long", settings.longBreakMin, 1, 90);
    u8("cycle", settings.sessionsPerCycle, 2, 8);
    u8("snooze", settings.snoozeMin, 1, 30);
    flag("sounds", settings.sounds);
    flag("click", settings.keyClick);
    flag("h12", settings.use12h);
    flag("autobreak", settings.autoBreak);
    flag("awake", settings.stayAwakeTiming);
    if (server.hasArg("tz")) {
        String tz = arg("tz");
        if (tz.length() && tz.length() < sizeof(settings.tz)) {
            strncpy(settings.tz, tz.c_str(), sizeof(settings.tz) - 1);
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

void handleWifi()
{
    String ssid = arg("ssid"), pass = arg("pass");
    if (ssid.length() > 32 || pass.length() > 64) return sendError(400, "Too long");
    if (pass.length() && pass.length() < 8) return sendError(400, "Password must be 8+ characters");
    sendState();                       // reply first: the connection may drop
    delay(50);
    net::setCredentials(ssid.c_str(), pass.c_str());
}

void handleSystem()
{
    String op = arg("op");
    if (op == "restart")      { sendState(); sys::restart(); return; }
    else if (op == "factory") { sendState(); sys::factoryReset(); return; }
    else if (op == "find")    { touched("Here I am!"); buzzer::play(buzzer::NOTIFY); }
    else if (op == "open")    { touched(); ui::openApp((int)argInt("app")); }
    else if (op == "wake")    { touched(); }
    else if (op == "sleep")   { power::sleepNow(); }
    else return sendError(400, "Unknown op");
    sendState();
}

void handleNotFound()
{
    // Captive portal: send every unknown host / path to the dashboard in setup mode.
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
    server.enableCORS(true);
    server.on("/", HTTP_GET, handleRoot);
    server.on("/index.html", HTTP_GET, handleRoot);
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
    server.on("/api/system", HTTP_POST, handleSystem);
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
