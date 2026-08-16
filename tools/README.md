# Drake 2.5 USB TUI

Bench dashboard over USB serial (same commands as BLE).

```bash
pip install -r tools/requirements.txt
python tools/tail_tui.py          # auto-picks CP2102 (COM5 here)
python tools/tail_tui.py -p COM5
python tools/tail_tui.py --list
```

Close Arduino Serial Monitor / PlatformIO monitor first.

| Key | Action |
|-----|--------|
| `0`–`9` | Mode |
| `a` | Mode 10 Blackout |
| `[` `]` | Brightness −/+ |
| `;` `'` | Speed −/+ |
| `,` `.` | Mic amp S |
| `g` `G` | Gate |
| `t` | Next theme |
| `p` | Police extra |
| `l` | Flash |
| `:` | Type a raw cmd (`C255,0,0`) |
| `q` | Quit |
