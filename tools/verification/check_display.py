"""Summarize packaged network-client frame intervals and the available DXGI observations."""
from collections import Counter
import csv
import json
import sys
from pathlib import Path

import numpy as np


def summarize(path: Path) -> dict:
    with path.open(encoding="utf-8-sig", newline="") as stream:
        samples = list(csv.DictReader(stream))
    if len(samples) < 100:
        raise ValueError("Too few game frames for the capture")
    durations = np.array([float(sample["game_frame_ms"]) for sample in samples])
    elapsed = np.cumsum(durations)
    ticks = [int(sample["referee_tick"]) for sample in samples]
    if elapsed[-1] < 34_000 or max(ticks) - min(ticks) < 1_500:
        raise ValueError("Insufficient duration or live referee progression")
    def statistics(values: np.ndarray) -> dict:
        budget = 1000 / 120
        misses = values > budget
        changes = np.diff(np.concatenate(([False], misses, [False])).astype(int))
        runs = np.flatnonzero(changes == -1) - np.flatnonzero(changes == 1)
        return {"over8_33ms": int(np.count_nonzero(misses)), "longestRunOverBudget": int(runs.max(initial=0)),
                "frames": len(values), "averageFps": round(1000 / float(np.mean(values)), 2),
                "medianMs": round(float(np.median(values)), 3), "p99Ms": round(float(np.quantile(values, .99)), 3),
                "p999Ms": round(float(np.quantile(values, .999)), 3), "maximumMs": round(float(np.max(values)), 3),
                "over10ms": int(np.count_nonzero(values > 10)), "over16_67ms": int(np.count_nonzero(values > 1000/60))}
    presents = [int(sample["present_id"]) for sample in samples if int(sample["present_id"])]
    refresh = [int(sample["present_refresh"]) for sample in samples if int(sample["present_id"])]
    result = {"totalMs": round(float(elapsed[-1]), 2), "fullInterval": statistics(durations),
              "afterFiveSeconds": statistics(durations[elapsed >= 5_000]), "refereeTicks": [min(ticks), max(ticks)],
              "maxRobots": max(int(sample["robots"]) for sample in samples),
              "maxProjectiles": max(int(sample["projectiles"]) for sample in samples),
              "distinctDxgiPresentsObserved": len(set(presents)), "refreshSpan": max(refresh) - min(refresh) if refresh else None}
    if "court_ready" in samples[0]:
        ready = np.array([s["court_ready"] == "1" for s in samples])
        first_ready = np.flatnonzero(ready)
        if not len(first_ready):
            raise ValueError("No complete procedurally animated playing field was rendered")
        first = int(first_ready[0])
        during_play = ready & np.concatenate(([False], ready[:-1]))
        prepare = np.array([float(s["rig_prepare_ms"]) for s in samples])
        submitted = [int(s["submitted_presents"]) for s in samples if int(s["submitted_presents"])]
        result.update({"firstPlayableMsFromCaptureStart": round(float(elapsed[first]), 2),
                       "fullyPlayableIntervals": statistics(durations[during_play]),
                       "maxRigPreparationMs": round(float(prepare.max()), 2),
                       "rigPreparationP99Ms": round(float(np.quantile(prepare[ready], .99)), 3),
                       "dxgiResults": dict(Counter(s["dxgi_statistics_result"] for s in samples)),
                       "submittedPresentSpan": max(submitted)-min(submitted) if submitted else None})
    return result


if __name__ == "__main__":
    print(json.dumps(summarize(Path(sys.argv[1]))))
