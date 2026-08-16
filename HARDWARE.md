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
| Mic analog | **36** (VP, ADC1_CH0) | 3.3 V Adafruit electret, ~1.25 V bias |
| Mic power | **4** | Optional; driven HIGH at boot |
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

## Mic

Adafruit electret + AGC, 0–3.3 V, DC bias ~1.25 V.

```
OFFSET ≈ 1.25 / 3.3 * 4095 ≈ 1551
```

Optional hardware LPF (same as 2.0): **~10 kΩ + 0.1 µF** at GPIO 36, fc ≈ 159 Hz.

## Reserved (roadmap)

| Piece | Plan |
|-------|------|
| UV emitters | PWM on GPIO 25; commands `U` / `u` / `v<n>` |
| IMU | I2C 21/22; bump flash + extra accel color |

## Windows serial

CP2102. If no COM port appears, install Silicon Labs VCP.
