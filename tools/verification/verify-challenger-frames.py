"""Exercise the shipped Windows drawing ABI with the approved sport rig."""
import argparse
import ctypes
import os
from time import monotonic, sleep
from hashlib import blake2b
from pathlib import Path

from PIL import Image


ROOT = Path(__file__).resolve().parents[2]
SIDE = 212


def load_worker(library: Path | None = None) -> ctypes.CDLL:
    runtime = ROOT / "unreal/ThirdParty/ChallengerDrawing/Win64"
    with os.add_dll_directory(str(runtime)):
        worker = ctypes.CDLL(str(library.resolve() if library else runtime / "ChallengerDrawing.dll"))
    pointer = ctypes.c_void_p
    floats = ctypes.POINTER(ctypes.c_float)
    worker.IlsCreate.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_float]
    worker.IlsCreate.restype = pointer
    worker.IlsSubmit.argtypes = [pointer, floats, ctypes.c_int, pointer, ctypes.c_float]
    worker.IlsExchange.argtypes = [pointer, floats, pointer, ctypes.c_float, floats, ctypes.POINTER(pointer)]
    worker.IlsExchange.restype = ctypes.c_int
    worker.IlsTake.argtypes = [pointer, floats]
    worker.IlsTake.restype = pointer
    worker.IlsError.argtypes = [pointer]
    worker.IlsError.restype = ctypes.c_char_p
    worker.IlsDestroy.argtypes = [pointer]
    return worker


def exchange_frame(worker: ctypes.CDLL, actor: int, state: ctypes.Array[ctypes.c_float],
                   sockets: ctypes.Array[ctypes.c_float]) -> int:
    pixels = ctypes.c_void_p()
    accepted = False
    deadline = monotonic() + 2
    while monotonic() < deadline:
        status = worker.IlsExchange(actor, None if accepted else state, None, 1, sockets, ctypes.byref(pixels))
        if status < 0:
            raise RuntimeError(worker.IlsError(actor))
        accepted |= bool(status & 2)
        if pixels.value and sockets[7] == state[0]:
            return pixels.value
        sleep(0.0001)
    raise RuntimeError(f"No completed drawing for simulation time {state[0]}")


def draw_team(worker: ctypes.CDLL, program: bytes, team: int, exchange: bool = False) -> list[bytes]:
    actor = worker.IlsCreate(program, SIDE, 64)
    if not actor:
        raise RuntimeError("Could not initialise the Challenger drawing worker")
    state = (ctypes.c_float * 32)()
    sockets = (ctypes.c_float * 9)()
    samples: list[bytes] = []
    try:
        for equipment in range(10):
            for gesture in range(5):
                fingerprints: set[bytes] = set()
                for frame in range(10):
                    state[0] = (100 * equipment + 10 * gesture + frame) / 120
                    for channel in range(3, 9):
                        state[channel] = 0.71
                    state[9], state[10] = equipment, team
                    state[15], state[16] = float(frame <= 4), gesture
                    state[17] = (frame - 4) * .03 if gesture else frame * .018
                    state[18], state[19] = float(frame % 2), 1 if frame % 2 == 0 else -1
                    state[21], state[22] = float(frame % 2), .67
                    state[27] = .05 if frame % 2 else 3
                    state[29], state[30] = -.5, .21
                    if exchange:
                        pixels = exchange_frame(worker, actor, state, sockets)
                    else:
                        worker.IlsSubmit(actor, state, 1, None, 1)
                        pixels = worker.IlsTake(actor, sockets)
                    if not pixels:
                        raise RuntimeError((team, equipment, gesture, frame, worker.IlsError(actor)))
                    image_bytes = ctypes.string_at(pixels, SIDE * SIDE * 4)
                    bounds = Image.frombytes("RGBA", (SIDE, SIDE), image_bytes).getbbox()
                    if bounds is None or min(bounds[:2]) <= 0 or max(bounds[2:]) >= SIDE:
                        raise RuntimeError(("Empty or clipped drawing", team, equipment, gesture, frame, bounds))
                    fingerprint = blake2b(image_bytes, digest_size=12).digest()
                    fingerprints.add(fingerprint)
                    samples.append(fingerprint)
                if len(fingerprints) < 3:
                    raise RuntimeError(("Static sequence", team, equipment, gesture))
    finally:
        worker.IlsDestroy(actor)
    return samples


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, help="Compare every frame against a previous approved drawing bundle")
    parser.add_argument("--exchange", action="store_true", help="Compare the nonblocking live exchange against every synchronous drawing")
    parser.add_argument("--library", type=Path, help="Exercise a newly built worker before installing it in the game")
    options = parser.parse_args()
    drawing = (ROOT / "unreal/Content/StadiumMedia/Challenger.txt").read_bytes()
    native = load_worker(options.library)
    aqua = draw_team(native, drawing, 0)
    coral = draw_team(native, drawing, 1)
    if any(first == second for first, second in zip(aqua, coral)):
        raise RuntimeError("Team uniforms produced identical drawings")
    if options.exchange:
        for team, current in enumerate((aqua, coral)):
            if draw_team(native, drawing, team, exchange=True) != current:
                raise RuntimeError(f"Asynchronous drawings differ for team {team}")
        print("PASS 1,000 nonblocking exchanges are pixel-identical")
    if options.reference:
        previous = options.reference.read_bytes()
        for team, current in enumerate((aqua, coral)):
            expected = draw_team(native, previous, team)
            differences = [i for i, (actual, old) in enumerate(zip(current, expected, strict=True)) if actual != old]
            if differences:
                raise RuntimeError(f"Team {team} differs on {len(differences)} frames, first indices {differences[:12]}")
        print("PASS all 1,000 reference drawings are pixel-identical")
    print("PASS 1,000 animated frames, 100 equipment/gesture/team combinations, both uniforms and canvas bounds")
