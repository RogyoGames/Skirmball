"""Replay each seat's actual ball animation through both Windows drawing runtimes."""
import argparse
import ctypes
import json
from itertools import groupby
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

from compare_drawings import ROOT, SIDE, SportDrawing


def compare(reference: Path, evidence: Path, player: str, scenarios: list[Path]) -> None:
    expected = [line.split()[0] for source in scenarios for line in source.read_text().splitlines()
                if line.strip() and not line.lstrip().startswith("#")]
    if not expected or len(set(expected)) != len(expected):
        raise ValueError("The fixture manifests must name each scenario exactly once")
    runtimes = [
        SportDrawing(reference / "builds/game" / player / "Skirmball_Data/Plugins/x86_64",
                     reference / "unity/Assets/Resources/Skirmball/Challenger.txt"),
        SportDrawing(ROOT / "unreal/ThirdParty/ChallengerDrawing/Win64",
                     ROOT / "unreal/Content/StadiumMedia/Challenger.txt"),
    ]
    traces = [(evidence / f"{engine}-ball-local.txt.poses").read_text().splitlines() for engine in ("unity", "unreal")]
    results = {}
    examples = []
    try:
        for name, group in groupby(zip(*traces, strict=True), key=lambda pair: pair[0].split()[0]):
            rows = list(group)
            report = {"drawings": 0, "identical": 0, "max_channel_delta": 0., "min_silhouette_iou": 1.}
            for seat in range(4):
                for runtime in runtimes:
                    runtime.start_clip()
                for step, pair in enumerate(rows[seat::4]):
                    frames = []
                    channels = []
                    for line, runtime in zip(pair, runtimes, strict=True):
                        clip, number, player, *vector = line.split()
                        if (clip, int(number), int(player), len(vector)) != (name, step, seat, 32):
                            raise ValueError(f"Unpaired animation trace at {name} {step} {seat}")
                        values = np.asarray(vector, dtype=np.float32)
                        channels.append(values)
                        frames.append(runtime.paint((ctypes.c_float * 32)(*values)))
                    left, right = frames
                    report["drawings"] += 1
                    report["identical"] += int(np.array_equal(left, right))
                    report["max_channel_delta"] = max(report["max_channel_delta"], float(abs(channels[0] - channels[1]).max()))
                    a, b = left[:, :, 3] > 16, right[:, :, 3] > 16
                    union = np.count_nonzero(a | b)
                    if union == 0:
                        raise ValueError(f"Missing Challenger at {name} {step} {seat}")
                    report["min_silhouette_iou"] = min(report["min_silhouette_iou"], np.count_nonzero(a & b) / union)
                    if name == "goal-shot" and seat == 0 and step in (1, 21, 40, 64, 69, 74):
                        examples.append((step, frames))
            if report["drawings"] != 760:
                raise ValueError(f"Incomplete replay for {name}")
            if name in results:
                raise ValueError(f"Duplicated scenario in animation trace: {name}")
            results[name] = report
    finally:
        for runtime in runtimes:
            runtime.finish_clip()
    sample = Image.new("RGB", (SIDE * 6, SIDE * 2 + 60), (47, 98, 99))
    pen = ImageDraw.Draw(sample)
    for i, (step, frames) in enumerate(examples):
        for row, frame in enumerate(frames):
            sprite = Image.fromarray(frame)
            x, y = SIDE * i, (SIDE + 30) * row
            sample.paste(sprite, (x, y + 22), sprite.getchannel("A"))
            pen.text((x+5, y+5), ("Unity" if row == 0 else "Unreal") + f" | {(step+1)/120:.3f} s")
    if examples:
        sample.save(evidence / "ball-shot-poses.png")
    (evidence / "ball-drawing-results.json").write_text(json.dumps(results, indent=2))
    if set(expected) != set(results):
        raise ValueError(f"Scenario mismatch: {sorted(set(expected) ^ set(results))}")
    if any(v["max_channel_delta"] > .0001 or v["min_silhouette_iou"] < .99 for v in results.values()):
        raise SystemExit("Ball pose regression")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, default=ROOT / "local/validation")
    parser.add_argument("--player", default="skirmball-result-team-colours", help="Directory under the reference project’s builds/game")
    parser.add_argument("--scenarios", type=Path, nargs="+", default=[Path(__file__).with_name("ball-scenarios.txt")],
                        help="Scenario manifests corresponding to the paired pose traces")
    args = parser.parse_args()
    compare(args.reference.resolve(), args.evidence.resolve(), args.player, args.scenarios)
