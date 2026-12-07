"""Inspect independent OS display timing for exactly the client selected for this run."""
import csv
import json
import sys
from collections import Counter
from pathlib import Path

import numpy as np


def summarize(directory: Path) -> dict:
    target = json.loads((directory / "capture-target.json").read_text(encoding="utf-8-sig"))
    with (directory / "presentmon.csv").open(encoding="utf-8-sig", newline="") as stream:
        rows = list(csv.DictReader(stream))
    if not rows or any(int(r["ProcessID"]) != target["pid"] for r in rows):
        raise ValueError("No matching process trace or mixed process identifiers")
    chains = Counter(r["SwapChainAddress"] for r in rows)
    primary, _ = chains.most_common(1)[0]
    samples = [r for r in rows if r["SwapChainAddress"] == primary]
    field = "DisplayedTime" if "DisplayedTime" in samples[0] else "MsBetweenDisplayChange"
    if field not in samples[0]:
        raise ValueError("Trace has no display durations")
    visible = np.array([float(r[field]) for r in samples if r[field] not in ("NA", "") and float(r[field]) > 0])
    result = {"processId": target["pid"], "swapChains": dict(chains), "primary": primary, "rows": len(samples),
              "presentModes": dict(Counter(r["PresentMode"] for r in samples)), "displayDurationField": field,
              "positiveDisplayDurations": int(visible.size), "missingOrZeroDurations": len(samples)-int(visible.size)}
    seconds = float(visible.sum()) / 1000
    if not np.isfinite(seconds) or seconds < 44:
        raise ValueError(f"The 45-second trace contains only {seconds:.3f} seconds of display intervals")
    result.update({"observedDisplaySeconds": round(seconds, 3), "visibleFps": round(len(visible)/seconds, 3),
                   "displayP50Ms": round(float(np.median(visible)), 3),
                   "displayP99Ms": round(float(np.quantile(visible, .99)), 3),
                   "displayMaximumMs": round(float(visible.max()), 3),
                   "over16_67ms": int((visible > 1000/60).sum())})
    return result


if __name__ == "__main__":
    print(json.dumps(summarize(Path(sys.argv[1]))))
