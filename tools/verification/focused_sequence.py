"""Record packaged game frames under continuous foreground ownership."""
import ctypes
from ctypes import wintypes
from pathlib import Path
import subprocess
import time

from PIL import Image

from focus_gamepad_window import focus
from movement.record_window import client_window


def record_focused_game(game: Path, arguments: list[str], environment: dict[str, str],
                        last_capture: Path, reference: bool) -> None:
    user = ctypes.windll.user32
    user.GetForegroundWindow.restype = wintypes.HWND
    user.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    with subprocess.Popen([str(game), *arguments], cwd=game.parent, env=environment,
                          stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL) as process:
        try:
            focus(process.pid)
            window = client_window(process.pid)
            if not window:
                raise RuntimeError(f"No {game.name} viewport")
            deadline = time.monotonic() + 38
            while process.poll() is None and time.monotonic() < deadline:
                if last_capture.is_file():
                    # The screenshot is written asynchronously; a complete PNG marks the final rendered phase.
                    try:
                        with Image.open(last_capture) as last:
                            last.verify()
                    except (OSError, SyntaxError):
                        time.sleep(.05)
                        continue
                    break
                if user.GetForegroundWindow() != window:
                    raise RuntimeError(f"Lost foreground during {game.name}")
                time.sleep(.05)
            else:
                if not last_capture.is_file():
                    raise RuntimeError(f"{game.name} ended or timed out before {last_capture.name}")
                with Image.open(last_capture) as last:
                    last.verify()
            if reference:
                # Unity releases its window before its process exits. All measured frames have been written.
                process.wait(timeout=30)
                if process.returncode != 0 or "SKIRMBALL_MATCH_REVIEW_OK" not in (last_capture.parent / "game.log").read_text(encoding="utf-8-sig"):
                    raise RuntimeError("The approved Unity rehearsal did not finish normally")
        finally:
            if process.poll() is None:
                handle = client_window(process.pid)
                if handle:
                    user.PostMessageW(handle, 0x0010, 0, 0)
                try:
                    process.wait(timeout=6)
                except subprocess.TimeoutExpired:
                    process.terminate()
                    process.wait(timeout=5)
