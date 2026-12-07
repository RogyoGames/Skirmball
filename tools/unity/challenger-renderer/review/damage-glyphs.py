"""Build the outlined web damage glyphs from the shared Barlow display font."""
import argparse
import json
from pathlib import Path
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.ttLib import TTFont


def stage(font_file: Path, folder: Path) -> None:
    symbols = []
    drawings = []
    frames = []
    with TTFont(font_file) as font:
        glyphs = font.getGlyphSet()
        cmap = font.getBestCmap()
        scale = 17 / font["head"].unitsPerEm
        baseline = (font["hhea"].ascent + font["hhea"].descent) * scale / 2
        for digit in "0123456789":
            key = cmap[ord(digit)]
            pen = SVGPathPen(glyphs)
            glyphs[key].draw(pen)
            symbols.append(f'<path id="d{digit}" d="{pen.getCommands()}"/>')
            half_advance = font["hmtx"][key][0] * scale / 2
            for kind, color in (("normal","#fff4d8"),("critical","#ffe9a8"),("blocked","#cedaff")):
                name = f"label-{kind}-{digit}"
                body = f'<g transform="translate({-half_advance} {baseline}) scale({scale} {-scale})" stroke-linejoin="round"><use href="#d{digit}" fill="{color}" stroke="#233238" stroke-width="{2.8/scale}"/><use href="#d{digit}" fill="{color}"/></g>'
                drawings.append((name,body))
    for label,width in (("small",8),("large",11)):
        shape = f'M{-width-2} -3 L{-width+1} -4 {-width} -8 0 -6 {width+2} -8 {width} -2 {width+3} 1 {width-1} 4 {width} 8 0 6 {-width-2} 8 {-width} 2Z'
        drawings.append(("label-plate-"+label, f'<path d="{shape}" fill="#5e382c" stroke="#ffc06b" stroke-width="1.15"/>'))
    views=[]
    filename="damage-labels.svg"
    for name,body in drawings:
        views.append(f'<svg id="{name}" width="184" height="138" viewBox="-16 -12 32 24">{body}</svg>')
        frames.append(dict(id=name,image=filename,element=name,pivot=[0.5,0.5]))
    (folder/filename).write_text('<svg xmlns="http://www.w3.org/2000/svg" width="184" height="138"><defs>'+"".join(symbols)+'</defs>'+"".join(views)+'</svg>\n',encoding="utf-8")
    descriptor=folder/"asset.json"
    design=json.loads(descriptor.read_text())
    design["frames"]=[f for f in design["frames"] if f["image"]!=filename]+frames
    descriptor.write_text(json.dumps(design,ensure_ascii=False,indent=2)+"\n",encoding="utf-8")


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font",type=Path)
    parser.add_argument("source",type=Path)
    args=parser.parse_args()
    stage(args.font,args.source)
