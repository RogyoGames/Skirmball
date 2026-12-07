"""Rebuild seeded soft-edged pigment from editable elliptical deposits."""
import math

import numpy as np
from PIL import Image


def deposit(size, parameters):
    width, height = size
    yy, xx = np.mgrid[:height, :width]
    x = (xx + .5) * 2 / width - 1
    y = (yy + .5) * 2 / height - 1
    rng = np.random.default_rng(parameters["seed"])

    def noise(resolution):
        samples = rng.integers(0, 256, (resolution, resolution), dtype=np.uint8)
        grid = Image.fromarray(samples).resize(size, Image.Resampling.BICUBIC)
        return np.asarray(grid) / 255 - .5

    coarse, medium, fine = (noise(n) for n in (7, 19, 45))
    u = x + .19 * coarse + .036 * medium
    v = y + .20 * noise(6) + .047 * noise(13)
    field = np.zeros_like(x)
    for cx, cy, sx, sy, angle, weight in parameters["ellipses"]:
        angle += rng.uniform(-.24, .24)
        dx = u - cx - rng.uniform(-.13, .13)
        dy = v - cy - rng.uniform(-.11, .11)
        lx = (dx * math.cos(angle) + dy * math.sin(angle)) / (sx * rng.uniform(.85, 1.18))
        ly = (-dx * math.sin(angle) + dy * math.cos(angle)) / (sy * rng.uniform(.85, 1.18))
        field += weight * np.exp(-1.22 * (lx * lx + ly * ly))
    cx, cy = rng.uniform(-.40, .40, 2)
    lift = np.exp(-((u - cx) / .35) ** 2 - ((v - cy) / .24) ** 2)
    field *= 1 - lift * rng.uniform(.29, .83)
    for _ in range(rng.integers(3, 8)):
        cx, cy = rng.uniform(-.82, .82, 2)
        sx = rng.uniform(.015, .095)
        sy = sx * rng.uniform(.33, 1.5)
        field += rng.uniform(.08, .24) * np.exp(-((x - cx) / sx) ** 2 - ((y - cy) / sy) ** 2)
    opacity = np.clip((field - .055) * (.81 + .47 * coarse + .40 * medium + .41 * fine), 0, .84)
    edge = np.clip((.995 - np.maximum(np.abs(x), np.abs(y))) * 12, 0, 1)
    alpha = (np.clip(opacity * edge, 0, 1) * 255).astype('uint8')
    grain = 4 + fine * 19 + coarse * 13 + medium * 9
    channels = [v + grain for v in parameters["rgb"]]
    return Image.fromarray(np.stack([*channels, alpha], axis=-1).clip(0, 255).astype('uint8'))
