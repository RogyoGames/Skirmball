"""Check the procedural actor's orientation and footprint in packaged Unreal screenshots."""
import argparse
import hashlib
import json
from math import isqrt
import time
from pathlib import Path

import numpy as np
from PIL import Image


def sample_texture(texture: np.ndarray, u: np.ndarray, v: np.ndarray) -> np.ndarray:
    """Reconstruct the GPU's four-texel bilinear lookup at each screen pixel centre."""
    x = np.floor(u).astype(int)
    y = np.floor(v).astype(int)
    dx = (u - x)[:, :, None]
    dy = (v - y)[:, :, None]
    height, width = texture.shape[:2]
    x1, y1 = np.minimum(x + 1, width - 1), np.minimum(y + 1, height - 1)
    return ((1 - dy) * ((1 - dx) * texture[y, x] + dx * texture[y, x1])
            + dy * ((1 - dx) * texture[y1, x] + dx * texture[y1, x1]))


def compare(prefix: Path, verbose: bool = True) -> list[dict]:
    views = sorted(prefix.parent.glob(prefix.name + "-*.view"))
    if len(views) != 6:
        raise ValueError(f"Expected six game viewport samples, found {len(views)}")
    evidence = []
    for view in views:
        tick, x, y, width, timestamp = map(float, view.read_text().split())
        frame = np.array(Image.open(view.with_suffix(".png")).convert("RGB"), dtype=float)
        raw = np.fromfile(view.with_suffix(".rgba"), np.uint8)
        side = isqrt(raw.size // 4)
        texture = raw.reshape((side, side, 4))
        top, left = int(y), int(x)
        extent = round(width)
        if top < 0 or left < 0 or top+extent >= frame.shape[0] or left+extent >= frame.shape[1]:
            continue
        observed = frame[top:top+extent,left:left+extent]
        rows, columns = np.indices((extent, extent))
        u = np.clip((left + columns + .5 - x) * side / width - .5, 0, side - 1)
        v = np.clip((top + rows + .5 - y) * side / width - .5, 0, side - 1)
        errors: list[float] = []
        for candidate in (texture[::-1],texture):
            sprite = sample_texture(candidate, u, v)
            interior = sprite[:,:,3] >= 249
            if np.count_nonzero(interior) < 70:
                raise ValueError(f"Too little visible artwork at tick {tick}")
            errors.append(float(np.abs(observed[interior] - sprite[:, :, :3][interior]).mean()))
        age = tick/60-timestamp
        if verbose:
            print(f"tick={tick:.0f} sample_age_ms={age*1000:.1f} width_px={width:.2f} "
                  f"rgb_abs_error={errors[0]:.2f} mirrored={errors[1]:.2f}")
        if errors[0] >= 13 or errors[0] >= errors[1]*.70:
            raise ValueError(f"Viewport and drawing disagree at {view}")
        evidence.append({"tick": int(tick), "widthPx": round(width, 2), "poseOffsetMs": round(age*1000, 2),
                         "rgbError": round(errors[0], 2), "mirroredError": round(errors[1], 2),
                         "texture": hashlib.sha256(texture.tobytes()).hexdigest()})
    if len(evidence) < 4:
        raise ValueError(f"Only {len(evidence)} complete on-screen poses")
    return evidence


def verify_network(directory: Path, observer: int | None = None) -> list[list[dict]]:
    devices = [observer] if observer is not None else [0,1]
    deadline = time.monotonic() + 70
    while not all(len(list(directory.glob(f"motion-{device}-*.png"))) == 6 for device in devices):
        if time.monotonic() >= deadline:
            raise ValueError("Both graphical clients must capture six independent poses")
        time.sleep(.5)
    results = [compare(directory / f"motion-{device}", False) for device in devices]
    for samples in results:
        if len(samples) != 6 or len({s["texture"] for s in samples}) < 4:
            raise ValueError("Expected six on-screen poses and changing rig pixels on each client")
        if max(s["tick"] for s in samples) - min(s["tick"] for s in samples) < 295:
            raise ValueError("Pose samples do not span five seconds of the match")
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path)
    parser.add_argument("--network", action="store_true")
    parser.add_argument("--observer", type=int, choices=[0,1])
    args = parser.parse_args()
    if args.network or args.observer is not None:
        print(json.dumps(verify_network(args.prefix, args.observer)))
    else:
        compare(args.prefix)
