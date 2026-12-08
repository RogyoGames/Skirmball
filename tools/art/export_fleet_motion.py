"""Bake every authored exposure used by the local referee's fleet presentation."""
import argparse
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "assets-bank/tools"))
from production.source import Source, merge
from production.sprite_atlas import pack

# Entries follow the role and pose vocabulary used by the game's animation reader.
CLIPS = {
    "characters/ils-rapide-clips": {"rapide-move": "graphite-walk", "rapide-attack": "graphite-shot"},
    "characters/ils-lourd-clips": {"lourd-move": "graphite-walk", "lourd-attack": "graphite-shot-left",
                                   "lourd-alternate": "graphite-shot-right"},
    "characters/ils-diffuseur-graphite-128-1": {"diffuseur-move": "graphite-slide", "diffuseur-attack": "graphite-plasma-volley"},
    "characters/ils-barricade-clips": {"barricade-move": "graphite-roll", "barricade-deploy": "graphite-deploy",
                                       "barricade-guard": "graphite-guard-roll"},
    "characters/ils-artillerie-graphite-128-1": {"artillerie-move": "graphite-drive"},
    "characters/ils-artillerie-graphite-128-2": {"artillerie-attack": "graphite-double-volley"},
    "characters/ils-epicentre-graphite-128-1": {"epicentre-move": "graphite-drive"},
    "characters/ils-epicentre-graphite-128-2": {"epicentre-attack": "graphite-charge-wave-cool"},
    "characters/ils-porteur-graphite-128-1": {"porteur-move": "graphite-flight-36"},
    "characters/ils-porteur-graphite-128-2": {"porteur-land": "graphite-land-218", "porteur-deploy": "graphite-open-260",
                                              "porteur-empty": "graphite-empty-315"},
    "props/ils-nettoyeur-standard-body-90-1": {"nettoyeur-move": "standard-body-0000"},
}
PIXELS_PER_METER = 48


def bake_asset(asset: str, selection: dict[str, str], folder: Path) -> list[dict]:
    source = Source(ROOT / "assets-bank/assets" / asset)
    manifest = source.base
    if asset == "characters/ils-barricade-clips":
        variant = source.directory / "variants/graphite/variant.json"
        manifest = merge(manifest, json.loads(variant.read_bytes()))
    drawings = {f["id"]: f for f in manifest["frames"]}
    animations = {a["id"]: a for a in manifest["animations"]}
    density = manifest["pixelsPerUnit"]
    clips = []
    for name, animation in selection.items():
        timeline = animations[animation]
        images = {}
        offsets = {}
        durations = []
        for step in timeline["steps"]:
            key = step["frame"]
            durations.append(step.get("duration", 1.0))
            if key in images:
                continue
            frame = drawings[key]
            image = source.frame_rgba(frame, {})
            # A fully transparent exposure is authored at the cleaner's entrance.
            x, y, right, bottom = image.getbbox() or (0, 0, 1, 1)
            width = max(1, round((right - x) * PIXELS_PER_METER / density))
            height = max(1, round((bottom - y) * PIXELS_PER_METER / density))
            images[key] = image.crop((x, y, right, bottom)).resize((width, height), Image.Resampling.LANCZOS)
            pivot_x, pivot_y = frame["pivot"]
            offsets[key] = (((x + right) * .5 - image.width * pivot_x) / density,
                            (image.height * pivot_y - (y + bottom) * .5) / density)
        if max(durations) - min(durations) > 1e-7:
            raise ValueError(f"{name} requires a variable-duration playback table")
        pages, placements = pack(list(images.values()))
        locations = dict(zip(images, placements, strict=True))
        if len(pages) != 1:
            raise ValueError(f"{name} exceeds one atlas")
        page = pages[0]
        page.save(folder / (name + ".png"))
        frames = []
        for step in timeline["steps"]:
            key = step["frame"]
            x, y, w, h = locations[key]["rect"]
            dx, dy = offsets[key]
            ox, oy = locations[key]["offset"]
            dx += (ox + (w - images[key].width) * .5) / PIXELS_PER_METER
            dy -= (oy + (h - images[key].height) * .5) / PIXELS_PER_METER
            frames.append(dict(x=x, y=page.height-y-h, w=w, h=h, dx=dx, dy=dy))
        clips.append(dict(id=name, ppu=PIXELS_PER_METER, duration=sum(durations), loop=timeline["mode"]=="loop", frames=frames))
        print(f"{name}: {len(frames)} exposures", flush=True)
    return clips


def export(destination: Path) -> None:
    destination.mkdir(parents=True, exist_ok=True)
    fleet = destination / "Fleet"
    fleet.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=destination) as staging:
        work = Path(staging)
        clips = []
        for asset, selection in CLIPS.items():
            clips.extend(bake_asset(asset, selection, work))
        for clip in clips:
            name = clip["id"] + ".png"
            (work / name).replace(fleet / name)
        metadata = work / "Graphite.json"
        metadata.write_text(json.dumps({"clips": clips}, separators=(",", ":"), allow_nan=False), encoding="utf-8")
        metadata.replace(destination / metadata.name)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "unreal/Content/StadiumMedia")
    export(parser.parse_args().output.resolve())
