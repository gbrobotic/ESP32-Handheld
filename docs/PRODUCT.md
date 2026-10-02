# From prototype to product

Notes on turning the handheld into something people would buy. They're ordered by how much difference each makes to the product, not by effort.

## What makes it different

Most gadgets in this space are smart watches or AI pins. This device sits between a notebook and a phone:

1. **One gesture to capture.** Hold the middle key anywhere, speak, let go. No unlocking, no app, no wake word. It's the hero interaction, so build the whole product and the marketing around it.
2. **Voice that files itself.** "Task …" or "habit …" lands in the right list. The rest is searchable text on the web app.
3. **No phone app.** The device hosts its own web app, so you can use it from any browser on the same Wi-Fi, with no account or cloud lock-in. Transcription can even run on the user's own computer, which is a strong privacy story.
4. **A recognisable look.** The Folio design: a Paper finish by day and a Graphite finish at night, serif numerals, and an accent bookmark that runs down the screen while you speak. The same on the device and the web. Keep it that strict; consistency is what makes it look expensive. The bookmark also works as a physical detail: an accent-coloured ribbon or tab on the enclosure.

## Firmware roadmap

| Next step | Why |
|---|---|
| **AI filing with an LLM** | Send the transcript to an OpenAI-compatible chat endpoint (Groq, OpenAI or a local model) and get back JSON: type, title, due time. "Remind me at six to call mom" then becomes a task **plus** an alarm. It reuses the HTTP client in `transcribe.cpp`. |
| **Daily recap** | Each evening: focus minutes, tasks done, habits kept, plus one-line summaries of the day's notes. Show it on the device and the web. |
| **Over-the-air updates** | The flash layout already has two app slots; add an upload button on the Device page. Essential once units are in other people's hands. |
| **Wi-Fi only when needed** | Connect, sync and transcribe, then switch the radio off. Probably the biggest single battery-life win. |
| **Backlight off with the screen** | Needs the backlight on a pin (Builds B/C); turns idle draw from tens of mA into a few. |
| **Calendar / reminders sync** | Export tasks as an iCal feed (`/tasks.ics`) so they show up on the phone. |
| **Security** | A web app password, a unique setup-hotspot password per device (set `SETUP_AP_PASS ""`), and HTTPS certificate pinning for the transcription service (it uses an encrypted connection without checking the certificate today). |
| **Longer offline recording** | IMA-ADPCM compression (4×, decoded during upload) or the Sense's microSD slot. Flash holds about 90 s of untranscribed audio today. |

## Hardware for a sellable unit

- **Custom PCB with an ESP32-S3 module** (e.g. ESP32-S3-MINI-1 with PSRAM). You get far more GPIOs, so the switch, buzzer and battery gauge all fit, and the BOM is cheaper than a XIAO.
- **A charger with power-path** (e.g. BQ24072/BQ24075, or MCP73871) plus a load switch on the 3V3 rail, so "off" is truly off and the device can run from USB with a flat battery.
- **Fuel gauge** (MAX17048) for an honest battery %.
- **Haptics:** a small LRA or coin vibration motor feels more premium than a buzzer and is silent in meetings.
- **The mic behind a proper acoustic port** with a mesh, away from the speaker/buzzer and buttons. Mechanical clicks show up clearly in recordings.
- **ESD protection** on the buttons and USB, and a good USB-C connector with 5.1 kΩ CC resistors.
- **Enclosure:** CNC aluminium or a matte-black injection-moulded shell, with one accent-coloured middle key as the signature.

## Before you sell it

- **Radio certification** (FCC in the US, CE/RED in Europe, WPC/ETA in India). A pre-certified module helps, but the finished product still needs testing.
- **Battery safety:** buy cells with protection circuits and the UN38.3 test summary (needed to ship lithium batteries).
- **Privacy:** recordings leave the device when a cloud transcription service is used. Say so clearly, offer the local-server option, and don't keep audio longer than needed (there's a "Keep recordings" setting).
- **API keys:** don't ship your own key inside the firmware. Each user brings theirs, or you run a small proxy service that you control and bill for.
