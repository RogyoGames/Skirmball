"""Compare a complete local 4v4 sport match from kickoff to the deciding goal."""
import argparse
import json
from itertools import zip_longest
from pathlib import Path


def compare(reference: Path, candidate: Path, output: Path) -> None:
    limits = {"match": 2, "player": 3, "robot": 3}
    peaks = dict.fromkeys(limits, 0.)
    counts = dict.fromkeys(limits, 0)
    scores: list[tuple[int, int, int]] = []
    failures = 0
    first = ""
    with reference.open() as a, candidate.open() as b:
        for index, (left, right) in enumerate(zip_longest(a, b)):
            if left is None or right is None:
                raise ValueError(f"Different trace lengths at line {index+1}")
            x, y = left.split(), right.split()
            tag = x[0]
            key = limits[tag]
            if x[:key] != y[:key] or len(x) != len(y):
                raise ValueError(f"Different objects or fields at line {index+1}")
            err = max(abs(float(ref) - float(test)) for ref, test in zip(x[key:], y[key:]))
            if err > .001:
                failures += 1
                if not first:
                    first = " ".join(x[:key])
            counts[tag] += 1
            peaks[tag] = max(peaks[tag], err)
            if tag == "match":
                score = (int(x[2]), int(x[3]))
                if not scores or scores[-1][1:] != score:
                    scores.append((int(x[1]), *score))
    if not scores or max(scores[-1][1:]) != 3 or counts["player"] != counts["match"] * 8 or counts["robot"] == 0:
        raise ValueError("Missing complete eight-player match and fleet observations")
    result = dict(steps=counts["match"], observations=counts, goals=scores[1:],
                  max_absolute_field_difference=peaks, outside_tolerance=failures, first_difference=first)
    output.write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps(result, indent=2))
    if failures:
        raise SystemExit(1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("result", type=Path)
    args = parser.parse_args()
    compare(args.unity, args.unreal, args.result)
