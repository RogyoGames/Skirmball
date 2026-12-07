"""Stage exact captured drawing commands in an existing production proposal."""
import argparse
import gzip
import hashlib
import json
from pathlib import Path
from PIL import Image


def stage(captures: Path, sources: Path) -> None:
    for group in ("field", "ordnance"):
        path = sources / "effects" / ("ils-challenger-" + group)
        descriptor = path / "asset.json"
        design = json.loads(descriptor.read_text(encoding="utf-8-sig"))
        recipe = json.loads((captures / (group + "-recipe.json")).read_text())
        frame_ids = set()
        for pose in recipe["frames"]:
            frame_ids.add(pose["id"])
            with Image.open(captures / "web" / (group + "-" + pose["id"] + ".png")) as image:
                pose["rgbaSha256"] = hashlib.sha256(image.convert("RGBA").tobytes()).hexdigest()
        found = set()
        for frame in design["frames"]:
            if frame["id"] in frame_ids:
                frame.update(image="effects.draw.json.gz", element=frame["id"])
                found.add(frame["id"])
        if found != frame_ids:
            raise ValueError(f"{group} has unmatched frame IDs")
        with (path / "effects.draw.json.gz").open("wb") as file:
            with gzip.GzipFile(fileobj=file, mode="wb", mtime=0) as archive:
                archive.write(json.dumps(recipe,separators=(",",":"),ensure_ascii=False).encode())
        descriptor.write_text(json.dumps(design,indent=2,ensure_ascii=False)+"\n",encoding="utf-8")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures",type=Path)
    parser.add_argument("sources",type=Path)
    args=parser.parse_args()
    stage(args.captures,args.sources)
