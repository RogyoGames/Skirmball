"""Compare the packaged immediate and remote Challenger rasters at identical game times."""
import ctypes as c
import math
import os
from pathlib import Path
import time

ROOT = Path(__file__).resolve().parents[3]
SIDE = 173
Channels = c.c_float * 32
Sockets = c.c_float * 9
FloatPtr = c.POINTER(c.c_float)


def bind(directory: Path) -> c.CDLL:
    with os.add_dll_directory(str(directory)):
        api = c.CDLL(str(directory / "ChallengerDrawing.dll"))
    api.IlsCreate.argtypes = [c.c_char_p, c.c_int, c.c_float]
    api.IlsCreate.restype = c.c_void_p
    api.IlsDestroy.argtypes = [c.c_void_p]
    api.IlsSubmit.argtypes = [c.c_void_p, FloatPtr, c.c_int, FloatPtr, c.c_float]
    api.IlsTake.argtypes = [c.c_void_p, FloatPtr]
    api.IlsTake.restype = c.c_void_p
    api.SkirmballSchedulePoses.argtypes = [c.c_void_p, FloatPtr, c.c_int, c.c_float, c.c_int]
    api.SkirmballTakePose.argtypes = [c.c_void_p, c.c_float, FloatPtr, c.POINTER(c.c_void_p),
                                    FloatPtr, c.POINTER(c.c_int)]
    return api


def state(i: int) -> list[float]:
    t = i / 180
    yaw = min(3.0, max(0.0, (i - 26) * .04))
    v = [0.0] * 32
    v[0:9] = [10+t, 3*t, t*t, math.cos(yaw), math.sin(yaw),
              math.cos(yaw), math.sin(yaw), math.cos(yaw), math.sin(yaw)]
    v[11] = float(35 <= i < 53)
    v[28] = (i-35)/180 if v[11] else 0
    v[15] = float(56 <= i < 129)
    v[16] = 3 if i >= 65 else 0
    v[17] = (i-129)/180 if i >= 65 else 2
    v[18:20] = [math.cos(yaw), math.sin(yaw)]
    v[21] = float(56 <= i < 65)
    v[22] = min(1.0, max(0.0, (i-65)/64))
    v[27] = 3
    return v


def compare(directory: Path, side: int = 424) -> None:
    api = bind(directory)
    source = (ROOT / "unreal/Content/StadiumMedia/Challenger.txt").read_bytes()
    local, remote = (api.IlsCreate(source, side, 52) for _ in range(2))
    if not local or not remote:
        raise RuntimeError("The authored Challenger could not load")
    def take(deadline: float):
        pts, holding, addr, sockets = c.c_float(), c.c_int(), c.c_void_p(), Sockets()
        status = api.SkirmballTakePose(remote, deadline, sockets, c.byref(addr), c.byref(pts), c.byref(holding))
        assert status >= 0
        return addr.value, list(sockets), pts.value, holding.value

    distinct = set()
    try:
        # A reversal resets both contexts through a second round, including queued future images.
        for offset in (0, 0):
            for start in range(offset, 160, 8):
                poses = [Channels(*state(i)) for i in range(start, start+8)]
                batch = (c.c_float * (len(poses)*32))(*(x for pose in poses for x in pose))
                before = poses[0][0]-.001
                api.SkirmballSchedulePoses(remote, batch, len(poses), before, int(start == 0))
                timeout = time.monotonic() + 4
                while True:
                    ptr, _, latest, _ = take(before)
                    assert not ptr, "A future raster escaped before its timestamp"
                    if latest >= poses[-1][0]:
                        break
                    if time.monotonic() > timeout:
                        raise TimeoutError("The scheduled batch did not finish")
                    time.sleep(.001)
                for pose in poses:
                    api.IlsSubmit(local, pose, 1, None, 1.)
                    expected_sockets = Sockets()
                    expected = api.IlsTake(local, expected_sockets)
                    ptr, sockets, _, holding = take(pose[0])
                    assert ptr and expected and sockets == list(expected_sockets)
                    assert sockets[7] == pose[0] and holding == int(pose[15])
                    pixels = c.string_at(ptr, side*side*4)
                    assert pixels == c.string_at(expected, side*side*4), f"Raster differs at {pose[0]}"
                    distinct.add(hash(pixels))
            # Leave a completed future pose queued. It must not survive the next restart.
            future = Channels(*state(162))
            api.SkirmballSchedulePoses(remote, future, 1, poses[-1][0], 0)
        immediate = Channels(*state(14))
        api.IlsSubmit(remote, immediate, 1, None, 1.)
        sockets = Sockets()
        assert api.IlsTake(remote, sockets) and sockets[7] == immediate[0]
        assert len(distinct) >= 75, "The fixture must exercise visibly changing art"
        print(f"320 scheduled poses match immediate RGBA and sockets. {len(distinct)} distinct images.")

        # Fill the published-image ring, then queue one further pose without advancing playback.
        # Consuming one image must let that pending pose finish without another submission.
        full = [Channels(*state(i)) for i in range(24)]
        before = full[0][0] - .1
        batch = (c.c_float * (32 * len(full)))(*(v for pose in full for v in pose))
        api.SkirmballSchedulePoses(remote, batch, len(full), before, 1)
        timeout = time.monotonic() + 4
        while take(before)[2] < full[-1][0]:
            if time.monotonic() > timeout:
                raise TimeoutError("The published-image ring did not fill")
            time.sleep(.001)
        following = Channels(*state(len(full)))
        api.SkirmballSchedulePoses(remote, following, 1, before, 0)
        first_pixels, first_sockets, _, _ = take(full[0][0])
        assert first_pixels and first_sockets[7] == full[0][0]
        timeout = time.monotonic() + 4
        while take(full[0][0])[2] < following[0]:
            if time.monotonic() > timeout:
                raise TimeoutError("Freeing one published image did not resume the raster worker")
            time.sleep(.001)
        last_pixels, last_sockets, _, _ = take(following[0])
        assert last_pixels and last_sockets[7] == following[0]
    finally:
        api.IlsDestroy(local)
        api.IlsDestroy(remote)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dll-dir", type=Path, default=ROOT / "unreal/ThirdParty/ChallengerDrawing/Win64")
    parser.add_argument("--side", type=int, choices=(173, 424), default=424)
    args = parser.parse_args()
    compare(args.dll_dir.resolve(), args.side)
