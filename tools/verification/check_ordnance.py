"""Read the displayed warning, team shots and three port impacts in the packaged ordnance rehearsal."""
import argparse
import ctypes
from ctypes import wintypes
import json
import math
import re
import subprocess
import time
from collections import Counter
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "unreal/Content/StadiumMedia"
PROJECTION = re.compile(r"ordnance image stage=(\d) tick=(\d+) age=([\d.]+) origin=(-?[\d.]+),(-?[\d.]+) scale=([\d.]+)")


def impact_colours(port: int, age: float, clip: dict) -> set[tuple[int, int, int]]:
    if clip["id"] != f"artillerie-brique-impact-{port}":
        raise ValueError("Wrong authored port")
    with Image.open(ART / "Fleet" / (clip["id"] + ".png")) as atlas:
        exposures = clip["frames"]
        index = math.floor(age / clip["duration"] * len(exposures))
        colours = set()
        for frame in exposures[max(0, index - 3):index + 4]:
            x, y, w, h = (frame[key] for key in ("x", "y", "w", "h"))
            rgba = atlas.crop((x, atlas.height-y-h, x+w, atlas.height-y)).convert("RGBA")
            major = Counter((r, g, b) for r, g, b, a in rgba.getdata() if a == 255 and r > 165)
            colours.update(colour for colour, _ in major.most_common(5))
        return colours


def warning_stroke_pixels(image: Image.Image, cx: float, cy: float, radius: float) -> int:
    # The translucent ring changes colour with the floor wash and warning pulse. Sample the floor on
    # either side of the authored stroke at each angle, including over the painted stadium lettering.
    def sample(x: float, y: float, distance: float) -> tuple[int, int, int]:
        pixel = image.getpixel((round(cx + distance * x), round(cy + distance * y)))
        assert isinstance(pixel, tuple) and len(pixel) == 3
        return pixel[0], pixel[1], pixel[2]

    def redness(pixel: tuple[int, int, int]) -> float:
        red, green, blue = pixel
        return red - (green + blue) * .5

    count = 0
    for index in range(96):
        angle = index * math.tau / 96
        x, y = math.cos(angle), math.sin(angle)
        stroke = sample(x, y, radius)
        background = (redness(sample(x, y, radius * .85)) + redness(sample(x, y, radius * 1.15))) * .5
        red, green, blue = stroke
        if red > max(green, blue) and green < 150 and blue < 155 and redness(stroke) >= background + 28:
            count += 1
    return count


def verify(folder: Path, log: Path) -> list[dict]:
    definitions = json.loads((ART / "Artillery.json").read_text())["clips"]
    landings = {int(c["id"][-1]): c for c in definitions if "-impact-" in c["id"]}
    records = PROJECTION.findall(log.read_text(encoding="utf-8-sig", errors="replace"))
    if [int(record[0]) for record in records] != [0, 1, 2]:
        raise ValueError("Expected the three distinct displayed phases with their camera projection")
    results = []
    for phase, tick, elapsed, x, y, pixels in records:
        stage = int(phase)
        age, ox, oy, scale = map(float, (elapsed, x, y, pixels))
        with Image.open(folder / f"ordnance-{stage}.png") as file:
            image = file.convert("RGB")
        observed = []
        for port in range(3):
            cx, cy = ox + (port-1) * 4 * scale, oy + 2 * scale
            if stage < 2:
                # The authored stroke centre is 55/64 of the texture half-width.
                radius = 1.5 * (55/64) * scale / .91
                count = warning_stroke_pixels(image, cx, cy, radius)
                if count < 48:
                    raise ValueError(f"Muted red danger stroke missing at stage {stage}, port {port} ({count}/96)")
            else:
                radius = .9 * scale
                patch = image.crop((round(cx-radius), round(cy-radius), round(cx+radius), round(cy+radius)))
                colours = impact_colours(port, age, landings[port])
                count = sum(pixel in colours for pixel in patch.getdata())
                if count < max(6, patch.width * patch.height * .025):
                    raise ValueError(f"Authored impact colours missing at port {port} ({count} pixels)")
            observed.append(count)
        teams = []
        if stage == 1:
            for team in (0, 1):
                # The rifle sheet extends forward from the shot anchor. Include a display frame of travel.
                cx = ox + (1 if team == 0 else -1)*6*age*scale
                cy = oy - (2+team)*scale
                patch = image.crop((round(cx-scale), round(cy-.4*scale), round(cx+scale), round(cy+.4*scale)))
                count = sum((b > r+35 and b > g+12 if team == 0 else r > g+50 and r > b+35)
                            for r, g, b in patch.getdata())
                if count < 2:
                    raise ValueError(f"Missing team {team} rifle on the displayed trajectory")
                teams.append(count)
        results.append({"stage": stage, "tick": int(tick), "age_seconds": age, "ports": observed, "team_shot_pixels": teams})
    return results


def local_rehearsal(game: Path, folder: Path) -> Path:
    from check_preparation import capture_client, client_window, preparation_bounds

    folder.mkdir(parents=True, exist_ok=False)
    logfile = folder / "game.log"
    args = [str(game), "/Engine/Maps/Entry?TeamSize=2?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0",
            "-windowed", "-ForceRes", "-ResX=1920", "-ResY=1080", "-NoSplash", "-nosound",
            "-SkirmballStateProbe", "-SkirmballOrdnanceReview", "-SkirmballOrdnanceScreens="+str(folder/"ordnance"),
            "-abslog="+str(logfile)]
    process = subprocess.Popen(args, cwd=game.parent)
    window = None
    try:
        user = ctypes.windll.user32
        user.SetThreadDpiAwarenessContext(ctypes.c_void_p(-4))
        user.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
        until = time.monotonic() + 70
        while time.monotonic() < until and process.poll() is None:
            window = client_window(process.pid)
            if window and preparation_bounds(capture_client(window)):
                break
            time.sleep(.25)
        else:
            raise RuntimeError("The packaged game did not reach local preparation")
        user.SetForegroundWindow(window)
        scan = user.MapVirtualKeyW(13, 0)
        user.PostMessageW(window, 0x100, 13, 1 | (scan << 16))
        time.sleep(.12)
        user.PostMessageW(window, 0x101, 13, 1 | (scan << 16) | (3 << 30))
        until = time.monotonic() + 30
        while time.monotonic() < until and process.poll() is None:
            if (folder / "ordnance-2.png").is_file():
                capture_client(window).save(folder / "presented.png")
                return logfile
            time.sleep(.15)
        raise RuntimeError("Missing the displayed local artillery impact")
    finally:
        if window:
            ctypes.windll.user32.PostMessageW(window, 0x10, 0, 0)
        try:
            process.wait(timeout=8)
        except subprocess.TimeoutExpired:
            process.terminate()
            process.wait()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--log", type=Path)
    mode.add_argument("--local-game", type=Path)
    parser.add_argument("--devices", action="store_true", help="Also locate both remote input-driven deployments")
    args = parser.parse_args()
    folder = args.folder.resolve()
    logfile = args.log or local_rehearsal(args.local_game.resolve(strict=True), folder)
    ordnance = verify(folder, logfile)
    if args.devices:
        from check_remote_deployments import verify_deployments
        print(json.dumps({"artillery": ordnance, "devices": verify_deployments(folder, logfile)}, indent=2))
    else:
        print(json.dumps(ordnance, indent=2))
