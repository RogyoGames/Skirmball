"""Check the procedural actor's orientation and footprint in packaged Unreal screenshots."""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image

SIDE = 173


def compare(prefix: Path) -> None:
    views = sorted(prefix.parent.glob(prefix.name + "-*.view"))
    if len(views) != 6:
        raise ValueError(f"Expected six game viewport samples, found {len(views)}")
    reviewed = 0
    for view in views:
        tick, x, y, width, timestamp = map(float, view.read_text().split())
        frame = np.array(Image.open(view.with_suffix(".png")).convert("RGB"), dtype=float)
        texture = np.fromfile(view.with_suffix(".rgba"), np.uint8).reshape((SIDE,SIDE,4))
        top, left = int(y), int(x)
        extent = round(width)
        if top < 0 or left < 0 or top+extent >= frame.shape[0] or left+extent >= frame.shape[1]:
            continue
        observed = frame[top:top+extent,left:left+extent]
        errors: list[float] = []
        for candidate in (texture[::-1],texture):
            sprite = np.array(Image.fromarray(candidate).resize((extent,extent),Image.Resampling.BILINEAR), dtype=float)
            interior = sprite[:,:,3] >= 249
            if np.count_nonzero(interior) < 70:
                raise ValueError(f"Too little visible artwork at tick {tick}")
            # One displayed pixel of allowance for fractional screen coordinates and the screenshot's frame boundary.
            scores = []
            for dy in (-1,0,1):
                for dx in (-1,0,1):
                    sample = np.roll(observed, (dy,dx), axis=(0,1))
                    scores.append(float(np.abs(sample[interior]-sprite[:,:,:3][interior]).mean()))
            errors.append(min(scores))
        age = tick/60-timestamp
        print(f"tick={tick:.0f} sample_age_ms={age*1000:.1f} width_px={width:.2f} "
              f"rgb_abs_error={errors[0]:.2f} mirrored={errors[1]:.2f}")
        if errors[0] >= 13 or errors[0] >= errors[1]*.70:
            raise ValueError(f"Viewport and drawing disagree at {view}")
        reviewed += 1
    if reviewed < 4:
        raise ValueError(f"Only {reviewed} complete on-screen poses")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("prefix", type=Path)
    compare(parser.parse_args().prefix)
