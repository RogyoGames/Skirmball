"""Verify the finish shown by the foreground observer against its opponent and the native referee."""
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import re
import sys
import time

from check_goal_lighting import replay_button
from check_preparation import capture_client, client_window
from focus_gamepad_window import focus


def verify(pid: int, folder: Path, home: int, away: int, finished: int, rows: int) -> dict:
    score = f"{home}-{away}"
    log = (folder / "client-0.log").read_text(encoding="utf-8-sig", errors="replace")
    opponent = (folder / "client-1.log").read_text(encoding="utf-8-sig", errors="replace")
    receipt = f"Skirmball remote full time score={score} tick={finished}"
    evidence = re.search(r"Skirmball remote result displayed tick=([\d.]+) latest=(\d+) finished=(\d+) score=(\d+-\d+) rows=(\d+)", log)
    if not evidence or receipt not in log or receipt not in opponent:
        raise ValueError("The two clients did not receive and show the referee's final outcome")
    shown, latest = float(evidence[1]), int(evidence[2])
    if (int(evidence[3]), evidence[4], int(evidence[5])) != (finished, score, rows):
        raise ValueError("The result panel has a different finish tick, score or roster")
    if shown < finished + 168 or shown > latest + .001:
        raise ValueError(f"The result opened outside the displayed celebration timeline: {evidence[0]}")
    user = ctypes.windll.user32
    user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    user.GetForegroundWindow.restype = wintypes.HWND
    focus(pid)
    window = client_window(pid)
    if not window:
        raise RuntimeError("The connected observer has no viewport")
    path = folder / "result-panel.png"
    deadline = time.monotonic() + 5
    while True:
        if user.GetForegroundWindow() != window:
            raise RuntimeError("The result viewport lost focus")
        picture = capture_client(window)
        if picture.size != (1920, 1080):
            raise ValueError(f"Unexpected result viewport {picture.size}")
        picture.save(path)
        try:
            button = replay_button(path)
            break
        except ValueError:
            if time.monotonic() >= deadline:
                raise
            time.sleep(.1)
    return dict(score=score, rows=rows, finished=finished, displayedTick=shown, latestTick=latest,
                celebrationSeconds=round((shown-finished)/60, 4), replayButton=button)


if __name__ == "__main__":
    home, away, finished, rows = map(int, sys.argv[3:7])
    print(json.dumps(verify(int(sys.argv[1]), Path(sys.argv[2]), home, away, finished, rows)))
