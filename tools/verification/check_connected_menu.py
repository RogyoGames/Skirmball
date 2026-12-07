"""Open a connected player's menu and observe the server and opponent during the interruption."""
import ctypes
from ctypes import wintypes
import json
from pathlib import Path
import re
import sys
import time

from check_preparation import capture_client, client_window, WM_KEYDOWN, WM_KEYUP


def verify(pid: int, folder: Path) -> dict:
    user = ctypes.windll.user32
    user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
    user.PostMessageW.argtypes = [wintypes.HWND,wintypes.UINT,wintypes.WPARAM,wintypes.LPARAM]
    paths = [folder / name for name in ("server.log","client-0.log","client-1.log")]

    def read(path: Path) -> str:
        return path.read_text(encoding="utf-8-sig",errors="replace") if path.exists() else ""

    def wait(path: Path, condition: str) -> None:
        until = time.monotonic()+15
        while time.monotonic()<until:
            if re.search(condition,read(path)):
                return
            time.sleep(.15)
        raise RuntimeError(f"No {condition} in {path.name}")

    def ticks() -> list[int]:
        return [int(re.findall(r"Skirmball snapshot tick=(\d+)",read(path))[-1]) for path in paths]

    wait(paths[1],r"Skirmball probe seat=0 sequence=120 ")
    wait(paths[2],r"Skirmball probe seat=4 sequence=120 ")
    window = client_window(pid)
    if not window:
        raise RuntimeError("The connected test client has no visible game window")

    def key(code: int) -> None:
        scan = user.MapVirtualKeyW(code, 0)
        user.PostMessageW(window,WM_KEYDOWN,code,1|(scan<<16))
        time.sleep(.16)
        user.PostMessageW(window,WM_KEYUP,code,1|(scan<<16)|(3<<30))

    key(0x1B)
    wait(paths[1],r"Skirmball connected menu open=1 seat=0")
    time.sleep(.4)
    capture_client(window).save(folder / "connected-menu.png")
    start=ticks()
    time.sleep(2.5)
    end=ticks()
    if any(b-a<100 for a,b in zip(start,end)):
        raise RuntimeError(f"Opening the personal menu interrupted remote play: {start}, {end}")
    key(0x0D)  # activate the focused play button
    wait(paths[1],r"Skirmball connected menu open=0 seat=0")
    if any("Skirmball preparation size=" in read(path) for path in paths):
        raise RuntimeError("A connected screen reset the round")
    return {"seat":0, "ticksOnOpen":start, "ticksBeforeResume":end}


if __name__ == "__main__":
    print(json.dumps(verify(int(sys.argv[1]),Path(sys.argv[2]))))
