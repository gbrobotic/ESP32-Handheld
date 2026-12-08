# handheld v4.2 (perfboard build)

A pocket productivity device with push-to-talk voice notes. It runs on a **Seeed XIAO ESP32-S3** with a **240×320 ST7789** screen, **three keys** and an **I2S microphone**, and hosts its own web app for your phone or computer.

Hold the middle key anywhere and speak. When you let go, the note is saved, transcribed in the background and, if you started with "task" or "habit", filed into the right list. The transcripts live on the web app, where you can search, play back, edit and export them.

- Wiring, pin plans and the charging fix: [`docs/HARDWARE.md`](docs/HARDWARE.md)
- Ideas for turning it into a product: [`docs/PRODUCT.md`](docs/PRODUCT.md)

---

## What's new in 4.2: plan with any AI, jump between cards

### Plan your week with ChatGPT (or any AI)
1. Web app > **Plan**: choose *Plan for* and what to include, then **Copy prompt**.
2. Paste it into ChatGPT, Gemini or any AI, say what you want to plan, and copy its whole reply.
3. Paste the reply into **Paste the reply**. The preview shows what the device will get and warns about anything it can't use. Choose what to replace, then **Send to device**.

The format the AI is asked for (you can also write it by hand):

```
PLAN START
TASKS
Mon | 09:00 | Call the PCB fab | !
Tue | Print case rev 5
Mon-Fri | 07:30 | Morning walk
Daily | 21:30 | Plan tomorrow
2026-12-18 | Pay the electricity bill
HABITS
Read 20 pages
ALARMS
06:30 | Mon-Fri | Wake up
FOOD
Breakfast | Oats | 1 | cup | 150 | 5 | 27 | 3
PLAN END
```

- **Day**: Mon...Sun (that day of the planned week), Today, Tomorrow, a date, or a weekly repeat (Daily, Weekdays, Weekends, Mon-Fri, Mon,Wed,Fri). **Time** is optional; a timed task gives a reminder (*Done*, *In 10 min*, *Close*). `!` = important.
- Each morning the day's tasks go on the task list (timed ones first). Finished ones leave the next day; unfinished ones stay.
- Up to 48 plan tasks, 20 on the list, 6 habits, 5 alarms. Food: amount in units, kcal and grams per unit (not needed for foods already in your library).

### Fewer key presses
- On the cards, **hold the top key** for a **GO TO** list of every card. (Screen off moved to the hold-bottom-key menu.)
- Web app > Device > **Cards on the device**: switch off cards you don't use and move favourites up.
- Lists say **HOLD BACK** / **HOLD MORE**: a tap moves, a hold goes back or opens options.

---

## What's new in 4.1.1: wake fix and a 300 mAh cell

- **Fixed: the device sometimes went dark and ignored every key until RESET.** Just before deep sleep the firmware called `Serial.flush()`. On the ESP32-S3 that call waits forever when no computer is reading the USB port, so on battery the chip hung on its way to sleep. It now never waits for the USB port (`Serial.setTxTimeoutMs(0)`, no flush before sleep).
- **Fixed: *Settings > Power off* said "press the middle key".** Only the key wired to 0 V (the **bottom** key on this build) can wake the chip from deep sleep; the message now says so (`WAKE_KEY_NAME` in `config.h`).
- The key that wakes the chip from deep sleep no longer also acts as a key press.
- **300 mAh cell:** `BATTERY_MAH 300`, the low warning moves to 20%, and Wi-Fi transmits at 15 dBm (`WIFI_TX_POWER`) so its current peaks don't pull a small, low cell down.
- `POWER_DEBUG` is off by default.

Rough battery life with 300 mAh: screen on **~6–7 h**, screen off **~15 h**, deep sleep **~20 h**, switch OFF **months**. The XIAO charges at about 100 mA, so a full charge takes **~3.5–4 h**.

| How it was asleep | What wakes it |
|---|---|
| Screen off (after *Screen off after*) | **any key** |
| Deep sleep (after *Deep sleep after*, default 15 min) | the **bottom key**, the slide switch (OFF, then ON), or an alarm |
| *Settings > Power off* | the **bottom key**, or the slide switch (OFF, then ON) |
| Slide switch OFF | sliding it ON |

If you want every key to work all the time, set *Settings > Power > Deep sleep after* to **Never**. The screen-off state costs only ~5 mA more on this build, because the backlight is lit either way.

---

## What's new in 4.1: battery life and a food log

### Power
| State | What happens | Approx. draw* |
|---|---|---|
| Screen on | CPU at 160 MHz (80 MHz with power saver) | ~45 mA |
| Screen off | Panel asleep, CPU in **light sleep**, wakes 8x a second to check the keys | ~20 mA (backlight still lit) |
| Deep sleep | After *Settings > Power > Deep sleep after* (default 15 min) with nothing running. Wakes on **the 0 V key (the bottom one on this build)**, the **slide switch**, or **25 s before the next alarm** | ~15 mA (backlight still lit) |
| Switch OFF | Display rail cut, deep sleep, still charges over USB | ~0.02 mA |

*The backlight on the perfboard build is tied to 3V3, so it draws whenever the switch is ON. For days of standby, slide the switch OFF.

- **Smart Wi-Fi** (default): the radio is off unless something needs it: the clock sync after boot and every 6 hours, the web app (it stays on while the page is open and for 5 min after), the *Web app* screen on the device, or *hold ▶ on the cards > Wi-Fi on for 15 min*. Other modes: *Always on* (v4 behaviour) and *Manual*.
- **Power saver**: screen off after 15 s, deep sleep after 5 min, Wi-Fi only when you turn it on, slower CPU.
- **Battery card**: %, voltage, Charging / On battery / Full, estimated time left with the screen on and off, and the measured drain once it has 20 minutes of data. A warning at 20%; below 3.40 V the device saves and goes to deep sleep.
- Set `BATTERY_MAH` in `config.h` to your cell (300 by default).

### Food
- **Web app > Food**: build a library of the foods you eat with their nutrition per unit (per roti, per cup, per 100 g...), set daily targets (kcal, protein, carbs, fat) and a **daily plan** grouped by meal. Log extras and see the last 7 days.
- **Device > Food card**: today's kcal ring and the macro bars. Press ● to open the list. ● ticks a planned item as eaten. *Add food* picks from the library, then ◀ ▶ sets the amount (0.25 steps below 1, then 0.5). Hold ▶ on an item for *ate a different amount*, *change planned amount* or *remove*.
- *Insights* has a new **Calories** chart.
- The plan repeats every day. At midnight the day's totals move to the history.

---

## What's new in 3.1: the Folio design

- **Two finishes, one design.** *Paper*: warm ivory, ink type, serif numerals (Instrument Serif). *Graphite*: warm charcoal, ivory type, thin numerals (Geist). **Auto** (the default) shows Paper from 7:00 to 19:00 and Graphite at night. Change it in *Settings → Finish* or on the web app's Device page.
- **Smooth, anti-aliased type** everywhere: Geist for text, Geist Mono for labels and Instrument Serif for numbers on Paper. The fonts are built into the firmware (`fonts_data.h`, about 230 KB of flash).
- **The bookmark**: an accent ribbon at the top right is the brand mark. While you record, it runs down the edge of the screen as the note fills up.
- **The day line** on the Today card shows the day from 6:00 to 24:00, with now marked.
- New accents that work on both finishes: Signature (vermilion on Paper, amber on Graphite), Crimson, Ochre, Moss, Cobalt and Ink.
- **The web app matches the device**, finish and accent included, with the same fonts served by the device itself (no internet needed).
- Fix: the frame-buffer diff could miss a tiny change in a row and leave stale pixels; it now uses a stronger row hash.

### Updating from 3.0

Copy the files from the update into your sketch folder and let them replace the old ones. **Keep your own `config.h`**: 3.1 doesn't change it, apart from the version number (`FW_VERSION "3.1.0"`), which you can edit by hand. Your tasks, habits, notes and settings are kept.

## What's new in v3

- **Three keys** instead of four, with one consistent scheme on every screen (below).
- **A deck of cards** replaces the watch faces and app grid: Today, Notes, Tasks, Habits, Focus, Timer, Stopwatch, Alarms, Insights and System. Flip through with ◀ ▶ and open one with ●.
- **Voice notes:** hold ● to record (up to 60 s). Notes are transcribed by any OpenAI-compatible Whisper service (Groq, OpenAI, or a server on your own computer). Recording works offline; transcription catches up when Wi-Fi is back.
- **Voice to task / habit:** "Task: order more filament", "Remind me to call mom", "New habit, read 20 minutes". Recorded on the Tasks or Habits card, anything you say becomes a task or habit.
- **Web app redesign** with a **Notes** page: playback, search, filters, edit, "make task" / "make habit", and Markdown export. A Device page sets up voice transcription, scans for Wi-Fi networks, and holds the display, time and sound settings.
- **Real off with charging:** with the slide switch wired to the display (see the hardware guide), switching off puts the device into deep sleep while USB keeps charging the battery.
- **Status light:** the XIAO's LED lights while recording and flashes for alarms when there's no buzzer.
- **First-run guide** that teaches the three keys.
- A **flash layout** (`partitions.csv`, used automatically) with 2.9 MB for voice notes and two app slots for future over-the-air updates.
- Your v2 tasks, habits, alarms and settings carry over.

---

## The three keys

| | Press | Hold |
|---|---|---|
| **◀** | previous / move up | **back** (on the card deck: screen off) |
| **●** | select / done / start | **record a voice note** (let go to save) |
| **▶** | next / move down | **options** for the selected item |

Value editors (the alarm editor, settings that take a value) are the exception: there, ◀ ▶ change the value (hold to repeat faster), and ● moves on and finally saves.

Every screen shows its keys along the bottom. While recording, ◀ discards the note.

### Cards (home)

| Card | Shows | ● opens |
|---|---|---|
| Today | the clock, the day line, what's next, today's progress | Tasks |
| Notes | latest note and its status | Notes list → transcript → actions |
| Tasks | open tasks (starred first) | Tasks (● done, hold ▶ star/move/delete) |
| Habits | habits, streaks, last 7 days | Habits (● done today) |
| Focus | Pomodoro ring | Focus (◀ ▶ length, ● start/pause, hold ▶ skip/reset) |
| Timer | countdown ring | Timer (◀ ▶ adjust, hold ▶ presets) |
| Stopwatch | time | Stopwatch (● start/stop, ▶ lap/reset) |
| Alarms | next alarm | Alarms (● edit, hold ▶ on/off) |
| Insights | 7-day bar chart | Insights (◀ ▶ switch chart) |
| System | Wi-Fi, web address, voice status | Settings |

On the card deck, hold ▶ for the device menu (screen off, power off, restart, key guide).

---

## Build and flash (Arduino IDE)

1. **ESP32 core:** Boards Manager → *esp32 by Espressif*. Tested with 2.0.17 and 3.3.12.
2. **Library:** Library Manager → **LovyanGFX**, version 1.1.16 or newer.
3. **Tools menu:** Board *XIAO_ESP32S3*, **USB CDC On Boot: Enabled**, **PSRAM: OPI PSRAM**. Leave Erase All Flash disabled to keep your data.
4. Open `ESP32-Handheld.ino` and press **Upload**. That's the whole process; there's no separate file-system upload.

> Replace the whole folder rather than copying files over v2. Then check the pins in `config.h` against your wiring. The defaults match: display D2/D3/D8/D10, keys D0/D4/D5, mic D6/D7/D9.

## First start

1. A short guide shows the three keys.
2. The device joins the Wi-Fi set in `config.h`. If that fails, it opens a hotspot (**handheld-XXXX**, password **handheld**). Open the **System** card → **Wi-Fi & web app** and scan the QR codes: first to join the hotspot, then to open the setup page.
3. In the web app (**http://handheld.local** or the IP shown on the device), go to **Device → Wi-Fi**, scan, pick your network and save.
4. **Device → Voice & transcription:**
   - **Groq** (free tier, fast): create a key at https://console.groq.com/keys, choose "Groq - Whisper", paste the key and press **Save & test**.
   - **OpenAI:** choose "OpenAI - Whisper" and paste an OpenAI key.
   - **Your own computer:** run an OpenAI-compatible Whisper server (for example *speaches*, formerly faster-whisper-server) and enter its `http://…/v1/audio/transcriptions` URL and model name. No key is needed and audio never leaves your network.
5. Hold ● and say "Task: try the new handheld". It appears in Tasks a few seconds later.

### Saying things

| You say | Becomes |
|---|---|
| "Task: buy M3 screws" · "Add a task to…" · "Remind me to…" · "To do…" | task "Buy M3 screws" |
| "Habit: stretch every morning" · "New habit…" · "Start a habit of…" | habit |
| "Note to self…" · "Idea…" · anything else | note (searchable on the web) |
| anything, recorded on the **Tasks** / **Habits** card | task / habit |

Turn this off with *Settings → Voice commands*. Any note can be made into a task or habit later, from the device (note → ●) or the web app.

The device font shows Latin letters only. Transcripts in other languages are kept in full and display correctly on the web app.

---

## Web API

Every `POST` takes form fields and returns the full state (`GET /api/state`).

| Endpoint | Fields |
|---|---|
| `GET /api/state` | device, net, time, settings, voice, tasks, habits, focus, timer, stopwatch, alarms, stats |
| `GET /api/notes` | every note with its transcript (`id created ms state kind text …`) |
| `GET /api/note/audio?id=` | the recording (WAV, 16 kHz mono); add `&download=1` to download it |
| `POST /api/note` | `op=delete/retry/task/habit&id=` · `op=text&id=&text=` |
| `POST /api/voice` | `url model lang key` (the key is never sent back) · `clearKey=1` · `test=1` |
| `POST /api/task` | `op=add&name=` · `op=done&id=&v=` · `op=star/delete/move/rename…` · `op=clear` |
| `POST /api/habit` | `op=add&name=` · `op=done&id=&v=` · `op=rename/delete/move&id=` |
| `POST /api/focus` · `/api/timer` · `/api/stopwatch` | `op=start/pause/toggle/reset/skip/cycle` · `op=set&sec=` · `op=lap` |
| `POST /api/alarm` | `op=set&i=0..4&h=&m=&days=(bit0 = Sunday)&on=&label=` · `op=on&i=&v=` · `op=dismiss/snooze` |
| `POST /api/settings` | `finish` (0 Auto, 1 Paper, 2 Graphite) `accent brightness sleep focus short long cycle snooze sounds click h12 autobreak awake commands keepAudio gain tz` |
| `POST /api/time` | `epoch=` |
| `POST /api/wifi` · `GET /api/wifi/scan` | `ssid=&pass=` · nearby networks |
| `POST /api/system` | `op=find/wake/sleep/restart/factory` · `op=open&card=0..9` |

The API has no password: keep the device on a trusted network.

---

## Customising

- **Pins and features:** `config.h` (mic type, buttons on a resistor ladder, buzzer, battery gauge, power switch).
- **Colours:** the Paper and Graphite palettes and the accents are at the top of `theme.cpp`; layout constants are in `theme.h`.
- **Fonts:** sizes and character sets are listed in `tools/build_fonts.py`. After changing them, run `pip install pillow` and then `python3 tools/build_fonts.py` to regenerate `fonts_data.h`.
- **The web app:** edit `web/index.html`, then run `python3 tools/build_web.py` before uploading. To work on it without the device, run `python3 extras/dashboard-dev/mock_api.py` (add `graphite` to see the dark finish) and open http://localhost:8080.
- **Desktop simulator** (Linux, macOS or WSL): `extras/simulator/build.sh` builds the real UI code for your computer. It clicks through every screen in both finishes, records fake voice notes, runs the logic checks and saves PNG screenshots to `shots/paper` and `shots/graphite`, so you can try a design change without flashing.
- **Adding a card:** write a `Screen` (see `ui_timers.cpp`) and add it to the `CARDS[]` table in `ui_home.cpp`.

## File layout

```
ESP32-Handheld.ino     setup() / loop()
config.h               pins, features, defaults
partitions.csv         flash layout (used automatically)
display.* framebuf.*   ST7789 + flicker-free frame buffer
input.*                3 keys (or one analog pin): press, hold, repeat
power.*                screen timeout, power switch, deep sleep, battery
buzzer.*               sounds, or the status light without a buzzer
mic.* recorder.*       I2S / PDM microphone, background WAV recorder
transcribe.*           Whisper-compatible upload in a background task
notes.*                voice notes: storage, queue, retries, voice commands
textutil.*             command parsing, text cleanup for the device font
tasks.* habits.* focus.* timers.* alarms.* stats.* settings.* storage.* timekeeper.* events.*
net.*                  Wi-Fi, setup hotspot, captive portal, mDNS
web.* web_assets.h     HTTP API + the built-in web app
theme.h theme.cpp      the Paper / Graphite palettes, accents, font roles, layout
fonts_data.h           the anti-aliased fonts (generated by tools/build_fonts.py)
widgets.*              type, numerals, the bookmark, rings, icons, soft keys
ui.*                   navigation, recording overlay, alerts, dialogs
ui_home.cpp            card deck + first-run guide
ui_notes.cpp           notes list and transcript view
ui_lists.cpp           tasks, habits
ui_timers.cpp          focus, timer, stopwatch
ui_alarms.cpp          alarms + editor
ui_system.cpp          insights, settings, web-app QR screen
web/index.html         web app source
tools/build_web.py     packs the web app and its fonts into web_assets.h
tools/build_fonts.py   renders the device fonts into fonts_data.h
tools/fonts/           font sources (SIL Open Font License)
docs/                  hardware guide, wiring diagram, product notes
extras/                desktop simulator, web-app mock server (not compiled by Arduino)
```

## Troubleshooting

| Symptom | Fix |
|---|---|
| Recording shows flat bars / "(no speech)" | Check the mic wiring (SCK D6, WS D7, SD D9, L/R → GND). If L/R goes to 3V3, set `MIC_SLOT_RIGHT 1`. Raise *Settings → Mic sensitivity*. |
| "Too short" | Keep holding ● while you speak; notes under 0.7 s are discarded. |
| "API key rejected" | Paste the key again under Device → Voice and press **Save & test**. |
| "Can't reach the server" | The device has no internet, or the URL is wrong. For a local server, check that your computer's firewall allows the port. |
| "Storage full" | Delete old notes, or turn off *Keep recordings*: transcripts stay, audio is removed. |
| Device keeps going to sleep straight away | `PIN_POWER_SENSE` is set but D1 isn't wired to the display rail. Set it to `-1` and re-upload (hold BOOT while plugging in if needed). |
| Upload fails | Turn the switch ON. If it still fails, hold BOOT while plugging in USB. |
| Colours look inverted | Toggle `TFT_INVERT` / `TFT_RGB_ORDER` in `config.h`. |
| Compile error "LovyanGFX is too old" | Update LovyanGFX in the Library Manager. |
| Colours look banded | There wasn't enough RAM for the full-colour screen buffer. Enable **PSRAM: OPI PSRAM**. |
| `handheld.local` doesn't open | Some Android phones don't support mDNS. Use the IP address shown on the System card. |
