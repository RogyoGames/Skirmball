"""Summarize real presentation intervals for a standalone Unity benchmark."""
import argparse
import csv
from pathlib import Path
from statistics import mean


def quantile(values: list[float], percentile: float) -> float:
    return sorted(values)[int((len(values)-1)*percentile)]


def summarize(path: Path) -> dict[str,object]:
    with path.open(encoding="utf-8-sig") as file:
        rows=[row for row in csv.DictReader(file) if float(row["wave_s"])>=2]
    frame=[float(row["frame_ms"]) for row in rows]
    main=[float(row["cpu_main_ms"]) for row in rows if float(row["cpu_main_ms"])>0]
    gpu=[float(row["gpu_ms"]) for row in rows if float(row["gpu_ms"])>0]
    return dict(run=path.stem,frames=len(frame),seconds=round(sum(frame)/1000,3),
                peak_live=max(int(row["alive"]) for row in rows),fps=round(1000/mean(frame),3),
                frame_p50_ms=round(quantile(frame,.5),3),frame_p95_ms=round(quantile(frame,.95),3),
                frame_p99_ms=round(quantile(frame,.99),3),slowest_ms=max(frame),above_16_67=sum(t>1000/60 for t in frame),
                cpu_p99_ms=round(quantile(main,.99),3),gpu_p99_ms=round(quantile(gpu,.99),3))


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output",type=Path)
    parser.add_argument("source",type=Path,nargs="+")
    args=parser.parse_args()
    measurements=[summarize(path) for path in args.source]
    with args.output.open("w",encoding="utf-8",newline="") as output:
        writer=csv.DictWriter(output,fieldnames=list(measurements[0]))
        writer.writeheader()
        writer.writerows(measurements)
    for row in measurements:
        print(row)
