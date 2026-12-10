"""Compare six native 1080p ordnance exposures from the approved player and Unreal."""
import argparse
import json
import math
import os
from pathlib import Path
import re

import numpy as np
from PIL import Image, ImageDraw

from focused_sequence import record_focused_game


NAMES = ("owners", *(f"expiry-{i}" for i in range(1, 6)))
TIMES = (4.12, 6.96, 7.08, 7.20, 7.32, 7.43)
STYLES = (0, 1, 2, 5, 8, 6)


def record(game: Path, folder: Path, reference: bool, capture_offset_ms: float = 0.) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    log = folder / "game.log"
    if reference:
        env.update(SKIRMBALL_SCENARIO="solo-ordnance", SKIRMBALL_REVIEW=str(folder), SKIRMBALL_REVIEW_SECONDS="9")
        args = ["-screen-fullscreen", "0", "-screen-width", "1920", "-screen-height", "1080", "-logFile", str(log)]
    else:
        args = ["/Engine/Maps/Entry?TeamSize=2?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0",
                "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", "-NoGamepad", "-NoSplash",
                "-UseFixedTimeStep", "-FPS=120", "-SkirmballReviewOpening", "-SkirmballHidePerformance",
                f"-SkirmballOrdnanceSequence={folder}", f"-SkirmballCaptureOffsetMs={capture_offset_ms}", f"-abslog={log}"]
    record_focused_game(game, args, env, folder / "expiry-5.png", reference)


def compare(folder: Path, reference: Path) -> dict:
    log = (folder / "unreal/game.log").read_text(encoding="utf-8-sig", errors="replace")
    matches = re.findall(r"ordnance sequence image=([\w-]+) time=([\d.]+) origin=(-?[\d.]+),(-?[\d.]+) scale=([\d.]+) live=(\d+) fading=(\d+)", log)
    if [m[0] for m in matches] != list(NAMES):
        raise ValueError("Missing or repeated viewport projection for a projectile exposure")
    regions = []
    crops = Image.new("RGB", (432, 6 * 134))
    overlap = Image.new("RGB", (2 * 152, len(NAMES) * 112))
    overlap_labels = ImageDraw.Draw(overlap)
    failures = []
    labels = ImageDraw.Draw(crops)
    for name, target, match in zip(NAMES, TIMES, matches, strict=True):
        t, ox, oy, scale = map(float, match[1:5])
        if abs(t - target) > .035:
            raise ValueError(f"{name} sampled at {t} instead of {target}")
        images = []
        for source in (reference, folder / "unreal"):
            with Image.open(source / f"{name}.png") as raw:
                if raw.size != (1920, 1080):
                    raise ValueError(f"Unexpected size in {source / name}: {raw.size}")
                images.append(raw.convert("RGB"))
        def box(x: float, y: float, half_width: float, half_height: float) -> tuple[int, int, int, int]:
            return (round(ox+(x-half_width)*scale), round(oy-(y+half_height)*scale),
                    round(ox+(x+half_width)*scale), round(oy-(y-half_height)*scale))
        def measure(label: str, rect: tuple[int, int, int, int]) -> dict:
            if not (0 <= rect[0] < rect[2] <= 1920 and 0 <= rect[1] < rect[3] <= 1080):
                return {"object": label, "in_view": False}
            a, b = [np.asarray(im.crop(rect), dtype=np.int16) for im in images]
            delta = np.abs(a-b)
            return {"object": label, "in_view": True, "rect": rect,
                    "mean_abs_rgb": round(float(delta.mean()), 3),
                    "pixels_over_32": int((delta.max(axis=2) > 32).sum())}
        # At mid-court the Coral projectile crosses the shell before a blast covers both.
        # These colour masks distinguish the objects even with different edge filtering.
        patch = box(0., 0., .39, .26)
        colors = []
        for i, image in enumerate(images):
            sample = image.crop(patch)
            red, green, blue = np.asarray(sample, dtype=np.int16).transpose(2, 0, 1)
            pink = (red > 220) & (blue > 100) & (red > green + 18) & (blue > green - 20)
            gold = (red > 180) & (green > 120) & (green > blue + 65)
            colors.append({"coral": int(pink.sum()), "shell": int(gold.sum())})
            y = NAMES.index(name) * 112
            overlap_labels.text((152*i, y), f"{name}  {'Unity' if i == 0 else 'Unreal'}")
            overlap.paste(sample.resize((sample.width*4, sample.height*4), Image.Resampling.NEAREST), (152*i, y+18))
        if name in ("owners", "expiry-1", "expiry-2"):
            if min(c["coral"] for c in colors) < 40 or min(c["shell"] for c in colors) < 60:
                failures.append(f"{name}: the projectile and the shell should both be visible")
        elif name in ("expiry-4", "expiry-5") and max(c["shell"] for c in colors) > 5:
            failures.append(f"{name}: the blast should cover the shell")
        comparisons = []
        age = t - 4
        for col, team in enumerate(("aqua", "coral", "neutral")):
            styles = STYLES if col < 2 else (3, 4, 3)
            for row, style in enumerate(styles):
                rise = 1.08 * math.sin(math.pi * min(age/3, 1.)) if style == 1 else 0
                comparisons.append(measure(f"{team}-{row}-style-{style}",
                    box((col-1)*3 + .05*age, 3.4-row*1.15+rise, .68, .55)))
        for y, team in ((-6.5, "aqua"), (-8., "neutral")):
            comparisons.append(measure(f"fast-{team}", box(-28+9*age, y, .83, .65)))
        comparisons.append(measure("artillery", box(4., -.65, 1.75, 1.75)))
        regions.append({"exposure":name, "seconds":t, "active":int(match[5]), "fading":int(match[6]),
                        "overlap": {"rect": patch, "unity": colors[0], "unreal": colors[1]}, "regions":comparisons})
        overview = box(0., -.95, 4.65, 4.85)
        y = NAMES.index(name)*134
        for i, image in enumerate(images):
            sample = image.crop(overview)
            sample.thumbnail((210, 115), Image.Resampling.LANCZOS)
            crops.paste(sample, (216*i, y+17))
            labels.text((216*i+3, y), f"{name}  {'Unity' if i == 0 else 'Unreal'}")
    crops.save(folder / "exposures.png")
    overlap.save(folder / "ball-overlap.png")
    return {"size":[1920,1080], "reference":str(reference), "exposures":regions, "failures":failures}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reference", type=Path, help="Reuse a previously captured native Unity sequence")
    parser.add_argument("--capture-offset-ms", type=float, default=0., help="Sample neighbouring Unreal frames to measure phase differences")
    args = parser.parse_args()
    if not -25 <= args.capture_offset_ms <= 25:
        parser.error("Capture offset must be within 25 ms of the authored time")
    output = args.output.resolve()
    reference = args.reference.resolve() if args.reference else output / "unity"
    if not args.reference:
        record(args.unity.resolve(), reference, True)
    record(args.unreal.resolve(), output / "unreal", False, args.capture_offset_ms)
    result = compare(output, reference)
    result["unreal_capture_offset_ms"] = args.capture_offset_ms
    (output / "comparison.json").write_text(json.dumps(result, indent=2)+"\n", encoding="utf-8")
    print(output / "comparison.json")
    if result["failures"]:
        raise SystemExit("\n".join(result["failures"]))
