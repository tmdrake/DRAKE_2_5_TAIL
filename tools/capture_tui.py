#!/usr/bin/env python3
"""One-shot TUI frame → docs/tui.svg (needs COM5 free)."""

import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).resolve().parent))

from rich.console import Console

from tail_tui import TailLink, build_ui, pick_port


def main() -> None:
    out = ROOT / "docs" / "tui.svg"
    out.parent.mkdir(exist_ok=True)
    port = pick_port("COM5" if len(sys.argv) < 2 else sys.argv[1])
    link = TailLink(port)
    try:
        link.open()
        time.sleep(1.6)
        with link._lock:
            snap = link.st
        console = Console(record=True, width=118, height=36, force_terminal=True)
        console.print(build_ui(snap, "k/K trigger band · M2 VU spectrum · q quit"))
        console.save_svg(str(out), title="Drake 2.5 USB TUI")
        print(f"wrote {out}")
    finally:
        link.close()


if __name__ == "__main__":
    main()
