#!/usr/bin/env python3
"""Mock of the handheld v3 HTTP API, for working on the web app without hardware.

    python3 mock_api.py [port] [setup|graphite]      then open http://localhost:8080/
"""
import io
import json
import math
import os
import pathlib
import struct
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

WEB = pathlib.Path(os.environ.get("WEB_FILE", pathlib.Path(__file__).resolve().parents[2] / "web" / "index.html"))
T0 = time.time()
FONTS = pathlib.Path(__file__).resolve().parents[2] / "tools" / "fonts" / "web"
# name, Paper, Graphite (as in theme.cpp)
ACCENTS = [("Signature", "#D94A26", "#F2A63C"), ("Crimson", "#B8323F", "#FF6F72"), ("Ochre", "#9C6B12", "#E8C46A"),
           ("Moss", "#4C7A2E", "#A8D36E"), ("Cobalt", "#2F5BD0", "#86A7FF"), ("Ink", "#1B1A17", "#ECE8DF")]


def finish_now(st):
    if st["finish"] == 1:
        return "paper"
    if st["finish"] == 2:
        return "graphite"
    h = time.localtime().tm_hour
    return "paper" if 7 <= h < 19 else "graphite"


def apply_finish(st):
    st["finishNow"] = finish_now(st)
    col = 1 if st["finishNow"] == "paper" else 2
    st["accents"] = [{"name": a[0], "hex": a[col]} for a in ACCENTS]
    st["accentHex"] = ACCENTS[st["accent"]][col]


def now():
    return int(time.time())


state = {
    "rev": 1, "notesRev": 1,
    "device": {"name": "handheld", "fw": "3.1.0", "chip": "ESP32-S3", "heap": 191432, "psram": 7895040, "uptime": 0,
               "battery": 72, "powerSwitch": True, "buzzer": False, "backlight": False},
    "power": {"volts": "3.95", "charge": "On battery", "leftOn": 288, "leftOff": 1080, "drain": "6.2", "wifiMode": 0,
              "wifiEffective": 0, "wifiLeft": 240, "autoOff": 2, "saver": False, "mah": 500},
    "food": {"targets": {"kcal": 2000, "p": 60, "c": 250, "f": 65},
             "today": {"kcal": 306, "p10": 206, "c10": 132, "f10": 186}, "planned": {"kcal": 1051, "p10": 403, "c10": 1384, "f10": 315},
             "foods": [{"id": 1, "name": "Roti", "unit": "roti", "kcal": 120, "p10": 31, "c10": 182, "f10": 37},
                       {"id": 2, "name": "Dal", "unit": "cup", "kcal": 180, "p10": 120, "c10": 260, "f10": 40},
                       {"id": 3, "name": "Rice", "unit": "cup", "kcal": 205, "p10": 43, "c10": 446, "f10": 4},
                       {"id": 4, "name": "Boiled egg", "unit": "egg", "kcal": 78, "p10": 63, "c10": 6, "f10": 53},
                       {"id": 5, "name": "Milk", "unit": "glass", "kcal": 150, "p10": 80, "c10": 120, "f10": 80}],
             "plan": [{"i": 0, "food": 4, "q": 8, "meal": 0, "eaten": True}, {"i": 1, "food": 5, "q": 4, "meal": 0, "eaten": True},
                      {"i": 2, "food": 1, "q": 12, "meal": 1, "eaten": False}, {"i": 3, "food": 2, "q": 4, "meal": 1, "eaten": False},
                      {"i": 4, "food": 3, "q": 4, "meal": 3, "eaten": False}],
             "log": [{"i": 0, "food": 4, "q": 8, "plan": 0, "min": 490, "kcal": 156, "p10": 126, "c10": 12, "f10": 106},
                     {"i": 1, "food": 5, "q": 4, "plan": 1, "min": 492, "kcal": 150, "p10": 80, "c10": 120, "f10": 80}],
             "history": [{"kcal": v, "p10": 0, "c10": 0, "f10": 0} for v in (1850, 2120, 0, 1760, 1990, 2240, 0)],
             "max": 48, "planMax": 20, "logMax": 40},
    "net": {"mode": "online", "ssid": "HomeWiFi", "ip": "192.168.1.42", "rssi": -58, "host": "handheld", "ap": "handheld-7F3A"},
    "time": {"valid": True, "ntp": True, "epoch": 0, "tz": "IST-5:30"},
    "settings": {"accent": 0, "accentHex": "#D94A26", "finish": 1, "finishNow": "paper", "accents": [],
                 "brightness": 80, "sleep": 3, "sounds": True, "click": False, "h12": False, "focus": 25, "short": 5,
                 "long": 15, "cycle": 4, "autobreak": True, "awake": True, "snooze": 5},
    "voice": {"mic": True, "storage": True, "configured": True, "url": "https://api.groq.com/openai/v1/audio/transcriptions",
              "model": "whisper-large-v3-turbo", "lang": "en", "hasKey": True, "keyHint": "gsk_...9f2a", "commands": True,
              "keepAudio": True, "gain": 4, "secondsLeft": 71, "used": 742000, "total": 3014656, "pending": 1, "count": 0,
              "max": 40, "maxSeconds": 60, "recording": False, "test": "", "testOk": False},
    "tasks": [
        {"id": 1, "name": "Finish PCB layout v3", "done": False, "star": True},
        {"id": 2, "name": "Reply to Rahul about the enclosure", "done": False, "star": False},
        {"id": 3, "name": "Order 18650 cells", "done": True, "star": False},
        {"id": 4, "name": "Review weekly focus stats", "done": False, "star": False},
        {"id": 5, "name": "Call the PCB fab about the quote", "done": False, "star": False},
    ],
    "maxTasks": 12,
    "habits": [
        {"id": 1, "name": "Morning workout", "done": False, "streak": 2, "best": 6, "week": [1, 1, 0, 1, 1, 1, 0]},
        {"id": 2, "name": "Read 20 minutes", "done": True, "streak": 10, "best": 10, "week": [1, 1, 1, 1, 1, 1, 1]},
        {"id": 3, "name": "Meditate", "done": False, "streak": 0, "best": 3, "week": [1, 0, 1, 0, 1, 0, 0]},
        {"id": 4, "name": "Drink 3L water", "done": True, "streak": 3, "best": 5, "week": [1, 0, 1, 1, 0, 1, 1]},
        {"id": 5, "name": "Stretch for ten minutes", "done": False, "streak": 0, "best": 0, "week": [0, 0, 0, 0, 0, 0, 0]},
    ],
    "maxHabits": 6,
    "plan": {"count": 0, "max": 48, "today": 0, "day": int(time.time() // 86400)},
    "cards": {"all": ["Today", "Notes", "Tasks", "Habits", "Food", "Focus", "Timer", "Stopwatch", "Alarms", "Insights", "Battery", "System"],
              "order": list(range(12))},
    "focus": {"phase": "focus", "state": "idle", "remaining": 1500, "duration": 1500, "cycle": 1, "perCycle": 4},
    "timer": {"state": "idle", "remaining": 600, "duration": 600},
    "stopwatch": {"running": False, "elapsed": 0, "laps": []},
    "alarms": [
        {"i": 0, "h": 6, "m": 30, "days": 62, "on": True, "label": "Wake up"},
        {"i": 1, "h": 9, "m": 30, "days": 127, "on": False, "label": ""},
        {"i": 2, "h": 13, "m": 0, "days": 0, "on": True, "label": "Standup call"},
        {"i": 3, "h": 18, "m": 0, "days": 42, "on": True, "label": ""},
        {"i": 4, "h": 22, "m": 30, "days": 127, "on": True, "label": "Wind down"},
    ],
    "ringing": -1, "snoozed": False, "nextAlarm": 0,
    "stats": [{"day": 20720 + i, "focus": f, "sessions": f // 25, "tasks": t, "habits": h}
              for i, (f, t, h) in enumerate([(75, 2, 3), (100, 4, 2), (50, 1, 3), (125, 3, 4), (0, 1, 2), (75, 2, 3), (50, 2, 2)])],
}

notes = [
    {"id": 6, "created": now() - 300, "ms": 2200, "audio": 70444, "state": "pending", "kind": "note", "link": 0, "error": "",
     "status": "Waiting for Wi-Fi", "text": ""},
    {"id": 5, "created": now() - 1500, "ms": 6400, "audio": 204844, "state": "done", "kind": "note", "link": 0, "error": "", "status": "",
     "text": "Idea for the enclosure: use a magnetic back cover so the battery can be swapped without screws, and add a small "
             "lanyard hole at the top. Also check if the speaker grille can double as the mic port."},
    {"id": 4, "created": now() - 3600, "ms": 1800, "audio": 57644, "state": "done", "kind": "habit", "link": 5, "error": "", "status": "",
     "text": "Stretch for ten minutes"},
    {"id": 3, "created": now() - 4000, "ms": 2600, "audio": 0, "state": "done", "kind": "task", "link": 5, "error": "", "status": "",
     "text": "Task: call the PCB fab about the quote."},
    {"id": 2, "created": now() - 90000, "ms": 9300, "audio": 297644, "state": "done", "kind": "note", "link": 0, "error": "", "status": "",
     "text": "Meeting with Priya. She liked the dot matrix clock. Asked for a version with a vibration motor instead of the "
             "buzzer, and wants to see battery life numbers before Friday."},
    {"id": 1, "created": now() - 200000, "ms": 4100, "audio": 131244, "state": "failed", "kind": "note", "link": 0,
     "error": "API key rejected", "status": "API key rejected", "text": ""},
]
runtime = {"focus_started": None, "timer_started": None, "sw_started": None}
next_id = {"task": 6, "habit": 6}


def wav(seconds=1.2, rate=16000):
    n = int(seconds * rate)
    buf = io.BytesIO()
    buf.write(b"RIFF" + struct.pack("<I", 36 + n * 2) + b"WAVEfmt " + struct.pack("<IHHIIHH", 16, 1, 1, rate, rate * 2, 2, 16))
    buf.write(b"data" + struct.pack("<I", n * 2))
    for i in range(n):
        v = int(6000 * math.sin(2 * math.pi * 440 * i / rate) * math.exp(-3 * i / n))
        buf.write(struct.pack("<h", v))
    return buf.getvalue()


def live():
    t = time.time()
    s = state
    s["device"]["uptime"] = int(t - T0) + 7800
    s["time"]["epoch"] = int(t)
    s["nextAlarm"] = int(t) + 3 * 3600 + 19 * 60
    s["voice"]["count"] = len(notes)
    s["voice"]["pending"] = sum(1 for n in notes if n["state"] in ("pending", "working"))
    f = s["focus"]
    if f["state"] == "running":
        f["remaining"] = max(0, int(f["_rem0"] - (t - runtime["focus_started"]) + 0.999))
    c = s["timer"]
    if c["state"] == "running":
        c["remaining"] = max(0, int(c["_rem0"] - (t - runtime["timer_started"]) + 0.999))
    w = s["stopwatch"]
    if w["running"]:
        w["elapsed"] = int(w["_el0"] + (t - runtime["sw_started"]) * 1000)
    out = json.loads(json.dumps(s))
    for k in ("focus", "timer", "stopwatch"):
        out[k] = {kk: vv for kk, vv in out[k].items() if not kk.startswith("_")}
    return out


def find(lst, id_, key="id"):
    for x in lst:
        if str(x[key]) == str(id_):
            return x
    return None


def bump_notes():
    state["notesRev"] += 1


def handle(path, a):
    s = state
    op = a.get("op", "")
    t = time.time()
    if path == "/api/task":
        if op == "add":
            if not a.get("name", "").strip():
                return 400, {"error": "Name is empty"}
            if len(s["tasks"]) >= s["maxTasks"]:
                return 409, {"error": "Task list is full"}
            s["tasks"].append({"id": next_id["task"], "name": a["name"].strip()[:39], "done": False, "star": a.get("star") == "1"})
            next_id["task"] += 1
        elif op == "clear":
            s["tasks"] = [x for x in s["tasks"] if not x["done"]]
        else:
            x = find(s["tasks"], a.get("id"))
            if not x:
                return 404, {"error": "Task not found"}
            i = s["tasks"].index(x)
            if op == "done":
                x["done"] = a.get("v") in ("1", "true")
            elif op == "star":
                x["star"] = a.get("v") in ("1", "true")
            elif op == "rename":
                x["name"] = a.get("name", x["name"])[:39]
            elif op == "delete":
                s["tasks"].remove(x)
            elif op == "move":
                j = i + (-1 if int(a.get("dir", 1)) < 0 else 1)
                if 0 <= j < len(s["tasks"]):
                    s["tasks"][i], s["tasks"][j] = s["tasks"][j], s["tasks"][i]
    elif path == "/api/habit":
        if op == "add":
            if len(s["habits"]) >= s["maxHabits"]:
                return 409, {"error": "Habit list is full"}
            s["habits"].append({"id": next_id["habit"], "name": a["name"][:39], "done": False, "streak": 0, "best": 0, "week": [0] * 7})
            next_id["habit"] += 1
        else:
            h = find(s["habits"], a.get("id"))
            if not h:
                return 404, {"error": "Habit not found"}
            if op == "done":
                v = a.get("v") in ("1", "true")
                if v != h["done"]:
                    h["done"] = v
                    h["week"][6] = 1 if v else 0
                    h["streak"] += 1 if v else -1
                    h["best"] = max(h["best"], h["streak"])
            elif op == "rename":
                h["name"] = a.get("name", h["name"])[:39]
            elif op == "delete":
                s["habits"].remove(h)
    elif path == "/api/focus":
        f = s["focus"]
        if op in ("toggle", "start", "pause"):
            if f["state"] == "running" and op != "start":
                live()
                f["state"] = "paused"
            elif f["state"] != "running" and op != "pause":
                f["_rem0"] = f["remaining"]
                runtime["focus_started"] = t
                f["state"] = "running"
        elif op == "reset":
            f.update(state="idle", remaining=f["duration"])
        elif op == "skip":
            nxt = "short" if f["phase"] == "focus" else "focus"
            d = (s["settings"]["short"] if nxt == "short" else s["settings"]["focus"]) * 60
            f.update(phase=nxt, state="idle", remaining=d, duration=d)
    elif path == "/api/timer":
        c = s["timer"]
        if op == "start" and c["state"] != "running":
            c["_rem0"] = c["remaining"]
            runtime["timer_started"] = t
            c["state"] = "running"
        elif op == "pause" and c["state"] == "running":
            live()
            c["state"] = "paused"
        elif op == "reset":
            c.update(state="idle", remaining=c["duration"])
        elif op == "set":
            sec = int(a.get("sec", 300))
            c.update(state="idle", remaining=sec, duration=sec)
    elif path == "/api/stopwatch":
        w = s["stopwatch"]
        if op == "start" and not w["running"]:
            w["_el0"] = w["elapsed"]
            runtime["sw_started"] = t
            w["running"] = True
        elif op == "stop" and w["running"]:
            live()
            w["running"] = False
        elif op == "lap" and w["running"]:
            live()
            w["laps"].append(w["elapsed"] - sum(w["laps"]))
        elif op == "reset":
            w.update(running=False, elapsed=0, laps=[])
    elif path == "/api/alarm":
        if op in ("dismiss", "snooze"):
            s["ringing"] = -1
            s["snoozed"] = op == "snooze"
        else:
            i = int(a.get("i", -1))
            if not 0 <= i < 5:
                return 404, {"error": "Alarm not found"}
            al = s["alarms"][i]
            if op == "on":
                al["on"] = a.get("v") in ("1", "true")
            elif op == "set":
                for k in ("h", "m", "days"):
                    if k in a:
                        al[k] = int(a[k])
                if "label" in a:
                    al["label"] = a["label"][:19]
                al["on"] = a.get("on", "1") in ("1", "true")
    elif path == "/api/settings":
        st, v = s["settings"], s["voice"]
        for k, val in a.items():
            if k == "tz":
                s["time"]["tz"] = val
            elif k == "commands":
                v["commands"] = val in ("1", "true")
            elif k == "keepAudio":
                v["keepAudio"] = val in ("1", "true")
            elif k == "gain":
                v["gain"] = int(val)
            elif k in ("wifiMode", "autoOff"):
                s["power"][k] = int(val)
            elif k == "saver":
                s["power"]["saver"] = val in ("1", "true")
            elif k in st:
                st[k] = (val in ("1", "true")) if isinstance(st[k], bool) else int(val)
        apply_finish(st)
    elif path == "/api/voice":
        v = s["voice"]
        for k in ("url", "model", "lang"):
            if k in a:
                v[k] = a[k]
        if a.get("key"):
            v["hasKey"] = True
            v["keyHint"] = a["key"][:4] + "..." + a["key"][-4:]
        v["configured"] = bool(v["url"]) and (v["hasKey"] or v["url"].startswith("http://"))
        if a.get("test") == "1":
            ok = v["hasKey"] and "groq" in v["url"]
            v["test"], v["testOk"] = ("Works - the service answered", True) if ok else ("API key rejected", False)
    elif path == "/api/note":
        n = find(notes, a.get("id"))
        if not n:
            return 404, {"error": "Note not found"}
        if op == "delete":
            notes.remove(n)
        elif op == "retry":
            n.update(state="done", error="", status="", text=n["text"] or "The 3D printer needs a new 0.4 nozzle.")
        elif op in ("task", "habit"):
            n["kind"] = op
            if op == "task":
                s["tasks"].append({"id": next_id["task"], "name": n["text"][:39], "done": False, "star": False})
                next_id["task"] += 1
            else:
                s["habits"].append({"id": next_id["habit"], "name": n["text"][:39], "done": False, "streak": 0, "best": 0, "week": [0] * 7})
                next_id["habit"] += 1
        elif op == "text":
            n["text"] = a.get("text", "")
        bump_notes()
    elif path == "/api/food":
        F = s["food"]
        def recalc():
            for x in F["plan"]:
                x["eaten"] = any(l["plan"] == x["i"] for l in F["log"])
            for k in ("kcal", "p10", "c10", "f10"):
                F["today"][k] = sum(l[k] for l in F["log"])
                F["planned"][k] = 0
            for x in F["plan"]:
                f = find(F["foods"], x["food"])
                if f:
                    for k in ("kcal", "p10", "c10", "f10"):
                        F["planned"][k] += round(f[k] * x["q"] / 4)
            F["history"][6] = dict(F["today"])
        def entry(fid, q, plan):
            f = find(F["foods"], fid)
            t = time.localtime()
            return {"i": len(F["log"]), "food": fid, "q": q, "plan": plan, "min": t.tm_hour * 60 + t.tm_min,
                    **{k: round(f[k] * q / 4) for k in ("kcal", "p10", "c10", "f10")}}
        q4 = lambda: max(1, round(float(a.get("q", "1")) * 4))
        if op == "save":
            fid = int(a.get("id", "0") or 0)
            rec = {"name": a.get("name", "")[:23], "unit": a.get("unit", "") or "serving", "kcal": int(float(a.get("kcal") or 0)),
                   "p10": round(float(a.get("p") or 0) * 10), "c10": round(float(a.get("c") or 0) * 10), "f10": round(float(a.get("f") or 0) * 10)}
            f = find(F["foods"], fid) if fid else None
            if f:
                f.update(rec)
            else:
                F["foods"].append({"id": max([x["id"] for x in F["foods"]] + [0]) + 1, **rec})
        elif op == "delete":
            fid = int(a.get("id"))
            F["foods"] = [x for x in F["foods"] if x["id"] != fid]
            F["plan"] = [x for x in F["plan"] if x["food"] != fid]
            for i, x in enumerate(F["plan"]):
                x["i"] = i
        elif op == "targets":
            for k in ("kcal", "p", "c", "f"):
                if k in a:
                    F["targets"][k] = int(a[k] or 0)
        elif op == "planadd":
            F["plan"].append({"i": 0, "food": int(a["food"]), "q": q4(), "meal": int(a.get("meal", 0)), "eaten": False})
            F["plan"].sort(key=lambda x: x["meal"])
            for i, x in enumerate(F["plan"]):
                x["i"] = i
        elif op == "plandel":
            i = int(a["i"])
            F["plan"].pop(i)
            for l in F["log"]:
                l["plan"] = -1 if l["plan"] == i else (l["plan"] - 1 if l["plan"] > i else l["plan"])
            for j, x in enumerate(F["plan"]):
                x["i"] = j
        elif op == "eat":
            i = int(a["i"])
            if a.get("v") == "1":
                F["log"].append(entry(F["plan"][i]["food"], F["plan"][i]["q"], i))
            else:
                F["log"] = [l for l in F["log"] if l["plan"] != i]
        elif op == "log":
            F["log"].append(entry(int(a["food"]), q4(), -1))
        elif op == "unlog":
            F["log"].pop(int(a["i"]))
        for i, l in enumerate(F["log"]):
            l["i"] = i
        recalc()
    elif path == "/api/time":
        s["time"]["valid"] = True
    elif path == "/api/wifi":
        s["net"]["ssid"] = a.get("ssid", "")
    elif path == "/api/plan":                      # v4.2
        if op == "clear":
            PLAN.clear()
        else:
            r = {"tasks": 0, "habits": 0, "alarms": 0, "foods": 0, "newFoods": 0, "skipped": 0, "note": ""}
            for line in a.get("text", "").split("\n"):
                f = line.split("\t")
                if f[0] == "T" and len(f) >= 6:
                    PLAN.append({"name": f[5], "day": int(f[1]), "days": int(f[2]), "min": int(f[3]), "star": f[4] == "1"}); r["tasks"] += 1
                elif f[0] == "H": r["habits"] += 1
                elif f[0] == "A": r["alarms"] += 1
                elif f[0] == "F": r["foods"] += 1
            s["plan"]["count"] = len(PLAN)
            s["rev"] += 1
            return 200, {"import": r, "state": live()}
        s["plan"]["count"] = len(PLAN)
    elif path == "/api/system" and op == "cards":
        s["cards"]["order"] = [0] + [int(x) for x in a.get("order", "").split(",") if x.strip()]
    elif path == "/api/system":
        if op == "ring":
            s["ringing"] = 2
    else:
        return 404, {"error": "Not found"}
    s["rev"] += 1
    return 200, live()


SCAN = {"at": 0}
PLAN = []


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, body, ctype="application/json", extra=None):
        data = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Access-Control-Allow-Origin", "*")
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        u = urlparse(self.path)
        q = {k: v[0] for k, v in parse_qs(u.query).items()}
        if u.path in ("/", "/index.html"):
            return self.send(200, WEB.read_bytes(), "text/html; charset=utf-8")
        if u.path.startswith("/f/") and (FONTS / u.path[3:]).is_file():
            return self.send(200, (FONTS / u.path[3:]).read_bytes(), "font/woff2", {"Cache-Control": "max-age=86400"})
        if u.path == "/api/state":
            return self.send(200, live())
        if u.path == "/api/plan":
            return self.send(200, {"today": state["plan"]["day"], "items": PLAN})
        if u.path == "/api/notes":
            return self.send(200, {"rev": state["notesRev"], "notes": notes})
        if u.path == "/api/note/audio":
            n = find(notes, q.get("id"))
            if not n or not n["audio"]:
                return self.send(404, {"error": "No audio"})
            return self.send(200, wav(n["ms"] / 1000), "audio/wav")
        if u.path == "/api/wifi/scan":
            if time.time() - SCAN["at"] > 10:
                SCAN["at"] = time.time()
                return self.send(200, {"scanning": True, "networks": []})
            return self.send(200, {"scanning": False, "networks": [
                {"ssid": "HomeWiFi", "rssi": -52, "open": False}, {"ssid": "Studio 5G", "rssi": -67, "open": False},
                {"ssid": "Cafe Guest", "rssi": -80, "open": True}]})
        self.send(404, {"error": "not found"})

    def do_POST(self):
        n = int(self.headers.get("Content-Length", 0))
        a = {k: v[0] for k, v in parse_qs(self.rfile.read(n).decode(), keep_blank_values=True).items()}
        code, body = handle(urlparse(self.path).path, a)
        self.send(code, body)


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8080
    if len(sys.argv) > 2 and sys.argv[2] == "graphite":
        state["settings"]["finish"] = 2
    apply_finish(state["settings"])
    if len(sys.argv) > 2 and sys.argv[2] == "setup":
        state["net"].update(mode="setup", ip="192.168.4.1", rssi=0)
        state["time"]["valid"] = False
        state["voice"].update(configured=False, hasKey=False, keyHint="")
    print(f"mock handheld API on http://localhost:{port}/")
    ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
