"""Locate repeated remote textures and compare their wall, simulation, scheduling and upload clocks."""
import argparse
import csv
import json
from pathlib import Path


def inspect(path: Path, minimum_ms: float) -> list[dict]:
    with path.open(encoding="utf-8-sig", newline="") as stream:
        samples = list(csv.DictReader(stream))
    spans: list[dict] = []
    start = 0
    elapsed = 0.0
    for index in range(1, len(samples) + 1):
        previous = samples[index-1]
        if index < len(samples):
            sample = samples[index]
            valid = sample["court_ready"] == "1" and int(sample["remote_seat"]) >= 0 and float(sample["uploaded_pose_s"]) >= 0
            same = all(sample[key] == previous[key] for key in ("remote_seat", "uploaded_pose_s"))
            if valid and same:
                elapsed += float(sample["game_frame_ms"])
                continue
        if elapsed >= minimum_ms and int(previous["remote_seat"]) >= 0:
            run = samples[start:index]
            def values(key: str) -> list[float]:
                return [float(row[key]) for row in run]
            def endpoints(key: str) -> list[float]:
                data = values(key)
                return [data[0], data[-1]]
            spans.append({"durationMs":round(elapsed, 2), "seat":int(previous["remote_seat"]), "frames":len(run),
                "refereeTicks":endpoints("referee_tick"), "confirmedTicks":endpoints("view_tick"), "motionTicks":endpoints("motion_tick"),
                "latestTicks":endpoints("latest_tick"), "requestedSeconds":endpoints("requested_pose_s"),
                "completedSeconds":endpoints("completed_pose_s"), "uploadedSeconds":float(previous["uploaded_pose_s"]),
                "uploadStatus":sorted(set(values("pose_upload_status"))), "x":endpoints("remote_x"), "y":endpoints("remote_y"),
                "largestFrameMs":max(values("game_frame_ms"))})
        start = index
        elapsed = 0.0
    return sorted(spans, key=lambda span: span["durationMs"], reverse=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("trace", type=Path)
    parser.add_argument("--minimum-ms", type=float, default=35)
    args = parser.parse_args()
    print(json.dumps(inspect(args.trace, args.minimum_ms), indent=2))
