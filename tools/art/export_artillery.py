"""Import the approved field mask and native artillery exposures without resampling."""
import argparse
import json
from pathlib import Path
from shutil import copyfile
from tempfile import TemporaryDirectory

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
NAMES = {"artillerie-brique-shell-shadow", *(f"artillerie-brique-impact-{port}" for port in range(3))}


def export(reference: Path, media: Path) -> None:
    resources = reference / "unity/Assets/Resources"
    native = resources / "Shutout"
    data = json.loads((native / "NativeClips.json").read_text(encoding="utf-8-sig"))
    clips = [clip for clip in data["clips"] if clip["id"] in NAMES]
    if len(clips) != 4 or {c["id"] for c in clips} != NAMES:
        raise ValueError("Incomplete native artillery clip catalogue")
    with TemporaryDirectory(dir=media) as staging:
        work = Path(staging)
        for clip in clips:
            offsets = {}
            pages = []
            height = 0
            for name in dict.fromkeys(frame["page"] for frame in clip["frames"]):
                with Image.open(native / "FleetNative" / (name + ".png")) as sheet:
                    pages.append(sheet.convert("RGBA"))
                offsets[name] = height
                height += pages[-1].height
            # Bottom-left UVs can address all original pages in a single vertical stack.
            atlas = Image.new("RGBA", (max(page.width for page in pages), height))
            for name, page in zip(offsets, pages, strict=True):
                atlas.paste(page, (0, height - offsets[name] - page.height))
            for frame in clip["frames"]:
                frame["y"] += offsets[frame.pop("page")]
            atlas.save(work / (clip["id"] + ".png"))
        (work / "Artillery.json").write_text(json.dumps({"clips":clips}, separators=(",", ":"), allow_nan=False) + "\n", encoding="utf-8")
        copyfile(resources / "Skirmball/CombatFieldMask.png", work / "CombatFieldMask.png")
        for clip in clips:
            filename = clip["id"] + ".png"
            (work / filename).replace(media / "Fleet" / filename)
        for filename in ("Artillery.json", "CombatFieldMask.png"):
            (work / filename).replace(media / filename)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    export(parser.parse_args().reference.resolve(), ROOT / "unreal/Content/StadiumMedia")
