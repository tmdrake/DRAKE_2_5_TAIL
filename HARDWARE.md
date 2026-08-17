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
| Mic power / VDD | **4** | Driven **HIGH** at boot (~3.3 V). Fine for MAX9814 current. |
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

## Mic — MAX9814 (locked)

Adafruit MAX9814 AGC electret. **3.3 V only** into GPIO 36. **No** 2.0 10 kΩ + 0.1 µF LPF (that was ~159 Hz and kills FFT bands).

| MAX9814 | ESP32 |
|---------|--------|
| VDD | **GPIO 4** (firmware holds HIGH) or the 3.3 V pin — either is fine |
| GND | GND |
| OUT | **GPIO 36** (VP) |
| GAIN | **VDD = 40 dB**, GND = 50 dB, float = 60 dB (this is *not* GPIO 4) |
| AR | leave default / datasheet cap if the breakout already has one |

GPIO 4 as VDD is OK: MAX9814 draws a few mA; an ESP32 pin can source that. Firmware already does `digitalWrite(4, HIGH)` in `spectrumBegin()`.

OUT is biased ~**1.25 V** on a 0–3.3 V swing. I2S ADC on GPIO 36 removes DC per FFT frame. Expect more BLE hash without the old LPF — AGC + software gate handle it.

After wire-up: quiet `Mic` in the TUI, set **G** above that, tap `K0`–`K2` for kick.

## Reserved (roadmap)

| Piece | Plan |
|-------|------|
| UV emitters | PWM on GPIO 25; commands `U` / `u` / `v<n>` |
| IMU | I2C 21/22; bump flash + extra accel color |

## Windows serial

CP2102. If no COM port appears, install Silicon Labs VCP.
