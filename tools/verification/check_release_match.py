"""Play a packaged 4v4 through the visible menu and time the focused Windows capture stream."""
import argparse
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import subprocess
import time

import numpy as np
from PIL import Image

from check_frame_histogram import panel_visible
from check_preparation import click_preparation_button, focused_frame, preparation_bounds, WM_CLOSE
from focus_gamepad_window import focus
from movement.record_window import client_window, initialize_capture_process


def measure_window(window: int, duration: float, folder: Path) -> dict:
    dll = Path(__file__).resolve().parents[2] / "local/validation/capture-tool/GameWindow.dll"
    api = ctypes.CDLL(str(dll))
    api.OpenGameWindow.argtypes = [wintypes.HWND, ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)]
    api.OpenGameWindow.restype = ctypes.c_void_p
    api.CloseGameWindow.argtypes = [ctypes.c_void_p]
    api.CloseGameWindow.restype = None
    api.ReadGameWindowTime.argtypes = [ctypes.c_void_p]
    api.ReadGameWindowTime.restype = ctypes.c_int64
    api.ReadGameWindowRegion.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int,
                                        ctypes.c_int, ctypes.c_int, ctypes.c_size_t]
    api.GameWindowTimestamp.argtypes = [ctypes.c_void_p]
    api.GameWindowTimestamp.restype = ctypes.c_int64
    user = ctypes.windll.user32
    user.GetForegroundWindow.restype = wintypes.HWND
    width, height = ctypes.c_int(), ctypes.c_int()
    source = api.OpenGameWindow(window, ctypes.byref(width), ctypes.byref(height))
    if not source:
        raise RuntimeError("The focused match did not provide a Windows graphics capture source")
    stamps: list[int] = []
    panels: list[tuple[int, np.ndarray]] = []
    # The HUD uses the reference canvas scaled to the verified 1080p client.
    origin, frame = wintypes.POINT(), wintypes.RECT()
    try:
        if not user.ClientToScreen(wintypes.HWND(window), ctypes.byref(origin)) or ctypes.windll.dwmapi.DwmGetWindowAttribute(
                wintypes.HWND(window), 9, ctypes.byref(frame), ctypes.sizeof(frame)) != 0:
            raise OSError("Missing capture bounds for the game HUD")
        x, y = origin.x - frame.left + 18, origin.y - frame.top + 115
        pixels = np.empty((250, 411, 4), dtype=np.uint8)
        next_panel = 4.
        until = time.monotonic() + duration + 2
        while time.monotonic() < until:
            if user.GetForegroundWindow() != window:
                raise RuntimeError("The game lost foreground during the measured interval")
            if stamps and (stamps[-1] - stamps[0]) / 1e7 >= next_panel:
                ready = api.ReadGameWindowRegion(source, pixels.ctypes.data, x, y, 411, 250, pixels.nbytes)
                stamp = api.GameWindowTimestamp(source) if ready > 0 else ready
                if stamp > 0:
                    panels.append((stamp, pixels[:, :, [2, 1, 0]].copy()))
                    next_panel += 4.
            else:
                stamp = api.ReadGameWindowTime(source)
            if stamp < 0:
                raise RuntimeError("The capture session lost the match window")
            if stamp:
                if stamps and stamp <= stamps[-1]:
                    raise RuntimeError("Non-increasing capture time")
                stamps.append(stamp)
                if (stamp - stamps[0]) / 1e7 >= duration:
                    break
            else:
                time.sleep(.001)
        else:
            raise TimeoutError("The complete foreground capture interval was unavailable")
    finally:
        api.CloseGameWindow(source)
    milliseconds = np.diff(stamps) / 10000.
    if len(panels) < int(duration // 4) - 1:
        raise RuntimeError("Too few overlapping game histogram samples")
    histories = []
    for index, (stamp, rgb) in enumerate(panels):
        name = f"histogram-{index:02}.png"
        Image.fromarray(rgb).save(folder / name)
        # Sample only the base of the bars, clear of the labelled guide lines.
        bases = rgb[210:213, 59:394].astype(np.int16)
        colors = {"green": (93, 218, 172), "yellow": (255, 197, 87), "red": (255, 103, 113)}
        seen = {color: bool(np.any(np.max(np.abs(bases - ink), axis=2) < 10)) for color, ink in colors.items()}
        if not any(seen.values()):
            raise RuntimeError("Could not read the filled game histogram")
        histories.append({"stamp100ns": stamp, "image": name, "bars": seen})
    return {"capture": "Windows Graphics Capture SystemRelativeTime", "durationSeconds": (stamps[-1]-stamps[0])/1e7,
            "frames": len(stamps), "captureHz": 1000 / float(np.mean(milliseconds)),
            "p50Ms": float(np.median(milliseconds)), "p99Ms": float(np.quantile(milliseconds, .99)),
            "maxMs": float(max(milliseconds)), "over16_67ms": int(np.sum(milliseconds > 1000/60)),
            "timestamps100ns": stamps, "engineHistogram": histories}


def check(game: Path, folder: Path, seconds: float) -> None:
    if seconds < 10:
        raise ValueError("The sample must cover at least one full HUD history")
    folder.mkdir(parents=True, exist_ok=False)
    initialize_capture_process()
    user = ctypes.windll.user32
    user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    user.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    process = subprocess.Popen([str(game), "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes",
                                "-WinX=160", "-WinY=75", "-NoSplash"], cwd=game.parent)
    try:
        focus(process.pid)
        window = client_window(process.pid)
        if not window:
            raise RuntimeError("The game has no visible client window")
        until = time.monotonic() + 40
        while time.monotonic() < until:
            picture = focused_frame(window)
            bounds = preparation_bounds(picture)
            if bounds:
                break
            time.sleep(.25)
        else:
            raise RuntimeError("The packaged game did not show its preparation menu")
        picture.save(folder / "startup.png")
        click_preparation_button(window, bounds, 185, 136)
        configured = focused_frame(window)
        configured.save(folder / "4v4.png")
        click_preparation_button(window, bounds, 720, 710)
        time.sleep(10.5)
        first = focused_frame(window)
        if preparation_bounds(first) or not panel_visible(first):
            raise RuntimeError("The match and default FPS histogram must both be visible")
        first.save(folder / "first.png")
        result = measure_window(window, seconds, folder)
        last = focused_frame(window)
        last.save(folder / "last.png")
        if preparation_bounds(last) or not panel_visible(last):
            raise RuntimeError("The focused match HUD disappeared")
        # Exclude the scoreboard and histogram when checking the on-court activity.
        area = (420, 230, 1600, 850)
        delta = np.abs(np.asarray(last.crop(area), dtype=np.int16) - np.asarray(first.crop(area), dtype=np.int16))
        changed = int((delta.max(axis=2) > 18).sum())
        if changed < 1000:
            raise RuntimeError("Insufficient court activity between the two exposures")
        result.update(build=str(game), pid=process.pid, clientSize=list(last.size), courtChangedPixels=changed,
                      foreground=True, mode="local watch both teams", teamSize=4)
        (folder / "result.json").write_text(json.dumps(result), encoding="utf-8")
        print(json.dumps({k: v for k, v in result.items() if k not in ("timestamps100ns", "engineHistogram")}))
    finally:
        window = client_window(process.pid)
        if window:
            user.PostMessageW(window, WM_CLOSE, 0, 0)
        try:
            process.wait(timeout=8)
        except subprocess.TimeoutExpired:
            process.terminate()
            process.wait(timeout=8)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--seconds", type=float, default=45)
    args = parser.parse_args()
    check(args.game.resolve(), args.output.resolve(), args.seconds)
