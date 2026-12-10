"""Compare the approved wide roster opening and the occlusion of both locker floors."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw


# Interior quads of the two room plates in the unchanged one-seat review camera.
DECKS = {
    "aqua": [(318, 712), (380, 626), (422, 662), (361, 744)],
    "coral": [(1147, 104), (1201, 33), (1253, 75), (1197, 143)],
}


def compare(unity: Path, unreal: Path, output: Path) -> None:
    with Image.open(unity) as left, Image.open(unreal) as right:
        if left.size != (1600, 900) or right.size != left.size:
            raise ValueError("Expected the two native 1600 × 900 one-seat roster viewports")
        ref, game = [np.asarray(im.convert("RGB"), dtype=np.int16) for im in (left, right)]
    error = np.abs(ref - game)
    floors: dict[str, dict[str, float | int]] = {}
    for team, points in DECKS.items():
        area = Image.new("1", (1600, 900))
        ImageDraw.Draw(area).polygon(points, fill=1)
        # Compare plain deck resin, excluding the moving lamps and changing stock labels.
        deck = np.all(np.abs(ref - [53, 73, 77]) <= 2, axis=2) & np.asarray(area)
        if int(deck.sum()) < 1000:
            raise ValueError(f"{team} room missing in the reference opening")
        difference = error[deck].max(axis=1)
        floors[team] = {"pixels": int(deck.sum()), "pixels_over_15": int(np.count_nonzero(difference > 15)),
                        "fraction_over_15": float(np.mean(difference > 15))}
    overview_error = float(error[:740].mean())
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps({"mean_rgb_error_above_hud": overview_error, "room_floors": floors}, indent=2) + "\n",
                      encoding="utf-8")
    if overview_error > 4 or any(room["fraction_over_15"] > .05 for room in floors.values()):
        raise SystemExit("Incorrect opening framing or spectators drawn over a locker floor")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    compare(args.unity, args.unreal, args.output)
