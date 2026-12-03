# Drake 2.5 — Hardware

**Board:** DORHEA ESP32-WROOM-32, 30-pin DevKit, CP2102, USB-C
([Amazon B0CRB5GSQV](https://www.amazon.com/dp/B0CRB5GSQV)). Flash as **ESP32 Dev Module** / PlatformIO `esp32dev`.

**Radio:** the module is **Wi‑Fi + Bluetooth Classic + BLE**. Drake 2.5 uses **BLE only** (NimBLE NUS). Classic SPP from the 2014 RN-42 is gone. Wi‑Fi is unused.

**USB (this bench):** Silicon Labs CP210x → **COM5**.

**Chip on the current board (esptool, 2026-04):** ESP32-D0WDQ6 rev 1.1, 40 MHz crystal, MAC `8C:4F:00:AD:85:4C`. Features report **WiFi + BT**.

Some units in that listing shipped as 38-pin and do not fit the 30-pin breakout. Count the pins on the module in your hand.

## Pin map (`firmware/src/pins.h`)

| Function | GPIO | Notes |
|----------|------|--------|
| Spike data | **13** | Leaves 21/22 free for later I2C IMU |
| Mic analog | **36** (VP, ADC1_CH0) | MAX9814 OUT |
| Mic power / VDD | **4** | Stays here. Driven HIGH at boot. |
| Mic GAIN | **32** | 3-state: Hi-Z / GND / 3.3 V. NVS `GN`. |
| Mic AR | **33** | 3-state: Hi-Z / GND / 3.3 V. NVS `AR`. |
| UV PWM | **25** | Reserved — not driven in v1 |
| IMU SDA / SCL | **21 / 22** | Reserved |
| Onboard LED | **2** | Bring-up |

Do **not** put the mic on an ADC2 pin (0, 2, 4, 12–15, 25–27). WiFi/BLE owns ADC2.

## Spikes

Default in firmware:

```
NUM_LEDS = 11
NEO_GRB + NEO_KHZ800   // WS2812
```

The 2014 tail was **11 × WS2811, NEO_RGB, 400 kHz**. Wrong flags = swapped colors. Confirm with:

```
T0          # purple theme
C255,0,0    # must be red
C0,255,0    # must be green
C0,0,255    # must be blue
```

If colors are rotated, change `LED_PIXEL_TYPE` in `pins.h` only.

## Power

- Pixels want a **separate 5 V rail** and common GND with the ESP32.
- Do not run 11 LEDs at full white off the DevKit USB 5 V pin.
- Spike data is 3.3 V. A 5 V strip needs a one-way single-transistor 3.3-to-5 V level shifter on the data line.

## Mic — MAX9814, 5-pin breakout (locked)

Adafruit-style AGC electret. **3.3 V only** into GPIO 36. **No** 2.0 10 kΩ + 0.1 µF LPF.

The five pads:

| Pad | Must wire? | ESP32 |
|-----|------------|--------|
| **VDD** | yes | **GPIO 4** (held HIGH at boot) or the 3.3 V pin |
| **GND** | yes | GND |
| **OUT** | yes | **GPIO 36** (VP) |
| **GAIN** | yes (DevKit) | **GPIO 32** — firmware tristate |
| **AR** | yes (DevKit) | **GPIO 33** — firmware tristate |

GPIO **34 / 35** sit closer to 36 but are **input-only** (no Hi-Z drive). GAIN/AR live on **32 / 33**, the first output pins on that row. VDD stays on **4**.

### GAIN (3 options, command `GN0`–`GN2`, NVS)

| `GN` | GAIN pad | Gain | When |
|------|----------|------|------|
| **0** (default) | **float** (GPIO 32 Hi-Z) | **60 dB** | quiet room; start here |
| **1** | **GND** (GPIO 32 LOW) | **50 dB** | a bit less hiss / AGC pumping |
| **2** | **VDD** (GPIO 32 HIGH) | **40 dB** | loud DJ / if FFT bars peg |

This pad is **not** GPIO 4. GPIO 4 is only VDD.

### AR (3 options, command `AR0`–`AR2`, NVS)

| `AR` | AR pad | Attack / release |
|------|--------|------------------|
| **0** (default) | **float** (GPIO 33 Hi-Z) | 1:4000 |
| **1** | **GND** (GPIO 33 LOW) | 1:2000 |
| **2** | **VDD** (GPIO 33 HIGH) | 1:500 |

Start at `GN0` / `AR0`. Saved in NVS with the other sliders; TUI `i` / `o` and the app Mic chips cycle them.

**Why not 34 / 35?** Input-only — they cannot drive GND or 3.3 V. ESP32 **0–33** can: `INPUT` + pull disabled = float, `OUTPUT LOW`, `OUTPUT HIGH`.

GPIO 4 as VDD is OK: MAX9814 draws a few mA. `digitalWrite(4, HIGH)` is already in `spectrumBegin()`.

OUT is biased ~**1.25 V** on a 0–3.3 V swing. 12-bit mid is `1.25/3.3×4095 ≈ 1551` (same `OFFSET` as Drake 2.0 — a 1600/2048 mid clips the bottom half-wave and sticks the VU).

- **VU / M0–M1 / STAT `Mic`:** time-domain `|sample − 1551|`, deadband 12, noise-floor excess (2.0 `micNorm01`).
- **FFT / SPEC:** still mean-subtracts each 512-sample frame (measured DC, usually ~1551). 512 / 20 kHz = **25.6 ms** per window.
- **BPM:** flux of mean K0–K2 excess (not `Mic`). See [BPM.md](BPM.md).

Expect more BLE hash without the old LPF — AGC + software gate handle it.

After wire-up: quiet `Mic` in the TUI, set **G** above that (default **40**). Tap `K0`–`K2` for kick. M0/M1 **SRC2** uses that band for inject; **SRC0** is 2.0 mic-only.

## Reserved (roadmap)

| Piece | Plan |
|-------|------|
| UV emitters | PWM on GPIO 25; commands `U` / `u` / `v<n>` |
| IMU | I2C 21/22; bump flash + extra accel color |

## ESP32-S3 SuperMini

Second PlatformIO env: `esp32-s3-supermini`. Chip **ESP32-S3FH4R2** (4 MB quad flash, 2 MB QSPI PSRAM, native USB on GPIO19/20). Board file is `esp32-s3-devkitc-1` with flash forced to 4 MB and `board_build.arduino.memory_type = qio_qspi` (never OPI). `pins.h` selects this map when `CONFIG_IDF_TARGET_ESP32S3` is set. The WROOM-32 map above is unchanged.

The S3 has no `I2S_MODE_ADC_BUILT_IN`. The 20 kHz / 512 / 16-band sampler uses the ESP-IDF 4.4 ADC continuous (DMA) driver on ADC1. NimBLE is unchanged. GPIO22–25 do not exist. GPIO36 is not an ADC pin. Only GPIO1–13 and 43/44 are on the headers. Do not use strapping pins **0, 3, 45, 46**. Leave **19/20** to USB.

| Function | WROOM-32 | SuperMini | Notes |
|----------|----------|-----------|--------|
| Spike data (WS2812) | GPIO **13** | GPIO **13** | Right header. One-way single-transistor 3.3-to-5 V shifter on this line. |
| MAX9814 OUT | GPIO **36** (ADC1_CH0) | GPIO **1** (ADC1_CH0) | Stay on ADC1 so sampling works with BLE. |
| MAX9814 VDD | GPIO **4** | GPIO **4** | Driven HIGH at boot. 3.3 V only. |
| MAX9814 GAIN | GPIO **32** | GPIO **5** | Hi-Z / GND / 3.3 V. |
| MAX9814 AR | GPIO **33** | GPIO **6** | Hi-Z / GND / 3.3 V. |
| Status LED | GPIO **2** | GPIO **48** WS2812 | On-board 1-pixel NeoPixel. Do not `digitalWrite(48)`. |
| UV PWM (reserved) | GPIO **25** | GPIO **7** | Not driven. |
| IMU SDA / SCL (reserved) | GPIO **21 / 22** | GPIO **8 / 9** | Arduino S3 Wire defaults. Not driven. |

Header, USB-C at the top:

- Left: **TX, RX, 1 (mic OUT), 2, 3, 4 (mic VDD), 5 (GAIN), 6 (AR), 7 (UV reserved)**
- Right: **5V, GND, 3V3, 13 (spike data), 12, 11, 10, 9 (SCL reserved), 8 (SDA reserved)**

**5 V WS2812 data on GPIO13 needs a one-way single-transistor 3.3-to-5 V level shifter.** The S3 pin is 3.3 V and the data only travels from the ESP32 to the first pixel, so one transistor in one direction is enough. Power the 11 spikes from a **separate 5 V rail** with common GND. Do not run a full-white strip off the SuperMini 5V pin. The MAX9814 stays on 3.3 V — no shifter on the mic, and never put 5 V on an S3 GPIO.

If the onboard pixel comes up red instead of green, that unit is likely an HW747 V0.0.2 and `STATUS_LED_TYPE` should be `NEO_RGB + NEO_KHZ800`. Spike color flags stay in `LED_PIXEL_TYPE`.

Arduino IDE: **ESP32S3 Dev Module**, USB CDC On Boot = **Enabled**, USB Mode = **Hardware CDC and JTAG**, Flash Size = **4MB**, PSRAM = **QSPI PSRAM**, partition scheme closest to **Minimal SPIFFS**. PlatformIO is the supported path (`pio run -e esp32-s3-supermini`).

This SuperMini map was checked by building both PlatformIO envs. It has not been flashed to hardware.

## Windows serial

WROOM-32: CP2102. If no COM port appears, install Silicon Labs VCP.

SuperMini: native USB CDC. No CP2102 driver. If no port appears, use a data-capable cable and hold BOOT while plugging in.
