"""Deterministic trimmed RGBA packing, with exact frame offsets and edge gutters."""
import hashlib
from PIL import Image, ImageChops

PACKER = {"version": 1, "maxSize": 4096, "extrude": 2, "rotation": False}


def layout(items, width, height):
    free = [(0, 0, width, height)]
    placed = {}
    for key, w, h in items:
        candidates = [(min(rw-w, rh-h), max(rw-w, rh-h), y, x) for x, y, rw, rh in free if w <= rw and h <= rh]
        if not candidates:
            continue
        _, _, y, x = min(candidates)
        placed[key] = (x, y, w, h)
        remaining = []
        for fx, fy, fw, fh in free:
            if x >= fx+fw or x+w <= fx or y >= fy+fh or y+h <= fy:
                remaining.append((fx, fy, fw, fh))
                continue
            if x > fx: remaining.append((fx, fy, x-fx, fh))
            if x+w < fx+fw: remaining.append((x+w, fy, fx+fw-x-w, fh))
            if y > fy: remaining.append((fx, fy, fw, y-fy))
            if y+h < fy+fh: remaining.append((fx, y+h, fw, fy+fh-y-h))
        remaining = list(dict.fromkeys(remaining))
        free = [r for r in remaining if not any(r != s and r[0] >= s[0] and r[1] >= s[1]
                and r[0]+r[2] <= s[0]+s[2] and r[1]+r[3] <= s[1]+s[3] for s in remaining)]
    return placed


def extruded(image, padding):
    width, height = image.size
    result = Image.new(image.mode, (width+padding*2, height+padding*2))
    result.paste(image, (padding, padding))
    for x0, y0, x1, y1, box in [
        (0, 0, width, 1, (padding, 0, padding+width, padding)),
        (0, height-1, width, height, (padding, padding+height, padding+width, height+padding*2)),
        (0, 0, 1, height, (0, padding, padding, padding+height)),
        (width-1, 0, width, height, (padding+width, padding, width+padding*2, padding+height)),
    ]:
        result.paste(image.crop((x0, y0, x1, y1)).resize((box[2]-box[0], box[3]-box[1]), Image.Resampling.NEAREST), box[:2])
    for x in (0, width-1):
        for y in (0, height-1):
            result.paste(image.getpixel((x,y)), (0 if x == 0 else padding+width, 0 if y == 0 else padding+height,
                padding if x == 0 else width+padding*2, padding if y == 0 else height+padding*2))
    return result


def pack(images, max_size=4096, padding=2, emission=None):
    unique = {}
    frames = []
    for index, image in enumerate(images):
        bounds = image.getchannel("A").getbbox() or (0, 0, 1, 1)
        crop = image.crop(bounds)
        signature = hashlib.sha256(str(crop.size).encode() + crop.tobytes())
        if emission is not None and emission[index] is not None:
            mask = emission[index]
            mx = mask.getbbox()
            if mx:
                if mx[0] < bounds[0] or mx[1] < bounds[1] or mx[2] > bounds[2] or mx[3] > bounds[3]:
                    raise ValueError("Emission falls outside the trimmed sprite")
                occupied = image.getchannel("A").crop(mx).point([0] + [255]*255)
                if ImageChops.subtract(mask.crop(mx), occupied).getbbox():
                    raise ValueError("Emission falls on transparent sprite pixels")
                signature.update(mask.crop(bounds).tobytes())
        key = signature.hexdigest()
        unique.setdefault(key, crop)
        frames.append((key, list(bounds[:2])))
    items = sorted(((key, im.width+2*padding, im.height+2*padding) for key, im in unique.items()),
                   key=lambda item: (-max(item[1:]), -item[1]*item[2], item[0]))
    if any(max(w,h) > max_size for _, w, h in items):
        raise ValueError("A trimmed frame exceeds the atlas page limit including gutters")
    best = None
    widths = sorted({min(max_size, w) for w in (256, 384, 512, 768, 1024, 1536, 2048, 2560, 3072, max_size)})
    for width in widths:
        placed = layout(items, width, max_size)
        if len(placed) == len(items):
            w = (max(x+rw for x,y,rw,rh in placed.values())+3)//4*4
            h = (max(y+rh for x,y,rw,rh in placed.values())+3)//4*4
            score = (w*h, max(w,h), w)
            if best is None or score < best[0]: best = (score, placed, w, h)
    pages = []
    locations = {}
    while items:
        if best is not None:
            _, placed, width, height = best
            best = None
        else:
            placed = layout(items, max_size, max_size)
            width = (max(x+w for x,y,w,h in placed.values())+3)//4*4
            height = (max(y+h for x,y,w,h in placed.values())+3)//4*4
        page = Image.new("RGBA", (width, height))
        for key, (x,y,w,h) in placed.items():
            page.paste(extruded(unique[key], padding), (x,y))
            locations[key] = {"page": len(pages), "rect": [x+padding,y+padding,w-2*padding,h-2*padding]}
        pages.append(page)
        items = [item for item in items if item[0] not in placed]
    return pages, [{**locations[key], "offset": offset} for key, offset in frames]


def emission_pages(masks, pages, locations, padding):
    result = [Image.new("L", page.size) for page in pages]
    for mask, location in zip(masks, locations):
        if mask is None:
            continue
        x, y, w, h = location["rect"]
        ox, oy = location["offset"]
        crop = mask.crop((ox, oy, ox+w, oy+h))
        result[location["page"]].paste(extruded(crop, padding), (x-padding, y-padding))
    return result


def restore(page, frame):
    """Restore one frame for checks or consumers needing a standalone image."""
    result = Image.new("RGBA", (frame["width"], frame["height"]))
    x,y,w,h = frame["rect"]
    result.paste(page.crop((x,y,x+w,y+h)), tuple(frame["offset"]))
    return result
