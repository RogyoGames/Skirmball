"""Compare live movement traces through each game's own Windows sport drawing runtime."""
import argparse
import ctypes
import json
from itertools import groupby
from math import hypot
import os
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

SIDE = 173
DENSITY = 52
CHANNELS = (1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 14, 20, 28)
ROOT = Path(__file__).resolve().parents[3]
CLIP_NAMES = {
    "stride": "Marche, course et demi-tour",
    "strafe": "Déplacement en visée",
    "dash": "Trois dashs enchaînés",
    "cover": "Déplacement à couvert",
    "reverse_cover": "Couverture en sens inverse",
}


def read_trace(path: Path) -> list[tuple[str, int, list[float]]]:
    result = []
    for line in path.read_text().splitlines():
        clip, tick, *values = line.split()
        if len(values) != 42:
            raise ValueError(f"{path}: missing pose channels at {clip} {tick}")
        result.append((clip, int(tick), [float(v) for v in values]))
    return result


class SportDrawing:
    def __init__(self, directory: Path, source: Path, side: int = SIDE):
        self.side = side
        self.search_path = os.add_dll_directory(str(directory))
        self.skia = ctypes.CDLL(str(directory / "libSkiaSharp.dll"))
        self.library = ctypes.CDLL(str(directory / "ChallengerDrawing.dll"))
        pointer = ctypes.c_void_p
        floats = ctypes.POINTER(ctypes.c_float)
        self.library.IlsCreate.argtypes = [ctypes.c_char_p, ctypes.c_int, ctypes.c_float]
        self.library.IlsCreate.restype = pointer
        self.library.IlsSubmit.argtypes = [pointer, floats, ctypes.c_int, pointer, ctypes.c_float]
        self.library.IlsTake.argtypes = [pointer, floats]
        self.library.IlsTake.restype = pointer
        self.library.IlsDestroy.argtypes = [pointer]
        self.program = source.read_bytes()
        self.actor = None

    def start_clip(self) -> None:
        self.finish_clip()
        self.actor = self.library.IlsCreate(self.program, self.side, DENSITY)
        if not self.actor:
            raise RuntimeError("Could not initialise the procedural sport rig")

    def finish_clip(self) -> None:
        if self.actor:
            self.library.IlsDestroy(self.actor)
            self.actor = None

    def frame(self, now: float, pose: list[float]) -> np.ndarray:
        state = (ctypes.c_float * 32)()
        state[0], state[17], state[27] = now, 2, 3
        for channel, value in zip(CHANNELS, pose, strict=True):
            state[channel] = value
        return self.paint(state)

    def draw(self, state: ctypes.Array[ctypes.c_float]) -> tuple[int, tuple[float, ...]]:
        sockets = (ctypes.c_float * 9)()
        self.library.IlsSubmit(self.actor, state, 1, None, 1)
        pixels = self.library.IlsTake(self.actor, sockets)
        if not pixels or sockets[7] != state[0]:
            raise RuntimeError(f"No matching drawing at {state[0]}s")
        return pixels, tuple(sockets)

    def paint(self, state: ctypes.Array[ctypes.c_float]) -> np.ndarray:
        pixels, _ = self.draw(state)
        data = ctypes.string_at(pixels, self.side * self.side * 4)
        return np.frombuffer(data, np.uint8).reshape((self.side, self.side, 4))[::-1]


def panel(pixels: np.ndarray, pose: list[float], name: str) -> Image.Image:
    view = Image.new("RGB", (192, 155), (49, 102, 102))
    pen = ImageDraw.Draw(view)
    for x in range(round(96 - pose[0] * DENSITY) % DENSITY, 192, DENSITY):
        pen.line((x, 0, x, 155), fill=(61, 119, 119))
    for y in range(round(78 + pose[1] * DENSITY) % DENSITY, 155, DENSITY):
        pen.line((0, y, 192, y), fill=(61, 119, 119))
    sprite = Image.fromarray(pixels)
    view.paste(sprite, (96-SIDE//2, 78-SIDE//2), sprite.getchannel("A"))
    pen.text((6, 5), name, fill="white")
    return view


def compare(reference: Path, evidence: Path, player: str) -> None:
    inputs = [read_trace(evidence / f"{engine}-movement.txt") for engine in ("unity", "unreal")]
    pairs = zip(*inputs, strict=True)
    unity = SportDrawing(reference / "builds/game" / player / "Skirmball_Data/Plugins/x86_64",
                        reference / "unity/Assets/Resources/Skirmball/Challenger.txt")
    unreal = SportDrawing(ROOT / "unreal/ThirdParty/ChallengerDrawing/Win64",
                         ROOT / "unreal/Content/StadiumMedia/Challenger.txt")
    frames: list[Image.Image] = []
    report = {}
    try:
        for clip, rows in groupby(pairs, key=lambda pair: pair[0][0]):
            unity.start_clip()
            unreal.start_clip()
            count = identical = changed_total = union_total = 0
            min_iou, max_root = 1.0, 0.0
            max_changed = 0
            discrete_changes = 0
            for (name, tick, first), (other, second_tick, second) in rows:
                if (name, tick) != (other, second_tick):
                    raise ValueError("Mismatched command sequence")
                for half in range(2):
                    index = 16 + half * len(CHANNELS)
                    a, b = [v[index:index+len(CHANNELS)] for v in (first, second)]
                    max_root = max(max_root, hypot(a[0]-b[0], a[1]-b[1]))
                    discrete_changes += int(a[8:12] != b[8:12])
                    now = ((tick-1)*2 + half + 1)/120
                    left, right = unity.frame(now,a), unreal.frame(now,b)
                    am, bm = left[:,:,3] > 0, right[:,:,3] > 0
                    union = np.count_nonzero(am | bm)
                    if not union:
                        raise ValueError("Empty foreground")
                    different = int(np.count_nonzero(np.any(left != right, axis=2) & (am | bm)))
                    identical += int(different == 0)
                    max_changed = max(max_changed, different)
                    changed_total += different
                    union_total += union
                    min_iou = min(min_iou, float(np.count_nonzero(am & bm)/union))
                    if count % 4 == 0:
                        view = Image.new("RGB", (385,177), (22,39,42))
                        view.paste(panel(left,a,"Unity"), (0,0))
                        view.paste(panel(right,b,"Unreal"), (193,0))
                        ImageDraw.Draw(view).text((7,159), f"{CLIP_NAMES[name]}   {now:.2f} s", fill="white")
                        frames.append(view)
                    count += 1
            report[clip] = dict(frames=count, pixel_identical=identical, max_root_m=max_root,
                                discrete_pose_differences=discrete_changes, minimum_silhouette_iou=min_iou,
                                max_changed_pixels=max_changed, changed_foreground_fraction=changed_total/union_total)
    finally:
        unity.finish_clip()
        unreal.finish_clip()
    (evidence / "movement-drawing-results.json").write_text(json.dumps(report,indent=2))
    frames[0].save(evidence / "movement-comparison.webp", save_all=True, append_images=frames[1:],
                   lossless=True, method=2, duration=[33,33,34]*(len(frames)//3)+[33]*(len(frames)%3), loop=0)
    print(json.dumps(report,indent=2))
    if any(v["max_root_m"] > .0001 or v["discrete_pose_differences"] or
           v["minimum_silhouette_iou"] < .99 for v in report.values()):
        raise SystemExit("Movement regression")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, default=ROOT / "local/validation")
    parser.add_argument("--player", default="skirmball-result-team-colours", help="Directory under the reference project’s builds/game")
    args = parser.parse_args()
    compare(args.reference.resolve(), args.evidence.resolve(), args.player)
