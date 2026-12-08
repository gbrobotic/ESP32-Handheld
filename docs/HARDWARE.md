# Hardware guide

![Pin map and power switch](wiring.png)

The XIAO ESP32-S3 has 11 usable pins (D0-D10). Your build — display, three buttons and an I2S mic — uses 10, and the power-switch sense takes the last one. Pins are set in `config.h`; this guide explains the default plan and what to change when you add parts.

---

## Build A: what you have now (the default `config.h`)

| Pin | Connects to | Notes |
|---|---|---|
| D0 | ◀ PREV button → GND | internal pull-up |
| D1 | power-switch sense | see "Charging and the switch" |
| D2 | display DC | |
| D3 | display CS | |
| D4 | ● SELECT button → GND | also wakes the chip from soft power-off |
| D5 | ▶ NEXT button → GND | |
| D6 | mic SCK (BCLK) | GPIO43 — needs **USB CDC On Boot: Enabled** |
| D7 | mic WS (LRCL) | GPIO44 — same |
| D8 | display SCL (SCK) | |
| D9 | mic SD (data) | |
| D10 | display SDA (MOSI) | |
| GPIO21 | the XIAO's own orange LED | lights while recording, flashes for alarms and timers |
| 3V3 | mic VDD, and the power switch | |
| GND | display, mic, buttons, mic L/R | |
| BAT+ / BAT- (back) | LiPo battery | always connected |

**Display (ST7789, 240×320):** VCC, BLK (backlight) and RES go to the switched display rail (or straight to 3V3 until the switch is rewired). The backlight can't be dimmed or switched off on this build because it has no pin of its own.

**Microphone (INMP441):** VDD → 3V3, GND → GND, L/R → GND, SCK → D6, WS → D7, SD → D9. If you tie L/R to 3V3 instead, set `MIC_SLOT_RIGHT 1`.

**No buzzer in Build A.** No pin is left for one, so alarms, timers and focus sessions wake the screen and flash the XIAO's LED. Build B or C adds sound.

---

## Charging and the switch

### Why it doesn't charge while "off" now

The XIAO's charger only works while the battery is connected to the BAT pads. With the slide switch in the battery wire, the battery is disconnected when the switch is OFF, so it can't charge. When the switch is ON it charges, but the device boots and runs, because USB power always starts the ESP32.

### The fix (one wire, no new parts)

1. Solder the battery **directly** to BAT+ / BAT- on the back of the XIAO.
2. Move the slide switch so it switches the **display**: `3V3 → switch → display VCC + BLK + RES`. That's the switched display rail.
3. Run a wire from the switched display rail to **D1**, through a 1 kΩ resistor. A plain wire also works; the resistor is just protection.
4. In `config.h`, set `#define PIN_POWER_SENSE D1` (leave `POWER_SENSE_ON_LEVEL HIGH`).

What happens:

| Switch | Screen | Firmware | Battery |
|---|---|---|---|
| OFF, no USB | off (no power) | deep sleep, tens of µA | lasts months |
| OFF, USB in | off | deep sleep | **charges** (the XIAO's charge LED shows it) |
| ON | on | running | charges if USB is in |

Switching ON wakes the chip, and it boots in about a second. A recording in progress is saved before it sleeps.

> **Set `PIN_POWER_SENSE` only after rewiring.** If D1 isn't connected to the display rail, the firmware reads "switch off" and keeps putting itself back to sleep. To recover, set it back to `-1`, hold BOOT while plugging in USB, and upload again.
>
> **Upload with the switch ON.** In deep sleep the USB port is off, so the Arduino IDE can't reset the board. If an upload ever fails, hold the XIAO's BOOT button while plugging in USB.

**Without the switch** (`PIN_POWER_SENSE -1`), use *Settings > Power off*. The chip deep-sleeps and charges, and a press of the 0 V key wakes it (the bottom key with the resistor ladder, ● with separate key pins). On Build A the backlight is wired to 3V3, though, so it stays lit while "off". Rewiring the switch fixes that.

**Alternative wiring:** with a double-pole (DPDT) switch, you can use the second pole to connect D1 to GND when the switch is ON. Set `POWER_SENSE_ON_LEVEL LOW` for that.

---

## Build B: three buttons on one pin (adds sound and a battery gauge)

Put all three buttons on one analog pin with a resistor ladder. That frees two pins.

```
3V3 ── 10k ──┬── D0
             ├── PREV ─────────── GND
             ├── SELECT ── 4.7k ── GND
             └── NEXT ──── 15k ─── GND
```

| Setting | Value |
|---|---|
| `BUTTONS_LADDER` | `1` |
| `PIN_BTN_LADDER` | `D0` |
| `PIN_BUZZER` | `D4`: active buzzer or a small vibration motor, through an NPN transistor (e.g. S8050) or a logic-level MOSFET |
| `PIN_BATTERY` | `D5`: LiPo+ → 100k → D5 → 100k → GND |

The ladder thresholds are `LADDER_*_MV` in `config.h`. If a key is misread, open the Serial Monitor and compare the millivolts with those values. Only one key can be read at a time on a ladder, which this interface never needs. PREV (0 V) is the key that wakes the chip from soft power-off.

---

## Build C: XIAO ESP32-S3 **Sense** (recommended for the product)

The Sense version has a digital (PDM) microphone on GPIO 41/42, which aren't among the 11 D pins. It also has a microSD slot.

| Setting | Value |
|---|---|
| `MIC_TYPE` | `MIC_PDM` |
| D6, D7, D9 | free → buzzer, battery gauge, dimmable backlight (`PIN_TFT_BL`, through a transistor) |

You save the external mic and three wires. The microSD slot could hold hours of audio later; this firmware stores notes in flash for now.

---

## Board settings (Arduino IDE)

| Setting | Value |
|---|---|
| Board | XIAO_ESP32S3 |
| USB CDC On Boot | **Enabled** (D6/D7 are the serial pins otherwise) |
| PSRAM | **OPI PSRAM** (strongly recommended: the screen buffer moves there, leaving RAM for HTTPS uploads) |
| Partition scheme | ignored: `partitions.csv` in the sketch folder is used automatically |
| Erase All Flash Before Sketch Upload | Disabled (keeps your tasks, habits and settings) |

---

## Power, roughly

These are estimates for planning, not measurements.

| State | Draw |
|---|---|
| Screen on, Wi-Fi connected | 80-120 mA |
| Recording + uploading | 120-200 mA peaks |
| Screen timed out (Build A, backlight still on) | 50-80 mA |
| Screen timed out (backlight on a pin) | 30-50 mA |
| Switch OFF / powered off | tens of µA |

A 1000 mAh cell gives a long working day. The biggest wins for battery life are turning the backlight off with the screen (Builds B and C) and switching Wi-Fi off between syncs. Both are on the roadmap in `docs/PRODUCT.md`.
