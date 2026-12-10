"""Measure one running Linux referee, including engine, simulation and transport threads."""
import argparse
import json
import os
from pathlib import Path
import sys
import time


def sample(pid: int) -> tuple[float, int, int]:
    record = (Path("/proc") / str(pid) / "stat").read_text()
    fields = record[record.rindex(")") + 2:].split()
    # /proc stat starts with PID and comm. utime, stime, starttime and rss are fields 14, 15, 22 and 24.
    return ((int(fields[11])+int(fields[12]))/os.sysconf("SC_CLK_TCK"),
            int(fields[19]), int(fields[21])*os.sysconf("SC_PAGE_SIZE"))


def record(pid: int, expected: Path, duration: float) -> None:
    exe = (Path("/proc") / str(pid) / "exe").resolve(strict=True)
    if exe != expected.resolve(strict=True):
        raise RuntimeError(f"Expected {expected}, found {exe}")
    first, identity, rss = sample(pid)
    start = time.monotonic()
    time.sleep(duration)
    last, end_identity, end_rss = sample(pid)
    wall = time.monotonic()-start
    if identity != end_identity:
        raise RuntimeError("The sampled process changed")
    print(json.dumps(dict(process_cpu_seconds=last-first, elapsed_seconds=wall,
                          mean_cpu_cores=(last-first)/wall, rss_bytes_start=rss, rss_bytes_end=end_rss,
                          jiffies_per_second=os.sysconf("SC_CLK_TCK"))))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("pid", type=int)
    parser.add_argument("executable", type=Path)
    parser.add_argument("--seconds", type=float, default=5.0)
    parser.add_argument("--wait-stdin", action="store_true", help="Arm before the game starts and sample on a start line")
    options = parser.parse_args()
    if not 1 <= options.seconds <= 600:
        parser.error("--seconds must fall between 1 and 600")
    if options.wait_stdin and sys.stdin.readline().strip() != "start":
        sys.exit(0)
    record(options.pid, options.executable, options.seconds)
