"""Compare original web effects with the installed bank's cropped atlases, at the authored pivot."""
import argparse
import csv
import json
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[4]


def compare(review: Path, gpu: Path | None) -> None:
    records = json.loads((review / "ordnance.json").read_text())
    atlases = {}
    results = []
    for record in records:
        group, frame_id = record["group"], record["id"]
        bank = ROOT / "unity/Assets/InstalledBank/effects" / ("ils-challenger-" + group)
        config = json.loads((bank / "delivery.json").read_text())["configurations"][0]
        frame = next(f for f in config["frames"] if f["id"] == frame_id)
        filename = bank / frame["path"] if gpu is None else gpu / (group + "-" + Path(frame["path"]).name)
        if filename not in atlases:
            with Image.open(filename) as image:
                atlases[filename] = image.convert("RGBA")
        x, y, w, h = frame["rect"]
        actual = Image.new("RGBA", (frame["width"], frame["height"]))
        actual.paste(atlases[filename].crop((x, y, x+w, y+h)), tuple(frame["offset"]))
        with Image.open(review / "web" / (group + "-" + frame_id + ".png")) as source:
            expected = source.convert("RGBA").resize(actual.size, Image.Resampling.LANCZOS)
        web, port = np.array(expected, dtype=np.int16), np.array(actual, dtype=np.int16)
        union = np.maximum(web[:,:,3], port[:,:,3]).sum()
        alpha_iou = float(np.minimum(web[:,:,3], port[:,:,3]).sum()) / max(1, int(union)) if union else 1.0
        opaque = (web[:,:,3]>224) & (port[:,:,3]>224)
        bad = (np.max(np.abs(web[:,:,:3]-port[:,:,:3]),axis=2)>12) & opaque
        results.append((group, frame_id, round(alpha_iou,6), round(float(bad.sum()) / max(1,int(opaque.sum())),6)))
    target = review / ("gpu-comparison.csv" if gpu else "bank-comparison.csv")
    with target.open("w",encoding="utf-8",newline="") as output:
        writer=csv.writer(output)
        writer.writerow(("asset","frame","alpha_iou","opaque_rgb_error_fraction"))
        writer.writerows(results)
    print(len(results),"effects compared; lowest alpha-weighted agreement",sorted(results,key=lambda r:r[2])[:6])


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("review",type=Path)
    parser.add_argument("--gpu",type=Path)
    args=parser.parse_args()
    compare(args.review,args.gpu)
