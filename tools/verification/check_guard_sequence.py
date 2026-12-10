"""Compare the approved guard hold and release in the two actual foreground players."""
import argparse
import json
import os
from pathlib import Path
import re

import numpy as np
from PIL import Image, ImageDraw

from focused_sequence import record_focused_game


def capture(game: Path, folder: Path, reference: bool) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    env = os.environ.copy()
    if reference:
        env.update(SKIRMBALL_SCENARIO="solo-guard", SKIRMBALL_REVIEW=str(folder), SKIRMBALL_REVIEW_SECONDS="11")
        args = ["-screen-fullscreen", "0", "-screen-width", "1920", "-screen-height", "1080",
                "-logFile", str(folder / "game.log")]
    else:
        args = ["/Engine/Maps/Entry?TeamSize=2?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0",
                "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", "-NoGamepad", "-NoSplash",
                "-UseFixedTimeStep", "-FPS=120", "-SkirmballReviewOpening", "-SkirmballHidePerformance",
                f"-SkirmballGuardSequence={folder}", f"-abslog={folder / 'game.log'}"]
    record_focused_game(game, args, env, folder / "guard-2.png", reference)


def compare(folder: Path) -> None:
    log = (folder / "unreal/game.log").read_text(encoding="utf-8-sig", errors="replace")
    matches = re.findall(r"Skirmball guard image=(\d+) time=([\d.]+) active=(\d) x=([-\d.]+) y=([-\d.]+) scale=([\d.]+)", log)
    if [int(m[2]) for m in matches] != [0, 1, 0]:
        raise ValueError(f"Expected a released, held and released guard in the actual game, got {matches!r}")
    tile = 200
    sheet = Image.new("RGB", (tile * 3, 2 * tile + 20))
    pen = ImageDraw.Draw(sheet)
    results = []
    for i, (number, age, held, x, y, scale) in enumerate(matches):
        if int(number) != i or not 3 + 2.5 * i <= float(age) < 3.02 + 2.5 * i:
            raise ValueError(f"Unexpected native stage {number} at {age}")
        left, top = round(float(x)) - tile // 2, round(float(y)) - tile // 2
        if not (0 <= left <= 1920 - tile and 0 <= top <= 1080 - tile):
            raise ValueError("The sampled challenger is outside the viewport")
        crops = []
        for row, name in enumerate(("unity", "unreal")):
            with Image.open(folder / name / f"guard-{i}.png") as image:
                if image.size != (1920, 1080):
                    raise ValueError(f"Unexpected {name} viewport {image.size}")
                crop = image.convert("RGB").crop((left, top, left + tile, top + tile))
            crops.append(np.asarray(crop, dtype=np.int16))
            sheet.paste(crop, (i * tile, 20 + row * tile))
        diff = np.abs(crops[0] - crops[1])
        pen.text((i * tile + 5, 3), ("before", "guard", "after")[i], fill="white")
        results.append({"time": float(age), "guard": bool(int(held)), "courtScale": float(scale),
                        "nativeCentre": [float(x), float(y)], "sameScreenCrop": [left, top, tile, tile],
                        "meanAbsoluteRGB": round(float(diff.mean()), 3), "p95AbsoluteRGB": float(np.percentile(diff, 95))})
    sheet.save(folder / "guard.jpg", quality=96)
    (folder / "comparison.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    print(f"Three guard frames in each 1920x1080 game: {folder}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--compare-existing", action="store_true")
    args = parser.parse_args()
    output = args.output.resolve()
    if not args.compare_existing:
        capture(args.unity.resolve(), output / "unity", True)
        capture(args.unreal.resolve(), output / "unreal", False)
    compare(output)
