"""Locate an opposing client's airborne and deployed devices in four foreground screenshots."""
import math
import re
from pathlib import Path

import numpy as np
from PIL import Image

from check_placement_sequence import locate_airborne_layer, locate_folded_drone


ART = Path(__file__).resolve().parents[2] / "unreal/Content/StadiumMedia/Effects"
PROJECTION = re.compile(r"opposing device stage=(\d) tick=(\d+) born=(\d+) ground=([-\d.]+),([-\d.]+) flight=([\d.]+) scale=([\d.]+)")


def verify_deployments(folder: Path, log: Path) -> list[dict]:
    records = PROJECTION.findall(log.read_text(encoding="utf-8-sig", errors="replace"))
    if sorted(int(row[0]) for row in records) != [0, 1, 2, 3]:
        raise ValueError("Missing or repeated opposing device phase")
    with Image.open(ART / "folded-drone-atlas-0.png") as atlas:
        drone = np.array(atlas.crop((79, 75, 152, 144)).convert("RGBA"))
    # Bank frame turret-head-0 has a 79 x 135 crop at 128 texels per metre.
    with Image.open(ART / "field-atlas-0.png") as atlas:
        head = np.array(atlas.crop((3567, 1151, 3646, 1286)).convert("RGBA"))
    results = []
    for phase, tick, born, x_text, y_text, flight_text, density_text in records:
        stage = int(phase)
        x, y, flight, scale = map(float, (x_text, y_text, flight_text, density_text))
        with Image.open(folder / f"ordnance-device-{stage}.png") as file:
            if file.size != (1920, 1080):
                raise ValueError(f"Unexpected viewport {file.size}")
            image = file.convert("RGB")
        result = {"stage": stage, "tick": int(tick), "born": int(born), "flight": flight}
        if stage in (0, 2):
            angle = flight * (180 if stage == 2 else math.degrees(8))
            cx, cy = x, y - 1.08 * math.sin(math.pi * flight) * scale
            if stage == 0:
                # The trimmed rectangle centre is offset from the authored rotation pivot.
                cosine, sine = math.cos(math.radians(angle)), math.sin(math.radians(angle))
                cx += (-cosine + 33 * sine) * scale / 128
                cy += (-sine - 33 * cosine) * scale / 128
                layer = locate_airborne_layer(image, head, (cx, cy), angle, scale, subpixel=True)
            else:
                layer = locate_folded_drone(image, drone, (x, y), flight, scale)
            if (not .28 <= flight <= .72 or layer["opaqueRGBError"] > 35
                    or math.dist(layer["center"], (cx, cy)) > 2.5 or abs(layer["degrees"] - angle) > 12):
                raise ValueError(f"Opposing airborne device {stage} differs from its atlas projection: {layer}")
            result.update(layer)
        else:
            if flight != 1:
                raise ValueError("Device did not reach the ground")
            radius = round(scale * .53)
            patch = np.asarray(image.crop((round(x)-radius, round(y)-radius, round(x)+radius, round(y)+radius)))
            # Distinct authored chassis colours also catch the wrong deployed mechanism.
            palette = (((39, 62, 67), (158, 216, 171)) if stage == 1 else ((79, 85, 76), (188, 170, 124)))
            for name, colour in zip(("chassis", "panel"), palette, strict=True):
                count = int((np.abs(patch.astype(np.int16)-colour).max(axis=2) <= 3).sum())
                if count < max(3, scale * scale * .012):
                    raise ValueError(f"Missing deployed {name} at stage {stage}, {count} pixels")
                result[name] = count
        results.append(result)
    return results
