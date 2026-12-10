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
    if "hud_time_100ns" in samples[0]:
        stamps = np.asarray([int(row["hud_time_100ns"]) for row in samples], dtype=np.int64)
        if np.any(np.diff(stamps) < 0):
            raise ValueError("The viewport clock moved backwards")
        seconds = (stamps - stamps[0]) // 10_000_000
        complete = int(seconds[-1])
        if complete:
            rates = np.bincount(seconds[seconds < complete], minlength=complete)
            result["fpsPerCompleteSecond"] = {
                "seconds": complete, "min": int(rates.min()), "median": float(np.median(rates)),
                "max": int(rates.max()), "under120": int(np.count_nonzero(rates < 120)),
            }
    # For consecutive presented IDs, DXGI also reports how many display refreshes separated them.
    # A skipped ID or a disjoint sample gives no individual presentation interval.
    intervals: Counter[int] = Counter()
    skipped_ids = 0
    previous_present: tuple[int, int, int] | None = None
    observation_time = observed_changes = observed_refreshes = 0
    for row in samples:
        present, refresh_id = int(row["present_id"]), int(row["present_refresh"])
        if not present or row.get("dxgi_statistics_result", "0") != "0":
            previous_present = None
            continue
        stamp = int(row.get("hud_time_100ns", 0))
        if previous_present:
            step = present - previous_present[0]
            refreshes = refresh_id - previous_present[1]
            # Fullscreen can present more than once per refresh. Its zero-refresh intervals
            # still occupy wall time. A discontinuity starts a fresh observation span.
            if stamp > previous_present[2] > 0 and step >= 0 and refreshes >= 0:
                observation_time += stamp - previous_present[2]
                observed_changes += int(step > 0 and refreshes > 0)
                observed_refreshes += refreshes
            if step == 1 and refreshes >= 0:
                intervals[refreshes] += 1
            if step > 1:
                skipped_ids += step - 1
        previous_present = (present, refresh_id, stamp)
    result["observedConsecutivePresentIdsByRefreshDelta"] = dict(sorted(intervals.items()))
    result["unsampledPresentIds"] = skipped_ids
    if observation_time:
        observed_seconds = observation_time / 10_000_000
        result["dxgiDisplayObservations"] = {
            "validObservationSeconds": round(observed_seconds, 3),
            "secondsBetweenObservedChanges": round(observed_seconds, 3),
            "observedChangesPerSecond": round(observed_changes / observed_seconds, 3),
            "meanRefreshHzAcrossObservedSpan": round(observed_refreshes / observed_seconds, 3),
            "consecutivePresentPairsAcrossMultipleRefreshes": sum(count for delta, count in intervals.items() if delta > 1),
            "maximumRefreshesBetweenConsecutivePresents": max(intervals, default=0),
        }
    if "submitted_presents" in samples[0]:
        # Both DXGI counts refer to the same swap chain. A skipped ID can have been discarded before scan-out.
        lead = [int(row["submitted_presents"]) - int(row["present_id"]) for row in samples
                if int(row.get("dxgi_statistics_result", -1)) == 0 and 0 < int(row["present_id"]) <= int(row["submitted_presents"])]
        if lead:
            result["dxgiSubmittedAheadOfDisplayed"] = {
                "samples": len(lead), "medianIds": float(np.median(lead)), "p95Ids": float(np.quantile(lead, .95)),
                "maximumIds": max(lead),
            }
    if "histogram_peak_ms" in samples[0]:
        peaks = np.array([float(row["histogram_peak_ms"]) for row in samples])
        shown = peaks > 0
        green = shown & np.array([row["histogram_all_green"] == "1" for row in samples])
        result["onScreenHistogram"] = {
            "sampledFrames": int(shown.sum()), "allGreenFrames": int(green.sum()),
            "sampledSeconds": round(float(durations[shown].sum()) / 1000, 3),
            "allGreenSeconds": round(float(durations[green].sum()) / 1000, 3),
            "largestDisplayedPeakMs": round(float(peaks[shown].max()), 3) if shown.any() else None,
        }
    for column in ("hud_draw_ms", "roster_draw_ms", "latest_gpu_ms", "engine_game_ms", "engine_game_wait_ms",
                   "engine_render_ms", "engine_render_wait_ms", "engine_rhi_ms", "engine_swap_ms", "draw_calls"):
        if column in samples[0]:
            measured = np.array([float(row[column]) for row in samples if float(row[column]) > 0])
            if measured.size:
                result[column] = {"samples": int(measured.size), "median": round(float(np.median(measured)), 3),
                                  "p99": round(float(np.quantile(measured, .99)), 3),
                                  "max": round(float(measured.max()), 3)}
    if "foreground" in samples[0]:
        states = Counter(row["foreground"] for row in samples)
        result["foregroundFrames"] = states.get("1", 0)
        if states.get("0", 0):
            raise ValueError(f'The game lost the foreground on {states["0"]} of {len(samples)} measured frames')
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
    rig_summary = path.with_name(path.stem + "-rigs.csv")
    if rig_summary.is_file():
        with rig_summary.open(encoding="utf-8-sig", newline="") as stream:
            rigs = list(csv.DictReader(stream))
        observed: dict[int, dict] = {}
        for rig in rigs:
            seat = int(rig["seat"])
            visible, moving, repeated = (int(rig[key]) for key in ("visible_frames", "moving_frames", "repeated_moving_frames"))
            if not (0 <= seat < 8 and seat not in observed and 0 <= repeated <= moving <= visible <= len(samples)):
                raise ValueError(f"Inconsistent visible rig counters for seat {seat}")
            observed[seat] = {"visibleFrames": visible, "movingFrames": moving, "repeatedMovingFrames": repeated,
                              "visibleSeconds": float(rig["visible_ms"]) / 1000, "movingSeconds": float(rig["moving_ms"]) / 1000,
                              "longestMovingHoldMs": float(rig["longest_moving_hold_ms"])}
            if "longest_active_hold_ms" in rig:
                observed[seat].update(settledMovingFrames=int(rig["settled_moving_frames"]),
                                      longestActiveHoldMs=float(rig["longest_active_hold_ms"]),
                                      activeHoldTick=int(rig["active_hold_tick"]))
        result["visibleRemoteRigs"] = observed
    return result


if __name__ == "__main__":
    print(json.dumps(summarize(Path(sys.argv[1]))))
