# BPM detection

**Status:** on the bench as a **2.5.1 add-on** (same tail `TMDrake_2.5`, not a 2.6 product). Firmware `bpm.cpp` / `bpm.h`. STAT `BPM` + `Conf`; unsolicited **`BHIST`**. App **0.3.1** and the USB TUI display it. **Does not drive LEDs.** Not stored in NVS.

DJ mixers (Pioneer, Denon, Serato, Traktor) do **not** “listen for a number.” They estimate **tempo + beat phase** from onsets, then lock a grid.

2.5 already has the hard part: **20 kHz I2S + 16-band FFT on core 0**. BPM sits on that stream. Do not add a second FFT.

---

## What mixers actually do

1. **Onset / transient** — a hit is a sudden rise in energy (kick, snare), not loudness alone.
2. **Onset envelope** — a 1-D pulse train, ~50–100 Hz, not 20 kHz audio.
3. **Tempo** — find the period that best explains those pulses (usually 70–180 BPM for dance).
4. **Phase lock** — pick which onset is “beat 1” and keep a running metronome.
5. **Confidence / hold** — ignore bars that disagree; don’t jump 128 → 96 on a fill.

Classic papers / names:

| Approach | Idea | ESP32? |
|----------|------|--------|
| **Scheirer comb filters** (1998) | Bank of resonators at candidate BPMs; largest output wins | Yes, small |
| **IOI histogram** | Histogram of gaps between onsets; peak = beat period | Yes — **this is what 2.5.1 does** |
| **Autocorrelation** of the onset envelope | Lag of the first strong peak = period | Yes, ~2–4 s buffer |
| **Tempogram / PLP** (Ellis, Böck) | Time–tempo map + phase | Heavy |
| **RNN / BeatNet** | Learned beat tracker | No (phone / Pi later; tail should not) |

Pioneer-style CDJs combine flux onsets + autocorrelation / comb + a lot of **hold** so the number stays still on the LCD. We only have flux + IOI + hold so far — no beat-1 phase, no grid.

---

## What 2.5.1 actually runs

One call per FFT frame from `spectrum.cpp` after `foldBands()` (`bpmOnFrame`). Frame is **512 samples @ 20 kHz = 25.6 ms** (~39 Hz). Energy is **mean excess of K0–K2** (kick region), not `STAT Mic` and not the selected `K` trigger.

```
I2S ADC 20 kHz, GPIO 36
    → 512 FFT on core 0
    → 16 log bands + per-band floor
    → bassEnergy = mean excess of bands 0,1,2
    → positive flux  (this − last, clamp 0)
    → adaptive threshold  (0.92/0.08 EMA of flux × 2.4 + 6)
    → onset if flux > thr and ≥ 200 ms since last
    → IOI ms → BPM = 60000/IOI, fold 2× / ½ into 70–180
    → hist[111]  (+5 at bin, +1 neighbors, cap 80; decay −1 every 10 frames)
    → winner = argmax; Conf = 100 * best / (sum+1), cut ⅔ if 2nd is close
    → lock number if Conf ≥ 28; hold 4 s after last good
    → STAT BPM/Conf  (~2 Hz while BLE subscribed; also on ?)
    → BHIST 22 bars   (~5 Hz USB always, BLE if subscribed)
```

AGC on the MAX9814 **helps** onsets (edges stay visible) and **hurts** absolute level. Use **flux**, not raw `Mic`.

### Constants (`firmware/src/bpm.cpp`)

| Item | Value |
|------|--------|
| Range | 70–180 BPM (111 bins, 1 BPM each) |
| Min onset gap | 200 ms (300 BPM ceiling before fold) |
| IOI window | 167–1714 ms (~35–360 BPM before fold) |
| Fold | `while < 70: ×2`; `while > 180: (b+1)/2` so 64 and 128 don’t fight |
| Hist hit | +5 at bin, +1 each neighbor, cap 80 |
| Decay | −1 per bin every 10 FFT frames (~256 ms) |
| Lock | Conf ≥ **28** and (no hold / within 8 BPM / new Conf ≥ old−8) |
| Hold | 4 s after last good lock, then BPM=0 / Conf=0 |
| Conf | `best*100/(sum+1)`, then ×⅔ if `best < 1.4 * second` |

**Conf is not a probability and does not gate the histogram.** Bars move as soon as onsets land. The **number** stays `BPM:0` until lock. On a clean kick, Conf > 50% is common; on mixed music it hunts. Best “record this tempo” rule of thumb: Conf ≥ 50 for 2–3 s.

### `BHIST` packing

Internal hist is too fat for BLE (111 ints). Fold to **22 bars × 5 BPM**, peak-normalized 0–255:

| Bar | BPM |
|-----|-----|
| 0 | 70–74 |
| 1 | 75–79 |
| … | +5 per bar |
| 20 | 170–174 |
| 21 | 175–180 (last 6 bins) |

```
BHIST 0,12,80,40,…     22 commas, ~5 Hz, ~90 bytes
```

Same hist that feeds STAT. Display only.

### App (0.3.1)

Mic section: `BPM n · conf c%` (or `BPM — · listening`) plus a **22-bar strip**. Gold + white outline = currently held tempo. Bars use a 4% min height so the widget is visible when silent. Parses `BHIST` in `tail_link.dart` the same way as `SPEC`.

### TUI

Live column:

```
BPM    128  conf 74%
hist   ··▁▃█▅▂··…  70-180
```

Magenta sparkline, yellow = locked bar, `·` = empty (never a blank row). `BHIST` / `SPEC` are parsed and **not** appended to the log — if you grep the log for `BHIST` you will not see it. After a firmware flash, **quit and relaunch** the TUI (`q`, then `python tools/tail_tui.py`); COM5 is exclusive and the script is not hot-reloaded.

Rich table cells are one line. Do not put the sparkline after a `\n` in the BPM cell — it will clip (that is why an earlier TUI build looked like it had no hist).

---

## Not in this slice

- No LED flash / inject on beat
- No beat-1 phase / metronome grid
- No BeatNet / aubio on the ESP32
- BPM / Conf / EQ / Police are **not** in NVS (`settings.cpp` saves mode, B, V, S, G, A, E, RGB, T, K, GN, AR, SRC)
- App has no “lock this BPM” button yet

LED use later (only after the number is stable on real MAX9814 music):

- Flash / inject on beat phase (like the 2014 lamp blip, but in time)
- VU peak hold synced to the grid

---

## Raspberry Pi (hint, not started)

A Pi is a good **optional brain** if onboard ESP32 BPM feels thin:

- 44.1 / 48 kHz USB or I2S mic, **aubio** / librosa / BeatNet-class trackers
- Talk to the tail over **USB serial** (same `K` / `M` / `SPEC` language) or BLE NUS
- ESP32 stays LEDs + local FFT fallback when the Pi is unplugged

Do not block the MAX9814 bench on this.

---

*Readout + histogram only. Tune flux/hold on real music before any beat-sync flash.*
