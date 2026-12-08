"""Record timestamped game-window pixels for a real-time visual motion review."""
import argparse
import csv
import ctypes
from ctypes import wintypes
import json
import struct
import subprocess
import sys
import zipfile
import zlib
from pathlib import Path
import time

import cv2
import numpy as np
from record_window import client_window, initialize_capture_process


def write_movie(path: Path, images: list[bytes], indices: np.ndarray, width: int, height: int) -> None:
    """Mux the recorded JPEGs into an indexed OpenDML-compatible small RIFF AVI without a second encoder."""
    def chunk(name: bytes, data: bytes) -> bytes:
        return name + struct.pack("<I", len(data)) + data + (b"\x00" if len(data) % 2 else b"")

    largest = max(map(len, images))
    header = struct.pack("<14I", round(1_000_000/120), largest*120, 0, 0x10, len(indices), 0, 1,
                         largest, width, height, 0, 0, 0, 0)
    stream = struct.pack("<4s4sIHH8I4h", b"vids", b"MJPG", 0, 0, 0, 0, 1, 120, 0, len(indices),
                         largest, 0xffffffff, 0, 0, 0, width, height)
    bitmap = struct.pack("<IiiHH4sIiiII", 40, width, height, 1, 24, b"MJPG", width*height*3, 0, 0, 0, 0)
    stream_list = chunk(b"LIST", b"strl" + chunk(b"strh", stream) + chunk(b"strf", bitmap))
    with path.open("wb") as file:
        file.write(b"RIFF\x00\x00\x00\x00AVI " + chunk(b"LIST", b"hdrl" + chunk(b"avih", header) + stream_list))
        file.write(b"LIST\x00\x00\x00\x00")
        origin = file.tell()
        file.write(b"movi")
        index = bytearray()
        for i in indices:
            data = images[int(i)]
            index.extend(struct.pack("<4sIII", b"00dc", 0x10, file.tell()-origin, len(data)))
            file.write(chunk(b"00dc", data))
        end = file.tell()
        file.seek(origin-4)
        file.write(struct.pack("<I", end-origin))
        file.seek(end)
        file.write(chunk(b"idx1", bytes(index)))
        size = file.tell()
        file.seek(4)
        file.write(struct.pack("<I", size-8))


def capture(pid: int, prefix: Path, seconds: float, orbit: bool) -> None:
    library = Path(__file__).resolve().parents[3] / "local/validation/capture-tool/GameWindow.dll"
    api = ctypes.CDLL(str(library))
    api.OpenGameWindow.argtypes = [wintypes.HWND, ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int)]
    api.OpenGameWindow.restype = ctypes.c_void_p
    api.ReadGameWindowRegion.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_int, ctypes.c_int,
                                        ctypes.c_int, ctypes.c_int, ctypes.c_size_t]
    api.CloseGameWindow.argtypes = [ctypes.c_void_p]
    api.CloseGameWindow.restype = None
    api.GameWindowTimestamp.argtypes = [ctypes.c_void_p]
    api.GameWindowTimestamp.restype = ctypes.c_int64
    window = client_window(pid)
    if not window:
        raise RuntimeError("The specified game process has no visible client window")
    width, height = ctypes.c_int(), ctypes.c_int()
    source = api.OpenGameWindow(window, ctypes.byref(width), ctypes.byref(height))
    if not source:
        raise RuntimeError("Windows Graphics Capture could not open the game window")
    prefix.parent.mkdir(parents=True, exist_ok=True)
    times: list[int] = []
    cv2.setNumThreads(1)
    try:
        # Windows captures the window frame. Keep the actual game client bounds in the recording.
        origin, bounds, client = wintypes.POINT(), wintypes.RECT(), wintypes.RECT()
        ctypes.windll.user32.ClientToScreen(wintypes.HWND(window), ctypes.byref(origin))
        ctypes.windll.user32.GetClientRect(wintypes.HWND(window), ctypes.byref(client))
        ctypes.windll.dwmapi.DwmGetWindowAttribute(wintypes.HWND(window), 9, ctypes.byref(bounds), ctypes.sizeof(bounds))
        x, y = origin.x - bounds.left, origin.y - bounds.top
        if x < 0 or y < 0 or x + client.right > width.value or y + client.bottom > height.value:
            raise RuntimeError("Captured game client bounds changed")
        columns, rows = client.right, client.bottom
        if orbit:
            if (columns, rows) != (1920,1080):
                raise ValueError("The fixed-camera orbit uses a 1920x1080 game window")
            x += 672
            y += 216
            columns, rows = 512, 384
        elif columns >= 960 and rows >= 640:
            # The gameplay camera follows play. Preserve the native suit pixels in the centre of its court.
            x += (columns - 960) // 2
            y += (round(rows * .85) - 540) // 2
            columns, rows = 960, 540
        pixels = np.empty((rows, columns, 4), np.uint8)
        tracker: list[tuple[int, float, float, int]] = []
        low, high = np.array([97,88,60],np.uint8), np.array([105,96,68],np.uint8)
        expires = time.monotonic() + seconds + 8
        with zipfile.ZipFile(prefix.with_suffix(".zip"), "w", compression=zipfile.ZIP_STORED) as storage:
            while time.monotonic() < expires:
                status = api.ReadGameWindowRegion(source, pixels.ctypes.data, x, y, columns, rows, pixels.nbytes)
                if status < 0:
                    raise RuntimeError("The captured game window disappeared")
                if status == 0:
                    time.sleep(.001)
                    continue
                stamp = int(api.GameWindowTimestamp(source))
                if times and stamp <= times[-1]:
                    continue
                scene = cv2.cvtColor(pixels, cv2.COLOR_BGRA2BGR)
                if orbit:
                    image = scene
                    mask = cv2.inRange(image, low, high)
                    _, _, stats, centres = cv2.connectedComponentsWithStats(mask)
                    candidates = [i for i in range(1,len(stats)) if 12 <= stats[i,cv2.CC_STAT_AREA] <= 65]
                    if candidates:
                        if tracker and (stamp-tracker[-1][0]) < 3_000_000:
                            _, last_x, last_y, _ = tracker[-1]
                            best = min(candidates, key=lambda i: (centres[i,0]-last_x)**2 + (centres[i,1]-last_y)**2)
                            displacement = np.hypot(centres[best,0]-last_x,centres[best,1]-last_y)
                            plausible = displacement <= 6 + (stamp-tracker[-1][0])*.000025
                        else:
                            best = max(candidates, key=lambda i: stats[i,cv2.CC_STAT_AREA])
                            plausible = True
                        cx, cy = centres[best]
                        if plausible and 20 <= cx < columns-20 and 20 <= cy < rows-20:
                            tile = scene[round(cy)-18:round(cy)+19,round(cx)-18:round(cx)+19]
                            tracker.append((stamp, float(cx), float(cy), zlib.crc32(tile.tobytes())))
                else:
                    image = scene
                ok, jpeg = cv2.imencode(".jpg", image, [cv2.IMWRITE_JPEG_QUALITY, 92])
                if not ok:
                    raise RuntimeError("Failed to retain a captured image")
                if not times:
                    ready = prefix.with_suffix(".ready.json")
                    pending = prefix.with_suffix(".ready.tmp")
                    pending.write_text(json.dumps({"wgcTime100ns": stamp}), encoding="utf-8")
                    pending.replace(ready)
                times.append(stamp)
                storage.writestr(f"{stamp}.jpg", jpeg.tobytes())
                if (stamp-times[0]) * 1e-7 >= seconds:
                    break
        if orbit:
            with prefix.with_suffix(".track.csv").open("w",newline="") as output:
                tracks = csv.writer(output)
                tracks.writerow(["wgc_time_100ns","helmet_x","helmet_y","moving_region_crc32"])
                tracks.writerows(tracker)
    finally:
        api.CloseGameWindow(source)
def make_video(prefix: Path, seconds: float) -> None:
    with zipfile.ZipFile(prefix.with_suffix(".zip")) as storage:
        names = storage.namelist()
        times = [int(Path(name).stem) for name in names]
        images = [storage.read(name) for name in names]
    if len(times) < 2 or (times[-1] - times[0]) * 1e-7 < seconds * .95:
        raise RuntimeError("The recording did not cover the requested duration")
    stamps = (np.asarray(times, dtype=np.int64) - times[0]) * 1e-7
    intervals = np.diff(stamps) * 1000
    prefix.parent.mkdir(parents=True, exist_ok=True)
    with prefix.with_suffix(".csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["observation", "wgc_time_100ns"])
        writer.writerows(enumerate(times))
    # Play at the recorded speed. A late capture repeats its preceding real image.
    sample_times = np.arange(int(stamps[-1]*120)) / 120
    indices = np.searchsorted(stamps, sample_times, side="right") - 1
    movie_path = prefix.with_suffix(".avi")
    first = cv2.imdecode(np.frombuffer(images[0], dtype=np.uint8), cv2.IMREAD_COLOR)
    if first is None:
        raise RuntimeError("The captured JPEG cannot be decoded")
    write_movie(movie_path, images, indices, first.shape[1], first.shape[0])
    verification = cv2.VideoCapture(str(movie_path))
    try:
        if round(verification.get(cv2.CAP_PROP_FRAME_COUNT)) != len(indices) or not verification.read()[0]:
            raise RuntimeError("The recorded video failed its decode check")
    finally:
        verification.release()
    result = {"observations": len(times), "seconds": float(stamps[-1]), "videoHz": 120,
              "captureHz": (len(times)-1)/float(stamps[-1]), "captureP99Ms": float(np.percentile(intervals,99)),
              "captureMaxMs": float(intervals.max()), "videoFrames": len(indices),
              "videoRepeatedForCaptureTiming": int(np.count_nonzero(np.diff(indices) == 0))}
    tracking = prefix.with_suffix(".track.csv")
    if tracking.exists():
        with tracking.open() as trace:
            samples = list(csv.DictReader(trace))
        pairs = changed = 0
        distance = 0.
        for a,b in zip(samples,samples[1:]):
            elapsed = (int(b["wgc_time_100ns"])-int(a["wgc_time_100ns"]))*1e-7
            dx,dy = float(b["helmet_x"])-float(a["helmet_x"]),float(b["helmet_y"])-float(a["helmet_y"])
            if elapsed <= 1.5/144:
                pairs += 1
                changed += int(a["moving_region_crc32"] != b["moving_region_crc32"])
            distance += float(np.hypot(dx,dy))
        result.update(trackedCaptures=len(samples), singleRefreshPairs=pairs, changedMovingRegionPairs=changed,
                      trackedTravelPixels=round(distance,1))
    prefix.with_suffix(".json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps(result))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pid", type=int)
    parser.add_argument("output", type=Path)
    parser.add_argument("--orbit", action="store_true")
    operation = parser.add_mutually_exclusive_group()
    operation.add_argument("--capture", action="store_true", help=argparse.SUPPRESS)
    operation.add_argument("--encode", action="store_true", help="Encode an existing timestamped capture")
    parser.add_argument("--wait-for", type=Path, help=argparse.SUPPRESS)
    parser.add_argument("--seconds", type=float, default=8.)
    options = parser.parse_args()
    if not 2 <= options.seconds <= 20:
        parser.error("Choose between two and twenty seconds")
    if options.encode:
        make_video(options.output, options.seconds)
    elif options.capture:
        if options.wait_for:
            deadline = time.monotonic() + 85
            while not options.wait_for.exists():
                if time.monotonic() >= deadline:
                    raise RuntimeError("The engine trace did not open the recording window")
                time.sleep(.025)
        initialize_capture_process()
        capture(options.pid, options.output, options.seconds, options.orbit)
    else:
        subprocess.run([sys.executable, "-X", "faulthandler", "-B", __file__, str(options.pid), str(options.output),
                        "--seconds", str(options.seconds), "--capture", *(["--orbit"] if options.orbit else [])], check=True, timeout=options.seconds + 25)
        make_video(options.output, options.seconds)
