"""Ingest SVG frames into shared source, with exact or bounded visual verification."""
from copy import deepcopy
import json
from pathlib import Path
from .files import atomic_write, contained, digest
from .source import Source
from .sprite_image import SpriteImage
from .vector_sheet import sheet


def compact_source(directory, destination, verify=True, visual=False):
    source = Source(Path(directory))
    selections = source.selections()
    if source.base["kind"] != "sprite": raise ValueError("SVG sprite source required")
    destination = Path(destination)
    if destination.exists(): raise ValueError("Compact source destination already exists")
    body = deepcopy(source.base); body.pop("authoring", None)
    variants = source.records("variants", "variant.json")
    colors = source.records("colors", "color.json")
    drawings = []
    names = {}
    used = set()
    def drawing(layer, identifier):
        key = (layer["image"], layer.get("element"))
        if key not in names:
            while identifier in used: identifier += "-alternate"
            used.add(identifier); names[key] = identifier
            drawings.append((identifier, source.image(layer)))
        return {**layer, "image": "drawings.svg", "element": names[key]}
    companions = set()
    def convert(frame):
        result = drawing(frame, frame["id"])
        if "emission" in frame:
            mask = frame["emission"]
            if source.image(mask).vector is not None:
                result["emission"] = drawing(mask, frame["id"]+"-emission")
            else:
                companions.add(mask["image"])
        return result
    body["frames"] = [convert(frame) for frame in body["frames"]]
    for variant in variants.values():
        if "frames" in variant: variant["frames"] = [convert(frame) for frame in variant["frames"]]
    optimization = None
    if visual:
        if not verify: raise ValueError('Visual optimization requires raster verification')
        from .vector_optimizer import optimize
        payload, optimization = optimize(drawings)
    else:
        payload = sheet(drawings)
    destination.mkdir(parents=True)
    atomic_write(destination / "drawings.svg", payload)
    def save(relative, value):
        atomic_write(destination / relative, (json.dumps(value, ensure_ascii=False, separators=(",", ":"), allow_nan=False)+"\n").encode())
    save("asset.json", body)
    for name, value in variants.items(): save("variants/"+name+"/variant.json", value)
    for name, value in colors.items(): save("colors/"+name+"/color.json", value)
    companions.update(frame["subject"]["image"] for s in selections for frame in s["frames"] if "subject" in frame)
    for relative in companions:
        atomic_write(contained(destination, relative, exists=False), source.depend(relative).read_bytes())
    verified = 0
    quality = []
    if verify:
        replacement = Source(destination)
        for before, after in zip(selections, replacement.selections()):
            palette = {source.base["palette"][role]: color for role,color in before["palette"].items()}
            for old, new in zip(before["frames"], after["frames"]):
                if "emission" in old and source.frame_emission(old).tobytes() != replacement.frame_emission(new).tobytes():
                    raise ValueError("SVG compaction changed emission: "+before["id"]+"/"+old["id"])
                if "subject" in old:
                    a = source.frame_rgba(old, palette)
                    b = replacement.frame_rgba(new, palette)
                else:
                    a = source.image(old).rgba(palette)
                    b = replacement.image(new).rgba(palette)
                if visual:
                    from .vector_quality import compare
                    quality.append(compare(a,b))
                elif a.size != b.size or a.tobytes() != b.tobytes():
                    raise ValueError("SVG compaction changed pixels: "+before["id"]+"/"+old["id"])
                verified += 1
    if any(digest(contained(source.directory, name)) != checksum for name,checksum in source.inputs.items()):
        raise ValueError("Source changed during compaction")
    return {"id": body["id"], "drawings": len(drawings), "verifiedFrames": verified,
            **({"optimization":optimization,"worstMeanChannelError":max(q['meanChannelError'] for q in quality),
                "maxPixelsAbove16":max(q['pixelsAbove16'] for q in quality),
                "maxSilhouetteFraction":max(q['silhouetteFraction'] for q in quality)} if visual else {}),
            "beforeBytes": sum(contained(source.directory, name).stat().st_size for name in source.inputs),
            "afterBytes": sum(path.stat().st_size for path in destination.rglob("*") if path.is_file())}
