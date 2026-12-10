"""Compare every object in two complete match traces, including asymmetric fields and finishes."""
import argparse
import hashlib
import json
import math
import struct
from itertools import groupby, zip_longest
from pathlib import Path
from collections.abc import Iterator


def frames(path: Path) -> Iterator[tuple[int, dict[tuple[str, int], list[float]]]]:
    with path.open() as stream:
        rows = (line.split() for line in stream if line.strip())
        for step, group in groupby(rows, lambda row: -1 if row[0] == "result" else int(row[1])):
            objects: dict[tuple[str, int], list[float]] = {}
            for row in group:
                tag = row[0]
                keyed = tag in ("player", "robot")
                key = (tag, int(row[2]) if keyed else 0)
                if key in objects:
                    raise ValueError(f"{path}: duplicate {key} at {step}")
                objects[key] = list(map(float, row[3 if keyed else 1 if tag == "result" else 2:]))
            if step >= 0 and (("match", 0) not in objects or sum(k[0] == "player" for k in objects) != 8):
                raise ValueError(f"{path}: incomplete roster at {step}")
            yield step, objects


def state_records(objects: dict[tuple[str, int], list[float]]) -> bytes:
    """Canonical little-endian records used by the packaged 120 Hz and 60 Hz replay tests."""
    data = bytearray()
    for (kind, identity), values in sorted(objects.items()):
        prefix = {"match": (0,), "player": (1, identity), "robot": (2, identity)}[kind]
        channels = (*prefix, *(value if value != 0.0 else 0.0 for value in values))
        data.extend(struct.pack(f"<{len(channels)}f", *channels))
    return bytes(data)


def compare(reference: Path, candidate: Path, output: Path, signatures: bool = False) -> None:
    failures = 0
    aligned_rows = 0
    exact_rows = 0
    first = {}
    counts = [0, 0]
    local_hash = hashlib.sha1()
    referee_hash = hashlib.sha1()
    scores: list[list[tuple[int, int, int]]] = [[], []]
    endings: list[list[float]] = [[], []]
    for pair in zip_longest(frames(reference), frames(candidate)):
        for side, sample in enumerate(pair):
            if sample is None:
                continue
            step, objects = sample
            if step == -1:
                endings[side] = objects["result", 0]
                continue
            if step != counts[side]:
                raise ValueError(f"Missing step on side {side} before {step}")
            counts[side] += 1
            if signatures and side == 0:
                records = state_records(objects)
                local_hash.update(records)
                if step % 2 == 1:
                    referee_hash.update(records)
            score = tuple(map(int, objects["match", 0][:2]))
            if not scores[side] or scores[side][-1][1:] != score:
                scores[side].append((step, score[0], score[1]))
        left, right = pair
        if left is None or right is None or left[0] != right[0]:
            failures += 1
            if not first:
                first = {"step_alignment": [left[0] if left else None, right[0] if right else None]}
            continue
        a, b = left[1], right[1]
        for key in sorted(a.keys() | b.keys()):
            x, y = a.get(key), b.get(key)
            aligned_rows += 1
            if x is not None and y is not None and len(x) == len(y):
                layout = f"<{len(x)}f"
                finite = all(math.isfinite(u) and math.isfinite(v) for u, v in zip(x, y))
                if finite and struct.pack(layout, *x) == struct.pack(layout, *y):
                    exact_rows += 1
                    continue
                if finite and all(abs(u-v) <= .001 for u, v in zip(x, y)):
                    continue
            failures += 1
            if not first:
                first = {"step": left[0], "object": key, "unity": x, "unreal": y}
    complete = all(e and e[0] == 1 for e in endings)
    report = dict(steps=counts, result=endings, scores=scores, outside_tolerance=failures, first_difference=first,
                  aligned_rows=aligned_rows, identical_float32_rows=exact_rows)
    if signatures:
        report["reference_state_sha1"] = {"local_120hz": local_hash.hexdigest(), "referee_60hz": referee_hash.hexdigest()}
    output.write_text(json.dumps(report, indent=2), encoding="utf-8")
    print(f"Unity/Unreal steps {counts}, endings {endings}, differences {failures}, first {first}")
    if not complete or failures:
        raise SystemExit(1)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity", type=Path)
    parser.add_argument("unreal", type=Path)
    parser.add_argument("result", type=Path)
    parser.add_argument("--signatures", action="store_true", help="Compute both packaged replay signatures from the reference")
    args = parser.parse_args()
    compare(args.unity, args.unreal, args.result, args.signatures)
