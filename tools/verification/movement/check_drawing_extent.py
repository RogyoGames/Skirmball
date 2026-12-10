"""Verify partial native readback against every texel and socket of the original full-size readback."""
import argparse
import ctypes
from pathlib import Path

import numpy as np

from compare_drawings import SportDrawing


def check(previous: Path, candidate: Path, program: Path) -> None:
    full = SportDrawing(previous, program, 424)
    compact = SportDrawing(candidate, program, 424)
    compact.library.SkirmballReadExtent.argtypes = [ctypes.c_void_p]
    compact.library.SkirmballReadExtent.restype = ctypes.c_int
    channels = ctypes.c_float * 32
    changes = 0
    extents = set()
    prior = 0
    try:
        for actor in (full, compact):
            actor.start_clip()
        for step in range(240):
            pose = channels()
            pose[0] = step / 120
            pose[1] = (step % 60) * .06
            pose[3], pose[5], pose[7] = .8, 1, 1
            pose[9], pose[10] = (step // 24) % 10, (step // 60) % 2
            pose[13], pose[17], pose[25], pose[27] = 2, 2, 1, 3
            if step % 60 < 10:
                pose[15], pose[17], pose[21] = 1, (step % 60) / 120, 1
                pose[29], pose[30] = pose[1] + 3.2, -1.3
            expected, expected_sockets = full.draw(pose)
            actual, actual_sockets = compact.draw(pose)
            raw = ctypes.string_at(actual, 424 * 424 * 4)
            if raw != ctypes.string_at(expected, len(raw)) or actual_sockets != expected_sockets:
                raise ValueError(f"Different texels or sockets at frame {step}")
            extent = compact.library.SkirmballReadExtent(compact.actor)
            if extent not in (192, 424):
                raise ValueError(f"Unexpected occupied extent {extent}")
            alpha = np.frombuffer(raw, np.uint8).reshape((424, 424, 4))[:, :, 3]
            y, x = np.nonzero(alpha)
            if not len(y):
                raise ValueError("Empty Challenger texture")
            margin = (424 - extent) // 2
            if min(y.min(), x.min()) < margin or max(y.max(), x.max()) >= 424 - margin:
                raise ValueError(f"Opaque pixels outside the claimed extent on frame {step}")
            extents.add(extent)
            changes += int(prior != 0 and prior != extent)
            prior = extent
    finally:
        full.finish_clip()
        compact.finish_clip()
    if extents != {192, 424} or changes < 4:
        raise ValueError(f"Insufficient transitions between surfaces: {extents}, {changes}")
    print(f"240 complete RGBA textures and sockets matched, including {changes} extent changes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original_library", type=Path)
    parser.add_argument("candidate_library", type=Path)
    parser.add_argument("program", type=Path)
    args = parser.parse_args()
    check(args.original_library.resolve(), args.candidate_library.resolve(), args.program.resolve())
