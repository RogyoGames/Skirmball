"""Compare the timed knockout, ambulance pickup and delivery against the approved Windows player."""
import argparse
import csv
import json
import os
from pathlib import Path
import re

import numpy as np
from PIL import Image, ImageDraw

from focused_sequence import record_focused_game


AGES = {"contact": (.01, .05, .095, .155, .22),
        "pickup": (.025, .20, .40, .60, .80, .97),
        "delivery": (.025, .20, .40, .60, .80, .97)}
Sample = tuple[float, float, float]


def record(game: Path, folder: Path, reference: bool) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    environment = dict(os.environ)
    log = folder / "game.log"
    if reference:
        environment.update(SKIRMBALL_SCENARIO="solo-rescue", SKIRMBALL_REVIEW=str(folder), SKIRMBALL_REVIEW_SECONDS="24")
        arguments = ["-screen-fullscreen", "0", "-screen-width", "1920", "-screen-height", "1080", "-logFile", str(log)]
    else:
        arguments = ["/Engine/Maps/Entry?TeamSize=2?AiLevels=000?FleetTargets=0,0,0,0,0,0,0,0,0",
                     "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", "-SkirmballHidePerformance", "-NoGamepad", "-NoSplash",
                     "-UseFixedTimeStep", "-FPS=120", "-SkirmballReviewOpening",
                     f"-SkirmballRescueSequence={folder}", f"-abslog={log}"]
    record_focused_game(game, arguments, environment, folder / "delivery-5.png", reference)


def samples(folder: Path, reference: bool) -> dict[str, Sample]:
    if reference:
        rows = list(csv.reader((folder / "samples.csv").read_text(encoding="utf-8-sig").splitlines()))
    else:
        rows = re.findall(r"Skirmball rescue sequence ([\w-]+) progress=([\d.]+) x=([-\d.]+) y=([-\d.]+)",
                          (folder / "game.log").read_text(encoding="utf-8-sig", errors="replace"))
    return {name: (float(progress), float(x), float(y)) for name, progress, x, y in rows}


def reference_image(capture: Path, rows: dict[str, Sample], name: str) -> Path:
    shot = capture / f"{name}.png"
    if shot.is_file() or name != "contact-2":
        return shot
    # StadiumReview also requests rescue-0 on the first frame strictly beyond 0.10 s.
    # If the first sample at 0.095 s already passed 0.10, both requests name the very same frame.
    if name in rows and "contact-1" in rows and rows["contact-1"][0] < .095 and rows[name][0] > .1005:
        return capture / "rescue-0.png"
    return shot


def scanner_interior(reference: np.ndarray, native: np.ndarray) -> dict[str, object]:
    """Measure the green beam on the locker-room floor before the patient covers it."""
    # Patient-relative box and floor swatch are fixed for both delivery exposures and both engines.
    # Select from the reference alone and discard the one-pixel silhouette boundary.
    left, top, right, bottom = 75, 77, 119, 103
    floor = np.median(reference[108:115, 91:110], axis=(0, 1))
    excess = reference[top:bottom, left:right, 1] - floor[1]
    mask = (excess > 12) & (excess < 80)
    padded = np.pad(mask, 1, constant_values=False)
    interior = np.logical_and.reduce([padded[dy:dy + mask.shape[0], dx:dx + mask.shape[1]]
                                      for dy in range(3) for dx in range(3)])
    if not interior.any():
        raise ValueError("Reference scanner interior is empty")
    expected = reference[top:bottom, left:right][interior]
    actual = native[top:bottom, left:right][interior]
    difference = actual - expected
    return {"pixels": int(interior.sum()), "referenceFloorRGB": floor.tolist(),
            "referenceMeanRGB": expected.mean(axis=0).round(2).tolist(),
            "nativeMeanRGB": actual.mean(axis=0).round(2).tolist(),
            "signedGreenError": round(float(difference[:, 1].mean()), 3),
            "meanAbsRGB": round(float(np.abs(difference).mean()), 3)}


def compare(folder: Path, references: list[Path]) -> None:
    takes = [(capture, samples(capture, True)) for capture in references]
    unreal = samples(folder / "unreal", False)
    names = [f"{phase}-{i}" for phase, ages in AGES.items() for i in range(len(ages))]
    if set(unreal) != set(names):
        raise ValueError(f"Missing or unexpected native rescue stages: {set(names) ^ set(unreal)}")
    selected = {}
    results: dict[str, dict[str, object]] = {}
    tile = 200
    for phase, ages in AGES.items():
        phase_names = [f"{phase}-{i}" for i in range(len(ages))]
        take = next(((capture, rows) for capture, rows in takes if all(name in rows and reference_image(capture, rows, name).is_file() for name in phase_names)), None)
        if take is None:
            raise ValueError(f"No approved run captured every frame of the {phase} phase")
        reference, unity = take
        selected[phase] = str(reference)
        sheet = Image.new("RGB", (tile * len(ages), 2 * tile + 20))
        captions = ImageDraw.Draw(sheet)
        for i, target in enumerate(ages):
            name = f"{phase}-{i}"
            crops = []
            for side, (engine, state) in enumerate((("unity", unity[name]), ("unreal", unreal[name]))):
                progress, x, y = state
                tolerance = .12 if phase != "contact" else .05
                if not target - .001 <= progress < target + tolerance:
                    raise ValueError(f"{engine} {name} trigger reached at {progress}, expected {target}")
                path = reference_image(reference, unity, name) if engine == "unity" else folder / "unreal" / f"{name}.png"
                with Image.open(path) as shot:
                    if shot.size != (1920, 1080) or not (0 <= x < shot.width and 0 <= y < shot.height):
                        raise ValueError(f"{engine} {name} patient position {(x, y)} in viewport {shot.size}")
                    left, top = round(x) - tile // 2, round(y) - tile // 2
                    crop = shot.convert("RGB").crop((left, top, left + tile, top + tile))
                    crops.append(np.asarray(crop, dtype=np.int16))
                    sheet.paste(crop, (i * tile, side * tile + 20))
            captions.text((i * tile + 3, 3), name, fill="white")
            results[name] = {"referenceFile": reference_image(reference, unity, name).name, "reference": unity[name], "native": unreal[name],
                             "patientCentreDistancePx": round(float(np.linalg.norm(np.subtract(unity[name][1:], unreal[name][1:]))), 3),
                             "patientCropMeanAbsRGB": round(float(np.abs(crops[0] - crops[1]).mean()), 3)}
            if phase == "delivery" and i < 2:
                results[name]["scannerInterior"] = scanner_interior(crops[0], crops[1])
        sheet.save(folder / (phase + ".jpg"), quality=95)
    report = {"unityByPhase": selected, "unreal": str(folder / "unreal"), "stages": results}
    (folder / "comparison.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{len(results)} rescue stages in both packaged players at 1920x1080: {folder}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reference-captures", type=Path, action="append", help="Reuse an approved recording. Each phase must be complete within one take.")
    parser.add_argument("--compare-existing", action="store_true", help="Compare native captures already in the output directory")
    args = parser.parse_args()
    output = args.output.resolve()
    references = [capture.resolve() for capture in args.reference_captures] if args.reference_captures else [output / "unity"]
    if not args.compare_existing:
        if not args.reference_captures:
            record(args.unity.resolve(), references[0], True)
        record(args.unreal.resolve(), output / "unreal", False)
    compare(output, references)
