# Drake 2.5 — App Interface

**Version:** 2.5.0 (wire format compatible with APP_INTERFACE **v2.0**)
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
- Unsolicited **STAT ~2 Hz** while a phone is subscribed.
- No RX for >10–12 s → app should mark STALE / reconnect.

---

## 3. STAT tokens

Example:

```
STAT M:1 B:65 V:100 S:100 G:300 A:100 E:1 C:255,60,0 T:1 Mic:260 HeadB:0 HeadT:0 U:340 Seq:168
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
C<r>,<g>,<b>    solid color → M9
T0–T4 | Tname   theme → M9
K0–K15          FFT trigger band (feeds LED peaks / M0–M2)
HB              heartbeat
L               flash
R               resync (reset animation phase)
Z               reboot
?               help + STAT + SPEC
```

Head leftovers (ignored): `F0` `F1` `F2` `FT` `I` `D`.

### 2.5 extras

```
P               police bounce (LED-only extra; not a 0–10 id)
U / u / v<n>    UV up / off / set — no-op until hardware
```

### Spectrum (2.5)

I2S ADC @ **20 kHz** on GPIO 36, 512-point FFT on **core 0**, 16 log bands (~50 Hz–9.8 kHz). Nyquist is 10 kHz.

```
App  →  K0 … K15     select trigger band (NVS)
Tail →  SPEC 12,34,… 16× 0–255  ~12 Hz while BLE subscribed
STAT includes K:<band>
```

Selected band energy drives `Mic` / M0–M2 intensity and LED peaks. Mode 2 paints the 16 bands onto the 11 spikes (gold = selected).

Do **not** fit the old 2.0 ~159 Hz envelope LPF on GPIO 36 or high bands go dead.

---

## 5. Modes

| ID | Name | Behaviour |
|----|------|-----------|
| 0 | Sound Phase | Mic-gated hue flood; idle breathe when quiet |
| 1 | Sound Pulse | Mic-gated 6-step chase; idle breathe when quiet |
| 2 | VU Meter | Always-on mic bar |
| 3 | Rainbow | Chase |
| 4 | Comet | Inject + shift |
| 5 | Breathe | Theme-color pulse |
| 6 | Dragonfire | Fire |
| 7 | Sparkle | Random twinkles |
| 8 | Wave | Sine wave |
| 9 | Solid | `C` / theme |
| 10 | Blackout | All off |

M0/M1 wake when raw `Mic` > `G` and `E=1`. Quiet ~2.5 s → idle breathe.

Themes: `T0` purple `157,78,221` · `T1` fire `255,60,0` · `T2` ice `80,180,255` · `T3` gold `255,180,40` · `T4` emerald `20,200,100`.
