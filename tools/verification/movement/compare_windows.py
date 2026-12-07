"""Align two real game-window recordings by the centre-court wordmark during camera zoom."""
import argparse
import csv
import json
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageDraw


class Recording:
    def __init__(self, directory: Path):
        self.video = cv2.VideoCapture(str(directory/"game.avi"))
        with (directory/"capture.csv").open(newline="") as stream:
            self.times = np.asarray([float(row["capture_seconds"]) for row in csv.DictReader(stream)])
        self.marks = np.full((len(self.times),3),np.nan)
        self.width = self.video.get(cv2.CAP_PROP_FRAME_WIDTH)
        self.height = self.video.get(cv2.CAP_PROP_FRAME_HEIGHT)
        for i in range(len(self.times)):
            ok,frame = self.video.read()
            if not ok:
                raise RuntimeError(f"Truncated recording at frame {i}")
            hsv = cv2.cvtColor(frame,cv2.COLOR_BGR2HSV)
            mask = cv2.inRange(hsv,np.array([9,62,135],np.uint8),np.array([32,245,255],np.uint8))
            mask = cv2.morphologyEx(mask,cv2.MORPH_CLOSE,np.ones((3,15),np.uint8))
            _,_,stats,_ = cv2.connectedComponentsWithStats(mask)
            candidates = [(area,x+w/2,y+h/2,w) for x,y,w,h,area in stats[1:]
                          if w>40 and 2.8<w/h<8 and h>=8 and y<self.height*.85 and area>.25*w*h]
            if candidates:
                _,x,y,w = max(candidates)
                self.marks[i] = [x/self.width,y/self.height,w/self.width]
        closely = np.flatnonzero(self.marks[:,2]>.084)
        if not len(closely):
            raise RuntimeError(f"No close camera in {directory}")
        self.transition = self.times[closely[0]]

    def index(self, second: float) -> int:
        return int(np.argmin(np.abs(self.times-second)))

    def frame(self, second: float) -> Image.Image:
        self.video.set(cv2.CAP_PROP_POS_FRAMES,self.index(second))
        ok,frame = self.video.read()
        if not ok:
            raise RuntimeError("Missing video sample")
        return Image.fromarray(cv2.cvtColor(frame,cv2.COLOR_BGR2RGB))


def compare(unity: Path, unreal: Path, output: Path) -> None:
    a,b = Recording(unity),Recording(unreal)
    # Anchor the take to the authored transition, then fit a single constant offset to the shared camera movement.
    # No time stretching, motion interpolation, pose replacement or independent zoom is applied to either take.
    best = None
    samples = np.arange(.6,6,.10)
    for offset in np.arange(-.8,.81,1/60):
        left = np.array([a.marks[a.index(a.transition+t)] for t in samples])
        right = np.array([b.marks[b.index(b.transition+t+offset)] for t in samples])
        valid = np.isfinite(left[:,0]) & np.isfinite(right[:,0])
        if np.count_nonzero(valid)<40:
            continue
        residual = left[valid]-right[valid]
        error = float(np.sqrt(np.mean(np.sum(residual**2,axis=1))))
        if best is None or error<best[0]:
            best=(error,float(offset),int(np.count_nonzero(valid)))
    if best is None:
        raise RuntimeError("Insufficient common camera observations")
    error,offset,matches = best
    a0=a.transition+.3
    b0=b.transition+.3+offset
    duration = min(7.,a.times[-1]-a0,b.times[-1]-b0)
    if duration<4.5:
        raise RuntimeError("Short common interval")
    frames: list[Image.Image] = []
    for t in np.arange(0,duration,1/15):
        pair=Image.new("RGB",(960,305),(20,34,41))
        for i,(tag,view) in enumerate((("Unity",a.frame(a0+t)),("Unreal",b.frame(b0+t)))):
            view.thumbnail((480,277),Image.Resampling.LANCZOS)
            pair.paste(view,(480*i,25))
            ImageDraw.Draw(pair).text((7+480*i,6),tag,fill="white")
        frames.append(pair)
    output.mkdir(parents=True,exist_ok=True)
    frames[0].save(output/"live-movement-comparison.webp",save_all=True,append_images=frames[1:],
                   lossless=False,quality=84,method=3,duration=[67,67,66]*(len(frames)//3)+[67]*(len(frames)%3),loop=0)
    report=dict(reference_start_seconds=a0,unreal_start_seconds=b0,duration_seconds=duration,
                relative_camera_rms=error,matched_landmarks=matches,offset_from_zoom_seconds=offset)
    (output/"live-movement-alignment.json").write_text(json.dumps(report,indent=2))
    print(json.dumps(report,indent=2))


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("unity",type=Path)
    parser.add_argument("unreal",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    compare(args.unity,args.unreal,args.output)
