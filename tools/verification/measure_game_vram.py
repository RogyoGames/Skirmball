"""Measure WDDM dedicated memory for a complete local Windows exhibition on the game's adapter."""
import argparse
import csv
import json
import re
import subprocess
import sys
import time
from datetime import datetime, timezone
from importlib import import_module
from pathlib import Path

from windows_test_client import test_client

# pywin32 distributes this Windows performance-counter provider as a native extension.
win32pdh = import_module("win32pdh")


def event(log: str, marker: str, *, last: bool = False) -> tuple[float, str]:
    lines = log.splitlines()
    line = next(line for line in (reversed(lines) if last else iter(lines)) if marker in line)
    stamp = line[1:line.index("]")]
    instant = datetime.strptime(stamp, "%Y.%m.%d-%H.%M.%S:%f").replace(tzinfo=timezone.utc)
    return instant.timestamp(), line.split(marker, 1)[1].strip()


def measure(game: Path, folder: Path, reinforced: bool, capture_goal: bool = False) -> None:
    folder.mkdir(parents=True, exist_ok=False)
    game = test_client(game)
    log = folder / "game.log"
    interval = .1
    url = "/Engine/Maps/Entry?TeamSize=4" + ("?Reinforced" if reinforced else "")
    args = [str(game), url, "-MULTIHOME=127.0.0.1", "-windowed", "-ResX=1920", "-ResY=1080", "-ForceRes", "-WinX=160", "-WinY=75",
            "-NoSplash", "-SkirmballExhibitionReview", "-SkirmballMeasureRound", "-SkirmballDisplaySeconds=900", "-SkirmballDisplayWarmup=20",
            "-SkirmballDisplayProbe=" + str(folder / "frames"), "-abslog=" + str(log)]
    if capture_goal:
        args.append(f"-SkirmballGoalReview={folder}")
    query = win32pdh.OpenQuery()
    rows: list[tuple[float, int, int, int, str]] = []
    try:
        # One PDH collection samples all three byte counters on the same host clock.
        dedicated, shared, total = [win32pdh.AddEnglishCounter(query, path) for path in
                                    (r"\GPU Process Memory(*)\Dedicated Usage", r"\GPU Process Memory(*)\Shared Usage",
                                     r"\GPU Adapter Memory(*)\Dedicated Usage")]
        win32pdh.CollectQueryData(query)
        with subprocess.Popen(args, cwd=game.parent) as game_process:
            keeper = subprocess.Popen([sys.executable, "-B", str(Path(__file__).with_name("focus_gamepad_window.py")),
                                       str(game_process.pid), "--hold"], creationflags=subprocess.CREATE_NO_WINDOW)
            prefix = f"pid_{game_process.pid}_"
            deadline = time.monotonic() + 935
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
                if keeper.poll() is None:
                    keeper.terminate()
                keeper.wait(timeout=10)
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
    report(game, folder, reinforced, game_process.pid, rows, interval)
    if capture_goal and not all((folder / name).is_file() for name in ("net.png", "net.view", "kickoff.png", "kickoff.view")):
        raise RuntimeError("The goal sequence did not produce both viewport captures and their match timestamps")


def report(game: Path, folder: Path, reinforced: bool, pid: int | None, rows: list[tuple[float, int, int, int, str]], interval: float) -> None:
    game_log = (folder / "game.log").read_text(encoding="utf-8-sig", errors="replace")
    with (folder / "frames.csv").open(newline="") as stream:
        frames = list(csv.DictReader(stream))
    if not frames or any(row.get("foreground") != "1" for row in frames):
        raise ValueError("The viewport trace did not keep the game foreground")
    start, setup = event(game_log, "Skirmball local kickoff")
    if "Skirmball local full time" in game_log:
        finish, score = event(game_log, "Skirmball local full time")
    else:
        # The display probe exits on the finished frame. The results panel logs the score 168 ticks later.
        # Both supported builds allow at least 300 s of tracing. An earlier stop demands the full-time flag.
        trace_start, _ = event(game_log, "Skirmball display trace started", last=True)
        trace_seconds = sum(float(frame["game_frame_ms"]) for frame in frames) / 1000
        limit = re.search(r"-SkirmballDisplaySeconds=(\d+)", game_log)
        if not frames or not limit or int(limit[1]) < 300 or trace_seconds >= int(limit[1]) - 1 or "-SkirmballMeasureRound" not in game_log:
            raise ValueError("The capture does not establish a final whistle before the probe timeout")
        finish = trace_start + trace_seconds
        score = f"finished at referee tick {frames[-1]['referee_tick']}"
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
    actual_size = re.search(r"Skirmball display probe (\d+x\d+)", game_log)
    if actual_size is None or actual_size[1] != "1920x1080":
        raise ValueError("Missing or unexpected gameplay viewport resolution")
    adapter_number = re.search(r"Chosen D3D12 Adapter Id = (\d+)", game_log)
    if adapter_number is None:
        raise ValueError("No renderer adapter identity")
    adapter_name = re.search(r"Found D3D12 adapter " + adapter_number[1] + r": (.*?) \(VendorId", game_log)
    if adapter_name is None:
        raise ValueError("Unknown renderer adapter")
    result = dict(executable=str(game), pid=pid, adapter_name=adapter_name[1], wddm_adapter=peak[4],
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
    parser.add_argument("--capture-goal", action="store_true", help="Save the first goal impact and restart from the actual game viewport")
    arguments = parser.parse_args()
    measure(arguments.executable.resolve(strict=True), arguments.output.resolve(), arguments.reinforced, arguments.capture_goal)
