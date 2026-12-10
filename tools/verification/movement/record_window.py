"""Record only the client area of a launched Skirmball rehearsal on Windows."""
import argparse
import csv
import ctypes
from ctypes import wintypes
import os
from pathlib import Path
import subprocess
import time




def initialize_capture_process() -> None:
    # The main thread owns WinRT for this capture process. Closing the last window
    # can leave GraphicsCapture.dll completing work until process exit.
    result = ctypes.windll.combase.RoInitialize(1)
    if result < 0 and result != -2147417850:  # RPC_E_CHANGED_MODE means an apartment already exists.
        raise OSError(f"Cannot initialize Windows Runtime for game capture (HRESULT {result:#x})")


def client_window(pid: int) -> int | None:
    user = ctypes.windll.user32
    user.GetTopWindow.argtypes = [wintypes.HWND]
    user.GetTopWindow.restype = wintypes.HWND
    user.GetWindow.argtypes = [wintypes.HWND,wintypes.UINT]
    user.GetWindow.restype = wintypes.HWND
    handle = user.GetTopWindow(None)
    while handle:
        owner = wintypes.DWORD()
        user.GetWindowThreadProcessId(handle,ctypes.byref(owner))
        bounds = wintypes.RECT()
        if owner.value == pid and user.IsWindowVisible(handle) and user.GetClientRect(handle,ctypes.byref(bounds)):
            if bounds.right >= 600 and bounds.bottom >= 330:
                return handle
        handle = user.GetWindow(handle,2)
    return None


def record(engine: str, game: Path, folder: Path, duration: int) -> None:
    import cv2
    import numpy as np

    folder.mkdir(parents=True,exist_ok=True)
    env = os.environ.copy()
    if engine == "unity":
        env.update(SKIRMBALL_SCENARIO="solo-capped", SKIRMBALL_REVIEW=str(folder),
                   SKIRMBALL_REVIEW_SECONDS=str(duration))
        args = ["-screen-fullscreen","0","-screen-width","960","-screen-height","540","-logFile",str(folder/"game.log")]
    else:
        args = ["/Engine/Maps/Entry?TeamSize=2","-windowed","-ResX=960","-ResY=540","-nosound","-NoSplash",
                "-SkirmballCircleReview","-SkirmballDisplayProbe="+str(folder/"display"),"-abslog="+str(folder/"game.log")]
    library_file = Path(__file__).resolve().parents[3] / "local/validation/capture-tool/GameWindow.dll"
    library = ctypes.CDLL(str(library_file))
    library.OpenGameWindow.argtypes = [wintypes.HWND,ctypes.POINTER(ctypes.c_int),ctypes.POINTER(ctypes.c_int)]
    library.OpenGameWindow.restype = ctypes.c_void_p
    library.ReadGameWindow.argtypes = [ctypes.c_void_p,ctypes.c_void_p]
    library.CloseGameWindow.argtypes = [ctypes.c_void_p]
    initialize_capture_process()
    game_process = subprocess.Popen([str(game),*args],cwd=game.parent,env=env,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    source = None
    writer = None
    fps = 30
    try:
        until = time.monotonic()+70
        handle = None
        while handle is None and time.monotonic()<until and game_process.poll() is None:
            handle = client_window(game_process.pid)
            time.sleep(.025)
        if not handle:
            raise RuntimeError("The rehearsal produced no game client window")
        width, height = ctypes.c_int(), ctypes.c_int()
        source = library.OpenGameWindow(handle,ctypes.byref(width),ctypes.byref(height))
        if not source:
            raise RuntimeError("The game window could not open a Graphics Capture session")
        pixels = np.empty((height.value,width.value,4),np.uint8)
        start = time.monotonic()
        frames = 0
        with (folder/"capture.csv").open("w",newline="") as stream:
            observations = csv.writer(stream)
            observations.writerow(["video_frame","capture_seconds"])
            while game_process.poll() is None and time.monotonic()-start<duration+20:
                captured = time.monotonic()-start
                result = library.ReadGameWindow(source,pixels.ctypes.data)
                if result < 0:
                    if game_process.poll() is None:
                        raise RuntimeError("The game capture surface became unavailable")
                    break
                if result == 0:
                    time.sleep(.002)
                    continue
                if writer is None:
                    writer = cv2.VideoWriter(str(folder/"game.avi"),cv2.VideoWriter.fourcc(*"MJPG"),fps,(width.value,height.value))
                    if not writer.isOpened():
                        raise RuntimeError("MJPEG video encoder unavailable")
                writer.write(cv2.cvtColor(pixels,cv2.COLOR_BGRA2BGR))
                observations.writerow([frames,f"{captured:.6f}"])
                frames+=1
                time.sleep(max(0,(frames/fps)-(time.monotonic()-start)))
        if frames<fps*5:
            raise RuntimeError("Fewer than five seconds of gameplay captured")
        print(f"{engine}: {frames} window samples in {time.monotonic()-start:.2f} seconds")
    finally:
        if source:
            library.CloseGameWindow(source)
        if writer is not None:
            writer.release()
        if game_process.poll() is None:
            game_process.terminate()
            game_process.wait(timeout=10)


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("engine",choices=("unity","unreal"))
    parser.add_argument("executable",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--seconds",type=int,default=16)
    options=parser.parse_args()
    record(options.engine,options.executable.resolve(strict=True),options.output.resolve(),options.seconds)
