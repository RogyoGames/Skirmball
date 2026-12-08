"""Audit pose holds, possession and engine cadence across an entire captured match."""
import csv
from itertools import groupby
import json
import re
from math import floor, hypot
from pathlib import Path
import sys


def percentile(values: list[float], fraction: float) -> float | None:
    if not values:
        return None
    ranked = sorted(values)
    return round(ranked[round((len(ranked) - 1) * fraction)], 3)


def inspect(folder: Path) -> dict:
    filename = folder / "display.csv"
    if not filename.exists():
        filename = folder / "orbit.csv"
    camera = folder / "camera.json"
    first, last = 0, 2**63-1
    if camera.exists():
        recording = json.loads(camera.read_text())
        first, last = recording["first100ns"], recording["last100ns"]
    with filename.open(encoding="utf-8-sig", newline="") as stream:
        rows = [r for r in csv.DictReader(stream) if r["court_ready"] == "1"
                and first <= int(r["hud_time_100ns"]) <= last]
    assert len(rows) > 2
    def stamp(r: dict) -> int:
        return int(r["hud_time_100ns"])
    server = (folder / "server.log").read_text(encoding="utf-8-sig", errors="replace")
    def reference_states() -> dict:
        out = {}
        for line in server.splitlines():
            if "Skirmball view reference " in line:
                fields = line.split("Skirmball view reference ", 1)[1].split()
                out[int(fields[0])] = tuple(map(int, fields[2].split(",")))
        return out
    moving_holds, movement_rows, ages = [], 0, []
    for (seat, pose), samples in groupby(rows, key=lambda r: (int(r["remote_seat"]), float(r["uploaded_pose_s"]))):
        group = list(samples)
        if seat < 0 or pose < 0:
            continue
        movement_rows += len(group)
        ages.extend((float(r["motion_tick"])/60-pose)*1000 for r in group)
        a,b = group[0],group[-1]
        distance = hypot(float(b["remote_x"])-float(a["remote_x"]), float(b["remote_y"])-float(a["remote_y"]))
        if distance >= .10:
            moving_holds.append((stamp(b)-stamp(a))/10000)
    span = (stamp(rows[-1])-stamp(rows[0]))/1e7
    frames = [float(r["game_frame_ms"]) for r in rows]
    ref = reference_states()
    eligible, disagree, hand_disagree, hand_eligible = 0, 0, 0, 0
    worst_hand, consecutive = 0., None
    for r in rows:
        carrier = int(r["carrier"])
        state = ref.get(floor(float(r["view_tick"])))
        if state is not None:
            eligible += 1
            disagree += int((carrier,int(r["flight"]),int(r["charge"])) != state)
        if "visible_remote_mask" in r:
            visible = int(r["visible_remote_mask"])
            expected = (1 << carrier) & visible if carrier >= 0 else 0
            hand_eligible += int(bool(visible))
            wrong = int(r["carrying_remote_mask"]) != expected
            if wrong:
                hand_disagree += 1
                consecutive = stamp(r) if consecutive is None else consecutive
                worst_hand = max(worst_hand, (stamp(r)-consecutive)/10000)
            else:
                if consecutive is not None:
                    worst_hand = max(worst_hand, (stamp(r)-consecutive)/10000)
                consecutive = None
    def moving_samples(name: str) -> int:
        return sum(a[name+"_id"] == b[name+"_id"] and a[name+"_id"] != "0"
                   and (a[name+"_x"],a[name+"_y"]) != (b[name+"_x"],b[name+"_y"])
                   for a,b in zip(rows,rows[1:]))
    result = dict(source=folder.name, seconds=round(span,2), frames=len(rows), fps=round((len(rows)-1)/span,2),
                  engineP99ms=percentile(frames,.99), selectedPoseRows=movement_rows,
                  poseAgeP95ms=percentile(ages,.95), poseAgeP99ms=percentile(ages,.99), movingHolds33ms=sum(x>=33 for x in moving_holds),
                  movingHolds50ms=sum(x>=50 for x in moving_holds),
                  longestMovingHoldMs=round(max(moving_holds,default=0),2),
                  ballReferenceRows=eligible, ballPhaseMismatchRows=disagree)
    digests = re.compile(r"Skirmball snapshot tick=(\d+) digest=(\d+)")
    authority = dict(digests.findall(server))
    matched, mismatched = [], 0
    for log in sorted(folder.glob("client-*.log")):
        received = dict(digests.findall(log.read_text(encoding="utf-8-sig", errors="replace")))
        shared = received.keys() & authority.keys()
        errors = sum(received[t] != authority[t] for t in shared)
        matched.append(len(shared)-errors)
        mismatched += errors
    result.update(matchedSnapshotsPerDevice=matched, mismatchedSnapshots=mismatched)
    if "visible_remote_mask" in rows[0]:
        result.update(handVisibleRows=hand_eligible,handMismatchRows=hand_disagree,
                      longestHandMismatchMs=round(worst_hand,2), movingRobotIntervals=moving_samples("robot"),
                      movingProjectileIntervals=moving_samples("shot"))
    if camera.exists():
        with (folder/"camera.csv").open(newline="") as stream:
            times = [int(r["wgc_time_100ns"]) for r in csv.DictReader(stream)]
        gaps = [(b-a)/10000 for a,b in zip(times,times[1:])]
        result.update(cameraGaps50ms=sum(x>=50 for x in gaps), cameraMaxMs=round(max(gaps),2))
    return result


if __name__ == "__main__":
    print(json.dumps([inspect(Path(p)) for p in sys.argv[1:]], indent=2))
