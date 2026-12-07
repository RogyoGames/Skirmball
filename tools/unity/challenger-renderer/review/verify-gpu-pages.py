"""Compare every GPU-read atlas with the installed delivery, including alpha precision."""
import argparse
import csv
from pathlib import Path
import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[4]


def verify(folder: Path) -> None:
    fleet = ROOT / "unity/Assets/Resources/Shutout/FleetNative"
    pages = [(file, folder/file.name) for file in sorted(fleet.glob("*.png"))]
    for group in ("field", "ordnance", "modules"):
        bank = ROOT/"unity/Assets/InstalledBank/effects"/("ils-challenger-"+group)
        pages.extend((file,folder/(group+"-"+file.name)) for file in sorted(bank.rglob("*.png")))
    rows = []
    for source, readback in pages:
        with Image.open(source) as first, Image.open(readback) as second:
            if first.size != second.size:
                raise ValueError(f"{readback.name}: {second.size} vs source {first.size}")
            rgba = np.asarray(first.convert("RGBA"))
            actual = np.asarray(second.convert("RGBA"))
            delta = np.abs(rgba.astype(np.int16)-actual)
            opaque = rgba[:,:,3]==255
            visible = rgba[:,:,3]>0
            rows.append((readback.name,first.width,first.height,int(delta[:,:,3].max()),
                         int(delta[:,:,:3][opaque].max(initial=0)), int(delta[:,:,:3][visible].max(initial=0)),
                         int((delta[:,:,3]!=0).sum()), int((np.any(delta[:,:,:3]!=0,axis=2) & opaque).sum())))
    with (folder/"gpu-atlases.csv").open("w",encoding="utf-8",newline="") as output:
        writer=csv.writer(output)
        writer.writerow(("texture","width","height","max_alpha_delta","max_opaque_rgb_delta","max_visible_rgb_delta","changed_alpha_pixels","changed_opaque_pixels"))
        writer.writerows(rows)
    print(len(rows),"GPU pages; maximum alpha/opaque/visible RGB deltas",*[max(r[i] for r in rows) for i in (3,4,5)])


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("readbacks",type=Path)
    verify(parser.parse_args().readbacks)
