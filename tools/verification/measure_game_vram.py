"""Measure WDDM dedicated memory for a complete local Windows exhibition on the game's adapter."""
import argparse
import csv
import json
import re
import subprocess
import time
from datetime import datetime, timezone
from pathlib import Path

import win32pdh


def event(log: str, marker: str) -> tuple[float, str]:
    line = next(line for line in log.splitlines() if marker in line)
    stamp = line[1:line.index("]")]
    instant = datetime.strptime(stamp, "%Y.%m.%d-%H.%M.%S:%f").replace(tzinfo=timezone.utc)
    return instant.timestamp(), line.split(marker, 1)[1].strip()


def measure(game: Path, folder: Path, reinforced: bool) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    log = folder / "game.log"
    interval = .1
    url = "/Engine/Maps/Entry?TeamSize=4" + ("?Reinforced" if reinforced else "")
    args = [str(game), url, "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", "-WinX=2650", "-WinY=75",
            "-NoSplash", "-SkirmballExhibitionReview", "-SkirmballMeasureRound", "-SkirmballDisplaySeconds=180",
            "-SkirmballDisplayProbe=" + str(folder / "frames"), "-abslog=" + str(log)]
    query = win32pdh.OpenQuery()
    rows: list[tuple[float, int, int, int, str]] = []
    try:
        # One PDH collection samples all three byte counters on the same host clock.
        dedicated, shared, total = [win32pdh.AddEnglishCounter(query, path) for path in
                                    (r"\GPU Process Memory(*)\Dedicated Usage", r"\GPU Process Memory(*)\Shared Usage",
                                     r"\GPU Adapter Memory(*)\Dedicated Usage")]
        win32pdh.CollectQueryData(query)
        with subprocess.Popen(args, cwd=game.parent) as game_process:
            prefix = f"pid_{game_process.pid}_"
            deadline = time.monotonic() + 215
            try:
                due = time.monotonic()
                while game_process.poll() is None:
                    if time.monotonic() > deadline:
                        raise TimeoutError("The packaged exhibition exceeded the time limit")
                    win32pdh.CollectQueryData(query)
                    stamp = time.time()
                    by_process = win32pdh.GetFormattedCounterArray(dedicated, win32pdh.PDH_FMT_LARGE)
                    by_adapter = win32pdh.GetFormattedCounterArray(total, win32pdh.PDH_FMT_LARGE)
                    shared_bytes = win32pdh.GetFormattedCounterArray(shared, win32pdh.PDH_FMT_LARGE)
                    for name, usage in by_process.items():
                        if name.startswith(prefix) and usage > 0 and name in shared_bytes:
                            adapter = name[len(prefix):]
                            if adapter in by_adapter:
                                rows.append((stamp, usage, shared_bytes[name], by_adapter[adapter], adapter))
                    due += interval
                    if due < time.monotonic():
                        due = time.monotonic() + interval
                    time.sleep(max(0., due - time.monotonic()))
            finally:
                if game_process.poll() is None:
                    game_process.terminate()
            if game_process.wait(timeout=15) != 0:
                raise RuntimeError("The exhibition exited unsuccessfully")
    finally:
        win32pdh.CloseQuery(query)

    with (folder / "gpu-memory.csv").open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["utc_epoch_s", "game_dedicated_bytes", "game_shared_bytes", "adapter_dedicated_bytes", "adapter"])
        writer.writerows(rows)
    game_log = log.read_text(encoding="utf-8-sig", errors="replace")
    start, setup = event(game_log, "Skirmball local kickoff")
    finish, score = event(game_log, "Skirmball local full time")
    if "size=4 watch=1" not in setup or f"fleet={int(reinforced)}" not in setup:
        raise ValueError(f"Unexpected match setup: {setup}")
    in_play = [r for r in rows if start <= r[0] <= finish]
    if not in_play:
        raise ValueError("No GPU samples in the interval between kickoff and the final whistle")
    peak = max(in_play, key=lambda row: row[1])
    samples = [r for r in in_play if r[4] == peak[4]]
    gaps = [b[0] - a[0] for a, b in zip(samples, samples[1:])]
    if not gaps or max(samples[0][0] - start, finish - samples[-1][0], *gaps) > 1:
        raise ValueError("Incomplete OS memory coverage during play")
    with (folder / "frames.csv").open(newline="") as stream:
        frames = list(csv.DictReader(stream))
    actual_size = re.search(r"Skirmball display probe (\d+x\d+)", game_log)
    if actual_size is None or actual_size[1] != "1920x1080":
        raise ValueError("Missing or unexpected gameplay viewport resolution")
    adapter_number = re.search(r"Chosen D3D12 Adapter Id = (\d+)", game_log)
    if adapter_number is None:
        raise ValueError("No renderer adapter identity")
    adapter_name = re.search(r"Found D3D12 adapter " + adapter_number[1] + r": (.*?) \(VendorId", game_log)
    if adapter_name is None:
        raise ValueError("Unknown renderer adapter")
    result = dict(executable=str(game), pid=game_process.pid, adapter_name=adapter_name[1], wddm_adapter=peak[4],
                  resolution=actual_size[1], setup=setup, result=score, duration_seconds=finish-start,
                  samples=len(samples), target_sample_interval_seconds=interval, maximum_sample_gap_seconds=max(gaps),
                  peak_game_dedicated_bytes=peak[1], seconds_from_kickoff_at_peak=peak[0]-start,
                  game_shared_bytes_at_game_peak=peak[2], adapter_dedicated_bytes_at_game_peak=peak[3],
                  peak_adapter_dedicated_bytes=max(r[3] for r in samples),
                  max_robots=max(int(f["robots"]) for f in frames), max_projectiles=max(int(f["projectiles"]) for f in frames))
    (folder / "result.json").write_text(json.dumps(result, indent=2), encoding="utf-8")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("executable", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--reinforced", action="store_true")
    arguments = parser.parse_args()
    measure(arguments.executable.resolve(strict=True), arguments.output.resolve(), arguments.reinforced)
