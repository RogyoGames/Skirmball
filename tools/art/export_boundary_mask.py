"""Bake the static court response sampled by the five recoil-light zones."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image


def smooth(start: float, end: float, values: np.ndarray) -> np.ndarray:
    t = np.clip((values - start) / (end - start), 0.0, 1.0)
    return t * t * (3.0 - 2.0 * t)


def export(source: Path, destination: Path) -> None:
    court = json.loads((source / "Court.json").read_text(encoding="utf-8-sig"))
    with Image.open(source / "Markings.png") as markings:
        width, height = markings.size
        paint = np.asarray(markings.getchannel("A"), dtype=np.float32) / 255.0
    with Image.open(source / "LightCircuits.png") as circuits:
        alpha = circuits.getchannel("A").resize((width, height), Image.Resampling.BILINEAR)
        hull = np.clip((np.asarray(alpha, dtype=np.float32) - 128.0) / 127.0, 0.0, 1.0)
    with Image.open(source / "CombatFieldMask.png") as mask:
        field = mask.getchannel("A")
        if field.size != (width, height):
            raise ValueError("The markings and combat field must use the same court projection")
        floor = 1.0 - np.asarray(field, dtype=np.float32) / 255.0
        def shifted(dx: float, dy: float) -> np.ndarray:
            moved = field.transform((width, height), Image.Transform.AFFINE,
                                    (1, 0, dx, 0, 1, dy), Image.Resampling.BILINEAR)
            return np.asarray(moved, dtype=np.float32) / 255.0
        dx, dy = .32 * width / court["width"], .32 * height / court["height"]
        edge = np.maximum(abs(shifted(dx, 0)-shifted(-dx, 0)), abs(shifted(0, dy)-shifted(0, -dy)))
    x = ((np.arange(width, dtype=np.float32)+.5) / width - .5) * court["width"]
    y = (.5 - (np.arange(height, dtype=np.float32)+.5) / height)[:, None] * court["height"]
    def circle(offset: np.ndarray, radius: float) -> np.ndarray:
        radial = np.hypot(offset, y) - radius
        return hull * (.28 * (1-smooth(-.18, .10, radial)) + .75 * paint * (1-smooth(.16, .40, abs(radial))))
    centre = circle(x, court["centreRadius"])
    offset = abs(x) - court["goalAreaX"]
    goal = circle(offset, court["goalAreaRadius"]) * (1-smooth(0, .13, offset))
    first_camp = min(abs(p["x"]) for line in court["camps"] for p in line["points"]) - .5
    end = max(p["x"] for p in court["border"]) + .5
    camp = hull * (.28 * floor + .75 * paint * edge) * ((abs(x) >= first_camp) & (abs(x) <= end))
    # The source sum can reach 1.03. Preserve this small highlight above unity.
    rgb = np.rint(np.clip(np.stack((centre, goal, camp), axis=-1) / 1.03, 0, 1) * 255).astype(np.uint8)
    Image.fromarray(rgb).save(destination, optimize=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    export(args.source, args.destination)
