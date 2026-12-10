"""Exercise the actual packaged local menu through Windows input. Capture only the test process."""
import argparse
import ctypes
from ctypes import wintypes
import json
import os
import re
import subprocess
import time
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

from focus_gamepad_window import focus
from movement.record_window import client_window

WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP = 0x0200, 0x0201, 0x0202
WM_KEYDOWN, WM_KEYUP, WM_CLOSE = 0x0100, 0x0101, 0x0010


def preparation_bounds(image: Image.Image) -> tuple[int, int, int, int] | None:
    pixels = np.asarray(image.convert("RGB"), dtype=np.int16)
    ink = np.array([14, 33, 38], dtype=np.int16)
    mask = np.all(np.abs(pixels - ink) <= 1, axis=2).astype(np.uint8)
    _, labels, stats, _ = cv2.connectedComponentsWithStats(mask, connectivity=8)
    for index in np.argsort(stats[1:, cv2.CC_STAT_AREA])[::-1] + 1:
        x, y, width, height, area = stats[index].tolist()
        if area > image.width * image.height * .08 and abs(width / height - 1080 / 746) < .045:
            # Partial antialias coverage can admit isolated edge pixels as the background moves.
            panel = labels[y:y + height, x:x + width] == index
            rows = np.flatnonzero(panel.sum(axis=1) >= width * .25)
            columns = np.flatnonzero(panel.sum(axis=0) >= height * .25)
            if rows.size and columns.size:
                return x + int(columns[0]), y + int(rows[0]), int(columns[-1] - columns[0] + 1), int(rows[-1] - rows[0] + 1)
    return None


def capture_client(window: int) -> Image.Image:
    library = ctypes.CDLL(str(Path(__file__).resolve().parents[2] / "local/validation/capture-tool/GameWindow.dll"))
    library.OpenGameWindow.argtypes = [wintypes.HWND, ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)]
    library.OpenGameWindow.restype = ctypes.c_void_p
    library.ReadGameWindow.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
    library.CloseGameWindow.argtypes = [ctypes.c_void_p]
    width, height = ctypes.c_int(), ctypes.c_int()
    source = library.OpenGameWindow(window, ctypes.byref(width), ctypes.byref(height))
    if not source:
        raise RuntimeError("Could not open Windows Graphics Capture for the test window")
    try:
        pixels = np.empty((height.value,width.value,4), np.uint8)
        until = time.monotonic() + 6
        while time.monotonic() < until:
            captured = library.ReadGameWindow(source,pixels.ctypes.data)
            if captured < 0:
                raise RuntimeError("Lost the test window capture")
            if captured:
                break
            time.sleep(.025)
        else:
            raise RuntimeError("No presented frame from the test window")
        frame, client = wintypes.RECT(), wintypes.RECT()
        origin = wintypes.POINT(0,0)
        if ctypes.windll.dwmapi.DwmGetWindowAttribute(wintypes.HWND(window),9,ctypes.byref(frame),ctypes.sizeof(frame)) != 0:
            raise OSError("Missing visible window bounds")
        ctypes.windll.user32.GetClientRect(wintypes.HWND(window),ctypes.byref(client))
        ctypes.windll.user32.ClientToScreen(wintypes.HWND(window),ctypes.byref(origin))
        x, y = origin.x - frame.left, origin.y - frame.top
        return Image.fromarray(cv2.cvtColor(pixels,cv2.COLOR_BGRA2RGB)).crop((x,y,x+client.right,y+client.bottom))
    finally:
        library.CloseGameWindow(source)


def focused_frame(window: int) -> Image.Image:
    user = ctypes.windll.user32
    user.GetForegroundWindow.restype = wintypes.HWND
    if user.GetForegroundWindow() != window:
        raise RuntimeError("The reviewed game window lost foreground before capture")
    picture = capture_client(window)
    if user.GetForegroundWindow() != window or picture.size != (1920, 1080):
        raise RuntimeError(f"Expected a focused 1920x1080 client frame, got {picture.size}")
    return picture


def click_preparation_button(window: int, bounds: tuple[int, int, int, int], x: int, y: int) -> None:
    user = ctypes.windll.user32
    user.PostMessageW.argtypes = [wintypes.HWND,wintypes.UINT,wintypes.WPARAM,wintypes.LPARAM]
    user.ClientToScreen.argtypes = [wintypes.HWND,ctypes.POINTER(wintypes.POINT)]
    left, top, width, height = bounds
    pixel = (round(left + width*x/1080), round(top + height*y/746))
    xy = pixel[0] | (pixel[1] << 16)
    # Slate gets the physical pointer from the OS when handling button events.
    point = wintypes.POINT(*pixel)
    if not user.ClientToScreen(window, ctypes.byref(point)):
        raise OSError("The test window lost its client area")
    user.SetCursorPos(point.x, point.y)
    user.PostMessageW(window, WM_MOUSEMOVE, 0, xy)
    time.sleep(.12)
    user.PostMessageW(window, WM_LBUTTONDOWN, 1, xy)
    time.sleep(.10)
    user.PostMessageW(window, WM_LBUTTONUP, 0, xy)
    time.sleep(.22)


def run(game: Path, folder: Path) -> None:
    user = ctypes.windll.user32
    user.PostMessageW.argtypes = [wintypes.HWND,wintypes.UINT,wintypes.WPARAM,wintypes.LPARAM]
    user.ClientToScreen.argtypes = [wintypes.HWND,ctypes.POINTER(wintypes.POINT)]
    user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    folder.mkdir(parents=True, exist_ok=False)
    logfile = folder / "game.log"
    # Prefer the left monitor when present and stay on-screen with a single monitor.
    window_x = int(os.environ.get("SKIRMBALL_REVIEW_WINDOW_X", user.GetSystemMetrics(76) + 60))
    process = subprocess.Popen([str(game), "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes",
                                f"-WinX={window_x}", "-WinY=80", "-NoSplash", "-nosound",
                                "-SkirmballStateProbe", "-abslog=" + str(logfile)], cwd=game.parent)
    try:
        focus(process.pid)
        until = time.monotonic() + 90
        handle = None
        bounds = None
        while time.monotonic() < until and process.poll() is None:
            handle = client_window(process.pid)
            if handle:
                picture = focused_frame(handle)
                bounds = preparation_bounds(picture)
                if bounds:
                    picture.save(folder / "startup.png")
                    break
            time.sleep(.35)
        if not bounds or not handle:
            if handle:
                focused_frame(handle).save(folder / "startup-failure.png")
            raise RuntimeError("The test process did not display the preparation panel at startup")
        window = handle
        left, top, width, height = bounds
        def button(x: int, y: int) -> None:
            click_preparation_button(window, bounds, x, y)

        def key(code: int) -> None:
            scan = user.MapVirtualKeyW(code, 0)
            user.PostMessageW(window, WM_KEYDOWN, code, 1 | (scan << 16))
            time.sleep(.16)
            user.PostMessageW(window, WM_KEYUP, code, 1 | (scan << 16) | (3 << 30))
            time.sleep(.3)

        def log() -> str:
            return logfile.read_text(encoding="utf-8-sig", errors="replace") if logfile.is_file() else ""

        def await_count(pattern: str, expected: int = 1) -> None:
            end = time.monotonic() + 12
            while time.monotonic() < end and process.poll() is None:
                if len(re.findall(pattern, log())) >= expected:
                    return
                time.sleep(.2)
            focused_frame(window).save(folder / "action-failure.png")
            raise RuntimeError("Menu action failed: " + pattern)

        time.sleep(1.0)
        baseline = focused_frame(window)
        key(0x70)  # F1 opens help over preparation
        help_image = focused_frame(window)
        help_image.save(folder / "controls.png")
        def changed_in_help_region(first: Image.Image, second: Image.Image) -> int:
            region = (left + 20,top + 45,left + 310,top + 182)
            a = np.asarray(first.crop(region),dtype=np.int16)
            b = np.asarray(second.crop(region),dtype=np.int16)
            return int(np.count_nonzero(np.max(np.abs(a-b),axis=2) > 18))
        opened_difference = changed_in_help_region(baseline,help_image)
        if opened_difference < 800:
            raise RuntimeError("The F1 controls panel did not appear over preparation")
        key(0x70)
        end = time.monotonic() + 4
        while True:
            restored = focused_frame(window)
            difference = changed_in_help_region(baseline,restored)
            if difference < opened_difference * .1:
                break
            if time.monotonic() >= end:
                baseline.save(folder / "controls-baseline.png")
                restored.save(folder / "controls-closed.png")
                raise RuntimeError(f"The F1 controls panel did not close ({opened_difference} changed pixels on open, {difference} on close)")
            time.sleep(.15)
        if re.search(r"Skirmball snapshot tick=[1-9]",log()):
            raise RuntimeError("The referee advanced before the first local match")
        key(0x1B)
        if preparation_bounds(focused_frame(window)) is None:
            raise RuntimeError("Escape in preparation dismissed the menu")
        button(968,39)
        await_count(r"Skirmball audio muted=[01]")
        first_mute = re.findall(r"Skirmball audio muted=([01])", log())[-1]
        button(968,39)
        await_count(r"Skirmball audio muted=" + str(1 - int(first_mute)))
        button(185,136)  # 4v4
        await_count(r"Skirmball preparation size=4 tick=0 home=0 away=0")
        button(980,98)   # zero fleet
        for group in range(3):
            button(60 + 350*group,634)  # inactive AI
        button(435,392)  # replace the rifle with a sniper
        focused_frame(window).save(folder / "configured.png")
        button(720,710)  # watch both teams
        await_count(r"Skirmball local kickoff size=4 watch=1 tick=0 kit=9 credits=0 fleet=2 ai=000")
        await_count(r"Skirmball snapshot tick=(?:[2-9]\d|\d{3,}) ")
        key(0x1B)
        await_count(r"Skirmball preparation size=4 tick=0 home=0 away=0",2)
        time.sleep(.5)
        returned = focused_frame(window)
        returned.save(folder / "escape.png")
        if preparation_bounds(returned) != bounds:
            raise RuntimeError("Escape did not restore the original preparation layout")
        button(4,4)  # empty part of the panel cannot start the match or swallow Enter
        key(0x0D)
        await_count(r"Skirmball local kickoff size=4 watch=0 tick=0 kit=9 credits=0 fleet=2 ai=000")
        key(0x1B)
        await_count(r"Skirmball preparation size=4 tick=0 home=0 away=0",3)
        button(78,136)  # keep the kit across format changes
        await_count(r"Skirmball preparation size=2 tick=0 home=0 away=0")
        button(925,710)
        await_count(r"Skirmball local kickoff size=2 watch=0 tick=0 kit=9 credits=0 fleet=2 ai=000")
        messages = re.findall(r"Skirmball (?:preparation size|local kickoff)[^\r\n]*", log())
        (folder / "result.json").write_text(json.dumps({"build": str(game), "panelBounds": bounds, "transitions": messages}, indent=2),encoding="utf-8")
        print(json.dumps(messages))
    finally:
        if process.poll() is None:
            handle = client_window(process.pid)
            if handle:
                user.PostMessageW(handle, WM_CLOSE, 0, 0)
            try:
                process.wait(timeout=8)
            except subprocess.TimeoutExpired:
                process.terminate()
                process.wait(timeout=8)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    run(args.game.resolve(), args.output.resolve())
