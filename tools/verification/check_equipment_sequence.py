"""Compare the ten loaded capacities in the approved and ported 1080p foreground players."""
import argparse
import json
import os
from pathlib import Path
import re

import numpy as np
from PIL import Image, ImageDraw

from focused_sequence import record_focused_game


ITEMS = ("Rifle", "Grenade", "Turret", "Pistol", "Drone", "Shield", "Reflector", "Heal", "Boost", "Sniper")


def record(game: Path, folder: Path, reference: bool) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    if reference:
        env.update(SKIRMBALL_SCENARIO="solo-equipment", SKIRMBALL_REVIEW=str(folder), SKIRMBALL_REVIEW_SECONDS="21")
        args = ["-screen-fullscreen", "0", "-screen-width", "1920", "-screen-height", "1080", "-logFile", str(folder / "game.log")]
    else:
        args = ["/Engine/Maps/Entry?TeamSize=2?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0",
                "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", "-NoGamepad", "-NoSplash",
                "-UseFixedTimeStep", "-FPS=120", "-SkirmballReviewOpening", "-SkirmballHidePerformance",
                f"-SkirmballEquipmentSequence={folder}", f"-abslog={folder / 'game.log'}"]
    record_focused_game(game, args, env, folder / "capacity-9.png", reference)


def compare(folder: Path, reference: Path) -> None:
    log = (folder / "unreal/game.log").read_text(encoding="utf-8-sig", errors="replace")
    matches = re.findall(r"equipment image=(\d+) time=([\d.]+) item=(\d+) age=([\d.]+) health=(\d+) x=([-\d.]+) y=([-\d.]+)", log)
    if len(matches) != len(ITEMS):
        raise ValueError(f"Only {len(matches)} equipment exposures")
    tile = 144
    sheet = Image.new("RGB", (4*tile, 5*(tile+19)))
    labels = ImageDraw.Draw(sheet)
    samples = []
    ring_failures = []
    for i, (name, match) in enumerate(zip(ITEMS, matches, strict=True)):
        index, time, item, weapon_age, health, x, y = match
        if int(health) != 150:
            raise ValueError(f"{name}: the deployed shield should absorb the rehearsal damage, observed {health} HP")
        if int(index) != i or int(item) != i or abs(float(time) - (2*i + .75)) > .022:
            raise ValueError(f"Unexpected active capacity or time at {name}: {match}")
        left, top = round(float(x)) - tile//2, round(float(y)) - tile//2
        if not (0 <= left <= 1920-tile and 0 <= top <= 1080-tile):
            raise ValueError(f"{name} outside the visible court at {(x,y)}")
        pair = []
        for j, source in enumerate((reference, folder / "unreal")):
            with Image.open(source / f"capacity-{i}.png") as shot:
                if shot.size != (1920, 1080):
                    raise ValueError(f"{name} is {shot.size}")
                crop = shot.convert("RGB").crop((left, top, left+tile, top+tile))
            xpos, ypos = ((i%2)*2+j)*tile, (i//2)*(tile+19)
            labels.text((xpos+2, ypos+1), f"{name}  {'Unity' if j==0 else 'Unreal'}")
            sheet.paste(crop, (xpos, ypos+18))
            pair.append(np.asarray(crop, dtype=np.int16))
        green_pixels = []
        for crop in pair:
            red, green, blue = crop.transpose(2, 0, 1)
            green_pixels.append(int(((green > 150) & (green > red + 70) & (green > blue + 70)).sum()))
        if name in ("Heal", "Boost", "Sniper") and green_pixels[1] > green_pixels[0] + 20:
            ring_failures.append((name, green_pixels))
        delta = np.abs(pair[0]-pair[1])
        samples.append({"capacity":name, "seconds":float(time), "weaponAge":float(weapon_age), "health":int(health),
                        "crop":[left, top, tile, tile], "meanAbsoluteRGB":round(float(delta.mean()),3),
                        "pixelsOver32":int((delta.max(axis=2)>32).sum()), "brightGreenPixels":green_pixels})
    sheet.save(folder / "capacities.png")
    (folder / "comparison.json").write_text(json.dumps({"reference":str(reference), "samples":samples}, indent=2)+"\n", encoding="utf-8")
    print(folder / "comparison.json")
    if ring_failures:
        raise ValueError(f"Unexpected green pixels around healing Challenger (Unity, Unreal): {ring_failures}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()
    output = args.output.resolve()
    reference = args.reference.resolve() if args.reference else output / "unity"
    if not args.reference:
        record(args.unity.resolve(), reference, True)
    record(args.unreal.resolve(), output / "unreal", False)
    compare(output, reference)
