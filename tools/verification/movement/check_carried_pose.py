"""Compare the foot contacts of a patient on stationary and moving stretchers."""
import argparse
import ctypes
from pathlib import Path

import numpy as np

from compare_drawings import SportDrawing


def check(library: Path, program: Path, team: int, step_seconds: float) -> int:
    still, moved, respawn = (SportDrawing(library, program, 424) for _ in range(3))
    channels = ctypes.c_float * 32
    checked = 0
    try:
        for actor in (still, moved, respawn):
            actor.start_clip()
        for step in range(round(1.7 / step_seconds)):
            now = step * step_seconds
            down = now >= .32
            carried = now >= .85
            pose = channels()
            pose[0], pose[1], pose[2] = now, min(now, .32) * 3, 5
            pose[3], pose[5], pose[7] = float(not down), 1, 1
            pose[9], pose[10], pose[13] = 0, team, -2 if carried else 2
            pose[17], pose[25], pose[26], pose[27] = 2, 1, now - .32 + .001 if down else 0, 3
            expected = still.paint(pose)
            if carried:
                # The two patients have the same pose. Only their world-space transport differs.
                distance = min(28., (now - .85) * 48.)
                pose[1] += distance
                pose[2] -= distance * .25
            actual = moved.paint(pose)
            if not np.array_equal(expected, actual):
                raise ValueError(f"The stretcher changed the body drawing at {now:.4f} s for team {team}")
            if carried:
                if actual[0, :, 3].any() or actual[-1, :, 3].any() or actual[:, 0, 3].any() or actual[:, -1, 3].any():
                    raise ValueError(f"The transported patient reached the edge at {now:.4f} s")
                checked += 1
        # The revived player plants both feet at the actual delivery point on the very first live pose.
        pose[0] += step_seconds
        pose[13], pose[26] = 2, 0
        if not np.array_equal(moved.paint(pose), respawn.paint(pose)):
            raise ValueError(f"Revival inherited the departure site's contacts for team {team}")
    finally:
        for actor in (still, moved, respawn):
            actor.finish_clip()
    return checked


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("library", type=Path)
    parser.add_argument("program", type=Path)
    args = parser.parse_args()
    count = sum(check(args.library.resolve(), args.program.resolve(), team, 1. / cadence)
                for team in (0, 1) for cadence in (30, 60, 120))
    print(f"{count} transported textures with identical foot contacts, six first-frame revivals")
