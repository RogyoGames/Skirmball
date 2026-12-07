"""Compare independent browser and Unity captures in the shared authored pixel grid."""
from __future__ import annotations

import csv
import json
import math
import sys
from pathlib import Path
from statistics import median

import numpy as np
from PIL import Image, ImageChops, ImageDraw

def compare(folder: Path) -> None:
    cases = json.loads((folder / "cases.json").read_text("utf-8"))
    with (folder / "unity-sockets.csv").open(encoding="utf-8-sig") as source:
        sockets = {row["frame"]: row for row in csv.DictReader(source)}
    rows = []
    full_rate = all(len(case["shots"]) == case["ticks"] for case in cases)
    if any(case["route"] == "belt" for case in cases):
        if not full_rate or any([shot["frame"] for shot in case["shots"]] != list(range(case["ticks"])) for case in cases):
            raise ValueError("The continuous comparison requires every 120 Hz tick in order.")
    for case in cases:
        for shot in case["shots"]:
            name = shot["file"]
            with Image.open(folder / "web" / (name + ".png")) as web_frame, Image.open(folder / "unity" / (name + ".png")) as unity_frame:
                if web_frame.size != unity_frame.size:
                    raise ValueError(f"Different capture dimensions for {name}")
                width, height = web_frame.size
                bounds = ImageChops.lighter(web_frame.getchannel("A"), unity_frame.getchannel("A")).getbbox()
                region = bounds or (0, 0, 1, 1)
                web = np.asarray(web_frame.crop(region).convert("RGBA"), dtype=np.int16)
                unity = np.asarray(unity_frame.crop(region).convert("RGBA"), dtype=np.int16)
            source_mask, port_mask = web[:, :, 3] >= 128, unity[:, :, 3] >= 128
            union = source_mask | port_mask
            mask_overlap = np.count_nonzero(source_mask & port_mask) / np.count_nonzero(union) if union.any() else 1.0
            intersection_alpha = np.minimum(web[:, :, 3], unity[:, :, 3]).sum()
            union_alpha = np.maximum(web[:, :, 3], unity[:, :, 3]).sum()
            coverage = float(intersection_alpha) / max(1, int(union_alpha)) if union_alpha else 1.0
            # Ignore fully transparent RGB and discount subpixel antialiasing on silhouette edges.
            opaque = (web[:, :, 3] > 240) & (unity[:, :, 3] > 240)
            visible = (web[:, :, 3] > 0) | (unity[:, :, 3] > 0)
            alpha_error = np.abs(web[:, :, 3] - unity[:, :, 3])
            mean_alpha_error = float(alpha_error[visible].mean()) if visible.any() else 0.0
            channel_error = np.max(np.abs(web[:, :, :3] - unity[:, :, :3]), axis=2)
            inside = np.count_nonzero((channel_error > 18) & opaque) / max(1, np.count_nonzero(opaque))
            points = sockets[name]
            muzzle_pixels = 128 * math.dist(shot["muzzle"], [float(points["muzzle_x"]), float(points["muzzle_y"])]) if "muzzle" in shot else 0.0
            heading = float(points["yaw"]) - shot.get("direction", 0)
            left, top, right, bottom = bounds or (0, 0, 0, 0)
            border = bool((top == 0 and union[0].any()) or (bottom == height and union[-1].any())
                          or (left == 0 and union[:, 0].any()) or (right == width and union[:, -1].any()))
            rows.append(dict(name=name, case=case["key"], iou=round(mask_overlap, 5), alpha_iou=round(coverage, 5), interior=round(inside, 5),
                             muzzle_px=round(muzzle_pixels, 4), yaw_deg=round(math.degrees(math.atan2(math.sin(heading), math.cos(heading))), 4),
                             touches_border=border, mean_alpha_byte_error=round(mean_alpha_error, 4), left=left, top=top, right=right, bottom=bottom))
    with (folder / "comparison.csv").open("w", newline="", encoding="utf-8") as dest:
        writer = csv.DictWriter(dest, fieldnames=list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)
    print("poses", len(rows), "ticks", sum(case["ticks"] for case in cases), "median/min IoU",
          round(median(row["iou"] for row in rows), 5), min(row["iou"] for row in rows),
          "border", sum(row["touches_border"] for row in rows))
    for case in cases:
        subset = [row for row in rows if row["case"] == case["key"]]
        worst = min(subset, key=lambda row: row["iou"])
        print(case["key"], len(subset), "worst", worst["name"], worst["iou"], "median",
              round(median(row["iou"] for row in subset), 5), "max muzzle px", max(row["muzzle_px"] for row in subset))
    chosen = [min((row for row in rows if row["case"] == case["key"]), key=lambda row: row["iou"])["name"] for case in cases]
    board = Image.new("RGB", (880, 120 * ((len(chosen) + 1) // 2)), "#263337")
    draw = ImageDraw.Draw(board)
    for i, name in enumerate(chosen):
        name = str(name)
        x, y = 440 * (i % 2), 120 * (i // 2)
        draw.text((x+4, y+1), name + "     Web  /  Unity  /  Difference", fill="#dfebe4")
        a, b = [Image.open(folder / side / (name + ".png")).convert("RGBA") for side in ("web", "unity")]
        def flatten(image: Image.Image) -> Image.Image:
            mat = Image.new("RGB", image.size, "#a2b7ae")
            mat.paste(image, mask=image.getchannel("A"))
            return mat
        crop = ImageChops.lighter(a.getchannel("A"), b.getchannel("A")).getbbox() or (0, 0, a.width, a.height)
        images = [flatten(a).crop(crop), flatten(b).crop(crop)]
        images.append(ImageChops.difference(images[0], images[1]).point(lambda v: min(255, v * 3)))
        for j, picture in enumerate(images):
            picture.thumbnail((111, 101), Image.Resampling.LANCZOS)
            board.paste(picture, (x + 112*j, y + 18))
    board.save(folder / "comparison.png")
    if full_rate:
        failures = []
        for row in rows:
            if row["case"] == "fx-defences":
                # A nearly transparent shield can cross the binary threshold with one alpha level.
                passed = row["mean_alpha_byte_error"] <= 2 and row["alpha_iou"] >= 0.90
            elif str(row["case"]).startswith("fx-"):
                passed = min(row["iou"], row["alpha_iou"]) >= 0.99
            else:
                passed = min(row["iou"], row["alpha_iou"]) >= 0.994 and row["muzzle_px"] <= 0.20
            if row["touches_border"] or not passed:
                failures.append(str(row["name"]))
        if failures:
            raise ValueError(f"{len(failures)} frames outside visual tolerances: {', '.join(failures[:10])}")

if __name__ == "__main__":
    compare(Path(sys.argv[1]))
