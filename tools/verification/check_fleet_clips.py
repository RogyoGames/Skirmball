"""Check packed UVs and verify that the dense fleet retains all sampled reference exposures and pivots."""
import argparse
import hashlib
import json
import re
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
MODELS = ("lourd", "rapide", "artillerie", "diffuseur", "epicentre", "barricade", "porteur", "nettoyeur")
POSES = ("move", "attack", "guard", "empty", "deploy")


def exposures(folder: Path, clip: dict) -> list[tuple]:
    path = folder / "Fleet" / (clip["id"] + ".png")
    with Image.open(path) as atlas:
        image = atlas.convert("RGBA")
    result = []
    for frame in clip["frames"]:
        x, w, h = frame["x"], frame["w"], frame["h"]
        y = image.height - frame["y"] - h
        pixels = image.crop((x, y, x + w, y + h))
        l, top, r, bottom = pixels.getbbox() or (0, 0, 1, 1)
        cropped = pixels.crop((l, top, r, bottom))
        ppu = clip["ppu"]
        dx = frame["dx"] + (l + r - w) / (2 * ppu)
        dy = frame["dy"] - (top + bottom - h) / (2 * ppu)
        result.append((cropped.size, hashlib.sha256(cropped.tobytes()).digest(), round(dx, 6), round(dy, 6), frame.get("yaw", 0)))
    return result


def verify(source: Path) -> dict:
    media = ROOT / "unreal/Content/StadiumMedia"
    table = (ROOT / "unreal/Source/Skirmball/Private/Presentation/FleetFrames.inl").read_text()
    frames, rest = table.split("constexpr FFleetClip Clips[]")
    clips, mappings = rest.split("constexpr uint8 RolePoses")
    frame_rows = [tuple(float(n) for n in re.findall(r"(-?[\d.]+)f", row))
                  for row in frames.splitlines() if row.lstrip().startswith("{") and "," in row]
    clip_rows = re.findall(r'\{TEXT\("Fleet/([^"]+)\.png"\), (\d+), (\d+), ([\d.]+)f, (true|false)\}', clips)
    lookup = [tuple(map(int, re.findall(r"\d+", row))) for row in mappings.splitlines() if row.lstrip().startswith("{")]
    records = json.loads((media / "Graphite.json").read_text())["clips"]
    reference_clips = {c["id"]: c for c in json.loads((source / "Graphite.json").read_text())["clips"]}
    if set(reference_clips) != {c["id"] for c in records}:
        raise ValueError("The clip inventories differ")
    names = [entry[0] for entry in clip_rows]
    counts = {}
    cursor = 0
    for item, (name, start, count, duration, loop) in zip(records, clip_rows, strict=True):
        if (item["id"], cursor, len(item["frames"]), item["loop"]) != (name, int(start), int(count), loop == "true"):
            raise ValueError(f"Clip definition mismatch for {name}")
        if abs(item["duration"] - float(duration)) > .000001:
            raise ValueError(f"Duration mismatch for {name}")
        png = Path("Fleet") / (name + ".png")
        reference = reference_clips[name]
        if abs(reference["duration"] - item["duration"]) > .00001 or reference["loop"] != item["loop"]:
            raise ValueError(f"Playback timing mismatch for {name}")
        current = iter(exposures(media, item))
        for exposure in exposures(source, reference):
            if not any(value == exposure for value in current):
                raise ValueError(f"Missing or reordered reference exposure in {name}")
        with Image.open(media / png) as sheet:
            width, height = sheet.size
        for offset, frame in enumerate(item["frames"]):
            x, y, w, h = (frame[k] for k in ("x", "y", "w", "h"))
            expected = (x/width, (height-y-h)/height, w/width, h/height, w/item["ppu"], h/item["ppu"],
                        frame.get("dx", 0), frame.get("dy", 0), frame.get("yaw", 0))
            if max(abs(a-b) for a, b in zip(expected, frame_rows[cursor+offset], strict=True)) > .000001:
                raise ValueError(f"Wrong UV, size, offset or rotation for {name} frame {offset}")
        counts[name] = int(count)
        cursor += int(count)
    if cursor != len(frame_rows) or not counts:
        raise ValueError("Fleet frame inventory is incomplete")
    for model, row in zip(MODELS, lookup, strict=True):
        for pose, index in zip(POSES, row, strict=True):
            target = model + "-" + pose
            if names[index] != (target if target in names else model + "-move"):
                raise ValueError(f"Incorrect fallback for {model} {pose}")
    if (source / "Medic.png").read_bytes() != (media / "Medic.png").read_bytes():
        raise ValueError("Ambulance artwork mismatch")
    return {"clips": counts, "cells": cursor, "role_pose_choices": len(MODELS)*len(POSES), "medic": True}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    baseline = parser.add_mutually_exclusive_group(required=True)
    baseline.add_argument("--reference", type=Path, help="Reference project with Unity resources")
    baseline.add_argument("--media-reference", type=Path, help="Extracted StadiumMedia from a reference Unreal package")
    args = parser.parse_args()
    source = args.media_reference or (args.reference / "unity/Assets/Resources/Skirmball")
    print(json.dumps(verify(source), indent=2))
