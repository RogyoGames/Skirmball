"""Measure the 424-texel raster worker using poses actually consumed during a match."""
import argparse
import ctypes
import json
from pathlib import Path
import struct
import time

from compare_drawings import SportDrawing


def measure(library: Path, program: Path, trace: Path, count: int, workload: str = "painted") -> dict:
    record = struct.Struct("<32f")
    stream = trace.read_bytes()
    if len(stream) % record.size or count <= 0 or len(stream) // record.size < count:
        raise ValueError(f"Expected {count} complete input records in {trace}")
    channels = ctypes.c_float * 32
    inputs = [channels(*pose) for pose in record.iter_unpack(stream[:count * record.size])]
    actor = SportDrawing(library.resolve(), program, 424)
    # Both controls keep the same native worker, surface clear, publication and Python call.
    if workload == "geometry-only":
        functions = ("putInk", "putRigContour", "putTaperedLinks", "paintAffine", "putFoldedContour")
        stubs = "".join(f"globalThis.{name} = function() {{}};\n" for name in functions)
        actor.program = stubs.encode() + actor.program
    elif workload == "clear-only":
        actor.program += (b"\n{ const state = new Float32Array(drawingState);"
                          b" globalThis.drawChallenger = function() { beginInk(0, 0); state[39] = state[0]; }; }")
    actor.library.IlsSetVisible.argtypes = [ctypes.c_void_p, ctypes.c_int]
    actor.library.IlsSetVisible.restype = None
    samples: list[float] = []
    actor.start_clip()
    try:
        # Match the priority of a Challenger visible on the court.
        actor.library.IlsSetVisible(actor.actor, 1)
        cpu = time.process_time()
        wall = time.perf_counter()
        for pose in inputs:
            before = time.perf_counter()
            actor.draw(pose)
            samples.append(1000 * (time.perf_counter() - before))
        elapsed = time.perf_counter() - wall
        cpu = time.process_time() - cpu
    finally:
        actor.finish_clip()
    samples.sort()
    return {"workload": workload, "library": str(library), "trace": trace.name, "poses": count,
            "cpuSeconds": cpu, "wallSeconds": elapsed, "p99Ms": samples[int((count-1)*.99)]}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("program", type=Path)
    parser.add_argument("trace", type=Path)
    parser.add_argument("libraries", type=Path, nargs="+", help="Run in the supplied order")
    parser.add_argument("--count", type=int, default=1600)
    parser.add_argument("--workload", choices=("painted", "geometry-only", "clear-only"), default="painted")
    args = parser.parse_args()
    for candidate in args.libraries:
        print(json.dumps(measure(candidate, args.program, args.trace, args.count, args.workload)), flush=True)
