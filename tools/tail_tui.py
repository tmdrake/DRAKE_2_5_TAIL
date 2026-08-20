#!/usr/bin/env python3
"""Drake 2.5 — USB serial TUI (Windows + Unix).

Same command language as BLE NUS / the Flutter app.

  python tools/tail_tui.py
  python tools/tail_tui.py -p COM5
"""

from __future__ import annotations

import argparse
import atexit
import os
import sys
import threading
import time
from collections import deque
from dataclasses import dataclass, field
from typing import Deque, Optional

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    print("Install deps:  pip install -r tools/requirements.txt")
    sys.exit(1)

try:
    from rich import box
    from rich.console import Console, Group
    from rich.layout import Layout
    from rich.live import Live
    from rich.panel import Panel
    from rich.table import Table
    from rich.text import Text
except ImportError:
    print("Install deps:  pip install -r tools/requirements.txt")
    sys.exit(1)

IS_WIN = os.name == "nt"

MODES = [
    (0, "Sound Phase"),
    (1, "Sound Pulse"),
    (2, "VU Meter"),
    (3, "Rainbow"),
    (4, "Comet"),
    (5, "Breathe"),
    (6, "Dragonfire"),
    (7, "Sparkle"),
    (8, "Wave"),
    (9, "Solid"),
    (10, "Blackout"),
]

THEMES = [
    (0, "purple"),
    (1, "fire"),
    (2, "ice"),
    (3, "gold"),
    (4, "emerald"),
]

BAND_HZ = [
    50, 75, 110, 165, 250, 375, 560, 840,
    1250, 1900, 2800, 4200, 5600, 7000, 8400, 9800,
]


@dataclass
class TailState:
    mode: int = 5
    brightness: int = 80
    speed: int = 50
    amp: int = 100
    gate: int = 40
    preamp: int = 100
    sound: int = 1
    color: str = "157,78,221"
    theme: int = 0
    mic: int = 0
    uptime: int = 0
    seq: int = 0
    trigger_band: int = 2
    eq_on: int = 0
    police_on: int = 0
    beat_on: int = 0
    gain_mode: int = 0  # 0 float 60dB, 1 GND 50dB, 2 VDD 40dB
    ar_mode: int = 0    # 0 float 1:4000, 1 GND 1:2000, 2 VDD 1:500
    inject_src: int = 1  # 0 mic, 1 mix, 2 K
    bpm: int = 0
    bpm_conf: int = 0
    spec: list = field(default_factory=lambda: [0] * 16)
    bhist: list = field(default_factory=lambda: [0] * 22)
    log: Deque[str] = field(default_factory=lambda: deque(maxlen=8))
    connected: bool = False
    port: str = ""
    last_stat: float = 0.0


def parse_stat(line: str, st: TailState) -> None:
    if "STAT" not in line:
        return
    line = line[line.index("STAT") :]
    for part in line.split():
        if ":" not in part:
            continue
        k, _, v = part.partition(":")
        try:
            if k == "M":
                st.mode = int(v)
            elif k == "B":
                st.brightness = int(v)
            elif k == "V":
                st.speed = int(v)
            elif k == "S":
                st.amp = int(v)
            elif k == "G":
                st.gate = int(v)
            elif k == "A":
                st.preamp = int(v)
            elif k == "E":
                st.sound = int(v)
            elif k == "C":
                st.color = v
            elif k == "T":
                st.theme = int(v)
            elif k == "Mic":
                st.mic = int(float(v))
            elif k == "K":
                st.trigger_band = max(0, min(15, int(v)))
            elif k == "GN":
                st.gain_mode = max(0, min(2, int(v)))
            elif k == "AR":
                st.ar_mode = max(0, min(2, int(v)))
            elif k == "EQ":
                st.eq_on = 1 if int(v) else 0
            elif k == "P":
                st.police_on = 1 if int(v) else 0
            elif k == "BEAT":
                st.beat_on = 1 if int(v) else 0
            elif k == "SRC":
                st.inject_src = max(0, min(2, int(v)))
            elif k == "BPM":
                st.bpm = max(0, int(v))
            elif k == "Conf":
                st.bpm_conf = max(0, min(100, int(v)))
            elif k == "U":
                st.uptime = int(float(v))
            elif k == "Seq":
                st.seq = int(v)
        except ValueError:
            pass
    st.last_stat = time.time()


def parse_spec(line: str, st: TailState) -> None:
    if "SPEC" not in line:
        return
    rest = line[line.index("SPEC") + 4 :].strip()
    vals = []
    for p in rest.replace(" ", ",").split(","):
        p = p.strip()
        if not p:
            continue
        try:
            vals.append(max(0, min(255, int(p))))
        except ValueError:
            continue
    if vals:
        spec = list(st.spec)
        for i, v in enumerate(vals[:16]):
            spec[i] = v
        st.spec = spec


def parse_bhist(line: str, st: TailState) -> None:
    if "BHIST" not in line:
        return
    rest = line[line.index("BHIST") + 5 :].strip()
    vals = []
    for p in rest.replace(" ", ",").split(","):
        p = p.strip()
        if not p:
            continue
        try:
            vals.append(max(0, min(255, int(p))))
        except ValueError:
            continue
    if vals:
        hist = list(st.bhist)
        for i, v in enumerate(vals[:22]):
            hist[i] = v
        st.bhist = hist


def list_serial_ports():
    ports = list(list_ports.comports())

    def score(p):
        d = (p.device + " " + (p.description or "")).lower()
        if "bluetooth" in d:
            return 99
        if "cp210" in d or "ch340" in d or "usbserial" in d or "silicon" in d:
            return 0
        return 1

    ports.sort(key=score)
    return ports


def pick_port(cli_port: Optional[str]) -> str:
    if cli_port:
        return cli_port
    ports = list_serial_ports()
    if not ports:
        print("No serial ports. Plug in the ESP32 USB cable.")
        sys.exit(1)
    for p in ports:
        if "bluetooth" not in (p.description or "").lower():
            return p.device
    return ports[0].device


class TailLink:
    def __init__(self, port: str, baud: int = 115200):
        self.port = port
        self.baud = baud
        self.ser: Optional[serial.Serial] = None
        self.st = TailState(port=port)
        self._stop = threading.Event()
        self._lock = threading.Lock()
        self._closed = False

    def open(self) -> None:
        # Idle DTR/RTS so we do not drop the ESP32 into download mode.
        self.ser = serial.Serial(
            port=self.port,
            baudrate=self.baud,
            timeout=0.05,
            write_timeout=1.0,
            dsrdtr=False,
            rtscts=False,
        )
        try:
            self.ser.dtr = False
            self.ser.rts = False
        except Exception:
            pass
        time.sleep(0.2)
        try:
            self.ser.reset_input_buffer()
            self.ser.reset_output_buffer()
        except Exception:
            pass
        self._closed = False
        self.st.connected = True
        self.st.log.append(f"opened {self.port} @ {self.baud}")
        self._stop.clear()
        threading.Thread(target=self._reader, daemon=True, name="tail-rx").start()
        self.send("?")
        self.send("HB")

    def close(self) -> None:
        if self._closed:
            return
        self._closed = True
        self._stop.set()
        ser = self.ser
        self.ser = None
        if ser is not None:
            try:
                ser.dtr = False
                ser.rts = False
                ser.close()
            except Exception:
                pass
        self.st.connected = False

    def send(self, cmd: str) -> None:
        if not self.ser or not self.ser.is_open:
            return
        try:
            with self._lock:
                self.ser.write((cmd.strip() + "\n").encode("utf-8"))
                self.ser.flush()
                self.st.log.append(f"→ {cmd.strip()}")
        except serial.SerialException as e:
            with self._lock:
                self.st.log.append(f"send error: {e}")
                self.st.connected = False

    def _reader(self) -> None:
        buf = ""
        while not self._stop.is_set():
            try:
                ser = self.ser
                if not ser or not ser.is_open:
                    time.sleep(0.1)
                    continue
                n = ser.in_waiting
                if not n:
                    time.sleep(0.03)
                    continue
                buf += ser.read(n).decode("utf-8", errors="replace")
                while "\n" in buf:
                    line, buf = buf.split("\n", 1)
                    line = line.strip("\r")
                    if not line:
                        continue
                    with self._lock:
                        if "STAT" in line:
                            parse_stat(line, self.st)
                        if "SPEC" in line:
                            parse_spec(line, self.st)
                            continue
                        if "BHIST" in line:
                            parse_bhist(line, self.st)
                            continue
                        show = line if len(line) <= 72 else line[:69] + "…"
                        if any(k in show for k in ("STAT", "HBACK", "OK", "→", "UV", "P ")):
                            self.st.log.append(show)
            except serial.SerialException:
                with self._lock:
                    self.st.connected = False
                    self.st.log.append("serial disconnected")
                break
            except Exception:
                break


GAIN_LABELS = ("60dB float", "50dB GND", "40dB VDD")
AR_LABELS = ("1:4000 float", "1:2000 GND", "1:500 VDD")
SRC_LABELS = ("mic 2.0", "mix mic×K", "spectrum K")


def bar(val: int, lo: int, hi: int, width: int = 16) -> str:
    if hi <= lo:
        return "·" * width
    t = max(0.0, min(1.0, (val - lo) / (hi - lo)))
    n = int(round(t * width))
    return "█" * n + "·" * (width - n)


# Index 0 is a visible dot so an empty hist is still 22 glyphs (not spaces).
_BLOCKS = "·▁▂▃▄▅▆▇█"


def spark(vals, highlight=None, hi_style: str = "bold yellow", style: str = "cyan") -> Text:
    t = Text()
    for i, v in enumerate(vals):
        n = max(0, min(8, int(round(int(v) / 255 * 8))))
        ch = _BLOCKS[n]
        if highlight is not None and i == highlight:
            t.append(ch, style=hi_style)
        else:
            t.append(ch, style=style)
    return t


def build_ui(st: TailState, hint: str) -> Layout:
    layout = Layout()
    layout.split_column(
        Layout(name="header", size=3),
        Layout(name="body", ratio=1),
        Layout(name="footer", size=4),
    )
    layout["body"].split_row(
        Layout(name="modes", ratio=2),
        Layout(name="settings", ratio=2),
        Layout(name="status", ratio=2),
    )

    link = "[bold green]USB LINK[/]" if st.connected else "[bold red]NO LINK[/]"
    age = f"  STAT {time.time() - st.last_stat:.1f}s ago" if st.last_stat else ""
    header = Text.from_markup(
        f"[bold magenta]Drake 2.5 TUI[/]  {link}  [dim]{st.port}[/]{age}"
    )
    layout["header"].update(Panel(header, style="magenta", box=box.ROUNDED))

    mt = Table(show_header=True, header_style="bold cyan", box=box.SIMPLE, expand=True)
    mt.add_column("#", width=3)
    mt.add_column("Mode")
    mt.add_column("", width=2)
    for mid, name in MODES:
        extra = st.eq_on or st.police_on or st.beat_on
        mark = "▶" if mid == st.mode and not extra else ""
        style = "bold white on purple" if mid == st.mode and not extra else ""
        mt.add_row(str(mid), name, mark, style=style)
    eq_style = "bold white on purple" if st.eq_on else ""
    mt.add_row("x", "Equalizer", "▶" if st.eq_on else "", style=eq_style)
    p_style = "bold white on purple" if st.police_on else ""
    mt.add_row("p", "Police", "▶" if st.police_on else "", style=p_style)
    b_style = "bold white on purple" if st.beat_on else ""
    mt.add_row("y", "Beat", "▶" if st.beat_on else "", style=b_style)
    layout["modes"].update(Panel(mt, title="Modes  [0-9] [a]=10  [x]=EQ  [p]=Police  [y]=Beat", border_style="cyan"))

    stbl = Table(show_header=False, box=box.SIMPLE, expand=True)
    stbl.add_column("Key", style="yellow", width=6)
    stbl.add_column("Setting")
    stbl.add_column("Value", justify="right")
    stbl.add_column("Bar")
    stbl.add_row("[ ]", "Brightness B", f"{st.brightness}", bar(st.brightness, 0, 100))
    stbl.add_row("; '", "Speed V", f"{st.speed}", bar(st.speed, 0, 100))
    stbl.add_row(", .", "S amp %", f"{st.amp}", bar(st.amp, 10, 400))
    stbl.add_row("g G", "G gate", f"{st.gate}", bar(st.gate, 5, 2000))
    stbl.add_row("n N", "A preamp %", f"{st.preamp}", bar(st.preamp, 50, 300))
    gn = GAIN_LABELS[st.gain_mode] if 0 <= st.gain_mode < 3 else GAIN_LABELS[0]
    ar = AR_LABELS[st.ar_mode] if 0 <= st.ar_mode < 3 else AR_LABELS[0]
    stbl.add_row("i", "GAIN GN", f"GN{st.gain_mode} {gn}", "")
    stbl.add_row("o", "AR", f"AR{st.ar_mode} {ar}", "")
    src = SRC_LABELS[st.inject_src] if 0 <= st.inject_src < 3 else SRC_LABELS[1]
    stbl.add_row("w", "Inject SRC", f"SRC{st.inject_src} {src}", "")
    stbl.add_row("e", "Sound detect", "ON" if st.sound else "OFF", "")
    th = next((n for i, n in THEMES if i == st.theme), "custom")
    stbl.add_row("t", "Theme", f"{st.theme} {th}", "")
    stbl.add_row("", "Color RGB", st.color, "")
    stbl.add_row(":", "Type cmd", "M5  C255,0,0", "")
    layout["settings"].update(Panel(stbl, title="Settings", border_style="yellow"))

    s2 = Table(show_header=False, box=box.SIMPLE, expand=True)
    s2.add_column("k", style="dim", width=8)
    s2.add_column("v")
    khz = BAND_HZ[st.trigger_band] if 0 <= st.trigger_band < 16 else 0
    s2.add_row("Mic", f"{st.mic}  {bar(st.mic, 0, 800, 12)}")
    bpm_n = str(st.bpm) if st.bpm else "—"
    s2.add_row("BPM", f"{bpm_n}  conf {st.bpm_conf}%")
    held = min(21, (st.bpm - 70) // 5) if st.bpm >= 70 else None
    hist_cell = spark(st.bhist, held, "bold yellow", "magenta")
    hist_cell.append("  70-180", style="dim")
    s2.add_row("hist", hist_cell)
    s2.add_row("Beat", "ON  (y)" if st.beat_on else "off  (y)")
    s2.add_row("Trig K", f"K{st.trigger_band} ~{khz} Hz  (k/K)")
    s2.add_row("Inject", SRC_LABELS[st.inject_src] if 0 <= st.inject_src < 3 else "?")
    s2.add_row("GAIN", GAIN_LABELS[st.gain_mode] if 0 <= st.gain_mode < 3 else "?")
    s2.add_row("AR", AR_LABELS[st.ar_mode] if 0 <= st.ar_mode < 3 else "?")
    s2.add_row("Gate G", f"{st.gate}  (wake M0/M1 when Mic > G)")
    s2.add_row("Uptime", f"{st.uptime}s")
    s2.add_row("HB Seq", f"{st.seq}")
    spec_row = spark(st.spec, st.trigger_band, "bold yellow", "cyan")
    log_txt = "\n".join(st.log) if st.log else "[dim](log empty)[/]"
    layout["status"].update(
        Panel(
            Group(
                s2,
                Text("FFT  ") + spec_row,
                Text(""),
                Text.from_markup(f"[dim]{log_txt}[/]"),
            ),
            title="Live / Spectrum / Log",
            border_style="green",
        )
    )

    help_text = (
        "[bold]Keys[/]  0-9 mode · a=M10 · [ ] B · ; ' V · , . S · g/G gate · n/N A · "
        "i GAIN · o AR · w inject SRC · k/K trigger band · x EQ · e sound · t theme · p police · y beat · l flash · "
        "[bold cyan]:[/] cmd · q quit\n"
        f"[dim]{hint}[/]"
    )
    layout["footer"].update(Panel(help_text, border_style="dim", box=box.ROUNDED))
    return layout


def read_key_win() -> Optional[str]:
    import msvcrt

    if not msvcrt.kbhit():
        return None
    ch = msvcrt.getwch()
    if ch in ("\x00", "\xe0"):
        msvcrt.getwch()
        return None
    return ch


def read_key_unix(fd) -> Optional[str]:
    import select as sel

    if sel.select([sys.stdin], [], [], 0.05)[0]:
        return sys.stdin.read(1)
    return None


def run_tui(port: str) -> None:
    console = Console()
    link = TailLink(port)
    atexit.register(link.close)

    try:
        link.open()
    except serial.SerialException as e:
        console.print(f"[red]Cannot open {port}: {e}[/]")
        console.print("Close Arduino Serial Monitor / another TUI, then retry.")
        sys.exit(1)

    hint = "q quits · i GAIN · o AR · k/K trigger · :GN0 :AR0 · M2 = VU bar"
    last_hb = 0.0
    cmd_mode = False
    cmd_buf = ""

    fd = None
    old = None
    if not IS_WIN:
        import termios
        import tty

        fd = sys.stdin.fileno()
        old = termios.tcgetattr(fd)
        tty.setcbreak(fd)

    def adj(attr: str, delta: int, lo: int, hi: int, prefix: str) -> None:
        with link._lock:
            cur = max(lo, min(hi, getattr(link.st, attr) + delta))
            setattr(link.st, attr, cur)
            val = cur
        link.send(f"{prefix}{val}")

    try:
        with Live(build_ui(link.st, hint), console=console, refresh_per_second=24) as live:
            while True:
                now = time.time()
                if now - last_hb >= 2.0 and not cmd_mode:
                    link.send("HB")
                    last_hb = now

                ch = read_key_win() if IS_WIN else read_key_unix(fd)
                if IS_WIN:
                    time.sleep(0.04)

                if ch:
                    if cmd_mode:
                        if ch in ("\x1b", "\x03"):
                            cmd_mode = False
                            cmd_buf = ""
                            hint = "Cmd cancelled"
                        elif ch in ("\r", "\n"):
                            raw = cmd_buf.strip()
                            cmd_mode = False
                            cmd_buf = ""
                            if raw:
                                for p in raw.split():
                                    link.send(p)
                                hint = f"Sent: {raw}"
                        elif ch in ("\x7f", "\b"):
                            cmd_buf = cmd_buf[:-1]
                            hint = f":{cmd_buf}█"
                        elif ch.isprintable() and len(cmd_buf) < 48:
                            cmd_buf += ch
                            hint = f":{cmd_buf}█"
                    elif ch in ("q", "Q", "\x03"):
                        break
                    elif ch == ":":
                        cmd_mode = True
                        cmd_buf = ""
                        hint = ":█  (M5 · C255,0,0 · G300 · Enter send · Esc cancel)"
                    elif ch in "0123456789":
                        link.send(f"M{ch}")
                    elif ch in ("a", "A"):
                        link.send("M10")
                    elif ch == "[":
                        adj("brightness", -5, 0, 100, "B")
                    elif ch == "]":
                        adj("brightness", 5, 0, 100, "B")
                    elif ch == ";":
                        adj("speed", -5, 0, 100, "V")
                    elif ch == "'":
                        adj("speed", 5, 0, 100, "V")
                    elif ch == ",":
                        adj("amp", -10, 10, 400, "S")
                    elif ch == ".":
                        adj("amp", 10, 10, 400, "S")
                    elif ch == "g":
                        adj("gate", -10, 5, 2000, "G")
                    elif ch == "G":
                        adj("gate", 10, 5, 2000, "G")
                    elif ch == "n":
                        adj("preamp", -10, 50, 300, "A")
                    elif ch == "N":
                        adj("preamp", 10, 50, 300, "A")
                    elif ch == "e":
                        with link._lock:
                            on = link.st.sound
                        link.send("e" if on else "E")
                    elif ch in ("t", "T"):
                        with link._lock:
                            nt = (link.st.theme + 1) % 5
                        link.send(f"T{nt}")
                    elif ch in ("l", "L"):
                        link.send("L")
                    elif ch in ("r", "R"):
                        link.send("R")
                    elif ch in ("h", "H"):
                        link.send("HB")
                    elif ch == "?":
                        link.send("?")
                    elif ch in ("i", "I"):
                        with link._lock:
                            ng = (link.st.gain_mode + 1) % 3
                        link.send(f"GN{ng}")
                    elif ch in ("o", "O"):
                        with link._lock:
                            na = (link.st.ar_mode + 1) % 3
                        link.send(f"AR{na}")
                    elif ch == "k":
                        with link._lock:
                            nb = (link.st.trigger_band - 1) % 16
                        link.send(f"K{nb}")
                    elif ch == "K":
                        with link._lock:
                            nb = (link.st.trigger_band + 1) % 16
                        link.send(f"K{nb}")
                    elif ch in ("w", "W"):
                        with link._lock:
                            ns = (link.st.inject_src + 1) % 3
                        link.send(f"SRC{ns}")
                    elif ch in ("x", "X"):
                        link.send("EQ")
                    elif ch == "p":
                        link.send("P")
                    elif ch in ("y", "Y"):
                        with link._lock:
                            on = link.st.beat_on
                        link.send("BEAT0" if on else "BEAT1")
                    elif ch == "z":
                        link.send("Z")
                        hint = "Reboot sent (Z)"

                with link._lock:
                    snap = TailState(
                        mode=link.st.mode,
                        brightness=link.st.brightness,
                        speed=link.st.speed,
                        amp=link.st.amp,
                        gate=link.st.gate,
                        preamp=link.st.preamp,
                        sound=link.st.sound,
                        color=link.st.color,
                        theme=link.st.theme,
                        mic=link.st.mic,
                        uptime=link.st.uptime,
                        seq=link.st.seq,
                        trigger_band=link.st.trigger_band,
                        eq_on=link.st.eq_on,
                        police_on=link.st.police_on,
                        beat_on=link.st.beat_on,
                        gain_mode=link.st.gain_mode,
                        ar_mode=link.st.ar_mode,
                        inject_src=link.st.inject_src,
                        bpm=link.st.bpm,
                        bpm_conf=link.st.bpm_conf,
                        spec=list(link.st.spec),
                        bhist=list(link.st.bhist),
                        log=deque(link.st.log, maxlen=8),
                        connected=link.st.connected,
                        port=link.st.port,
                        last_stat=link.st.last_stat,
                    )
                if cmd_mode:
                    hint = f":{cmd_buf}█  (Enter send · Esc cancel)"
                live.update(build_ui(snap, hint))
    finally:
        if old is not None and fd is not None:
            import termios

            try:
                termios.tcsetattr(fd, termios.TCSADRAIN, old)
            except Exception:
                pass
        link.close()
        console.print("[dim]TUI closed — COM port released.[/]")


def main() -> None:
    ap = argparse.ArgumentParser(description="Drake 2.5 USB TUI")
    ap.add_argument("-p", "--port", help="Serial port (default: auto CP2102)")
    ap.add_argument("-l", "--list", action="store_true", help="List ports and exit")
    args = ap.parse_args()

    if args.list:
        for p in list_serial_ports():
            print(f"{p.device:20}  {p.description}")
        return

    port = pick_port(args.port)
    print(f"Opening {port} … (q quits)")
    run_tui(port)


if __name__ == "__main__":
    main()
