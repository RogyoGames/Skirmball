"""Measure how much of the approved drawing surface the live pose traces actually use."""
import argparse
import ctypes
from itertools import groupby
import json
from pathlib import Path
from typing import TypedDict

from PIL import Image

from compare_drawings import SportDrawing


class PoseExtent(TypedDict):
    trace: str
    scenario: str
    seat: int
    samples: int
    overLimit: int
    requiredSide: int
    worst: dict | None


def measure(runtime: SportDrawing, traces: list[Path], limit: int, output: Path) -> None:
    report: list[PoseExtent] = []
    output.mkdir(parents=True, exist_ok=True)
    threshold = [0] * 8 + [255] * 248
    channels = ctypes.c_float * 32
    try:
        for trace in traces:
            with trace.open(encoding="utf-8-sig") as file:
                for scenario, group in groupby(file, key=lambda row: row.split(maxsplit=1)[0]):
                    seats: dict[int, list[list[float]]] = {}
                    for row in group:
                        _, _, seat, *values = row.split()
                        if len(values) != 32:
                            raise ValueError(f"{trace}: invalid pose in {scenario}")
                        seats.setdefault(int(seat), []).append(list(map(float, values)))
                    for seat, poses in seats.items():
                        runtime.start_clip()
                        outside = maximum = 0
                        worst = None
                        for pose in poses:
                            address, _ = runtime.draw(channels(*pose))
                            side = runtime.side
                            pixels = Image.frombytes("RGBA", (side, side), ctypes.string_at(address, side * side * 4))
                            bounds = pixels.getchannel("A").point(threshold).getbbox()
                            if bounds is None:
                                raise ValueError(f"Empty Challenger at {scenario} {pose[0]}")
                            width = max(side - 2*bounds[0], side - 2*bounds[1], 2*bounds[2] - side, 2*bounds[3] - side)
                            outside += width > limit
                            if width > maximum:
                                maximum = width
                                worst = {"seconds": pose[0], "boundsBottomUp": bounds, "item": int(pose[9]),
                                         "carrying": bool(pose[15]), "action": int(pose[16])}
                                if width > limit:
                                    pixels.transpose(Image.Transpose.FLIP_TOP_BOTTOM).save(output / f"{trace.stem}-{scenario}-{seat}.png")
                        report.append({"trace": trace.name, "scenario": scenario, "seat": seat, "samples": len(poses),
                                       "overLimit": outside, "requiredSide": maximum, "worst": worst})
    finally:
        runtime.finish_clip()
    (output / "bounds.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"{sum(r['samples'] for r in report)} poses; {sum(r['overLimit'] for r in report)} extend beyond {limit} texels")
    print(f"Largest centred extent: {max(r['requiredSide'] for r in report)} texels")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("program", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("traces", type=Path, nargs="+")
    parser.add_argument("--surface", type=int, default=424)
    parser.add_argument("--limit", type=int, default=173)
    args = parser.parse_args()
    if not 0 < args.limit <= args.surface:
        parser.error("The comparison width must fit inside the drawing surface")
    measure(SportDrawing(args.library.resolve(), args.program, args.surface), args.traces, args.limit, args.output)
