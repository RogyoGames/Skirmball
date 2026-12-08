"""Compare the original Unity player's ball trace with the C++ local match step."""
import argparse
import json
import math
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("result", type=Path)
    args = parser.parse_args()
    reports: dict[str, dict[str, float]] = {}
    mismatches: list[str] = []
    with args.unity.open() as unity, args.unreal.open() as unreal:
        for reference, port in zip(unity, unreal, strict=True):
            left, right = reference.split(), port.split()
            if len(left) not in (10, 11) or len(left) != len(right) or left[:2] != right[:2]:
                raise ValueError(f"Unpaired steps: {reference!r}, {port!r}")
            name, number = left[:2]
            report = reports.setdefault(name, {"steps": 0, "max_spatial_error_m": 0, "max_gesture_error_s": 0})
            if int(number) != report["steps"]:
                raise ValueError(f"{name} has a missing step at {number}")
            report["steps"] += 1
            distance = math.dist(tuple(map(float, left[5:8])), tuple(map(float, right[5:8])))
            age_error = abs(float(left[9]) - float(right[9]))
            report["max_spatial_error_m"] = max(report["max_spatial_error_m"], distance)
            report["max_gesture_error_s"] = max(report["max_gesture_error_s"], age_error)
            orientation_error = 0.
            if len(left) == 11:
                orientation_error = abs(math.remainder(float(left[10]) - float(right[10]), math.tau))
                report["max_orientation_error_rad"] = max(report.get("max_orientation_error_rad", 0.), orientation_error)
            if (left[2:5] != right[2:5] or left[8] != right[8] or not distance <= .001
                    or not age_error <= .0001 or not orientation_error <= .0001):
                mismatches.append(f"{name} step {number}")
    if not reports or any(report["steps"] < 190 for report in reports.values()):
        raise ValueError("Incomplete ball replay")
    args.result.write_text(json.dumps({"cases": reports, "failures": mismatches}, indent=2), encoding="utf-8")
    print(f"{len(reports)} cases, {sum(int(r['steps']) for r in reports.values())} steps, {len(mismatches)} mismatches")
    if mismatches:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
