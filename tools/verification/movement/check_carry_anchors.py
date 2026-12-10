"""Measure the offset between a fresh drawn carry socket and the referee anchor for the same pose."""
import argparse
import ctypes
import json
from itertools import groupby
from math import hypot
from pathlib import Path
from statistics import median

from compare_drawings import SportDrawing


def measure(runtime: SportDrawing, traces: list[Path]) -> dict:
    report = {}
    try:
        for trace in traces:
            with trace.open() as stream:
                for name, group in groupby(stream, key=lambda line: line.split(maxsplit=1)[0]):
                    rows = list(group)
                    errors: list[float] = []
                    fallback_samples = 0
                    releases = []
                    for seat in range(4):
                        runtime.start_clip()
                        held = False
                        previous_error = 0.0
                        for step, row in enumerate(rows[seat::4]):
                            scenario, number, actor, *values = row.split()
                            if (scenario, int(number), int(actor), len(values)) != (name, step, seat, 32):
                                raise ValueError(f"Incorrect pose order in {trace} at {name}, {step}, {seat}")
                            pose = (ctypes.c_float * 32)(*map(float, values))
                            _, sockets = runtime.draw(pose)
                            carrying = bool(pose[15])
                            if held and not carrying:
                                releases.append(dict(seat=seat, step=step, previous_offset_metres=previous_error))
                            if carrying:
                                # Same relative offset as FChallenger::BallCarryPosition, in court coordinates.
                                fallback_x = .31 * pose[5] - .28 * pose[6]
                                fallback_y = .31 * pose[6] + .28 * pose[5]
                                if sockets[0] ** 2 + sockets[1] ** 2 > .001:
                                    previous_error = hypot(fallback_x - sockets[0], fallback_y - sockets[1])
                                else:
                                    previous_error = 0.0
                                    fallback_samples += 1
                                errors.append(previous_error)
                            held = carrying
                    if name in report:
                        raise ValueError(f"Repeated scenario {name}")
                    report[name] = dict(carrier_samples=len(errors), fallback_samples=fallback_samples,
                                        median_metres=median(errors) if errors else None,
                                        max_metres=max(errors, default=None), end_of_possession=releases)
    finally:
        runtime.finish_clip()
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path, help="Directory holding the approved drawing libraries")
    parser.add_argument("program", type=Path, help="Approved Challenger drawing program")
    parser.add_argument("output", type=Path)
    parser.add_argument("poses", nargs="+", type=Path)
    args = parser.parse_args()
    measured = measure(SportDrawing(args.runtime.resolve(), args.program.resolve()), args.poses)
    args.output.write_text(json.dumps(measured, indent=2), encoding="utf-8")
    print(f"Compared drawn and rule anchors for {len(measured)} scenarios")
