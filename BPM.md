# BPM detection (not in firmware yet)

DJ mixers (Pioneer, Denon, Serato, Traktor) do **not** “listen for a number.” They estimate **tempo + beat phase** from onsets, then lock a grid.

2.5 already has the hard part: **20 kHz I2S + 16-band FFT on core 0**. BPM can sit on that stream. Do not add a second FFT.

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
| **IOI histogram** | Histogram of gaps between onsets; peak = beat period | Yes, simplest |
| **Autocorrelation** of the onset envelope | Lag of the first strong peak = period | Yes, ~2–4 s buffer |
| **Tempogram / PLP** (Ellis, Böck) | Time–tempo map + phase | Heavy |
| **RNN / BeatNet** | Learned beat tracker | No (phone could, tail should not) |

Pioneer-style CDJs combine flux onsets + autocorrelation / comb + a lot of **hold** so the number stays still on the LCD.

---

## Fit on Drake 2.5

Reuse the **selected trigger band** (`K0`–`K15`, default bass `K0`–`K2` for kick):

```
FFT bands @ ~40 Hz
    → trigger-band (or K0–K2 sum) energy
    → half-wave / positive flux  (this_frame − last, clamp 0)
    → peak-pick (above adaptive threshold, min 200 ms apart)
    → IOI histogram or autocorr over ~3–6 s
    → BPM = 60 / period   (fold 2× / ½ so 64 and 128 don’t fight)
    → STAT  BPM:128  Conf:0-100
```

AGC on the MAX9814 **helps** onsets (edges stay visible) and **hurts** absolute level. Use **flux**, not raw `Mic`.

LED use later (not required for a first number):

- Flash / inject on beat phase (like the 2014 lamp blip, but in time)
- VU peak hold synced to the grid

App: one BPM readout + confidence. Optional “use this band for beat” is already `K`.

---

## First slice when we build it

Keep it on **core 0** next to FFT (same task, after `foldBands`), or a tiny follow-up on core 1. No extra ADC.

- Track 70–180 BPM
- Publish `BPM` + `Conf` on STAT (~2 Hz is enough)
- Hold last good tempo through 2–3 quiet bars
- Do **not** drive modes until the number is stable on real music with the MAX9814 wired

Command sketch (only when implemented — then update APP_INTERFACE):

```
STAT … BPM:128 Conf:74
```

---

## Raspberry Pi (hint, not started)

A Pi is a good **optional brain** if onboard ESP32 BPM feels thin:

- 44.1 / 48 kHz USB or I2S mic, **aubio** / librosa / BeatNet-class trackers
- Talk to the tail over **USB serial** (same `K` / `M` / `SPEC` language) or BLE NUS
- ESP32 stays LEDs + local FFT fallback when the Pi is unplugged

Do not block the MAX9814 bench on this. Tail-only BPM first; Pi if we want DJ-deck confidence.

---

*Design only. Mic path is on the bench (GPIO 4 / 36 / 32 / 33). Implement BPM after flux on K0–K2 looks honest on real music.*
