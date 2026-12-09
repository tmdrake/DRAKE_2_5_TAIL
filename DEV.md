# Notes for the next developer

Read this before changing firmware or the phone app.

This repo is **Drake 2.5 Tail** — a standalone ESP32 tail (spikes + mic + BLE). It is **not** a fork of the 2.0 suit hub and **not** a line-by-line port of the 2014 Arduino sketch.

---

## What we already decided (do not reopen without asking)

| Decision | Why |
|----------|-----|
| **This repo = built tails** | Standalone ESP32 tails (spikes + mic + BLE). No Head, no PAWB, no ESP-NOW, no ASK. App has no **Resync**. The **full suit** lives in the 2.0 tree. Do **not** merge repos or fold BPM into the suit build **today**. Later (roadmap): BPM/BEAT on the Drake Suit Build; merge only if it still makes sense then. |
| **Keep 2.0 mode names 0–10** | Drake 2.0 APP labels stay honest. Police is extra command `P`, not mode 6 |
| **BLE NUS + APP_INTERFACE v2.0 text** | Phone and USB share one parser (`processCommand`) |
| **Advertise `TMDrake_2.5`** | Distinct from `TMDrake_tail`. 2.0 APP will still *see* it (name contains `TMDrake` + NUS) |
| **New Flutter app in `app/`** | Same TMDrake look as 2.0 (head, Impeller ambient, purple/cyan). Thinner UI + **device picker**. After first tap, **Keep tail linked** saves the ID and auto-reconnects |
| **UV / IMU later** | Pins reserved. Commands stubbed. Owner thinks they have an IMU; confirm chip first |
| **MAX9814 VDD = GPIO 4** | Stay on 4. Neighbors of GPIO 36 cannot source power. |
| **MAX9814 GAIN = GPIO 32, AR = GPIO 33** | First output pins on the VP row. Tristate (`GN0–2` / `AR0–2`), NVS. Not 34/35 (input-only). |
| **BPM** | Add-on on this 2.5 tail (not a 2.6 product). Flux on K0–K2 + IOI histogram. STAT `BPM`/`Conf` + `BHIST` + extra `BEAT` (pulse on locked grid, off by default, not NVS). App 0.3.2 + TUI `y`. [BPM.md](BPM.md) |
| **CPU 240 MHz** | Default. Fine in the tail for now. Owner has underclocked ESP32 in the past to run cooler — only if die heat becomes a problem. Do not drop clock “for fun.” |
| **Die temp later** | Chip sits **inside the tail**, so internal TSENS (crude die °C) may be worth a STAT token if it runs hot. Not wired, not in firmware yet. Not a room thermometer. |

---

## Two products (keep the trees separate)

| Product | Repo | What it is |
|---------|------|------------|
| **Tails you built** (this repo) | [tmdrake/DRAKE_2_5_TAIL](https://github.com/tmdrake/DRAKE_2_5_TAIL) | Standalone tail: 11 spikes + MAX9814 + BLE NUS. App `com.tmdrake.drake_2_5_app`. BPM / `BHIST` / `BEAT` live **here**. |
| **Full suit** | [tmdrake/DRAKE_2_0_TAIL](https://github.com/tmdrake/DRAKE_2_0_TAIL) + Drake 2.0 APP (`com.tmdrake.drake_2_0_app`) | Hub: BLE + ESP-NOW Head + ASK paws. No BPM yet. |

Both APKs can live on the same phone. They are **different applicationIds**.

**Later (not today):** add the BPM / `BEAT` piece to the Drake Suit Build so the full suit can lock tempo too. **Merging the repos is allowed if it still helps then** (one firmware family, one app, or a shared `bpm.cpp`). Do not start that merge, do not copy this FFT/BPM into 2.0, and do not turn this tail-only screen into a suit remote until that project is explicit.

Related history (notes only, do not mix into either product):

| Tree | Path | Role |
|------|------|------|
| **2014 tail** | [`Drakes_New_tail_archive.rar`](Drakes_New_tail_archive.rar) + [ORIGINAL_TAIL.md](ORIGINAL_TAIL.md) | Stolen RedBot + RN-42 SPP. Personality only. Blocking `delay()`, classic BT |
| **2.0 phone app** | `C:\Users\drago\Desktop\Drake APP` | Flutter. Auto-grabs strongest NUS / `TMDrake*` |

The 2.0 APP is **Flutter**. `android/` is just Gradle wrapping the APK. Do not rewrite 2.5 as native Kotlin unless someone explicitly wants that.

---

## This bench (as of 2026-08)

| Item | Value |
|------|--------|
| Board | DORHEA ESP32-WROOM-32, 30-pin, CP2102, USB-C ([B0CRB5GSQV](https://www.amazon.com/dp/B0CRB5GSQV)) |
| Chip flashed | **ESP32-D0WDQ6 rev 1.1** — WiFi + BT, dual core, 40 MHz crystal |
| MAC | `8C:4F:00:AD:85:4C` |
| USB | Silicon Labs CP210x → **COM5** |
| Phone used | Samsung **SM-G986U** (S20+ 5G), Android 13, serial `R5CN21FMDYE` |
| Flutter | `C:\Users\drago\flutter\bin\flutter.bat` (3.44.8) — not on PATH |
| PlatformIO | `C:\Users\drago\AppData\Roaming\Python\Python314\Scripts\pio.exe` — not on PATH |
| ADB | `C:\Users\drago\AppData\Local\Android\Sdk\platform-tools\adb.exe` |

Some Amazon units shipped as 38-pin and do not fit the 30-pin breakout. Count pins on the module in your hand.

---

## Firmware map

```
firmware/src/
  main.cpp        loop: USB + mic + modes + BLE + NVS debounce
  pins.h          ONLY file to edit for wiring / LED chip / name
  commands.cpp    USB and BLE both call processCommand()
  ble_nus.cpp     NimBLE NUS, name TMDrake_2.5
  modes.cpp       non-blocking millis() frames — never add delay() here
                  M0/M1 = 2.0 soundloop. G wakes. SRC0/1/2 = mic / mix / K inject.
                  Idle = 2.0 fading() purple pulse @ 50 ms (not Speed, not theme).
  mic.cpp         2.0 envelope: AC vs measured DC + floor + excess (VU / gate)
  spectrum.cpp    I2S ADC 20 kHz, 512 FFT on core 0, 16 bands; calls bpmOnFrame
  bpm.cpp         kick flux K0–K2 + IOI histogram → STAT BPM/Conf + BHIST
                  extra BEAT pulses palette on locked grid (modes.cpp case 13)
  leds.cpp        brightness scale + flash overlay
  settings.cpp    NVS namespace "drake25"
```

Platform: `espressif32@6.9.0` (Arduino-ESP32 **2.0.17**) + **NimBLE-Arduino 1.4.3**.

Do **not** bump to Arduino-ESP32 3.x / NimBLE 2.x without rewriting `ble_nus.cpp` callbacks (`onWrite` / `onSubscribe` signatures changed).

### Flash / serial

```powershell
$env:Path = "C:\Users\drago\AppData\Roaming\Python\Python314\Scripts;" + $env:Path
cd firmware
pio run -t upload          # upload_port = COM5
python ..\tools\tail_tui.py
```

Boot log must include:

```
Drake 2.5 Tail
USB 115200 · BLE TMDrake_2.5 · BPM on · type ?
BLE advertising TMDrake_2.5
```

**DTR/RTS:** opening the COM port with DTR/RTS asserted drops the chip into download mode (`waiting for download`). The TUI forces `dtr=False, rts=False`. If serial looks like garbage + `waiting for download`, reset with GPIO0 high / EN pulse, or unplug USB.

**COM5 is exclusive.** Close Serial Monitor / TUI before `pio run -t upload`, and vice versa.

### Do not copy from 2014

- RN-42 `$$$` / `SN,Drake Dragon`
- `delay()` inside mode loops (ESP32 loop WDT)
- RedBot accel library
- EEPROMAnything → use NVS (`settings.cpp`)
- `NEO_RGB + NEO_KHZ400` unless the strip is actually WS2811

Wrong `LED_PIXEL_TYPE` = swapped colors. Prove with `C255,0,0` (must be red).

---

## Phone app map

```
app/lib/
  main.dart
  ui/home_page.dart     one screen: scan list → modes / theme / mic / BPM hist
  ble/tail_link.dart    NUS + HB every 2s + STAT / SPEC / BHIST parse + picker
  ble/nus_constants.dart  appVersionLabel 0.3.2
  ble/tail_state.dart   mode labels 0–10 (2.0 names) + bhist[22]
```

Package: `com.tmdrake.drake_2_5_app`  
Version: **0.3.2+5**  
Launcher label: **Drake 2.5**

```powershell
cd app
& "C:\Users\drago\flutter\bin\flutter.bat" build apk --debug
& "C:\Users\drago\AppData\Local\Android\Sdk\platform-tools\adb.exe" devices
& "C:\Users\drago\AppData\Local\Android\Sdk\platform-tools\adb.exe" install -r build\app\outputs\flutter-apk\app-debug.apk
```

**Keep tail linked** (default ON after first successful connect):

- Saves `tail_remote_id` + name in SharedPreferences
- On next launch, connects by ID (no “grab strongest RSSI”)
- Backoff reconnect on drop; resume from background pokes `HB`
- **Forget saved tail** clears prefs
- No Android foreground service yet (2.0 APP has one). OS may pause BLE if the app is swiped away.

Steal BLE stability ideas from Drake 2.0 APP (`BleLinkService`) if GATT 133 shows up: settle delay, write-without-response, soft STALE before hard reconnect. Do not copy Head/fan/eyes UI.

---

## Wire format (short)

Full contract: [APP_INTERFACE.md](APP_INTERFACE.md).

```
Phone →  M0-10  B  V  S  G  A  E/e  C  T  K0-15  SRC0-2  GN0-2  AR0-2  EQ  P  BEAT  HB  L  R  Z  ?
Tail  →  HBACK Seq:n U:sec
Tail  →  STAT M: B: V: S: G: A: E: C:r,g,b T: Mic: K: SRC: GN: AR: EQ: P: BEAT: BPM: Conf: HeadB:0 HeadT:0 U: Seq:
Tail  →  SPEC 16× 0–255 ~30 Hz
Tail  →  BHIST 22× 0–255 ~5 Hz  (5 BPM/bar, 70–180, peak-norm)
```

Head commands `F*` `I` `D` are accepted and ignored. STAT always stubs `HeadB:0 HeadT:0`.

2.5 extras: `P`/`P1`/`P0` police (not mode 6). `EQ` 16-band paint on 11 spikes. `BEAT`/`BEAT1`/`BEAT0` pulse on locked BPM (not NVS; parse before `B`). `SRC0–2` M0/M1 inject (mic / mix / K; **gate stays mic**). `GN0–2` / `AR0–2` MAX9814 (GPIO 32/33, NVS). `T`/`C` recolor only — do **not** switch to M9. `U`/`u`/`v` print `UV reserved`.

Old NVS `G=300` (FFT-scale default) is migrated to `40` on load.

NVS namespace `drake25` (1.5 s debounce after last change):

| Saved | Not saved |
|-------|-----------|
| mode, B, V, S, G, A, E | EQ, Police, BEAT extras |
| r, g, b, T, K | BPM / Conf / BHIST (live only) |
| GN, AR, SRC | |

---

## Roadmap (not started)

1. Confirm spike chip (WS2812 vs leftover 2014 WS2811) with RGB test (`C255,0,0` must be red).
2. BPM / `BEAT` on **this tail** is on the bench ([BPM.md](BPM.md)). Optional later on the tail: persist `BEAT`; beat-sync VU; “lock this BPM” if Conf ≥ 50 for 2–3 s. Do not persist the tempo number.
3. **Drake Suit Build (later, not this session):** port BPM / `BHIST` / `BEAT` onto the full suit so Head/paws can follow tempo. Investigate **merging repos** then (shared `bpm.cpp`, or one app) **if it is still possible and useful**. Until that project starts: this repo stays tails; 2.0 stays the suit hub. Do not copy files across now.
4. UV PWM on GPIO 25 + live `U`/`u`/`v`.
5. IMU on 21/22 once the chip is identified (not RedBot). Bump flash + optional accel color extra.
6. Optional STAT die temp if the enclosed chip runs hot. Then underclock only if that number is ugly. Hall shares GPIO 36/39 — do not enable it on this board (mic is 36).
7. **Next PCB:** break out leftover sensors (touch, hall on a pin **other than 36**, optional external analog temp). Keep 21/22 I2C. [HARDWARE.md](HARDWARE.md).
8. Optional keep-linked foreground service in the Flutter app.
9. **All-in-one app** (maybe, with #3): one phone UI for tail + Head + paws. Bring back Resync / suit phase lock, ESP-NOW, ASK.
10. **Log / dB mic + gate** (maybe, do not rush): envelope is **linear** peak-abs + peak-relative. **LED brightness already tracks the music well without compression** — leave inject/VU linear. `STAT Mic` and `G` are the **same EMA count** (wake if Mic > G). The app Mic bar is that pair with a white G tick. VU/inject is a **different** 0–1 excess/peak. If we add dB, put it on the Mic/G meter only.

Mic wiring, 16-band FFT, `K` trigger, `SRC` inject, Equalizer, Police, hue wheel, no-Resync app, BPM readout + `BHIST` + `BEAT` extra, and GitHub (`tmdrake/DRAKE_2_5_TAIL`) are **done**.

---

## If something is broken

| Symptom | Check |
|---------|--------|
| `waiting for download` | DTR/RTS; unplug; TUI not opening in flash mode |
| No COM port | CP2102 VCP driver |
| Colors wrong | `LED_PIXEL_TYPE` in `pins.h` |
| Mic stuck / noisy | Pin must be ADC1 (36). ADC2 dies when BLE is on |
| M0/M1 stay on purple pulse | `E=1` and `G` above quiet `Mic` (default 40). Sound detect off = idle only |
| Theme/color jumps to Solid | Fixed: `T`/`C` no longer set M9. Update firmware + app |
| Idle EQ bars dance | Per-band floor + `|sample−DC|` deadband. Try `GN1` (50 dB) if hissy |
| Drake 2.0 APP grabbed this board | Expected — it matches any `TMDrake*` / NUS. Use Drake 2.5 picker |
| `flutter` / `pio` / `adb` not found | Not on PATH — use the full paths in the bench table |
| `pio` toolchain download fails | Retry; first install needed espressif32 6.9.0 xtensa 8.4.0 |
| App install “apk does not exist” | `flutter build apk --debug` first; `flutter install` looks for *release* |
| TUI shows BPM number but no hist | Restart TUI after pull/flash (`q` then `python tools/tail_tui.py`). Hist is the **hist** row under BPM, not the log (`BHIST` is skipped like `SPEC`). Empty bins are `·`. Conf does not gate bars. The Live snapshot must copy `bhist` (fixed in 0.3.2). |
| Beat extra on but no pulse | Needs a **locked** BPM (`BPM` 70–180). Unlocked = dim palette only. Tap **Drive LEDs from BPM** / Beat tile / TUI `y`. Firmware must include `BEAT` (boot line still `BPM on`). |
| TUI missing after `pio upload` | Upload needs COM5 exclusive — the TUI was killed. Relaunch it. |
| Phone has hist, TUI doesn’t | Firmware is fine (BLE `BHIST` works). TUI script is stale or clipped — restart from `tools/tail_tui.py`. |
