"""Compare result-card glyphs from two native viewports at the same resolution and card scale."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

# Inner rectangles exclude the rounded borders of the badge and button.
SAMPLES = (
    ("J1", (165, 146, 34, 20.5), (1, 3, 4), (29, 219, 234)),
    ("Aqua 1", (43, 140, 113, 32), (241, 220, 169), (27, 52, 57)),
    ("Motif", (29, 70, 346, 22), (114, 148, 142), (14, 33, 38)),
    ("Challenger", (41, 110, 153, 24), (114, 148, 142), (14, 33, 38)),
    ("Buts", (248, 110, 105, 24), (114, 148, 142), (14, 33, 38)),
    ("AQUA", (575, 16, 132, 24), (64, 227, 235), (14, 33, 38)),
    ("Rejouer", (700, 345, 169, 40), (1, 3, 4), (247, 194, 117)),
    ("Victoire", (30, 16, 120, 50), None, (14, 33, 38)),
)


# Inner rectangles of the single local player's card. Its right edge is anchored to the central scoreboard.
LIVE_SAMPLES = (
    ("J1", (11, 4, 28, 18), (1, 4, 5), (29, 219, 234)),
    ("AQUA", (46, 3, 60, 20), (114, 148, 142), (26, 49, 54)),
    ("150 / 150", (244, 2, 103, 22), (241, 220, 169), (26, 49, 54)),
)


def compare(unity: Path, unreal: Path, folder: Path, live_roster: bool = False,
            require_plate_colours: bool = False, local_badges: int | None = None) -> None:
    if require_plate_colours and not live_roster:
        raise ValueError("Equipment plates belong to the live roster")
    with Image.open(unity) as left, Image.open(unreal) as right:
        if left.size != right.size:
            raise ValueError(f"Different source viewports: {left.size} and {right.size}")
        width, height = left.size
        sources = (left.convert("RGB"), right.convert("RGB"))
    if local_badges is not None:
        if live_roster or local_badges not in range(1, 5):
            raise ValueError("Choose one same-team badge count from one to four")
        scale = max(.48, min(width / 1250, height / 660, 1.7))
        card_x, card_y = 0., height * .85 + 4 * scale
        middle = width / (2 * scale)
        wing = middle - 106
        colours = ((29, 219, 234), (255, 199, 62), (255, 137, 180), (118, 232, 149))
        badges = []
        left_count = (local_badges + 1) // 2
        for side, count in enumerate((left_count, local_badges - left_count)):
            if not count:
                continue
            cell = min(354., (wing - 4 * (count - 1)) / count)
            origin = middle + 94 if side else middle - 94 - count * (cell + 4) + 4
            for index in range(count):
                slot = len(badges)
                badges.append((f"J{slot + 1}", (origin + index * (cell + 4) + 11, 4, 28, 18),
                               (1, 4, 5), colours[slot]))
        samples = tuple(badges)
    elif live_roster:
        scale = max(.48, min(width / 1250, height / 660, 1.7))
        card_width = min(354 * scale, width / 2 - 106 * scale)
        card_x = width / 2 - 94 * scale - card_width
        card_y = height * .85 + 4 * scale
        samples = LIVE_SAMPLES
        if card_width < 354 * scale:
            raise ValueError("The live crops require the full single-seat card width")
    else:
        scale = min(width / 1020, height / 700, 1.9)
        card_x, card_y = (width - 910 * scale) / 2, (height - 408 * scale) / 2
        samples = SAMPLES
    report = {}
    contact = Image.new("RGB", (880, 126 * len(samples) + 35), "#16282c")
    pen = ImageDraw.Draw(contact)
    pen.text((25, 10), "Unity", fill="white")
    pen.text((465, 10), "Unreal", fill="white")
    for row, (name, (x, y, w, h), ink, background) in enumerate(samples):
        rect = tuple(round(v) for v in (card_x + x * scale, card_y + y * scale,
                                        card_x + (x + w) * scale, card_y + (y + h) * scale))
        results = {}
        masks = []
        for i, source in enumerate(sources):
            patch = source.crop((rect[0], rect[1], rect[2], rect[3]))
            pixels = np.asarray(patch, dtype=float)
            paint = ink
            if paint is None:
                # The title uses the winning team's ink; its first word is common to both outcomes.
                paint = (255, 99, 77) if pixels[:, :, 0].max() > pixels[:, :, 2].max() else (64, 227, 235)
            direction = np.subtract(paint, background, dtype=float)
            weight = (pixels - background) @ direction / (direction @ direction)
            mask = weight > .5
            masks.append(mask)
            ys, xs = np.nonzero(mask)
            if not len(xs):
                raise ValueError(f"Missing visible {name} in viewport {i + 1}")
            bounds = [int(xs.min()), int(ys.min()), int(xs.max() + 1), int(ys.max() + 1)]
            if bounds[0] == 0 or bounds[1] == 0 or bounds[2] == patch.width or bounds[3] == patch.height:
                raise ValueError(f"{name} touches its crop edge in viewport {i + 1}; check the full glyph extent")
            results[("unity", "unreal")[i]] = dict(left=rect[0] + bounds[0], top=rect[1] + bounds[1],
                        width=bounds[2] - bounds[0], height=bounds[3] - bounds[1], ink_pixels=len(xs))
            # Both extracts keep their original position in the same authored rectangle.
            factor = min(3., 400 / patch.width, 98 / patch.height)
            enlarged = patch.resize((max(1, round(patch.width * factor)), max(1, round(patch.height * factor))), Image.Resampling.NEAREST)
            contact.paste(enlarged, (25 + i * 440, 46 + row * 126))
        def overlap(a: np.ndarray, b: np.ndarray) -> float:
            return float(np.count_nonzero(a & b) / np.count_nonzero(a | b))

        # Preserve the authored placement in mask_iou. Align copies to distinguish bearing from glyph shape.
        original, candidate = (np.pad(mask, 3) for mask in masks)
        shifts = [(x, y) for x in range(-2, 3) for y in range(-2, 3)]
        fits = [(overlap(original, np.roll(candidate, (y, x), axis=(0, 1))), x, y) for x, y in shifts]
        best, dx, dy = max(fits, key=lambda fit: (fit[0], -abs(fit[1]) - abs(fit[2])))
        report[name] = dict(**results, mask_iou=round(overlap(original, candidate), 4),
                            aligned_mask_iou=round(best, 4), unreal_offset_to_align_px=[dx, dy])
        pen.text((25, 143 + row * 126), name, fill="#acc6c7")
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "glyphs.json").write_text(json.dumps(dict(viewport=[width, height], threshold=.5, samples=report),
                                                  indent=2), encoding="utf-8")
    contact.save(folder / "glyphs.png")
    if live_roster:
        plates = []
        for slot in range(3):
            # The large flat region spans the interior without sampling outlines or the adjacent slot.
            left = card_x + (10 + 116 * slot) * scale
            top = card_y + 39 * scale
            rect = (round(left), round(top), round(left + 93 * scale), round(top + 40 * scale))
            colours = []
            for source in sources:
                pixels = np.asarray(source.crop(rect)).reshape(-1, 3)
                unique, counts = np.unique(pixels, axis=0, return_counts=True)
                colours.append(unique[counts.argmax()].tolist())
            plates.append({"slot": slot, "rect": rect, "unity": colours[0], "unreal": colours[1]})
        (folder / "plates.json").write_text(json.dumps(plates, indent=2), encoding="utf-8")
        if require_plate_colours and any(plate["unreal"] != plate["unity"] for plate in plates):
            raise ValueError("The live equipment background colours differ from the approved frame")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--live-roster", action="store_true", help="Compare the solo in-match card at full health")
    parser.add_argument("--local-badges", type=int, choices=range(1, 5), help="Compare every badge in a same-team couch match")
    parser.add_argument("--require-plate-colours", action="store_true")
    args = parser.parse_args()
    compare(args.unity, args.unreal, args.folder, args.live_roster, args.require_plate_colours, args.local_badges)
