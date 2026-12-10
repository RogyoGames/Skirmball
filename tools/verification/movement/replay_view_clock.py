"""Compare remote playout reserves on the same captured per-frame packet availability."""
import csv
import json
from pathlib import Path
from statistics import median
import sys


def replay(rows: list[dict[str, str]], ceiling: float, half_life: float | None, extra_gait: float) -> dict:
    first = rows[0]
    latest = float(first["latest_tick"])
    play = float(first["view_tick"])
    motion = float(first["motion_tick"])
    last_arrival = wall = 0.0
    spacing, margin = 1.0, max(0.0, latest-play-2.0)
    holds: list[float] = []
    reserve: list[float] = []
    stall = stalls_total = 0.0
    for row in rows[1:]:
        dt = float(row["game_frame_ms"]) / 1000
        wall += dt
        tick = float(row["latest_tick"])
        if tick > latest:
            interval = wall-last_arrival
            if tick-latest > 30 or interval > .5:
                # The actual renderer flushes history over this bound. Restart at its recorded state.
                play, motion = float(row["view_tick"]), float(row["motion_tick"])
                margin, spacing = 0.0, 1.0
            else:
                spacing += ((tick-latest)-spacing)*.06
                decay = .98 if half_life is None else 2 ** (-interval / half_life)
                margin = max(margin*decay, interval*60-spacing)
            last_arrival = wall
            latest = tick
        target = min(ceiling, max(2.0, spacing+margin+.75+min(2.0, margin*.45)))
        advance = dt*60*min(1.15, max(.85, 1+(latest-play-target)*.045))
        old_play, old_motion = play, motion
        play = min(play+advance, latest)
        if old_play+advance >= latest:
            horizon = 6 + min(extra_gait, max(0.0, target-5.0)*2)
            motion = min(latest+horizon, max(play, motion+advance))
        else:
            lead = max(0.0, motion-old_play)
            motion = play+max(0.0, lead-(play-old_play)*.4)
        if wall < 3:  # Initial reserve is only partially observed.
            continue
        reserve.append((latest-play)*1000/60)
        if abs(motion-old_motion) < 1e-8:
            stall += dt*1000
            stalls_total += dt*1000
        elif stall:
            holds.append(stall)
            stall = 0.0
    holds.append(stall)
    return {"ceilingTicks":ceiling, "marginHalfLifeS":half_life, "extraGaitTicks":extra_gait, "medianReserveMs":round(median(reserve),1),
            "worstMotionClockHoldMs":round(max(holds),1), "totalMotionClockHoldMs":round(stalls_total,1),
            "holdsOver35Ms":sum(value > 35 for value in holds)}


if __name__ == "__main__":
    for argument in sys.argv[1:]:
        path = Path(argument)
        with path.open(encoding="utf-8-sig", newline="") as stream:
            trace = [row for row in csv.DictReader(stream) if float(row["view_tick"]) >= 0]
        print(json.dumps({"trace":str(path), "models":[replay(trace, *configuration)
              for configuration in [(11,None,0),(11,None,9),(11,None,12),(15,1.5,12),(18,1.5,12)]]}))
