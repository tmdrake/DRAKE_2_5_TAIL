# Drake 2.5 Tail

**Next developer:** start at **[DEV.md](DEV.md)** — locked decisions, bench paths, firmware/app map, and gotchas.

2014 RedBot source is archived here as [`Drakes_New_tail_archive.rar`](Drakes_New_tail_archive.rar) ([notes](ORIGINAL_TAIL.md)). Not part of the ESP32 build.

**This repo is the tails you built** — standalone ESP32 spikes + analog mic + BLE. The **full suit** (Head / paws / hub) stays in Drake 2.0. Later we may add BPM to the suit build and merge repos **if that is still possible**; that is not in scope today.

The 2014 RedBot tail used classic Bluetooth SPP (`$$$` / RN-42). This board is an **ESP32-WROOM-32** — Wi‑Fi **and BLE** are on the chip. Firmware advertises **`TMDrake_2.5`** as a Nordic UART Service (NUS) device so a phone can drive modes the same way Drake 2.0 APP talks to `TMDrake_tail`.

```
Phone (BLE NUS)  →  ESP32 tail  →  11 spikes + mic
USB serial 115200  →  same commands (lab / first bring-up)
```

| | |
|--|--|
| Board | DORHEA ESP32-WROOM-32, CP2102, USB-C — flash as `esp32dev` |
| Also | ESP32-S3 SuperMini (ESP32-S3FH4R2) — env `esp32-s3-supermini`. Pin remap in [HARDWARE.md](HARDWARE.md) |
| USB | **COM5** (Silicon Labs CP210x) on the WROOM-32. SuperMini is native USB CDC (no COM port pinned) |
| BLE name | `TMDrake_2.5` |
| NUS | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| Pins | [HARDWARE.md](HARDWARE.md) |
| Wire format | [APP_INTERFACE.md](APP_INTERFACE.md) |
| BPM / hist | [BPM.md](BPM.md) |
| Dev notes | [DEV.md](DEV.md) |

---

## Two pieces in this repo

| Folder | What it is | What it is not |
|--------|------------|----------------|
| `firmware/` | ESP32 C++ (PlatformIO / Arduino) — LEDs, mic, **BLE**, USB | Not a phone app |
| `app/` | **Flutter** controller (same stack as Drake 2.0 APP) | Not a from-scratch native Gradle app |

### “Wasn’t the other app Gradle?”

**Drake 2.0 APP is Flutter.** The Android build is Gradle — every Flutter Android app has `android/app/build.gradle.kts`. The UI and BLE live in Dart (`lib/`).

Drake 2.5 is the same:

```
app/
  lib/                 ← Flutter / Dart (scan, modes, sliders)
  android/             ← Gradle wrapper (permissions, APK)
    app/build.gradle.kts
```

We did **not** rewrite the controller as a native Kotlin/Gradle app. That would throw away the working BLE link code from Drake 2.0. 2.5 is a thinner Flutter UI: device picker, one screen, no Head/fan/eyes.

---

## BLE (yes, the ESP32 does this)

ESP32-WROOM-32 = dual-mode Bluetooth (Classic + **BLE 4.2**). Firmware uses **NimBLE** (not classic SPP, not Wi‑Fi).

On boot it:

1. Advertises name `TMDrake_2.5`
2. Exposes NUS RX (phone writes commands) + TX (tail notifies `STAT` / `HBACK` / `SPEC` / `BHIST`)
3. Speaks the same text language over USB 115200

Drake 2.0 APP will also see this tail (it matches NUS and names containing `TMDrake`). Use **Drake 2.5** if both tails are on — it shows a list instead of grabbing the strongest RSSI.

---

## Flash firmware

`pio run` builds both boards. Flash one env.

WROOM-32 (CP2102 → COM5):

```bash
cd firmware
pio run -e esp32dev -t upload
pio device monitor -b 115200
```

ESP32-S3 SuperMini (native USB, no CP2102). 5 V WS2812 data on GPIO13 needs a one-way single-transistor 3.3-to-5 V level shifter. See [HARDWARE.md](HARDWARE.md).

```bash
cd firmware
pio run -e esp32-s3-supermini -t upload
pio device monitor -b 115200
```

You should see:

```
Drake 2.5 Tail
USB 115200 · BLE TMDrake_2.5 · BPM on · type ?
BLE advertising TMDrake_2.5
```

Type `?` in the serial monitor, then `M5` (breathe) or `T0` (purple solid).

Arduino IDE alternative: board **ESP32 Dev Module**, libraries **NimBLE-Arduino** + **Adafruit NeoPixel**. PlatformIO is the supported path.

---

## Screens

USB TUI (COM5) and Drake 2.5 on the S20+. Spectrum bars are live FFT; gold is the selected **K** trigger. BPM hist is the 22-bar IOI strip (70–180). MAX9814 is on GPIO 4 / 36 / 32 / 33.

| USB TUI | Phone app |
|:-------:|:---------:|
| ![TUI](docs/tui.svg) | ![App](docs/app.png) |

## USB TUI (firmware bench)

Close any Serial Monitor first (COM5 is exclusive).

```bash
pip install -r tools/requirements.txt
python tools/tail_tui.py
python tools/tail_tui.py -p COM5
python tools/tail_tui.py --list
```

`0`–`9` mode · `a` blackout · `x` Equalizer · `p` Police · `w` inject SRC · `i`/`o` GAIN/AR · `k`/`K` trigger band · `[` `]` brightness · `t` theme · `l` flash · `:` raw cmd · `q` quit.

Live column shows **BPM + conf** and a **hist** sparkline (22 bars, 70–180). `SPEC` / `BHIST` are not in the log. After a firmware flash, quit and relaunch — COM5 is exclusive.

## Run the app

```bash
cd app
flutter pub get
flutter run
```

Phone: Scan → tap **TMDrake_2.5** → modes (incl. Equalizer + Police + **Beat**) / color wheel / spectrum **K** / inject SRC / **BPM + 22-bar hist** / Drive LEDs from BPM / Mic vs G.

App version **0.3.2**. Package `com.tmdrake.drake_2_5_app`.

---

## Modes

| ID | Name | ID | Name |
|----|------|----|------|
| 0 | Sound Phase | 6 | Dragonfire |
| 1 | Sound Pulse | 7 | Sparkle |
| 2 | VU Meter | 8 | Wave |
| 3 | Rainbow | 9 | Solid |
| 4 | Comet | 10 | Blackout |
| 5 | Breathe | | |

2.5 extras (not 0–10 ids): **`EQ`** Equalizer · **`P`** Police · **`BEAT`** pulse on locked BPM · **`SRC0–2`** Phase/Pulse inject (mic / mix / K).  
Also: `L` flash · `Z` reboot · `GN0–2` / `AR0–2` MAX9814 · `U`/`u`/`v` UV reserved.  
`R` still works on USB/TUI (animation reset). The **2.5 app has no Resync** — that was suit-wide Head/paws lock. Later maybe one app for the whole suit.

`T` / `C` update the palette only — they do **not** jump to Solid.

---

## Mic (MAX9814)

No 2.0 159 Hz LPF. VDD **GPIO 4**, OUT **GPIO 36**, GAIN **GPIO 32**, AR **GPIO 33**. `GN0–2` / `AR0–2` persist in NVS. M0/M1 gate on broadband `Mic`; inject source is selectable. BPM uses **K0–K2 flux**, not `Mic`. See [HARDWARE.md](HARDWARE.md) and [BPM.md](BPM.md).

## Bench first

1. Confirm 30-pin vs 38-pin on the DORHEA module.
2. Spikes: GPIO **13**, default 11× WS2812 GRB 800 kHz. 2014 parts were WS2811 RGB 400 kHz — if colors are wrong, edit `firmware/src/pins.h`.
3. Mic: OUT **36**, VDD **4**, GAIN **32**, AR **33**. 3.3 V Adafruit-style only.
4. Do not power a full strip from the DevKit USB 5 V pin.

http://tmdrake.com
