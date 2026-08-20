# Drake 2.5 USB TUI

Bench dashboard over USB serial (same commands as BLE), including the 16-band FFT.

Close Serial Monitor / PlatformIO monitor first — **COM5 is exclusive**.

```powershell
cd C:\Users\drago\Desktop\Drake_2.5_Tail
pip install -r tools/requirements.txt
python tools/tail_tui.py
python tools/tail_tui.py -p COM5
python tools/tail_tui.py --list
```

`q` quits and releases the port. After `pio run -t upload` you must relaunch — COM5 is exclusive and this script is not hot-reloaded.

Live column (right): Mic, **BPM + conf**, **hist** sparkline (22 bars, 70–180, `·` empty / `█` peak, yellow = locked tempo), FFT, short log.

`SPEC` (~30 Hz) and `BHIST` (~5 Hz) are parsed into those sparklines and **skipped in the log**. You will not see a `BHIST …` line scroll by; look at the **hist** row. Conf does **not** gate the bars — they move before the BPM number locks (Conf ≥ 28).

| Key | Action |
|-----|--------|
| `0`–`9` | Mode (`2` = VU bar; `x` = 16-band Equalizer) |
| `a` | Mode 10 Blackout |
| `k` / `K` | Trigger band − / + (`K0`–`K15`) |
| `[` `]` | Brightness |
| `;` `'` | Speed |
| `,` `.` | Mic amp S |
| `g` `G` | Gate |
| `i` | Cycle MAX9814 GAIN (`GN0`–`GN2`) |
| `o` | Cycle MAX9814 AR (`AR0`–`AR2`) |
| `x` | Equalizer extra (`EQ`) |
| `w` | Cycle Phase/Pulse inject (`SRC0` mic · `SRC1` mix · `SRC2` K) |
| `t` | Next theme |
| `p` | Police extra |
| `y` | Beat extra (`BEAT` — pulse on locked BPM) |
| `l` | Flash |
| `:` | Raw cmd (`K0`, `C255,0,0`) |
| `q` | Quit |
