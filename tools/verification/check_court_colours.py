"""Measure the approved 1600 × 900 four-seat opening, including end lines and all eight identity discs."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image


# Both captured games use the approved roster drill camera and fixed starting locations.
MARKERS = {
    "J1 aqua": (606, 450), "J2 gold": (410, 277), "J3 pink": (239, 523), "J4 green": (239, 207),
    "coral north-east": (1360, 243), "coral centre-north": (996, 314),
    "coral centre-south": (1190, 488), "coral south-east": (1360, 560),
}


def compare(reference: Path, candidate: Path, output: Path, require_markers: bool) -> None:
    with Image.open(reference) as left, Image.open(candidate) as right:
        if left.size != (1600, 900) or right.size != left.size:
            raise ValueError("Both inputs must be original 1600 × 900 four-seat roster screenshots")
        a, b = [np.asarray(image.convert("RGB"), dtype=np.int16) for image in (left, right)]

    def sample(mask: np.ndarray) -> dict:
        if np.count_nonzero(mask) < 100:
            raise ValueError("The reference region does not contain its expected artwork")
        original, actual = a[mask], b[mask]
        original_rgb = np.median(original, axis=0)
        actual_rgb = np.median(actual, axis=0)
        return {
            "pixels": len(original), "referenceMedianRGB": original_rgb.tolist(),
            "candidateMedianRGB": actual_rgb.tolist(), "largestMedianChannelError": float(np.max(np.abs(actual_rgb-original_rgb))),
            "meanAbsoluteChannelError": np.abs(actual-original).mean(axis=0).round(3).tolist(),
        }

    y, x = np.ogrid[:900, :1600]
    court = {
        "resin": sample((x >= 520) & (x < 610) & (y >= 280) & (y < 325)),
        "aqua dashed end": sample((x < 150) & (y >= 301) & (y < 629) & (a[:, :, 1] > 210)),
        "coral dashed end": sample((x >= 1450) & (y >= 151) & (y < 629) & (a[:, :, 0] > 228) & (a[:, :, 1] < 175)),
    }
    markers = {}
    for name, (cx, cy) in MARKERS.items():
        radius_squared = (x-cx)**2 + (y-cy)**2
        # The inner annulus stays outside the suit, its shadow and the antialiased edge.
        markers[name] = sample((radius_squared >= 18**2) & (radius_squared <= 23**2))
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text(json.dumps({"court": court, "markers": markers}, indent=2) + "\n", encoding="utf-8")
    checked = {**court, **(markers if require_markers else {})}
    failures = [name for name, result in checked.items() if result["largestMedianChannelError"] > 1]
    if failures:
        raise SystemExit("Outside one RGB level: " + ", ".join(failures))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--require-markers", action="store_true")
    args = parser.parse_args()
    compare(args.reference, args.candidate, args.output, args.require_markers)
