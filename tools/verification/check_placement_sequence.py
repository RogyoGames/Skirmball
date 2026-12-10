"""Compare the approved grenade, turret and drone placements at each authored review time."""
import argparse
import itertools
import json
import math
import os
from pathlib import Path
import re

import cv2
import numpy as np
from PIL import Image, ImageDraw

from focused_sequence import record_focused_game


TOOLS = (("Grenade", 1), ("Turret", 2), ("Drone", 4))
PHASES = (.45, .71, .79, .89, 1.01, 1.13, 1.33, 1.65)


def record(game: Path, folder: Path, unity: bool, capture_offset_ms: float = 0.) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    if unity:
        env.update(SKIRMBALL_SCENARIO="solo-placement", SKIRMBALL_REVIEW=str(folder), SKIRMBALL_REVIEW_SECONDS="9")
        args = ["-screen-fullscreen", "0", "-screen-width", "1920", "-screen-height", "1080",
                "-logFile", str(folder / "game.log")]
    else:
        args = ["/Engine/Maps/Entry?TeamSize=2?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0",
                "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", "-NoGamepad", "-NoSplash",
                "-UseFixedTimeStep", "-FPS=120", "-SkirmballReviewOpening", "-SkirmballHidePerformance",
                f"-SkirmballPlacementSequence={folder}", f"-SkirmballPlacementCaptureOffsetMs={capture_offset_ms}",
                f"-abslog={folder / 'game.log'}"]
    record_focused_game(game, args, env, folder / "place-Drone-7.png", unity)


def locate_folded_drone(image: Image.Image, atlas: np.ndarray, ground: tuple[float, float],
                        flight: float, density: float) -> dict:
    air = (ground[0], ground[1] - 1.08 * math.sin(math.pi * flight) * density)
    return locate_airborne_layer(image, atlas, air, flight * 180, density)


def locate_airborne_layer(image: Image.Image, atlas: np.ndarray, center: tuple[float, float],
                          angle: float, density: float, subpixel: bool = False) -> dict:
    # Search the displayed pixels independently using the opaque interior of an approved bank cell.
    x, y = center
    side = math.ceil(density * math.hypot(*atlas.shape[:2]) / 128 + 2) | 1
    margin = max(4, round(density * .42))
    left, top = round(x) - side // 2 - margin, round(y) - side // 2 - margin
    size = side + 2 * margin
    region = np.array(image.crop((left, top, left + size, top + size)), dtype=np.float32)
    pivot_x = (atlas.shape[1] - 1) * .5
    pivot_y = (atlas.shape[0] - 1) * .5
    candidates = []
    translations = (-.4, -.2, 0., .2, .4) if subpixel else (0.,)
    for offset, dx, dy in itertools.product(range(-24, 25, 3), translations, translations):
        rotation = cv2.getRotationMatrix2D((pivot_x, pivot_y), -(angle + offset), density / 128)
        rotation[0, 2] += side // 2 - pivot_x + dx
        rotation[1, 2] += side // 2 - pivot_y + dy
        sprite = cv2.warpAffine(atlas, rotation, (side, side), flags=cv2.INTER_LINEAR)
        mask = np.array(sprite[:, :, 3] > 235, dtype=np.uint8)
        error = cv2.matchTemplate(region, sprite[:, :, :3].astype(np.float32), cv2.TM_SQDIFF, mask=mask)
        total, _, point, _ = cv2.minMaxLoc(error)
        rms = math.sqrt(max(0., total) / (3 * int(mask.sum())))
        candidates.append((rms, (point[0] + dx, point[1] + dy), angle + offset))
    rms, point, degrees = min(candidates)
    cx, cy = left + point[0] + side // 2, top + point[1] + side // 2
    return {"center": [cx, cy], "degrees": round(degrees, 2), "opaqueRGBError": round(rms, 2)}


def painted_wordmark(images: list[np.ndarray], box: tuple[int, int, int, int],
                     cx: float, cy: float, density: float) -> dict:
    left = round(cx - 1.55 * density) - box[0]
    top = round(cy + .74 * density) - box[1]
    right = round(cx + 7.35 * density) - box[0]
    bottom = round(cy + 2.55 * density) - box[1]
    panels = [image[top:bottom, left:right].astype(np.float32) for image in images]
    inks = [image[:, :, 0] - image[:, :, 1] for image in panels]
    mask = cv2.dilate((inks[0] > 18).astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool)
    edges = []
    for ink in inks:
        gradient = np.hypot(cv2.Sobel(ink, cv2.CV_32F, 1, 0), cv2.Sobel(ink, cv2.CV_32F, 0, 1)) / 8
        edges.append(round(float(np.percentile(gradient[mask], 90)), 2))
    return {"unityEdge90": edges[0], "unrealEdge90": edges[1],
            "meanAbsoluteRGB": round(float(np.abs(panels[0] - panels[1])[mask].mean()), 2)}


def compare(folder: Path, reference: Path | None = None) -> None:
    reference = (reference or folder / "unity").resolve(strict=True)
    report = folder if reference == (folder / "unity").resolve() else folder / ("against-" + reference.parent.name)
    report.mkdir(parents=True, exist_ok=True)
    issues: list[str] = []
    log = (folder / "unreal/game.log").read_text(encoding="utf-8-sig", errors="replace")
    matches = re.findall(r"Skirmball placement image=(\S+) time=([\d.]+) tool=(\d+) shots=(\d+) "
                         r"x=([-\d.]+) y=([-\d.]+) scale=([\d.]+)", log)
    if len(matches) != len(TOOLS) * len(PHASES):
        raise ValueError(f"Incomplete placement stages: {len(matches)}")
    rows = []
    with Image.open(Path(__file__).resolve().parents[2] / "unreal/Content/StadiumMedia/Effects/folded-drone-atlas-0.png") as atlas:
        folded = np.array(atlas.convert("RGBA").crop((79, 75, 152, 144)))
    for group, (tool, tool_id) in enumerate(TOOLS):
        sheet = Image.new("RGB", (4 * 232, 4 * 140))
        labels = ImageDraw.Draw(sheet)
        for stage, phase in enumerate(PHASES):
            name, age, equipped, shots, x, y, scale = matches[group * len(PHASES) + stage]
            if name != f"place-{tool}-{stage}" or int(equipped) != tool_id or not 0 <= float(age) - (group * 2 + phase) < .02:
                raise ValueError(f"Incorrect equipped tool or scenario timestamp: {name}, {age}, {equipped}")
            # Include the hand, aim and the space in front of the Challenger in the same screen coordinates.
            cx, cy, density = float(x), float(y), float(scale)
            box = (round(cx - 2.2 * density), round(cy - 2.8 * density),
                   round(cx + 8.6 * density), round(cy + 3.2 * density))
            if not (0 <= box[0] < box[2] <= 1920 and 0 <= box[1] < box[3] <= 1080):
                raise ValueError(f"Placement crop outside the match at {name}: {box}")
            regions = []
            devices = {}
            placement = re.search(rf"placement device={name} ground_x=([\d.]+) ground_y=([\d.]+) flight=([\d.]+)", log)
            for player, engine in enumerate(("unity", "unreal")):
                source = reference if engine == "unity" else folder / "unreal"
                with Image.open(source / (name + ".png")) as image:
                    if image.size != (1920, 1080):
                        raise ValueError(f"Incorrect viewport in {engine}: {image.size}")
                    display = image.convert("RGB")
                    crop = display.crop(box)
                    if tool == "Drone" and 2 <= stage <= 5:
                        if placement is None:
                            raise ValueError(f"Missing flight sample for {name}")
                        gx, gy, flight = map(float, placement.groups())
                        devices[engine] = locate_folded_drone(display, folded, (gx, gy), flight, density)
                regions.append(np.asarray(crop, dtype=np.int16))
                col, row = stage % 4, (stage // 4) * 2 + player
                crop.thumbnail((232, 122))
                sheet.paste(crop, (col * 232, row * 140 + 16))
                labels.text((col * 232 + 3, row * 140), f"{engine} {tool} {phase:.2f} s", fill="white")
            error = np.abs(regions[0] - regions[1])
            rows.append({"stage": name, "time": float(age), "shots": int(shots), "sameScreenCrop": box,
                         "meanAbsoluteRGB": round(float(error.mean()), 3),
                         "percentile95RGB": float(np.percentile(error, 95))})
            if stage == 0 and tool in ("Grenade", "Drone"):
                wordmark = painted_wordmark(regions, box, cx, cy, density)
                rows[-1]["paintedWordmark"] = wordmark
                if wordmark["meanAbsoluteRGB"] > 6 or abs(wordmark["unrealEdge90"] / wordmark["unityEdge90"] - 1) > .08:
                    issues.append(f"Painted wordmark edge at {name}: {wordmark}")
            if tool == "Drone" and stage >= 6:
                if placement is None:
                    raise ValueError(f"Missing landing for {name}")
                gx, gy, flight = map(float, placement.groups())
                height, width = regions[0].shape[:2]
                iy, ix = np.ogrid[:height, :width]
                footprint = (ix + box[0] - gx) ** 2 + (iy + box[1] - gy) ** 2 < (.32 * density) ** 2
                overlap_error = float(error[footprint].mean())
                rows[-1]["landedOverlapMeanAbsoluteRGB"] = round(overlap_error, 3)
                if flight < 1 or overlap_error > 5:
                    issues.append(f"Established turret at {name}: RGB error {overlap_error:.2f}")
            if devices:
                distance = math.dist(devices["unity"]["center"], devices["unreal"]["center"])
                rotation_error = abs(devices["unity"]["degrees"] - devices["unreal"]["degrees"])
                rows[-1]["foldedDrone"] = dict(devices, centerDistancePx=round(distance, 2), rotationDifferenceDeg=round(rotation_error, 2))
                if distance > 2.5 or rotation_error > 10 or max(d["opaqueRGBError"] for d in devices.values()) > 35:
                    issues.append(f"Folded device at requested phase {name}: {devices}")
        sheet.save(report / (tool + ".jpg"), quality=96)
    (report / "comparison.json").write_text(json.dumps(rows, indent=2) + "\n", encoding="utf-8")
    (report / "checks.json").write_text(json.dumps({"reference": str(reference), "issues": issues}, indent=2) + "\n", encoding="utf-8")
    if issues:
        raise ValueError("\n".join(issues))
    print(f"Compared {len(rows)} phases across both foreground players: {report}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--compare-existing", action="store_true")
    parser.add_argument("--reference-captures", type=Path, help="Reuse a previously captured, focused approved player sequence")
    parser.add_argument("--capture-offset-ms", type=float, default=0., help="Shift only Unreal screenshot timing to diagnose frame-boundary differences")
    args = parser.parse_args()
    if not -25 <= args.capture_offset_ms <= 25:
        parser.error("Capture offset must be within 25 ms of the authored time")
    output = args.output.resolve()
    if not args.compare_existing:
        if args.reference_captures is None:
            record(args.unity.resolve(), output / "unity", True)
        record(args.unreal.resolve(), output / "unreal", False, args.capture_offset_ms)
    compare(output, args.reference_captures)
