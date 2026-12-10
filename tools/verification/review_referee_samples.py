"""Correlate Linux userspace CPU samples with the referee's measured foreground loop intervals."""
import argparse
from bisect import bisect_left
from collections import Counter
from datetime import datetime, timezone
import json
from pathlib import Path
import re


def report(folder: Path, minimum_ms: float) -> dict:
    clocks = [json.loads(line) for line in (folder / "clocks.jsonl").read_text().splitlines()]
    if len(clocks) != 2 or clocks[1]["utc_ns"] <= clocks[0]["utc_ns"]:
        raise ValueError("The sampling interval needs both clock readings")
    first, last = clocks
    scale = (last["monotonic_ns"] - first["monotonic_ns"]) / (last["utc_ns"] - first["utc_ns"])
    utc_offset_change_ms = (last["utc_ns"] - first["utc_ns"] - last["monotonic_ns"] + first["monotonic_ns"]) / 1e6
    if abs(utc_offset_change_ms) > 5:
        raise ValueError("The Linux UTC and monotonic clocks diverged during sampling")
    events: list[tuple[float, str, str, str, int]] = []
    time_re = re.compile(r"^\s*\d+\s+([\d.]+):(?:\s+(\d+)\s+(cpu-clock|cycles|instructions)[^:]*:)?\s*$")
    leaf_re = re.compile(r"^\s*[0-9a-f]+ (.+) \((.*)\)$")
    stamp = None
    counter, period = "cpu-clock", 0
    for line in (folder / "leaves.txt").read_text(encoding="utf-8", errors="replace").splitlines():
        timing = time_re.match(line)
        if timing:
            stamp = float(timing[1])
            counter, period = timing[3] or "cpu-clock", int(timing[2] or 0)
            continue
        leaf = leaf_re.match(line)
        if stamp is not None and leaf:
            events.append((stamp, leaf[1], Path(leaf[2]).name, counter, period))
            stamp = None
    if not events:
        raise ValueError("No matching perf script samples")
    times = [event[0] for event in events]
    if times != sorted(times):
        raise ValueError("Sample times are out of order")

    def summarize(start: float, end: float) -> dict:
        portion = events[bisect_left(times,start):bisect_left(times,end)]
        cpu_samples = [event for event in portion if event[3] == "cpu-clock"]
        modules = Counter(event[2] for event in cpu_samples)
        symbols = Counter(event[2] + " " + event[1] for event in cpu_samples)
        totals: Counter[str] = Counter()
        for event in portion:
            if event[4] > 0:
                totals[event[3]] += event[4]
        return {"samples": len(cpu_samples), "sampledPeriods": dict(totals), "modules": dict(modules.most_common()),
                "leafSymbols": dict(symbols.most_common(16))}

    pattern = re.compile(r"\[(\d{4}\.\d\d\.\d\d-\d\d\.\d\d\.\d\d:\d+)\].*?"
                         r"referee stall from=(\d+) to=(\d+) loop_ms=([\d.]+) work_ms=([\d.]+) "
                         r"thread_cpu_ms=([\d.]+) user_ms=([\d.]+) system_ms=([\d.]+)")
    stalls: list[dict] = []
    with (folder.parent / "server.log").open(encoding="utf-8", errors="replace") as stream:
        for line in stream:
            hit = pattern.search(line)
            if not hit:
                continue
            loop, work, cpu, user, system = map(float, hit.group(4,5,6,7,8))
            if max(loop, work) < minimum_ms:
                continue
            utc = datetime.strptime(hit[1], "%Y.%m.%d-%H.%M.%S:%f").replace(tzinfo=timezone.utc)
            recorded = (first["monotonic_ns"] + (utc.timestamp()*1e9 - first["utc_ns"])*scale) / 1e9
            cpu_bounds = re.search(r"cpu_begin_mono=([\d.]+) cpu_end_mono=([\d.]+)", line)
            if cpu_bounds and float(cpu_bounds[2]) > 0:
                recorded = float(cpu_bounds[2])
            start = recorded - work/1000
            previous = start - loop/1000
            if previous < times[0] or recorded > times[-1]:
                continue
            stalls.append({"fromTick": int(hit[2]), "toTick": int(hit[3]), "loopMs": loop,
                           "gameModeMs": work, "threadCpuMs": cpu, "userMs": user, "systemMs": system,
                           "cpuAccountingInterval": summarize(float(cpu_bounds[1]),recorded) if cpu_bounds and float(cpu_bounds[1]) > 0 else None,
                           "betweenGameModeStarts": summarize(previous, start),
                           "currentGameMode": summarize(start, recorded)})
    return {"thread": (folder / "thread.txt").read_text().strip(), "userSamples":sum(e[3]=="cpu-clock" for e in events),
            "clockOffsetChangeMs": round(utc_offset_change_ms,4),
            "all": summarize(times[0], float("inf")), "stalls": sorted(stalls, key=lambda x:x["loopMs"], reverse=True)}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--minimum-ms", type=float, default=75)
    args = parser.parse_args()
    print(json.dumps(report(args.folder,args.minimum_ms), indent=2))
