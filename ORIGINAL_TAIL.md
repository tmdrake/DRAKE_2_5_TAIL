# Original 2014 tail (archive)

**File:** [`Drakes_New_tail_archive.rar`](Drakes_New_tail_archive.rar)

This is the **Drakes_New_tail** Arduino / RedBot sketch from 2014 (the stolen tail). It is **not** built or flashed by this repo. Keep it for notes, personality, and a possible future port of leftover ideas (police, UV, bump, accel color).

Do not treat it as current firmware. 2.5 is a rewrite on ESP32 + BLE NUS. See [DEV.md](DEV.md).

## What is inside (as archived)

| File | Role |
|------|------|
| `Drakes_New_tail.ino` | Setup/loop, NeoPixel 11× WS2811 400 kHz RGB, RN-42 SPP, EEPROM |
| `Background_loop.ino` | Purple breathe (`fading`) |
| `sound_activate.ino` | Mic chase (`soundloop`) — uses `delay()` |
| `sound_vu.ino` | Single-pixel VU |
| `color_1.ino` | Random chase + accel RGB |
| `police_mode.ino` | Red/blue bounce |
| `xmas_fading.ino` | Random colors |
| `menu.ino` | Serial: `L` `U`/`D`/`u`/`v` `s` `M` |
| `EEPROMAnything.h` | EEPROM blob helper |

## Hardware it assumed (do not copy pin numbers)

- SparkFun RedBot (ATmega328, 5 V)
- 11 spikes, pin 8, `NEO_RGB + NEO_KHZ400`
- UV PWM pin 6, mic A0, mic power pin 4
- RedBot accelerometer
- Classic Bluetooth SPP (`$$$` / `SN,Drake Dragon`) — **not BLE**

## Extract

Windows: open the `.rar` (7-Zip / WinRAR).  
Do not unzip into `firmware/` — keep it a side archive.
