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
- Many WS2812s accept 3.3 V data; add a level shifter if the first pixel is flaky.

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

## Clock / thermal

The module is **inside the tail**, so die heat is real (BLE + 512 FFT + pixels).

- **Keep 240 MHz** unless the tail actually runs hot. Owner has underclocked ESP32 before to cool it; that is a last resort, not a default.
- On-chip **TSENS** = crude **die** °C, not room air. Useful as a “is the pouch cooking” STAT later. Not enabled yet.
- On-chip **hall** uses ADC1 **GPIO 36 / 39**. **Do not turn hall on this spin** — 36 is MAX9814 OUT.
- No per-core thermal diodes. One TSENS for the silicon.

## Reserved (roadmap)

| Piece | Plan |
|-------|------|
| UV emitters | PWM on GPIO 25; commands `U` / `u` / `v<n>` |
| IMU | I2C 21/22; bump flash + extra accel color |
| Die temp STAT | Firmware-only; no extra pin. If enclosed chip runs hot. |
| **Next PCB** | Break out leftover ESP32 sensors: touch pads, hall on a pin **other than 36**, optional external analog temp. Leave 21/22 for IMU. Do not steal ADC1_CH0 from the mic. |

## Windows serial

CP2102. If no COM port appears, install Silicon Labs VCP.
