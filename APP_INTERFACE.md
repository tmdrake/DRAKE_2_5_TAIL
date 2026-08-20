# Drake 2.5 — App Interface

**Version:** 2.5.1 (wire format compatible with APP_INTERFACE **v2.0**)
**Device name:** `TMDrake_2.5`
**Audience:** Drake 2.5 Flutter app (this repo) and Drake 2.0 APP (fallback)

Tail-only. The ESP32 advertises BLE NUS — no classic Bluetooth, no Wi‑Fi control path. Head/fan/eyes commands are accepted and ignored. STAT stubs `HeadB:0 HeadT:0`.

---

## 1. Transport

### BLE NUS

| Item | Value |
|------|--------|
| Name | `TMDrake_2.5` |
| Service | `6E400001-B5A3-F393-E0A9-E50E24DCCA9E` |
| RX (app → tail) | `6E400002-…` write / write-without-response |
| TX (tail → app) | `6E400003-…` notify |
| Framing | UTF-8, one command per write. Replies are notify strings (often `\n`). |

### USB serial

| Item | Value |
|------|--------|
| Baud | **115200** |
| Protocol | Identical to BLE |

---

## 2. Heartbeat

```
App  →  HB
Tail →  HBACK Seq:<n> U:<uptimeSec>
Tail →  STAT M:… B:… V:… S:… G:… A:… E:… C:r,g,b T:… Mic:… HeadB:0 HeadT:0 U:… Seq:…
```

- Send `HB` on notify subscribe and every **2–5 s** while linked.
- Unsolicited **STAT ~2 Hz** while a phone is subscribed (includes `BPM` / `Conf`).
- Unsolicited **SPEC ~30 Hz** on USB always, and on BLE while subscribed.
- Unsolicited **BHIST ~5 Hz** on USB always, and on BLE while subscribed.
- No RX for >10–12 s → app should mark STALE / reconnect.
- `SPEC` / `BHIST` are high-rate paint lines. Skip them in USB logs (TUI already does).

---

## 3. STAT tokens

Example:

```
STAT M:1 B:65 V:100 S:100 G:40 A:100 E:1 C:255,60,0 T:1 Mic:260 K:2 SRC:1 GN:0 AR:0 EQ:0 P:0 BEAT:0 BPM:128 Conf:74 HeadB:0 HeadT:0 U:340 Seq:168
```

| Token | Meaning |
|-------|---------|
| `M` | Mode 0–10 |
| `B` | Brightness 0–100 |
| `V` | Speed 0–100 |
| `S` | Mic amp % 10–400 |
| `G` | Gate vs raw `Mic` 5–2000 |
| `A` | Preamp % 50–300 |
| `E` | Sound detect 0/1 |
| `C` | Solid RGB `r,g,b` |
| `T` | Theme id −1…4 (−1 = custom `C`) |
| `Mic` | Raw envelope |
| `K` | FFT trigger band 0–15 |
| `GN` | MAX9814 GAIN 0–2 (float / GND / VDD) |
| `AR` | MAX9814 AR 0–2 (float / GND / VDD) |
| `SRC` | M0/M1 inject 0–2 (mic / mix / K) |
| `EQ` | Equalizer extra 0/1 |
| `P` | Police extra 0/1 |
| `BEAT` | Pulse-on-BPM extra 0/1 (off by default; not NVS). Parse command `BEAT*` before `B`. |
| `BPM` | Tempo 70–180, or **0 if unlocked** (FFT flux + IOI, not BeatNet). Lock at Conf ≥ 28, hold 4 s. |
| `Conf` | BPM confidence 0–100 (`best*100/(sum+1)`). Does **not** gate `BHIST`. |
| `HeadB` / `HeadT` | Always 0 (no Head) |
| `U` | Uptime seconds |
| `Seq` | Last HB sequence |

---

## 4. Commands

```
M0–M10          mode
B0–100          brightness
V0–100          speed
S10–400         mic amp %
A50–300         mic preamp %
G5–2000         mic gate (M0/M1 wake)
E / e           sound detect on / off
C<r>,<g>,<b>    palette RGB (does not change mode)
T0–T4 | Tname   theme palette (does not change mode)
K0–K15          FFT trigger band (feeds LED peaks / M0–M2)
GN0–GN2         MAX9814 GAIN (0 float 60 dB · 1 GND 50 dB · 2 VDD 40 dB)
AR0–AR2         MAX9814 AR (0 float 1:4000 · 1 GND 1:2000 · 2 VDD 1:500)
HB              heartbeat
L               flash — full-bright white, ignores B
R               resync / reset animation phase (TUI / 2.0 APP). 2.5 app does not show it (tail only; no Head/paws). Later all-in-one app may bring it back.
Z               reboot
?               help + STAT + SPEC  (BHIST keeps streaming on its own timer)
```

Head leftovers (ignored): `F0` `F1` `F2` `FT` `I` `D`.

### 2.5 extras

```
P / P1 / P0     police bounce (LED-only extra; not a 0–10 id). STAT `P:0|1`
EQ / EQ1 / EQ0  16-band equalizer on 11 spikes (2.5 extra; not a 0–10 id)
BEAT / BEAT1 / BEAT0  pulse spikes on locked BPM grid (2.5 extra; not a 0–10 id). STAT `BEAT:0|1`. Parse **before** `B`. Not NVS.
SRC0 / SRC1 / SRC2  M0/M1 inject: mic · mix · K-band (gate stays mic; NVS)
GN0 / GN1 / GN2 MAX9814 GAIN on GPIO 32 (NVS)
AR0 / AR1 / AR2 MAX9814 AR on GPIO 33 (NVS)
U / u / v<n>    UV up / off / set — no-op until hardware
```

Parse `SRC*` **before** `S` (amp). Parse `GN*` / `AR*` **before** `G` (gate) and `A` (preamp). Parse `BEAT*` **before** `B` (brightness). Extra STAT tokens are ignored by Drake 2.0 APP.

**2.5 vs 2.0:** `T` / `C` change the palette only. They do **not** switch to M9. Tap `M9` for Solid. Drake 2.0 APP still works; theme chips there will recolor without jumping mode.

### Spectrum (2.5)

I2S ADC @ **20 kHz** on GPIO 36, 512-point FFT on **core 0**, 16 log bands (~50 Hz–9.8 kHz). Nyquist is 10 kHz.

```
App  →  K0 … K15     select trigger band (NVS)
Tail →  SPEC 12,34,… 16× 0–255  ~30 Hz on USB and while BLE subscribed
STAT includes K:<band>
```

**G** wakes M0/M1 (`Mic` raw > G, ~2.5 s hold). Inject source is `SRC0` mic / `SRC1` mix / `SRC2` selected K (NVS). Mode 2 is the 2.0 VU bar. `EQ` paints the 16 bands on 11 spikes (gold = selected).

Do **not** fit the old 2.0 ~159 Hz envelope LPF on GPIO 36 or high bands go dead.

### BPM histogram (2.5.1 add-on)

Flux on **K0–K2** (kick region), IOI histogram 70–180, hold + `Conf`. `BPM:0` while unlocked. Extra `BEAT` (off by default) pulses spikes on the locked grid. Full algorithm: [BPM.md](BPM.md).

```
STAT … BPM:128 Conf:74
Tail →  BHIST 0,12,80,…  22× 0–255  ~5 Hz on USB always, BLE while subscribed
```

| Item | Value |
|------|--------|
| Bars | 22 |
| Width | 5 BPM (70–74, 75–79, … last bar **175–180**) |
| Scale | Peak-normalized 0–255 (silent → all 0) |
| Rate | 200 ms (`main.cpp`) |
| Size | `BHIST ` + 22 ints ≈ 90 bytes (fits 247 MTU) |
| Drive | Display always. LEDs only if extra `BEAT` is on **and** BPM is locked. |

**`Conf` does not gate `BHIST`.** Bars move as soon as onsets land; the number waits for lock. Drake 2.0 APP ignores the extra tokens and the `BHIST` line.

App **0.3.2**: 22-bar strip under the BPM line (gold = held) + **Drive LEDs from BPM** / Beat tile. TUI: `hist` row + `y`. `BEAT` pulses current palette on the held grid (`60000/BPM` ms); dim idle while unlocked. Off by default. Not NVS.

---

## 5. Modes

| ID | Name | Behaviour |
|----|------|-----------|
| 0 | Sound Phase | `E` + `Mic>G` wake, 2.5 s hold; flood HSV wheel; idle = 2.0 purple pulse (50 ms) |
| 1 | Sound Pulse | Same gate; flood 6-color wheel; same 2.0 idle pulse |
| 2 | VU Meter | 2.0-style rising bar + peak hold on **11** spikes (`|sample − 1.25 V|`) |
| 3 | Rainbow | Chase |
| 4 | Comet | Inject + shift |
| 5 | Breathe | Theme-color pulse |
| 6 | Dragonfire | Fire |
| 7 | Sparkle | Random twinkles |
| 8 | Wave | Sine wave |
| 9 | Solid | `C` / theme |
| 10 | Blackout | All off |

M0/M1 wake when raw `Mic` > `G` and `E=1`. Quiet ~2.5 s → **2.0 purple pulse** (`150,0,255`, 50 ms ticks, 0→75→0). Speed `V` is flood clock only (100→8 ms), not idle.

Themes: `T0` purple `157,78,221` · `T1` fire `255,60,0` · `T2` ice `80,180,255` · `T3` gold `255,180,40` · `T4` emerald `20,200,100`.
