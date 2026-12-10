"""Check the mounted injector, spent doses and absence of a healing ground ring on two clients."""
import argparse
import json
import re
import time
from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]


def inspect_frame(prefix: Path, art: np.ndarray) -> dict:
    values = list(map(float, prefix.with_suffix(".view").read_text().split()))
    tick, viewer, active, cx, cy, width = values[:6]
    with Image.open(prefix.with_suffix(".png")) as image:
        pixels = np.array(image.convert("RGB"), dtype=np.int16)
    half = int(np.ceil(width / 2)) + 1
    x, y = round(cx) - half, round(cy) - half
    crop = pixels[y : y + 2 * half, x : x + 2 * half]
    if width < 9 or crop.shape[:2] != (2 * half, 2 * half):
        raise ValueError(f"{prefix.name} ring outside the usable field")
    rows, cols = np.indices(crop.shape[:2])
    u = np.clip(((x + cols + .5 - cx) / width + .5) * art.shape[1], 0, art.shape[1] - 1).astype(int)
    v = np.clip(((y + rows + .5 - cy) / width + .5) * art.shape[0], 0, art.shape[0] - 1).astype(int)
    expected = art[v, u] >= 180
    red, green, blue = crop.transpose(2, 0, 1)
    observed = (green > 150) & (green > red + 70) & (green > blue + 70)
    overlap = float(np.mean(observed[expected]))
    if overlap > .15:
        raise ValueError(f"{prefix.name} spurious green ground ring at tick {tick:.0f}: {overlap:.3f}")
    if len(values) != 9:
        raise ValueError(f"{prefix.name} lacks injector and health measurements")
    mount, doses, health = map(int, values[6:])
    return {"tick": int(tick), "viewer": int(viewer), "active": bool(active), "center": [cx, cy],
            "diameter": width, "ringCoverage": round(overlap, 3), "mount": mount, "doses": doses, "health": health}


def verify_previous(directory: Path) -> dict:
    log = (directory / "server.log").read_text(encoding="utf-8", errors="replace")
    transitions = [(int(tick), active == "1") for tick, active in
                   re.findall(r"Skirmball healing tick=(\d+) active=([01])", log)]
    causes = {int(tick): (active == "1", edge == "1", int(health)) for tick, active, edge, health in
              re.findall(r"Skirmball capacity change tick=(\d+) active=([01]) focus_edge=([01]) health=(\d+) seat=0", log)}
    with Image.open(ROOT / "unreal/Content/StadiumMedia/Ring.png") as original:
        art = np.asarray(original.convert("RGBA"))[:, :, 3]
    devices = []
    activation_ticks: set[int] = set()
    for device in range(2):
        frames = [inspect_frame(directory / f"healing-{device}-{phase}", art) for phase in range(4)]
        if [f["active"] for f in frames] != [False, True, True, False]:
            raise ValueError(f"Device {device} missed a healing phase")
        for frame in frames:
            changes = [change for change in transitions if change[0] <= frame["tick"]]
            if not changes or changes[-1][1] != frame["active"]:
                raise ValueError(f"Device {device} tick {frame['tick']} disagrees with referee")
            if frame["active"]:
                activation_ticks.add(changes[-1][0])
        devices.append(frames)
    viewers = [frames[0]["viewer"] for frames in devices]
    if len(activation_ticks) != 1 or 0 not in viewers or len(set(viewers)) != 2:
        raise ValueError(f"Missing distinct owner and observer for one event: {viewers}, {activation_ticks}")
    activation = activation_ticks.pop()
    endings = [tick for tick, active in transitions if tick > activation and not active]
    if not endings:
        raise ValueError(f"No end for activation at tick {activation}")
    deactivation = endings[0]
    for tick, active in [(activation, True), (deactivation, False)]:
        cause = causes.get(tick)
        if cause is None or cause[:2] != (active, True) or cause[2] == 0:
            raise ValueError(f"Tick {tick} did not come from a living player's focus edge: {cause}")
    return {"activationTick": activation, "deactivationTick": deactivation, "viewers": viewers, "frames": devices}


def recorded_events(directory: Path) -> tuple[list[tuple[int, bool, bool, int]], list[list[tuple[Path, str, int]]]]:
    log = (directory / "server.log").read_text(encoding="utf-8", errors="replace")
    events = [(int(tick), active == "1", edge == "1", int(health)) for tick, active, edge, health in
              re.findall(r"Skirmball capacity change tick=(\d+) active=([01]) focus_edge=([01]) health=(\d+) seat=0", log)]
    devices = []
    for device in range(2):
        files = []
        for image in directory.glob(f"healing-{device}-*-*.png"):
            tick, phase = image.stem.split("-")[2:]
            if tick.isdigit() and image.stat().st_size:
                files.append((image.with_suffix(""), phase, int(tick)))
        devices.append(sorted(files, key=lambda item: item[2]))
    return events, devices


def verify_events(directory: Path, timeout: int) -> dict:
    deadline = time.monotonic() + timeout
    while True:
        events, devices = recorded_events(directory)
        for start, end in zip(events, events[1:]):
            if not (start[1] and start[2] and start[3] and not end[1] and end[2] and end[3]):
                continue
            def completed(files: list[tuple[Path, str, int]]) -> bool:
                return (any(phase in ("baseline", "off") and tick < start[0] for _, phase, tick in files) and
                        all(any(tag == phase and start[0] <= tick < end[0] for _, tag, tick in files)
                            for phase in ("on", "sustained")) and
                        any(phase == "off" and tick >= end[0] and not any(end[0] < e[0] <= tick for e in events)
                            for _, phase, tick in files))
            if all(completed(files) for files in devices):
                return check_event_pixels(events, devices, start[0], end[0])
        if time.monotonic() >= deadline:
            raise ValueError(f"No complete shared focus-driven healing episode. Referee events: {events}; captures: {devices}")
        time.sleep(1)


def check_event_pixels(events: list[tuple[int, bool, bool, int]], devices: list[list[tuple[Path, str, int]]],
                       start: int, end: int) -> dict:
    with Image.open(ROOT / "unreal/Content/StadiumMedia/Ring.png") as original:
        art = np.asarray(original.convert("RGBA"))[:, :, 3]
    evidence = []
    for files in devices:
        frames = []
        episode: dict[str, dict] = {}
        for prefix, phase, tick in files:
            frame = inspect_frame(prefix, art)
            previous = [e for e in events if e[0] <= tick]
            authority = previous[-1][1] if previous else False
            if frame["active"] != authority or frame["active"] != (phase in ("on", "sustained")):
                raise ValueError(f"{prefix.name} disagrees with the authoritative transition")
            frames.append({**frame, "phase": phase})
            if start <= tick < end:
                episode[phase] = frame
        opening, sustained = episode["on"], episode["sustained"]
        spent = opening["doses"] - sustained["doses"]
        restored = sustained["health"] - opening["health"]
        if sustained["mount"] != 255 or spent <= 0 or spent != restored:
            raise ValueError(f"Expected a mounted injector and one health point per dose: {opening} -> {sustained}")
        evidence.append(frames)
    viewers = [frames[0]["viewer"] for frames in evidence]
    if set(viewers) != {0, 1}:
        raise ValueError(f"Expected owner and opposing observer, got {viewers}")
    return {"activationTick": start, "deactivationTick": end, "viewers": viewers, "frames": evidence,
            "refereeTransitions": events}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    parser.add_argument("--events", action="store_true")
    parser.add_argument("--wait", type=int, default=0)
    args = parser.parse_args()
    result = verify_events(args.directory, args.wait) if args.events else verify_previous(args.directory)
    print(json.dumps(result))
