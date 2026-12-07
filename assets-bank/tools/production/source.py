"""Resolve one self-contained sprite/audio source and its compact selections."""
from copy import deepcopy
import math
import re
from PIL import Image, ImageChops
from .files import ROOT, asset_id, contained, digest, identifier, is_link, read_json
from .sprite_image import SpriteImage
from .sprite_animation import animations, attachment
from .sprite_assembly import assembly


def merge(base, patch):
    result = deepcopy(base)
    for key, value in patch.items():
        if value is None:
            result.pop(key, None)
        elif isinstance(value, dict) and isinstance(result.get(key), dict):
            result[key] = merge(result[key], value)
        else:
            result[key] = deepcopy(value)
    return result


def positive(value, name):
    if type(value) not in (int, float) or not math.isfinite(value) or value <= 0:
        raise ValueError(name + " must be positive and finite")
    return value


class Source:
    def __init__(self, directory, root=ROOT):
        self.root = root.resolve()
        self.directory = directory.resolve()
        self.base = read_json(contained(directory, "asset.json"))
        self.validate_schema(self.base)
        asset_id(self.base.get("id"))
        if self.base.get("schema") != 1 or self.base.get("kind") not in ("sprite", "audio"):
            raise ValueError("Unsupported source schema/kind")
        if not isinstance(self.base.get("name"), str) or not self.base["name"].strip():
            raise ValueError("Asset name required")
        if (self.base["kind"] == "audio") != self.base["id"].startswith("audio/"):
            raise ValueError("Audio sources belong to audio/")
        self.inputs = {"asset.json": digest(directory / "asset.json")}
        self.images = {}
        self.export_map = None
        if "authoring" in self.base:
            authoring = self.base["authoring"]
            master = self.depend(authoring["master"])
            if master.suffix.lower() != ".ai":
                raise ValueError("The Illustrator authoring master must be an .ai file")
            self.export_map = read_json(self.depend(authoring["exportMap"]))
            if not isinstance(self.export_map, dict) or self.export_map.get("masterHash") != digest(master):
                raise ValueError("Illustrator exports are stale: master hash differs")
            if not isinstance(self.export_map.get("images"), dict):
                raise ValueError("Illustrator export map requires images")

    def validate_schema(self, body):
        from jsonschema import Draft202012Validator, ValidationError
        schema = read_json(ROOT / "assets-bank/schemas/asset.schema.json")
        try:
            Draft202012Validator(schema).validate(body)
        except ValidationError as error:
            raise ValueError("Invalid asset source: " + error.message) from error

    def records(self, folder, filename):
        parent = self.directory / folder
        if not parent.exists():
            return {}
        result = {}
        for entry in sorted(parent.iterdir()):
            if is_link(entry) or not entry.is_dir():
                raise ValueError("Unexpected selection source")
            identifier(entry.name)
            relative = (entry / filename).relative_to(self.directory).as_posix()
            path = contained(self.directory, relative)
            value = read_json(path)
            if not isinstance(value, dict):
                raise ValueError("Selection source must be a JSON object")
            self.inputs[relative] = digest(path)
            result[entry.name] = value
        return result

    def selections(self):
        variants = self.records("variants", "variant.json")
        colors = self.records("colors", "color.json")
        if "base" in variants or "default" in colors:
            raise ValueError("base/default selection ids are reserved")
        configurations = []
        for variant, patch in {"base": {}, **variants}.items():
            if set(patch) - {"frames", "pixelsPerUnit", "sounds", "engine", "name", "animations", "attachment"}:
                raise ValueError("Variants may override frames, scale, sounds, engine, animations, attachment and name only")
            resolved = merge(self.base, patch)
            self.validate_schema(resolved)
            for color, palette in {"default": {}, **colors}.items():
                if set(palette) - {"palette", "name"}:
                    raise ValueError("Colors only own semantic palette values and name")
                source_palette = self.base.get("palette", {})
                replacements = palette.get("palette", {})
                if not isinstance(replacements, dict):
                    raise ValueError("Color palette must be an object")
                if set(replacements) - set(source_palette):
                    raise ValueError("Color uses an unknown palette role")
                for value in [*source_palette.values(), *replacements.values()]:
                    if not isinstance(value, str) or not re.fullmatch(r"#[a-fA-F0-9]{6}", value):
                        raise ValueError("Palettes use #RRGGBB")
                selection = {"id": variant + "/" + color, "variant": variant, "color": color,
                             "name": resolved.get("name", self.base["name"]), "palette": replacements}
                if resolved["kind"] == "sprite":
                    selection.update(self.sprite(resolved))
                else:
                    if color != "default":
                        raise ValueError("Audio has no color domain")
                    selection.update(self.audio(resolved))
                configurations.append(selection)
        return configurations

    def input_path(self, relative):
        if relative.startswith("@project/"):
            return contained(self.root, relative[len("@project/"):])
        return contained(self.directory, relative)

    def depend(self, relative):
        path = contained(self.directory, relative)
        if relative not in self.inputs:
            self.inputs[relative] = digest(path)
        return path

    def image(self, frame):
        relative = frame["image"]
        if relative not in self.images:
            if relative.endswith(".draw.json.gz"):
                from .canvas_source import CanvasSource
                self.images[relative] = CanvasSource(self.depend(relative), self)
            else:
                self.images[relative] = SpriteImage(self.depend(relative))
        element = frame.get("element")
        if element is None:
            return self.images[relative]
        key = (relative, element)
        if key not in self.images:
            self.images[key] = self.images[relative].select(element)
        return self.images[key]

    def frame_rgba(self, frame, palette):
        image = self.image(frame).rgba(palette)
        if "rect" in frame:
            x, y, w, h = frame["rect"]
            image = image.crop((x, y, x+w, y+h))
        subject = frame.get("subject")
        if subject:
            with Image.open(self.depend(subject["image"])) as original:
                if "A" not in original.getbands() or max(original.size) > 16384:
                    raise ValueError("Inventory subject requires transparent artwork up to 16384 pixels per side")
                ink = original.convert("RGBA")
            alpha = ink.getchannel("A")
            if alpha.getextrema()[0] == 255:
                raise ValueError("Inventory subject requires transparent negative space")
            # Invisible fringe in a generated master must not displace a solid subject.
            bounds = alpha.point([0]*16 + [255]*240).getbbox()
            if bounds is None:
                raise ValueError("Inventory subject is empty")
            pad = max(1, max(ink.size)//200)
            bounds = (max(0, bounds[0]-pad), max(0, bounds[1]-pad),
                      min(ink.width, bounds[2]+pad), min(ink.height, bounds[3]+pad))
            x, y, w, h = subject["rect"]
            cutout = ink.crop(bounds)
            scale = min(w/cutout.width, h/cutout.height)
            size = (max(1, round(cutout.width*scale)), max(1, round(cutout.height*scale)))
            fitted = cutout.resize(size, Image.Resampling.LANCZOS)
            image.alpha_composite(fitted, (x+(w-fitted.width)//2, y+(h-fitted.height)//2))
        return image

    def frame_emission(self, frame):
        if "emission" not in frame:
            return None
        image = self.image(frame["emission"]).rgba()
        if "rect" in frame:
            x, y, w, h = frame["rect"]
            image = image.crop((x, y, x + w, y + h))
        red, green, blue, alpha = image.split()
        if ImageChops.difference(red, green).getbbox() or ImageChops.difference(red, blue).getbbox():
            raise ValueError("Emission must be a grayscale mask: " + frame["id"])
        return ImageChops.multiply(red, alpha)

    def sprite(self, resolved):
        scale = positive(resolved.get("pixelsPerUnit"), "pixelsPerUnit")
        frames = resolved.get("frames")
        if not isinstance(frames, list) or not 1 <= len(frames) <= 512:
            raise ValueError("Sprite requires 1..512 explicitly named frames")
        seen = set()
        for frame in frames:
            identifier(frame.get("id"))
            if frame["id"] in seen:
                raise ValueError("Duplicate frame")
            seen.add(frame["id"])
            image = self.depend(frame.get("image", ""))
            if self.export_map is not None:
                record = self.export_map["images"].get(frame["image"], {})
                if not isinstance(record, dict) or record.get("sha256") != digest(image) or not record.get("artboard"):
                    raise ValueError("Illustrator export missing or modified: " + frame["image"])
            width, height = self.image(frame).size
            if "emission" in frame and self.image(frame["emission"]).size != (width, height):
                raise ValueError("Emission must share the source frame canvas: " + frame["id"])
            rect = frame.get("rect", [0, 0, width, height])
            if (not isinstance(rect, list) or len(rect) != 4 or any(type(v) is not int for v in rect)
                    or min(rect[:2]) < 0 or min(rect[2:]) <= 0
                    or rect[0] + rect[2] > width or rect[1] + rect[3] > height):
                raise ValueError("Frame rectangle escapes its source")
            if "subject" in frame:
                subject = frame["subject"]
                self.depend(subject["image"])
                x, y, w, h = subject["rect"]
                if w < 1 or h < 1 or x+w > rect[2] or y+h > rect[3]:
                    raise ValueError("Inventory subject rectangle escapes its frame")
            pivot = frame.get("pivot", [0.5, 0.5])
            if (not isinstance(pivot, list) or len(pivot) != 2
                    or any(type(v) not in (int, float) or not math.isfinite(v) or not 0 <= v <= 1 for v in pivot)):
                raise ValueError("Pivot must be normalized")
        result = {"frames": frames, "pixelsPerUnit": scale}
        tracks = {}
        for frame in frames:
            if frame["image"].endswith(".draw.json.gz"):
                sheet = self.images[frame["image"]]
                track = sheet.tracks.get(frame.get("element"))
                if track:
                    tracks[frame["id"]] = track
        if tracks:
            result["frameTracks"] = tracks
        if "assembly" in resolved:
            result["assembly"] = assembly(resolved, seen)
        if "animations" in resolved:
            result["animations"] = animations(resolved, seen)
        if "attachment" in resolved:
            result["attachment"] = attachment(resolved, seen)
        else:
            attachment(resolved, seen)
        return result

    def audio(self, resolved):
        if "engine" in resolved:
            from .engine_audio import resolve
            return resolve(self, resolved["engine"])
        import wave
        sounds = resolved.get("sounds")
        if not isinstance(sounds, list) or not 1 <= len(sounds) <= 64:
            raise ValueError("Audio requires 1..64 named PCM WAV recordings")
        seen = set()
        for sound in sounds:
            identifier(sound.get("id"))
            if sound["id"] in seen:
                raise ValueError("Duplicate sound id")
            seen.add(sound["id"])
            path = self.depend(sound.get("file", ""))
            if path.suffix.lower() != ".wav":
                raise ValueError("Audio delivery currently supports PCM WAV")
            with wave.open(str(path), "rb") as stream:
                if stream.getcomptype() != "NONE" or stream.getnframes() == 0:
                    raise ValueError("Uncompressed nonempty WAV required")
        return {"sounds": sounds}
