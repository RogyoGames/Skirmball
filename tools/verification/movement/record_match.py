"""Record the complete client area at observed presentation times during a network match."""
import argparse
import csv
import ctypes
from concurrent.futures import ThreadPoolExecutor
from collections import deque
from ctypes import wintypes
from fractions import Fraction
import json
from pathlib import Path
import re
import time

import av
import numpy as np
from record_window import client_window, initialize_capture_process


def record(pid: int, folder: Path, limit: int, client_log: Path) -> None:
    tools = Path(__file__).resolve().parents[3] / "local/validation/capture-tool"
    initialize_capture_process()
    api = ctypes.CDLL(str(tools / "GameWindow.dll"))
    api.OpenGameWindow.argtypes = [wintypes.HWND, ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)]
    api.OpenGameWindow.restype = ctypes.c_void_p
    api.CloseGameWindow.argtypes = [ctypes.c_void_p]
    api.CloseGameWindow.restype = None
    api.ReadGameWindowRegionAfter.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int,
                                        ctypes.c_int, ctypes.c_int, ctypes.c_size_t, ctypes.c_int64]
    api.GameWindowTimestamp.argtypes = [ctypes.c_void_p]
    api.GameWindowTimestamp.restype = ctypes.c_int64
    until = time.monotonic() + 55
    window = client_window(pid)
    while not window and time.monotonic() < until:
        time.sleep(.1)
        window = client_window(pid)
    if not window:
        raise RuntimeError("The game has no visible client window")
    user = ctypes.windll.user32
    user.GetForegroundWindow.restype = wintypes.HWND
    width, height = ctypes.c_int(), ctypes.c_int()
    source = api.OpenGameWindow(window, ctypes.byref(width), ctypes.byref(height))
    if not source:
        raise RuntimeError("Windows could not capture the game")
    stamps: list[int] = []
    winning_score = ""
    trace_finished = False
    ticks = Fraction(1, 1000)
    try:
        origin, bounds, client = wintypes.POINT(), wintypes.RECT(), wintypes.RECT()
        ctypes.windll.user32.ClientToScreen(wintypes.HWND(window), ctypes.byref(origin))
        ctypes.windll.user32.GetClientRect(wintypes.HWND(window), ctypes.byref(client))
        ctypes.windll.dwmapi.DwmGetWindowAttribute(wintypes.HWND(window), 9, ctypes.byref(bounds), ctypes.sizeof(bounds))
        x, y = origin.x - bounds.left, origin.y - bounds.top
        w, h = client.right, client.bottom
        if w < 960 or h < 540 or x < 0 or y < 0 or x+w > width.value or y+h > height.value:
            raise RuntimeError(f"Unexpected game window geometry {x},{y},{w},{h}")
        pixels = np.empty((h,w,4), np.uint8)
        with av.open(str(folder / "match-picture.mp4"), "w", options={"movflags":"+faststart"}) as dest, ThreadPoolExecutor(max_workers=1) as encoder:
            video = dest.add_stream("h264_nvenc", rate=72)
            if not isinstance(video, av.video.stream.VideoStream):
                raise TypeError("The encoder did not provide a video stream")
            video.width, video.height, video.pix_fmt = w, h, "yuv420p"
            video.bit_rate = 5_000_000
            video.time_base = video.codec_context.time_base = ticks
            video.codec_context.gop_size = 72
            video.options = {"preset":"p4", "tune":"ll", "rc":"vbr", "maxrate":"7000k", "bufsize":"7000k", "bf":"0"}
            video.codec_context.open()
            def encode_frame(frame: av.VideoFrame) -> None:
                for packet in video.encode(frame):
                    dest.mux(packet)

            pending = deque()
            encoder_drops = 0
            (folder / "camera-ready").touch()
            until = time.monotonic()+80
            while not (folder / "start-match-film").exists():
                if time.monotonic() >= until:
                    raise TimeoutError("The last seat did not arrive")
                time.sleep(.025)
            foreground_checks = 0

            def check_foreground() -> None:
                nonlocal foreground_checks
                foreground_checks += 1
                if user.GetForegroundWindow() != window or user.IsIconic(wintypes.HWND(window)):
                    raise RuntimeError("The recorded game window lost foreground focus")

            check_foreground()
            start_stamp = time.perf_counter_ns() // 100
            deadline = time.monotonic() + limit + 5
            slot = -1
            earliest = start_stamp
            next_check = 0.
            end_at = 0.
            while time.monotonic() < deadline:
                check_foreground()
                now = time.monotonic()
                if now > next_check:
                    next_check = now + .5
                    if not end_at:
                        with client_log.open("rb") as log:
                            log.seek(max(0,client_log.stat().st_size-8192))
                            tail = log.read()
                            trace_finished = b"Skirmball display probe " in tail and b" saved=1" in tail
                            score = re.search(rb"Skirmball (?:local |remote )?full time score=(\d+-\d+)\b", tail)
                        if score:
                            winning_score = score[1].decode("ascii")
                            end_at = now+2
                    if trace_finished or (end_at and now >= end_at):
                        break
                while pending and pending[0].done():
                    pending.popleft().result()
                status = api.ReadGameWindowRegionAfter(source,pixels.ctypes.data,x,y,w,h,pixels.nbytes,earliest)
                if status < 0:
                    raise RuntimeError("Game capture failed")
                if not status:
                    time.sleep(.001)
                    continue
                check_foreground()
                stamp = int(api.GameWindowTimestamp(source))
                # The frame pool can retain an image from before the eighth connection.
                if stamp < start_stamp:
                    continue
                elapsed = (stamp-stamps[0]) / 1e7 if stamps else 0.
                new_slot = int(elapsed * 72)
                if new_slot <= slot:
                    continue
                slot = new_slot
                earliest = (stamps[0] if stamps else stamp) + ((slot+1)*10_000_000+71)//72
                if len(pending) >= 5:
                    encoder_drops += 1
                    continue
                frame = av.VideoFrame.from_ndarray(pixels, format="bgra")
                frame.time_base, frame.pts = ticks, round(elapsed*1000)
                pending.append(encoder.submit(encode_frame, frame))
                if not stamps:
                    (folder/"first-frame.json").write_text(json.dumps({"first100ns":stamp}), encoding="utf-8")
                stamps.append(stamp)
                if elapsed >= limit:
                    break
            for work in pending:
                work.result()
            for packet in video.encode(None):
                dest.mux(packet)
        if len(stamps) < 2:
            raise RuntimeError("No complete real-time capture")
        duration = (stamps[-1]-stamps[0])/1e7
        if duration < limit - 1 and not winning_score and not trace_finished:
            raise RuntimeError("The film ended early without a result")
        with (folder/"camera.csv").open("w",newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(["wgc_time_100ns"])
            writer.writerows((v,) for v in stamps)
        (folder/"camera.json").write_text(json.dumps({"width":w,"height":h,"seconds":duration,
            "foregroundChecks":foreground_checks,"foregroundPid":pid,"foregroundWindow":window,
            "frames":len(stamps),"encoderDrops":encoder_drops,"first100ns":stamps[0],"last100ns":stamps[-1],"winningScore":winning_score}),encoding="utf-8")
    finally:
        api.CloseGameWindow(source)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pid",type=int)
    parser.add_argument("folder",type=Path)
    parser.add_argument("seconds",type=int)
    parser.add_argument("client_log",type=Path)
    args = parser.parse_args()
    record(args.pid,args.folder,args.seconds,args.client_log)
