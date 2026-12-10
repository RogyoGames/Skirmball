"""Exercise the frame histogram and its keyboard chord in a packaged Windows client."""
import argparse
import ctypes
from ctypes import wintypes
from datetime import datetime, timezone
from pathlib import Path
import re
import subprocess
import time

import numpy as np
from PIL import Image

from check_preparation import focused_frame, preparation_bounds
from focus_gamepad_window import focus
from movement.record_window import client_window


def panel_visible(image: Image.Image) -> bool:
    scale = ((image.width / 1600) * (image.height / 900)) ** .5
    area = tuple(round(n * scale) for n in (20, 100, 352, 294))
    pixels = np.asarray(image.crop(area), dtype=np.int16)
    pink = np.all(np.abs(pixels - [97, 43, 74]) < [28, 22, 24], axis=2)
    return float(np.mean(pink)) > .65


def filled_columns(image: Image.Image) -> int:
    scale = ((image.width / 1600) * (image.height / 900)) ** .5
    area = tuple(round(n * scale) for n in (64, 151, 344, 274))
    pixels = np.asarray(image.crop(area), dtype=np.int16)
    colors = ([93, 218, 172], [255, 197, 87], [255, 103, 113])
    bars = np.any([np.max(np.abs(pixels - color), axis=2) < 12 for color in colors], axis=0)
    return int(np.count_nonzero(np.any(bars, axis=0)))


def run(game: Path, folder: Path, position: list[int] | None = None) -> None:
    user = ctypes.windll.user32
    user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    user.GetForegroundWindow.restype = wintypes.HWND
    folder.mkdir(parents=True, exist_ok=False)
    logfile = folder / "game.log"
    process = subprocess.Popen([str(game), "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes",
                                "-NoSplash", "-nosound", "-forcelogflush", "-SkirmballGamepadTrace",
                                *([f"-WinX={position[0]}", f"-WinY={position[1]}"] if position else []),
                                "-abslog=" + str(logfile)], cwd=game.parent)
    held: set[int] = set()
    try:
        focus(process.pid)
        until = time.monotonic() + 85
        window = None
        while process.poll() is None and time.monotonic() < until:
            window = client_window(process.pid)
            if window and preparation_bounds(focused_frame(window)):
                break
            time.sleep(.25)
        else:
            raise RuntimeError("The preparation screen did not appear.")
        assert window
        focus(process.pid)

        def key(code: int, down: bool) -> None:
            if down:
                focus(process.pid)
            flags = (0 if down else 2) | (1 if code == 0xA3 else 0)
            user.keybd_event(code, user.MapVirtualKeyW(code, 0), flags, 0)
            if down:
                held.add(code)
            else:
                held.discard(code)

        def tap(code: int) -> None:
            key(code, True)
            time.sleep(.09)
            key(code, False)

        def chord(ctrl: int) -> None:
            key(ctrl, True)
            tap(0x44)
            key(ctrl, False)

        def screenshot(name: str, visible: bool) -> Image.Image:
            time.sleep(.25)
            picture = focused_frame(window)
            picture.save(folder / (name + ".png"))
            if panel_visible(picture) != visible:
                raise RuntimeError("Wrong histogram visibility: " + name)
            return picture

        screenshot("startup", True)
        chord(0xA2)
        screenshot("initial-toggle-off", False)
        chord(0xA2)
        time.sleep(2.)
        first = filled_columns(screenshot("preparation-on", True))
        time.sleep(1.)
        second = filled_columns(screenshot("preparation-later", True))
        if first < 8 or second <= first + 8:
            raise RuntimeError(f"Visible histogram did not sample and scroll: {first}, {second}")
        chord(0xA2)
        screenshot("preparation-off", False)
        tap(0x44)
        screenshot("plain-d-in-menu", False)
        time.sleep(10.5)  # A hidden panel must neither fill nor flush its time window.
        tap(0x0D)
        time.sleep(.8)
        if "Skirmball local kickoff" not in logfile.read_text(encoding="utf-8-sig", errors="replace"):
            raise RuntimeError("Enter did not start a match.")

        key(0xA3, True)
        key(0x44, True)
        time.sleep(.12)
        key(0xA3, False)
        blocked_start = time.time()
        time.sleep(.55)
        key(0x44, True)  # Simulate repeat after releasing Ctrl first.
        time.sleep(.8)
        blocked_end = time.time()
        key(0x44, False)
        resumed = filled_columns(screenshot("match", True))
        if not second <= resumed < second + 85:
            raise RuntimeError(f"History advanced or expired while hidden: {second}, {resumed}")
        key(0x44, True)
        plain_start = time.time()
        time.sleep(1.3)
        plain_end = time.time()
        key(0x44, False)
        chord(0xA2)
        screenshot("match-off", False)
        tap(0x1B)
        chord(0xA2)
        if preparation_bounds(screenshot("returned", True)) is None:
            raise RuntimeError("Escape did not return to preparation.")

        recorded = logfile.read_text(encoding="utf-8-sig", errors="replace")
        samples = []
        for stamp, move in re.findall(r"\[([\d.:-]+)\].*?Skirmball gamepad seat=0 .*? move=(-?\d+),", recorded):
            when = datetime.strptime(stamp, "%Y.%m.%d-%H.%M.%S:%f").replace(tzinfo=timezone.utc)
            samples.append((when.timestamp(), int(move)))
        blocked = [v for t, v in samples if blocked_start + .1 < t < blocked_end]
        plain = [v for t, v in samples if plain_start + .1 < t < plain_end]
        if not blocked or max(map(abs, blocked)) > 8 or not plain or min(plain) != 127:
            raise RuntimeError(f"Right movement with reserved D / plain D: {blocked} / {plain}")
        print(f"PASS preparation and match; sampled plot widths {first}, {second}, {resumed}; "
              f"right movement with reserved D / plain D: {blocked} / {plain}")
    finally:
        for code in held:
            user.keybd_event(code, user.MapVirtualKeyW(code, 0), 2 | (1 if code == 0xA3 else 0), 0)
        if process.poll() is None:
            handle = client_window(process.pid)
            if handle:
                user.PostMessageW(wintypes.HWND(handle), 0x0010, 0, 0)
            try:
                process.wait(timeout=8)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait(timeout=8)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--position", nargs=2, type=int, metavar=("X", "Y"))
    args = parser.parse_args()
    run(args.game.resolve(), args.folder.resolve(), args.position)
