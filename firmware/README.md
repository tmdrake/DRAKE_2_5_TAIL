# Drake 2.5 firmware

PlatformIO project. Two envs, one source tree (`src/pins.h` picks the map):

| Env | Board |
|-----|--------|
| `esp32dev` | DORHEA **ESP32-WROOM-32**, CP2102. Mic sampler is I2S ADC on GPIO36. |
| `esp32-s3-supermini` | **ESP32-S3 SuperMini** (ESP32-S3FH4R2, 4 MB flash, 2 MB QSPI PSRAM). Native USB on GPIO19/20. Mic sampler is ADC continuous DMA on GPIO1 — the S3 has no `I2S_MODE_ADC_BUILT_IN`. |

- `src/pins.h` — GPIO + LED type (both maps)
- `src/ble_nus.cpp` — NimBLE Nordic UART, advertises `TMDrake_2.5`
- `src/commands.cpp` — USB + BLE share `processCommand`
- `src/modes.cpp` — modes 0–10 + EQ / Police / **BEAT** extras; M0/M1 2.0 flood + idle pulse
- `src/mic.cpp` — 2.0 envelope / gate (`|sample − DC|`)
- `src/spectrum.cpp` — 20 kHz, 512 FFT, 16-band SPEC (I2S ADC or S3 ADC DMA)
- `src/bpm.cpp` — kick flux on K0–K2 + IOI hist → STAT `BPM`/`Conf` + `BHIST` (~5 Hz). Extra `BEAT` pulses current palette on the locked grid (off by default, not NVS). See [BPM.md](../BPM.md).
- `src/settings.cpp` — NVS (`GN` / `AR` / `SRC` / `K` / sliders)

## Build / flash

`pio run` builds **both** envs. Pass `-e` to flash one board.

WROOM-32 USB on this bench is **COM5** (`upload_port` only on `esp32dev`). The SuperMini has no CP2102 — PlatformIO picks the native USB CDC port. Do not set `upload_port` / `monitor_port` on the S3 env.

```bash
cd firmware
pio run
pio run -e esp32dev -t upload
pio run -e esp32-s3-supermini -t upload
pio device monitor -b 115200
```

S3 boot log adds `(S3 ADC DMA)` on the FFT line. The onboard pixel is the GPIO48 WS2812 (dim green heartbeat), not GPIO2.

Arduino IDE, SuperMini: board **ESP32S3 Dev Module**, USB CDC On Boot **Enabled**, USB Mode **Hardware CDC and JTAG**, Flash Size **4MB**, PSRAM **QSPI PSRAM**, partition scheme **Minimal SPIFFS** (or the closest 4 MB minimal-SPIFFS scheme). WROOM-32 stays **ESP32 Dev Module**.

5 V spike data leaves GPIO13 at 3.3 V. Those WS2812s need a one-way single-transistor 3.3-to-5 V level shifter (data only goes out to the pixels). The MAX9814 is 3.3 V only — no shifter on the mic.

Libraries: Adafruit NeoPixel, NimBLE-Arduino 1.4.x (Arduino-ESP32 2.x via `espressif32@6.9.0`). Do not bump to Arduino-ESP32 3.x / NimBLE 2.x without rewriting `ble_nus.cpp`.

Do not open the serial port with DTR/RTS asserted — that puts the chip in download mode. The TUI keeps both lines low. See [DEV.md](../DEV.md).

On the SuperMini, if no serial port appears, use a data-capable cable and hold BOOT while plugging in (or while tapping RST), then press RST after the flash. Pin map and the level-shifter note are in [HARDWARE.md](../HARDWARE.md). This port was compile-checked only; it has not been flashed to a SuperMini.

## BLE smoke test

After reset, phone BLE scan should list **TMDrake_2.5**. Serial log:

```
Drake 2.5 Tail
USB 115200 · BLE TMDrake_2.5 · BPM on · type ?
BLE advertising TMDrake_2.5
BLE connect
BLE notify on
```

USB always prints `SPEC` (~30 Hz) and `BHIST` (~5 Hz). BLE notifies those only while a phone is subscribed. STAT (~2 Hz) includes `BPM` / `Conf` / `BEAT` when subscribed.
