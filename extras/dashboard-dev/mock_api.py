#!/usr/bin/env python3
"""Mock of the Handheld v2 HTTP API, for testing the dashboard without hardware.

    python3 mock_api.py [port]      then open http://localhost:8080/
"""
import json
import pathlib
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

WEB = pathlib.Path(__import__("os").environ.get("WEB_FILE", str(pathlib.Path(__file__).resolve().parents[2] / "web" / "index.html")))
T0 = time.time()

state = {
    "rev": 1,
    "device": {"name": "Handheld", "fw": "2.0.0", "chip": "ESP32-S3", "heap": 187432, "uptime": 0, "battery": -1},
    "net": {"mode": "online", "ssid": "HomeWiFi", "ip": "192.168.1.42", "rssi": -58, "host": "handheld", "ap": "Handheld-Setup-7F3A"},
    "time": {"valid": True, "ntp": True, "epoch": 0, "tz": "IST-5:30"},
    "settings": {"accent": 0, "brightness": 80, "hasBacklight": False, "sleep": 3, "sounds": True, "click": False, "h12": False,
                 "face": 0, "focus": 25, "short": 5, "long": 15, "cycle": 4, "autobreak": True, "awake": True, "snooze": 5},
    "tasks": [
        {"id": 1, "name": "Finish PCB layout v3", "done": False, "star": True},
        {"id": 2, "name": "Reply to Rahul about the enclosure", "done": False, "star": False},
        {"id": 3, "name": "Order 18650 cells", "done": True, "star": False},
        {"id": 4, "name": "Gym at 6 pm", "done": False, "star": False},
        {"id": 5, "name": "Buy M2 screws and standoffs", "done": True, "star": False},
        {"id": 6, "name": "Review weekly focus stats", "done": False, "star": False},
    ],
    "maxTasks": 12,
    "habits": [
        {"id": 1, "name": "Morning workout", "done": False, "streak": 2, "best": 6, "week": [1, 1, 0, 1, 1, 1, 0]},
        {"id": 2, "name": "Read 20 minutes", "done": True, "streak": 10, "best": 10, "week": [1, 1, 1, 1, 1, 1, 1]},
        {"id": 3, "name": "Meditate", "done": False, "streak": 0, "best": 3, "week": [1, 0, 1, 0, 1, 0, 0]},
        {"id": 4, "name": "Drink 3L water", "done": True, "streak": 3, "best": 5, "week": [1, 0, 1, 1, 0, 1, 1]},
    ],
    "maxHabits": 6,
    "focus": {"phase": "focus", "state": "idle", "remaining": 1500, "duration": 1500, "cycle": 1, "perCycle": 4},
    "timer": {"state": "idle", "remaining": 300, "duration": 300},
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
              for i, (f, t, h) in enumerate([(25, 2, 3), (100, 4, 2), (50, 1, 3), (125, 3, 4), (0, 1, 2), (75, 2, 3), (50, 2, 2)])],
}
runtime = {"focus_started": None, "timer_started": None, "sw_started": None}
next_id = {"task": 7, "habit": 5}


def live():
    now = time.time()
    s = state
    s["device"]["uptime"] = int(now - T0) + 7800
    s["time"]["epoch"] = int(now)
    s["nextAlarm"] = int(now) + 3 * 3600 + 19 * 60
    f = s["focus"]
    if f["state"] == "running":
        rem = f["_rem0"] - (now - runtime["focus_started"])
        f["remaining"] = max(0, int(rem + 0.999))
    c = s["timer"]
    if c["state"] == "running":
        c["remaining"] = max(0, int(c["_rem0"] - (now - runtime["timer_started"]) + 0.999))
    w = s["stopwatch"]
    if w["running"]:
        w["elapsed"] = int(w["_el0"] + (now - runtime["sw_started"]) * 1000)
    out = json.loads(json.dumps(s))
    for k in ("focus", "timer", "stopwatch"):
        out[k] = {kk: vv for kk, vv in out[k].items() if not kk.startswith("_")}
    return out


def find(lst, id_):
    for x in lst:
        if str(x["id"]) == str(id_):
            return x
    return None


def handle(path, a):
    s = state
    op = a.get("op", "")
    now = time.time()
    if path == "/api/task":
        if op == "add":
            if not a.get("name", "").strip():
                return 400, {"error": "Name is empty"}
            if len(s["tasks"]) >= s["maxTasks"]:
                return 409, {"error": "Task list is full"}
            s["tasks"].append({"id": next_id["task"], "name": a["name"].strip()[:39], "done": False, "star": a.get("star") == "1"})
            next_id["task"] += 1
        elif op == "clear":
            s["tasks"] = [t for t in s["tasks"] if not t["done"]]
        else:
            t = find(s["tasks"], a.get("id"))
            if not t:
                return 404, {"error": "Task not found"}
            i = s["tasks"].index(t)
            if op == "done":
                t["done"] = a.get("v") in ("1", "true")
                s["stats"][6]["tasks"] += 1 if t["done"] else -1
            elif op == "star":
                t["star"] = a.get("v") in ("1", "true")
            elif op == "rename":
                t["name"] = a.get("name", t["name"])[:39]
            elif op == "delete":
                s["tasks"].remove(t)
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
                runtime["focus_started"] = now
                f["state"] = "running"
        elif op == "reset":
            f.update(state="idle", remaining=f["duration"])
        elif op == "skip":
            nxt = "short" if f["phase"] == "focus" else "focus"
            dur = (s["settings"]["short"] if nxt == "short" else s["settings"]["focus"]) * 60
            f.update(phase=nxt, state="idle", remaining=dur, duration=dur)
    elif path == "/api/timer":
        c = s["timer"]
        if op == "start" and c["state"] != "running":
            c["_rem0"] = c["remaining"]
            runtime["timer_started"] = now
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
            runtime["sw_started"] = now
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
        if op == "dismiss":
            s["ringing"] = -1
        elif op == "snooze":
            s["ringing"] = -1
            s["snoozed"] = True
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
        st = s["settings"]
        for k, v in a.items():
            if k == "tz":
                s["time"]["tz"] = v
            elif k in st:
                st[k] = (v in ("1", "true")) if isinstance(st[k], bool) else int(v)
        if s["focus"]["state"] == "idle" and s["focus"]["phase"] == "focus":
            s["focus"]["duration"] = s["focus"]["remaining"] = st["focus"] * 60
    elif path == "/api/time":
        s["time"]["valid"] = True
    elif path == "/api/wifi":
        s["net"]["ssid"] = a.get("ssid", "")
    elif path == "/api/system":
        if op == "ring":
            s["ringing"] = 2
    else:
        return 404, {"error": "Not found"}
    s["rev"] += 1
    return 200, live()


class H(BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def send(self, code, body, ctype="application/json"):
        data = body if isinstance(body, bytes) else json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(data)))
        self.send_header("Access-Control-Allow-Origin", "*")
        self.end_headers()
        self.wfile.write(data)

    def do_GET(self):
        u = urlparse(self.path)
        if u.path in ("/", "/index.html"):
            return self.send(200, WEB.read_bytes(), "text/html; charset=utf-8")
        if u.path == "/api/state":
            return self.send(200, live())
        self.send(404, {"error": "not found"})

    def do_POST(self):
        n = int(self.headers.get("Content-Length", 0))
        a = {k: v[0] for k, v in parse_qs(self.rfile.read(n).decode(), keep_blank_values=True).items()}
        code, body = handle(urlparse(self.path).path, a)
        self.send(code, body)


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8080
    if len(sys.argv) > 2 and sys.argv[2] == "setup":
        state["net"].update(mode="setup", ip="192.168.4.1", rssi=0)
        state["time"]["valid"] = False
    ThreadingHTTPServer(("127.0.0.1", port), H).serve_forever()
