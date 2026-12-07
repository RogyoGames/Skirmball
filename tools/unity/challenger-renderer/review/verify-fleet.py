"""Verify every staged fleet exposure and packed page against the authored web delivery."""
import argparse
import csv
import json
from pathlib import Path
from runpy import run_path
from PIL import Image, ImageChops

ROOT = Path(__file__).resolve().parents[4]
STAGE = run_path(str(ROOT / "tools/unity/stage-fleet.py"))
OUT = ROOT / "unity/Assets/Resources/Shutout"


def verify(media: Path, report: Path, runtime: Path | None) -> None:
    playback = {}
    if runtime is not None:
        with runtime.open(encoding="utf-8-sig") as file:
            playback = {(r["clip"],int(r["index"])):r for r in csv.DictReader(file)}
    clips = {r["id"]: r for r in json.loads((OUT / "NativeClips.json").read_text())["clips"]}
    yaw = STAGE["read_assignment"](media / "motion.js", "BarricadeYaw")
    heights: dict[str, int] = {}
    audited = set()
    rows = []
    for source, variable in (("fleet", "FleetFrames"), ("effects", "FleetEffects")):
        sheets = STAGE["read_assignment"](media / (source + ".js"), variable)
        for model, sheet in sheets.items():
            for name, animation in sheet["clips"].items():
                alias = "death" if name == "destroyed" else STAGE["ALIASES"][model].get(name, name)
                key = model + "-brique-" + alias
                clip = clips[key]
                assert key not in audited
                audited.add(key)
                assert clip["duration"] == animation["duration"] and clip["loop"] == (animation["mode"] == "loop"), key
                for i, (frame_id, port) in enumerate(zip(animation["frames"], clip["frames"], strict=True)):
                    x, y, w, h, dx, dy, page, ppu = sheet["frames"][frame_id]
                    texture = sheet["pages"][page]
                    if texture not in heights:
                        with Image.open(media / (texture + ".webp")) as original, Image.open(OUT / "FleetNative" / (texture + ".png")) as installed:
                            delta = ImageChops.difference(original.convert("RGBA"), installed.convert("RGBA"))
                            assert delta.getbbox(alpha_only=False) is None, texture
                            heights[texture] = installed.height
                    assert (port["x"], port["y"], port["w"], port["h"], port["page"]) == (x, heights[texture]-y-h, w, h, texture), (key, i)
                    assert (port["dx"], port["dy"], clip["ppu"]) == ((dx+w/2)/ppu, -(dy+h/2)/ppu, ppu), (key, i)
                    assert port["yaw"] == (yaw[name][i] if model == "barricade" and name in yaw else 0), (key, i)
                    if runtime is not None:
                        sample = playback.pop((key,i))
                        assert sample["texture"] == texture, (key,i)
                        assert [float(sample[k]) for k in ("x","y","width","height")] == [x,heights[texture]-y-h,w,h] and abs(float(sample["ppu"])-ppu) < 0.00002, (key,i)
                        assert all(abs(float(sample[k])-port[j]) < 0.00002 for k,j in (("offset_x","dx"),("offset_y","dy"),("yaw","yaw"))), (key,i)
                rows.append((model, name, key, len(clip["frames"]), clip["duration"]))
    assert audited == set(clips) and not playback
    with report.open("w", newline="", encoding="utf-8") as output:
        writer = csv.writer(output)
        writer.writerow(("robot", "web_clip", "unity_clip", "exposures", "duration_s"))
        writer.writerows(rows)
    print(f"{len(heights)} lossless pages, {len(rows)} clips, {sum(row[3] for row in rows)} exposures verified")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("media", type=Path)
    parser.add_argument("report", type=Path)
    parser.add_argument("--runtime",type=Path)
    args = parser.parse_args()
    verify(args.media, args.report, args.runtime)
