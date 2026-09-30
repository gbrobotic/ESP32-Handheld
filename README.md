# Handheld v2

A pocket productivity device built on a **Seeed XIAO ESP32-S3**, a **240×320 ST7789** screen, **4 buttons** and a **buzzer**. It runs the device apps on the screen, plus a web dashboard you open from your phone.

Version 2 is a full rewrite of v1. The wiring is unchanged, and your v1 tasks, habits and alarms are imported on the first boot.

---

## What's new in v2

**Look and feel**
- The screen no longer flickers. Every frame is drawn off-screen, and only the rows that changed are sent to the panel.
- An app launcher with icons, and screens that slide in and out.
- Three watch faces: **Dashboard**, **Digital** and **Analog**. Switch between them with ◀ ▶.
- A status bar showing the time, Wi-Fi signal, alarm bell, running timers and battery (if a battery monitor is fitted).
- Toasts, confirmation dialogs, hold-OK context menus and full-screen alerts.
- Six accent colours. The screen can switch off after a set time, and any key wakes it.

**Buttons**
- Input no longer blocks the rest of the firmware, so the web dashboard keeps responding while you press keys.
- Keys support short press, long press (OK and HOME) and auto-repeat that speeds up while held (◀ ▶).

**Apps**

| App | What it does |
|---|---|
| **Tasks** | Up to 12 tasks. Tick them off, star them, reorder them, delete them, or clear all completed ones. |
| **Habits** | Up to 6 daily habits. They reset every day and track streaks, your best streak and a 7-day history. |
| **Focus** | A full Pomodoro cycle: focus, short break, and a long break after N sessions. It keeps running in the background and chimes at the end of each phase. |
| **Timer** | A countdown with quick presets. It keeps running in the background. |
| **Stopwatch** | Hundredths of a second, laps, and the best and worst lap highlighted. |
| **Alarms** | 5 alarms with repeat days (every day, weekdays, weekends, custom or once), labels and snooze. |
| **Stats** | Today's totals and a 7-day chart of focus minutes, tasks or habits. |
| **Settings** | Everything configurable from the device itself. |
| **Device** | Wi-Fi status, a QR code that opens the dashboard, uptime, free memory and firmware version. |

**Network**
- Your Wi-Fi name and password are saved on the device and can be changed from the dashboard.
- If the saved network can't be reached, the device starts its own **setup hotspot** with a captive portal. The Device screen then shows a QR code to join it.
- You can reach the device at **http://handheld.local** (mDNS) as well as by its IP address.
- If there's no internet for NTP, the device takes the time from your phone.
- The dashboard is built into the firmware, so there's no separate LittleFS upload any more.
- The dashboard is new: it works on phones, updates live, and lets you edit names in place.

**Bugs fixed from v1**
- Alarms only fired **once per boot**: the `triggered` flag was never reset, so the next day's alarm stayed silent.
- An alarm set for 05:30 could go off at boot. Before NTP synced, the clock read 05:30 on 1 Jan 1970 (epoch 0 in IST).
- Habits never reset for a new day, and there were no streaks.
- Holding a button froze everything, including the web server. `delay(100)` in `loop()` also made input slow.
- Every screen change did a full `fillScreen`, which caused flicker.
- The JSON API broke on task names containing `"` or `\`, and the dashboard didn't escape HTML.
- The Focus timer stopped whenever you left its screen.
- `server.cpp` didn't compile on ESP32 core 3.x (`WiFi` was used without `#include <WiFi.h>`).

---

## Hardware

Same wiring as v1:

| Part | XIAO pin |
|---|---|
| ST7789 SCLK | D8 |
| ST7789 MOSI (SDA) | D10 |
| ST7789 DC | D2 |
| ST7789 CS | D3 |
| ST7789 RST | not connected (`-1`) |
| Button ◀ LEFT | D0 → GND |
| Button OK | D4 → GND |
| Button ▶ RIGHT | D5 → GND |
| Button ⌂ HOME | D6 → GND |
| Buzzer (active, + side) | D7 |

Optional extras, set in `config.h`:
- **Battery gauge:** connect LiPo+ → 100 kΩ → **D1** → 100 kΩ → GND, then set `PIN_BATTERY D1`.
- **Dimmable backlight:** wire the panel's BL pin through a transistor to e.g. **D9**, then set `PIN_TFT_BL D9`. A Brightness option then appears in Settings.
- **Passive buzzer** (one that needs a tone): set `BUZZER_PASSIVE 1`.

---

## Building and flashing (Arduino IDE)

1. **ESP32 core:** Boards Manager → *esp32 by Espressif*. Both **2.0.x** and **3.x** are tested (2.0.17 and 3.3.12).
2. **Library:** Library Manager → **LovyanGFX**, version **1.1.16 or newer**. The latest is recommended.
3. **Board:** *XIAO_ESP32S3*.
4. Tools menu:
   - **USB CDC On Boot: Enabled.** This is the default and it's required, because D6 and D7 share pins with the hardware serial port.
   - **PSRAM: OPI PSRAM.** This is recommended: it moves the 150 KB frame buffer out of internal RAM. The firmware also works without it.
5. Open `ESP32-Handheld.ino` and click **Upload**. That's the whole process: there's no data or LittleFS upload step any more.

> ⚠️ **Replace the whole folder.** Don't copy the new files over the old ones. Old files such as `server.cpp`, `clock.cpp`, `wifi.cpp` and `data_storage.cpp` would clash with the new code. The `.git` folder is kept, so `git status` shows exactly what changed.

The Serial Monitor (115200 baud) prints the frame-buffer mode, the Wi-Fi status and the device's IP address.

## First start

1. The device tries the Wi-Fi network set in `config.h` (`ESP_AP` / `12345678`, the same as v1).
2. If that fails for 20 seconds, it starts a hotspot called **Handheld-Setup-XXXX**, password **handheld**.
   - Open **Device** on the handheld and scan the QR code to join the hotspot. Press ◀ ▶ to switch to the second QR code, which opens the setup page (`http://192.168.4.1`). Most phones also show a "Sign in to network" prompt.
   - On the dashboard, go to **Device → Wi-Fi**, enter your network name and password, and tap **Save & connect**.
3. Once it's connected, open **http://handheld.local** or the IP address shown on the Device screen.
4. The clock syncs by NTP. If there's no internet, the dashboard sets it from your phone automatically.

---

## Controls

**Everywhere**

| Key | Action |
|---|---|
| ◀ ▶ | Move or change a value. Hold to repeat, faster the longer you hold. |
| OK | Select, toggle, or start/pause |
| Hold OK | Context menu or secondary action (shown in the footer) |
| ⌂ HOME | Back |
| Hold ⌂ | Go straight to the watch face. On the watch face, turn the screen off. |
| Any key while the screen is off | Wakes the screen without doing anything else |

Every screen shows its own key hints in the footer. The screen-specific keys:

| Screen | Keys |
|---|---|
| Watch face | ◀ ▶ change face · OK open apps |
| Tasks | OK done/undone · hold OK: star, move, delete, clear completed |
| Habits | OK mark today done · hold OK: move, delete |
| Focus | Idle: ◀ ▶ change length, OK start. Running: OK pause, ▶ skip, hold OK reset |
| Timer | Idle: ◀ ▶ adjust (15 s / 1 min / 5 min steps), hold OK for presets. Running: OK pause, hold OK reset |
| Stopwatch | OK start/stop · ▶ lap (while running) or reset (while stopped) |
| Alarms | OK edit · hold OK on/off. In the editor: ◀ ▶ change value, OK next field, ⌂ save |
| Alarm ringing | OK stop · ◀ ▶ or ⌂ snooze. If nobody responds, it snoozes itself after 2 minutes. |

---

## Web API

Every `POST` takes form fields (`application/x-www-form-urlencoded`) and returns the full state.

| Endpoint | Fields |
|---|---|
| `GET /api/state` | Everything: device, net, time, settings, tasks, habits, focus, timer, stopwatch, alarms, stats |
| `POST /api/task` | `op=add&name=` · `op=done&id=&v=0/1` · `op=toggle/star/delete/move&id=` (`dir=-1/1`) · `op=rename&id=&name=` · `op=clear` |
| `POST /api/habit` | `op=add&name=` · `op=done&id=&v=` · `op=rename/delete/move&id=` |
| `POST /api/focus` | `op=start/pause/toggle/reset/skip/cycle` |
| `POST /api/timer` | `op=start/pause/reset` · `op=set&sec=` |
| `POST /api/stopwatch` | `op=start/stop/reset/lap` |
| `POST /api/alarm` | `op=set&i=0..4&h=&m=&days=(bitmask, bit0 = Sunday)&on=&label=` · `op=on&i=&v=` · `op=dismiss/snooze` |
| `POST /api/settings` | `accent brightness sleep face focus short long cycle snooze sounds click h12 autobreak awake tz` |
| `POST /api/time` | `epoch=` (Unix seconds) |
| `POST /api/wifi` | `ssid=&pass=` |
| `POST /api/system` | `op=find/wake/sleep/restart/factory` · `op=open&app=0..8` |

Example: `curl -d "op=add&name=Buy milk" http://handheld.local/api/task`

> The API has no password. That's fine on a home network, but don't expose the device to the internet.

---

## Customising

- **Pins, capacity, defaults:** `config.h`.
- **Colours and fonts:** `theme.h`.
- **Time zone:** Device → Time on the dashboard, or `TZ_DEFAULT` (a POSIX TZ string).
- **Dashboard:** edit `web/index.html`, then run `python3 tools/build_web.py` to regenerate `web_assets.h` before uploading. To work on it without the device, run `python3 extras/dashboard-dev/mock_api.py` and open http://localhost:8080.
- **Adding an app:**
  1. Create a `ui_myapp.cpp` with a class derived from `Screen` (see `ui_timers.cpp` for an example).
  2. Export it as `Screen& SCR_MYAPP`.
  3. Declare it in `ui.h`.
  4. Add it to the `APPS[]` table in `ui.cpp`. The launcher grid is 3×3, so either replace an app or make the grid scroll.
- **Desktop simulator** (Linux or WSL): `extras/simulator/build.sh` builds the real UI code for your PC. It clicks through every screen, runs the logic checks and writes PNG screenshots to `extras/simulator/shots`. This lets you try UI changes without flashing.

## File layout

```
ESP32-Handheld.ino   setup() / loop()
config.h             pins, features, defaults
display.*            ST7789 driver + frame buffer allocation
framebuf.*           changed-rows push, dim effect
input.*              buttons (debounce, long press, repeat)
buzzer.*             non-blocking sound patterns
power.*              screen timeout, battery
timekeeper.*         NTP, time zone, day numbers
storage.*            NVS storage + v1 import
settings.*           user settings
tasks.* habits.* focus.* timers.* alarms.* stats.*   app logic (no drawing)
events.*             model -> UI notifications
net.*                Wi-Fi, setup hotspot, captive portal, mDNS
web.*  web_assets.h  HTTP API + built-in dashboard
theme.h widgets.*    colours, fonts, icons, rings, lists, footers
ui.*                 navigation, rendering loop, dialogs, alerts
ui_home.cpp          watch faces + launcher
ui_lists.cpp         Tasks, Habits
ui_timers.cpp        Focus, Timer, Stopwatch
ui_alarms.cpp        Alarms + editor
ui_system.cpp        Stats, Settings, Device
web/index.html       dashboard source
tools/build_web.py   packs the dashboard into web_assets.h
extras/              desktop simulator + dashboard mock server (not compiled by Arduino)
```

## Troubleshooting

| Symptom | Fix |
|---|---|
| Colours look inverted or wrong | Toggle `TFT_INVERT` or `TFT_RGB_ORDER` in `config.h`. |
| HOME button doesn't work, or the buzzer clicks at boot | Set Tools → **USB CDC On Boot → Enabled**. |
| Buzzer stays on, or makes no sound | You may have a passive buzzer: set `BUZZER_PASSIVE 1`. |
| Compile error "LovyanGFX is too old" | Update LovyanGFX in the Library Manager. |
| Colours look banded or greenish | There wasn't enough RAM for the full-colour frame buffer. Enable **PSRAM: OPI PSRAM**. |
| Screen is black but alarms still ring | The screen switched off after the timeout. Press any key, or change *Screen off after* in Settings. |
| Clock shows `--:--` | There's no internet for NTP. Open the dashboard once and it sets the clock from your phone. |
| `handheld.local` doesn't open | Some Android phones don't support mDNS. Use the IP address shown on the Device screen instead. |
| Text in other scripts or emoji doesn't show on the device | The built-in fonts are ASCII only. Those names still show correctly in the web dashboard. |
