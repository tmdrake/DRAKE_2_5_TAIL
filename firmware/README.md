# Drake 2.5 firmware

PlatformIO project for **ESP32-WROOM-32** (`esp32dev`).

- `src/pins.h` — GPIO + LED type
- `src/ble_nus.cpp` — NimBLE Nordic UART, advertises `TMDrake_2.5`
- `src/commands.cpp` — USB + BLE share `processCommand`
- `src/modes.cpp` — modes 0–10 + EQ / Police / **BEAT** extras; M0/M1 2.0 flood + idle pulse
- `src/mic.cpp` — 2.0 envelope / gate (`|sample − DC|`)
- `src/spectrum.cpp` — I2S ADC 20 kHz, 512 FFT, 16-band SPEC
- `src/bpm.cpp` — kick flux on K0–K2 + IOI hist → STAT `BPM`/`Conf` + `BHIST` (~5 Hz). Extra `BEAT` pulses current palette on the locked grid (off by default, not NVS). See [BPM.md](../BPM.md).
- `src/settings.cpp` — NVS (`GN` / `AR` / `SRC` / `K` / sliders)

## Build / flash

USB CP2102 on this bench is **COM5** (`upload_port` in `platformio.ini`).

```bash
cd firmware
pio run
pio run -t upload
pio device monitor -b 115200
```

Libraries: Adafruit NeoPixel, NimBLE-Arduino 1.4.x (Arduino-ESP32 2.x via `espressif32@6.9.0`).

Do not open the serial port with DTR/RTS asserted — that puts the chip in download mode. The TUI keeps both lines low. See [DEV.md](../DEV.md).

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
