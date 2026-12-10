"""Compare uploaded remote reception textures with the approved rig driven by the submitted match poses."""
import argparse
import csv
import ctypes
import json
from math import isqrt
from collections.abc import Iterator
from pathlib import Path
import struct

import numpy as np
from PIL import Image, ImageDraw

from compare_drawings import SportDrawing

REQUEST = struct.Struct("<ii32f")
CHANNELS = ctypes.c_float * 32
EXECUTED = struct.Struct("<32f")


def composite(rgba: np.ndarray) -> np.ndarray:
    side = rgba.shape[0]
    backdrop = Image.new("RGB", (side, side), (54, 100, 103))
    layer = Image.fromarray(rgba)
    backdrop.paste(layer, (0, 0), layer.getchannel("A"))
    return np.asarray(backdrop, dtype=np.int16)


def difference(actual: np.ndarray, reference: np.ndarray) -> float:
    area = (actual[:, :, 3] > 4) | (reference[:, :, 3] > 4)
    if not area.any():
        raise ValueError("Both reception textures are empty")
    return round(float(np.abs(composite(actual) - composite(reference))[area].mean()), 3)


def history(directory: Path, seat: int, requests: bytes, exposures: dict[int, dict]) -> Iterator[tuple[int | None, tuple]]:
    targets = {key: row for key, row in exposures.items() if int(row["seat"]) == seat}
    if "executed_index" in next(iter(targets.values())):
        records = {int(row["executed_index"]): key for key, row in targets.items()}
        data = (directory / f"display-painted-inputs-{seat}.bin").read_bytes()
        if len(records) != len(targets) or min(records) < 0 or len(data) % EXECUTED.size or max(records) >= len(data) // EXECUTED.size:
            raise ValueError(f"Incomplete executed input history for seat {seat}")
        for index, pose in enumerate(EXECUTED.iter_unpack(data)):
            if index > max(records):
                break
            key = records.get(index)
            if key is not None and pose != REQUEST.unpack_from(requests, key * REQUEST.size)[2:]:
                raise ValueError(f"Different scheduled and executed inputs for exposure {key}")
            yield key, pose
    else:
        last = max(targets)
        for key, record in enumerate(REQUEST.iter_unpack(requests)):
            if key > last:
                break
            if record[0] == seat:
                yield key if key in targets else None, record[2:]


def compare(directory: Path, library: Path, program: Path, output: Path, require_exact: bool) -> None:
    with (directory / "display-receptions.csv").open(newline="", encoding="utf-8-sig") as file:
        exposures = {int(row["request"]): row for row in csv.DictReader(file)}
    if not exposures:
        raise ValueError("No visible reception textures")
    requests = (directory / "display-drawing-inputs.bin").read_bytes()
    if len(requests) % REQUEST.size or max(exposures) >= len(requests) // REQUEST.size:
        raise ValueError("Incomplete drawing schedule")
    by_seat = {int(row["seat"]) for row in exposures.values()}
    first = next(iter(exposures.values()))
    size = (directory / f"display-reception-{first['image']}.rgba").stat().st_size
    side = isqrt(size // 4)
    if not side or 4 * side**2 != size:
        raise ValueError(f"Invalid square RGBA upload of {size} bytes")
    sheet = Image.new("RGB", (3 * side, (side + 22) * len(exposures)))
    label = ImageDraw.Draw(sheet)
    samples: list[dict] = []
    kinds = set()
    for seat in sorted(by_seat):
        expected = SportDrawing(library, program, side)
        old = SportDrawing(library, program, side)
        expected.start_clip()
        old.start_clip()
        try:
            for index, pose in history(directory, seat, requests, exposures):
                present = index is not None
                inputs = CHANNELS(*pose)
                reference = expected.paint(inputs) if present else None
                if not present:
                    expected.draw(inputs)
                # The previous observer skipped the contact age and point of a non-ground catch.
                if pose[16] == 0 and not pose[21] and 0 <= pose[17] < .2:
                    inputs[17] = 2.
                    inputs[29] = inputs[30] = inputs[31] = 0.
                neutral = old.paint(inputs) if present else None
                if not present:
                    old.draw(inputs)
                    continue
                assert index is not None and reference is not None and neutral is not None
                row = exposures[index]
                if int(row["seat"]) != seat or abs(float(row["painted_seconds"]) - pose[0]) > .00001:
                    raise ValueError(f"Wrong request for exposure {row}")
                if not pose[15] or pose[16] or not 0 <= pose[17] < .1:
                    raise ValueError(f"Not an intake pose: {row}")
                kind = "pickup" if pose[21] else "catch"
                kinds.add(kind)
                actual_path = directory / f"display-reception-{row['image']}.rgba"
                actual = np.frombuffer(actual_path.read_bytes(), np.uint8).reshape((side, side, 4))[::-1]
                phase = round(1000 * pose[17], 2)
                top = (side + 22) * len(samples)
                for col, (name, image) in enumerate((("Unity rig", reference), ("Unreal upload", actual), ("Prior inputs", neutral))):
                    label.text((side*col + 2, top + 2), f"{name} | {kind} {phase:g} ms")
                    sheet.paste(Image.fromarray(composite(image).astype(np.uint8)), (side*col, top + 20))
                samples.append({"seat":seat, "request":index, "image":row["image"], "kind":kind,
                                "ageMs":phase, "time":pose[0], "inputHistory":"executed" if "executed_index" in row else "scheduled",
                                "contactMetres":pose[29:31], "yawRadians":pose[31],
                                "differentRGBATexels":int(np.any(actual != reference, axis=2).sum()),
                                "approvedMeanAbsoluteRGB":difference(actual, reference),
                                "priorInputMeanAbsoluteRGB":difference(actual, neutral)})
        finally:
            expected.finish_clip()
            old.finish_clip()
    if len(samples) != len(exposures):
        raise ValueError("Incomplete reception exposure lookup")
    output.mkdir(parents=True, exist_ok=True)
    sheet.save(output / "reception-comparison.png")
    (output / "reception-comparison.json").write_text(json.dumps(samples, indent=2) + "\n", encoding="utf-8")
    print(f"{len(samples)} uploaded reception textures across {sorted(kinds)}")
    if require_exact and any(sample["differentRGBATexels"] for sample in samples):
        raise ValueError("At least one displayed texture differs from the synchronous drawing")
    catches = [sample for sample in samples if sample["kind"] == "catch"]
    if not catches:
        raise ValueError("The match did not show a non-ground reception")
    if sum(sample["approvedMeanAbsoluteRGB"] for sample in catches) >= sum(sample["priorInputMeanAbsoluteRGB"] for sample in catches):
        raise ValueError("The submitted reception textures did not reproduce the approved catch more closely")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("match", type=Path)
    parser.add_argument("approved_library", type=Path)
    parser.add_argument("approved_program", type=Path)
    parser.add_argument("--output", type=Path)
    parser.add_argument("--require-exact", action="store_true")
    args = parser.parse_args()
    compare(args.match.resolve(), args.approved_library.resolve(), args.approved_program.resolve(),
            (args.output or args.match).resolve(), args.require_exact)
