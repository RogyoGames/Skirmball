"""Verify three photographed stages of the same network patient's delivery."""
import argparse
import csv
import json
from pathlib import Path
import re
from collections import defaultdict

from PIL import Image, ImageDraw


EXPOSURES = (.08, .42, .78)
TRACE = re.compile(r"Skirmball observed scan (delivery-(\d+)-(\d+)-(\d+)) tick=([\d.]+) "
                   r"progress=([\d.]+) x=([-\d.]+) y=([-\d.]+) ppm=([\d.]+)")


def verify_scan_clocks(folder: Path) -> None:
    pattern = re.compile(r"Skirmball authority scan seat=(\d+) knockout=(\d+) phase=(pickup|delivery) tick=(\d+) progress=([\d.]+)")
    starts: dict[tuple[int, int, str], float] = {}
    for seat, knockout, phase, tick, progress in pattern.findall((folder / "server.log").read_text(encoding="utf-8-sig", errors="replace")):
        key = (int(seat), int(knockout), phase)
        start = int(tick) - float(progress) * 24.
        if key in starts and abs(starts[key] - start) > .0001:
            raise ValueError(f"Referee gave two distinct start times for {key}")
        starts[key] = start
    if not starts:
        raise ValueError("No referee scan starts recorded")
    maxima: dict[str, float] = {}
    counts: dict[str, int] = defaultdict(int)
    matched: set[tuple[int, int, str]] = set()
    with (folder / "display-patients.csv").open(encoding="utf-8-sig", newline="") as stream:
        for row in csv.DictReader(stream):
            phase = row["phase"]
            if phase not in ("pickup", "delivery") or row["remote"] != "1":
                continue
            key = (int(row["seat"]), int(row["knockout_tick"]), phase)
            if key not in starts:
                raise ValueError(f"No independent authority origin for {key}")
            expected = max(0., min(1., (float(row["view_tick"]) - starts[key]) / 24.))
            # The observer writes the painted progress to five decimal places.
            error_ms = abs(float(row["scan"]) - expected) * 400.
            maxima[phase] = max(error_ms, maxima.get(phase, 0.))
            counts[phase] += 1
            matched.add(key)
    if set(counts) != {"pickup", "delivery"}:
        raise ValueError(f"Missing visible transfer phase: {counts}")
    report = {"samplesByPhase": counts, "matchedScans": len(matched), "halfTickScans": sum(
        abs(starts[key] - round(starts[key])) > .4 for key in matched), "maximumClockErrorMs": maxima}
    (folder / "scan-clocks.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(report))
    if max(maxima.values()) > .01:
        raise ValueError("Displayed scanner progress differs from independent referee time by more than .01 ms")


def verify(folder: Path, device: int) -> None:
    with (folder / "display-patients.csv").open(encoding="utf-8-sig", newline="") as stream:
        samples = list(csv.DictReader(stream))
    captures: dict[tuple[int, int], dict[int, tuple[str, float, float, float, float, float]]] = defaultdict(dict)
    for name, seat, knockout, stage, tick, progress, x, y, scale in TRACE.findall(
            (folder / f"client-{device}.log").read_text(encoding="utf-8-sig", errors="replace")):
        captures[int(seat), int(knockout)][int(stage)] = (name, float(tick), float(progress), float(x), float(y), float(scale))
    match = next(((key, stages) for key, stages in captures.items() if set(stages) == {0, 1, 2}), None)
    if match is None:
        raise ValueError(f"No complete remote delivery in {folder}: {list(captures)}")
    (seat, knockout), stages = match
    rows = [row for row in samples if int(row["seat"]) == seat and int(row["knockout_tick"]) == knockout
            and row["phase"] == "delivery" and row["remote"] == "1" and row["body_drawn"] == "1"]
    if not rows:
        raise ValueError("No matching remote painted patient in this match")
    sheet = Image.new("RGB", (3 * 256, 280), "#101c21")
    pen = ImageDraw.Draw(sheet)
    results = []
    last_tick = -1.
    for index, threshold in enumerate(EXPOSURES):
        name, tick, progress, x, y, scale = stages[index]
        if not threshold <= progress < threshold + .15 or tick <= last_tick or scale <= 0:
            raise ValueError(f"Unexpected transfer exposure {name}: {stages[index]}")
        last_tick = tick
        nearest = min(rows, key=lambda row: abs(float(row["view_tick"]) - tick))
        # The independent patient recorder writes one entry per sixth of the 24-tick scan.
        if abs(float(nearest["view_tick"]) - tick) > 4.5 or abs(float(nearest["scan"]) - progress) > .19:
            raise ValueError(f"No nearby painted scan sample for {name}")
        image_path = folder / f"display-{name}.png"
        with Image.open(image_path) as screenshot:
            if screenshot.size != (1920, 1080) or not (0 <= x < 1920 and 0 <= y < 918):
                raise ValueError(f"Unexpected gameplay viewport or patient position in {name}")
            radius = round(scale * 2.4)
            cx, cy = round(x), round(y)
            patch = screenshot.convert("RGB").crop((cx-radius, cy-radius, cx+radius, cy+radius))
            sheet.paste(patch.resize((256,256), Image.Resampling.NEAREST), (256 * index, 24))
        pen.text((256 * index + 4, 4), f"Seat {seat}  {100*progress:.1f}%  tick {tick:.2f}", fill="white")
        results.append({"image": image_path.name, "progress": progress, "viewTick": tick, "ppm": scale,
                        "patientCentre": [x,y], "patientTraceTick": float(nearest["view_tick"]), "paintedPoseCRC": nearest["rig_crc"]})
    sheet.save(folder / "delivery-exposures.png")
    (folder / "delivery-exposures.json").write_text(json.dumps({"seat": seat, "knockout": knockout, "exposures": results}, indent=2) + "\n", encoding="utf-8")
    print(f"Three focused remote exposures of seat {seat}, knockout {knockout}: {folder}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--device", type=int, default=7)
    parser.add_argument("--clocks-only", action="store_true", help="Compare the rendered phases with the referee on runs recorded with delivery tracing.")
    args = parser.parse_args()
    if args.clocks_only:
        verify_scan_clocks(args.folder)
    else:
        verify(args.folder, args.device)
