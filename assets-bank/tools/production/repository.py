"""Build verified sprite atlases/audio deliveries and explicit read-only catalogues."""
from copy import deepcopy
import io
import shutil
import wave
from pathlib import Path
from .files import ROOT, asset_id, atomic_write, contained, digest, fingerprint, read_json, write_json
from .source import Source
from .sprite_image import SVG_RENDERER
from .sprite_atlas import PACKER, pack, emission_pages


class Repository:
    def __init__(self, root=ROOT):
        self.root = Path(root).resolve()
        self.bank = self.root / "assets-bank/assets"

    def space(self, identifier):
        import sys
        sys.path.insert(0, str(ROOT / "temporary-tool"))
        from temporary_spaces import TemporarySpaces
        return TemporarySpaces(self.root).read(identifier, active_only=True)[0]

    def build(self, asset, space=None, work_space=None):
        asset_id(asset)
        owner = self.space(space) if space else self.root
        source_root = owner / ("sources" if space else "assets-bank/assets")
        contained(source_root, asset + "/asset.json")
        source = Source(source_root / asset, self.root)
        if source.base["id"] != asset:
            raise ValueError("Asset identity differs from its directory")
        if not space and "authoring" in source.base:
            raise ValueError("AI study files are not bank inputs; compact the SVG source first")
        selections = source.selections()
        builder = {"version": 4}
        if source.base["kind"] == "sprite": builder["atlas"] = PACKER
        if any(path.endswith(".draw.json.gz") for path in source.inputs):
            from .canvas_source import RUNNER
            builder["canvasRenderer"] = [digest(RUNNER), digest(RUNNER.with_name("canvas_source.py"))]
            if any(any(t["type"] == "pigment-deposit" for t in image.resources)
                   for image in source.images.values() if hasattr(image, "resources")):
                builder["pigmentRenderer"] = digest(RUNNER.with_name("pigment.py"))
        if any("emission" in f for s in selections for f in s.get("frames", [])):
            builder["emissionAtlas"] = 1
        if any("subject" in f for s in selections for f in s.get("frames", [])):
            from PIL import __version__ as pillow_version
            builder["subjectCompositor"] = "contain-v3/pillow-" + pillow_version
        if any(Path(path).suffix.lower() == ".svg" for path in source.inputs): builder["svgRenderer"] = SVG_RENDERER
        revision = fingerprint({"builder": builder, "inputs": source.inputs, "selections": selections})
        output = owner / "builds/assets" / asset / revision
        manifest_path = contained(self.root, (output / "asset-manifest.json").relative_to(self.root), exists=False)
        configurations = self._configurations(source, selections, output)
        expected = {"schema": 1, "builder": builder, "id": asset, "name": source.base["name"], "kind": source.base["kind"],
                    "revision": revision, "space_id": space, "inputs": source.inputs, "configurations": configurations,
                    "delivery": (output / "delivery.json").relative_to(self.root).as_posix()}
        if source.base['kind']=='sprite':
            expected['package']=(output/'atlas.zip').relative_to(self.root).as_posix()
        cached = self._cached(manifest_path, expected, output)
        if cached is not None: return cached
        for selection, config in zip(selections, configurations):
            if "engine" in selection:
                from .engine_audio import prepare
                import sys
                sys.path.insert(0, str(ROOT / "temporary-tool"))
                from temporary_spaces import TemporarySpaces
                task = None if space or work_space else TemporarySpaces(self.root).create("Prepare recorded engine " + asset)
                work_owner = self.space(work_space) if work_space else owner
                work = work_owner / "work/engine-recording" / asset if task is None else Path(task["path"])
                prepare(source, selection, output, work / selection["variant"])
                if task is not None:
                    TemporarySpaces(self.root).delete(task["space_id"])
                continue
            if source.base["kind"] == "sprite":
                palette = {source.base["palette"][role]: color for role, color in selection["palette"].items()}
                images = []
                for frame in selection["frames"]:
                    images.append(source.frame_rgba(frame, palette))
                masks = ([source.frame_emission(f) for f in selection["frames"]]
                         if any("emission" in f for f in selection["frames"]) else None)
                pages, locations = pack(images, PACKER["maxSize"], PACKER["extrude"], emission=masks)
                companions = emission_pages(masks, pages, locations, PACKER["extrude"]) if masks is not None else []
                config["atlases"] = []
                for index, image in enumerate(pages):
                    directory = output / config["id"]
                    page = {"path": self._save_page(directory / f"atlas-{index}.png", image),
                            "width": image.width, "height": image.height}
                    if companions:
                        page["emission"] = self._save_page(directory / f"emission-{index}.png", companions[index])
                    config["atlases"].append(page)
                for frame, location in zip(config["frames"], locations):
                    frame.update({"path": config["atlases"][location["page"]]["path"],
                                  "rect": location["rect"], "offset": location["offset"]})
            else:
                for sound, delivery in zip(selection["sounds"], config["sounds"]):
                    atomic_write(contained(self.root, delivery["path"], exists=False), source.depend(sound["file"]).read_bytes())
        if any(digest(source.input_path(path)) != checksum for path, checksum in source.inputs.items()):
            raise ValueError("Source changed during preparation; retry the current source")
        write_json(contained(self.root, expected["delivery"], exists=False), self._runtime(expected, output))
        if expected['kind']=='sprite':
            from .atlas_package import create
            create(self.root, output, expected, [page[key] for config in configurations for page in config["atlases"]
                                                  for key in ("path", "emission") if key in page])
        files = {path: digest(contained(self.root, path)) for path in self._inventory(expected, output)}
        manifest = {**expected, "files": files}
        write_json(manifest_path, manifest)
        return manifest

    def _save_page(self, path, image):
        relative = path.relative_to(self.root).as_posix()
        stream = io.BytesIO()
        image.save(stream, format="PNG")
        atomic_write(contained(self.root, relative, exists=False), stream.getvalue())
        return relative

    def _configurations(self, source, selections, output):
        result = []
        for selection in selections:
            config = {k: v for k,v in selection.items() if k not in ("frames", "sounds", "palette", "engine")}
            if source.base["kind"] == "sprite":
                config["frames"] = []
                for frame in selection["frames"]:
                    width,height = frame["rect"][2:] if "rect" in frame else source.image(frame).size
                    config["frames"].append({"id": frame["id"], "width": width, "height": height,
                        "pivot": frame.get("pivot", [.5,.5]), **({"socket": frame["socket"]} if "socket" in frame else {})})
                    if "emission" in frame:
                        config["frames"][-1]["emissive"] = True
                        if "origin" in frame["emission"]:
                            config["frames"][-1]["emissionOrigin"] = frame["emission"]["origin"]
            else:
                config["sounds"] = []
                if "engine" in selection:
                    prefix = output / selection["id"] / "Resources/EngineAudio" / selection["engine"]["preset"]
                    config["enginePreset"] = (prefix / "preset.json").relative_to(self.root).as_posix()
                    config["sounds"] = [{"id": sound["id"], "path": (prefix / (sound["id"] + ".wav")).relative_to(self.root).as_posix(),
                        "duration": sound["frames"] / 48000, "sampleRate": 48000, "channels": 1} for sound in selection["sounds"]]
                    result.append(config)
                    continue
                for sound in selection["sounds"]:
                    with wave.open(str(source.depend(sound["file"])), "rb") as stream:
                        config["sounds"].append({"id": sound["id"],
                            "path": (output / selection["id"] / (sound["id"]+".wav")).relative_to(self.root).as_posix(),
                            "duration": stream.getnframes()/stream.getframerate(), "sampleRate": stream.getframerate(),
                            "channels": stream.getnchannels()})
            result.append(config)
        return result

    def _runtime(self, manifest, output):
        runtime = {key: deepcopy(manifest[key]) for key in ("schema", "id", "name", "kind", "revision", "configurations")}
        for config in runtime["configurations"]:
            if "enginePreset" in config:
                config["enginePreset"] = (self.root / config["enginePreset"]).relative_to(output).as_posix()
            for item in [*config.get("frames", config.get("sounds", [])), *config.get("atlases", [])]:
                item["path"] = (self.root / item["path"]).relative_to(output).as_posix()
                if "emission" in item:
                    item["emission"] = (self.root / item["emission"]).relative_to(output).as_posix()
        return runtime

    def _inventory(self, manifest, output):
        paths = {manifest["delivery"]}
        if manifest['kind']=='sprite':
            if manifest['package']!=(output/'atlas.zip').relative_to(self.root).as_posix():raise ValueError('Unexpected atlas archive')
            paths.add(manifest['package'])
        for config in manifest["configurations"]:
            if manifest["kind"] == "audio":
                if "enginePreset" in config:
                    paths.add(config["enginePreset"])
                paths.update(item["path"] for item in config["sounds"])
                continue
            atlases = config["atlases"]
            if not isinstance(atlases, list) or not 1 <= len(atlases) <= len(config["frames"]):
                raise ValueError("Invalid atlas inventory")
            pages = {}
            emissive = any(frame.get("emissive") for frame in config["frames"])
            for index, page in enumerate(atlases):
                path = (output / config["id"] / f"atlas-{index}.png").relative_to(self.root).as_posix()
                fields = {"path", "width", "height"}
                if emissive:
                    mask = (output / config["id"] / f"emission-{index}.png").relative_to(self.root).as_posix()
                    if page.get("emission") != mask:
                        raise ValueError("Unexpected emission atlas")
                    paths.add(mask)
                    fields.add("emission")
                if page["path"] != path or set(page) != fields:
                    raise ValueError("Unexpected atlas page")
                if any(type(page[key]) is not int or not 1 <= page[key] <= PACKER["maxSize"] for key in ("width", "height")):
                    raise ValueError("Invalid atlas dimensions")
                pages[path] = page; paths.add(path)
            for frame in config["frames"]:
                page = pages[frame["path"]]
                rect, offset = frame["rect"], frame["offset"]
                if len(rect) != 4 or len(offset) != 2 or any(type(v) is not int for v in [*rect,*offset]):
                    raise ValueError("Invalid trimmed frame")
                x,y,w,h = rect; ox,oy = offset
                if min(x,y,ox,oy) < 0 or min(w,h) < 1 or x+w > page["width"] or y+h > page["height"] \
                        or ox+w > frame["width"] or oy+h > frame["height"]:
                    raise ValueError("Trimmed frame escapes its page or original canvas")
        return paths

    def _cached(self, path, expected, output):
        try:
            cached = read_json(path)
            base = deepcopy(cached)
            base.pop("files", None)
            if expected["kind"] == "sprite":
                for config in base["configurations"]:
                    config.pop("atlases", None)
                    for frame in config["frames"]:
                        for key in ("path", "rect", "offset"): frame.pop(key, None)
            if base != expected: return None
            paths = self._inventory(cached, output)
            if set(cached["files"]) != paths: return None
            for relative in paths:
                target = contained(self.root, relative, exists=False)
                if digest(target) != cached["files"][relative]: return None
            if read_json(contained(self.root, cached["delivery"])) != self._runtime(cached, output): return None
            return cached
        except (OSError, ValueError, KeyError, TypeError, AttributeError):
            return None

    def publish(self):
        entries = [self.build(path.parent.relative_to(self.bank).as_posix()) for path in sorted(self.bank.glob("*/*/asset.json"))]
        document = {"schema": 1, "entries": entries, "revision": fingerprint(entries)}
        path = contained(self.root, "builds/viewer/catalog.json", exists=False)
        try: unchanged = read_json(path) == document
        except (OSError, ValueError): unchanged = False
        if not unchanged: write_json(path, document)
        return document

    def admit(self, asset, space):
        return self.admit_many([asset], space)[0]

    def admit_many(self, assets, space):
        if not assets or len(set(assets)) != len(assets): raise ValueError("Admission requires distinct asset ids")
        for asset in assets:
            asset_id(asset)
            contained(self.root, "assets-bank/assets/"+asset+"/asset.json", exists=False)
            if (self.bank/asset).exists(): raise ValueError("Admission does not overwrite an existing source")
        manifests = [self.build(asset, space) for asset in assets]
        if any(any(Path(path).suffix.lower() == ".ai" for path in item["inputs"]) for item in manifests):
            raise ValueError("AI study files are not bank inputs; compact the SVG source before admission")
        admitted = []
        for manifest in manifests:
            asset = manifest["id"]
            source = self.space(space)/"sources"/asset
            target = self.bank/asset
            target.parent.mkdir(parents=True, exist_ok=True); target.mkdir()
            for relative, checksum in manifest["inputs"].items():
                if relative.startswith("@project/"):
                    if digest(contained(self.root, relative[len("@project/"):])) != checksum:
                        raise ValueError("Shared engine input changed during admission")
                    continue
                original = contained(source, relative)
                destination = contained(target, relative, exists=False)
                destination.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(original, destination)
                if digest(destination) != checksum: raise ValueError("Admitted source differs from reviewed source: "+relative)
            admitted.append(self._transfer_delivery(manifest, space))
        self.publish()
        return admitted

    def _transfer_delivery(self, manifest, space):
        source = self.space(space)/"builds/assets"/manifest["id"]/manifest["revision"]
        output = self.root/"builds/assets"/manifest["id"]/manifest["revision"]
        manifest_path = contained(self.root, (output/"asset-manifest.json").relative_to(self.root), exists=False)
        admitted = deepcopy(manifest); admitted["space_id"] = None; admitted["files"] = {}
        paths = {}
        for relative, checksum in manifest["files"].items():
            original = contained(self.root, relative)
            destination = contained(output, original.relative_to(source), exists=False)
            destination.parent.mkdir(parents=True, exist_ok=True); shutil.copy2(original, destination)
            if digest(destination) != checksum: raise ValueError("Admitted delivery differs from reviewed delivery: "+relative)
            rebased = destination.relative_to(self.root).as_posix()
            paths[relative] = rebased; admitted["files"][rebased] = checksum
        admitted["delivery"] = paths[manifest["delivery"]]
        if 'package' in admitted:admitted['package']=paths[manifest['package']]
        for config in admitted["configurations"]:
            if "enginePreset" in config:
                config["enginePreset"] = paths[config["enginePreset"]]
            for item in [*config.get("frames", config.get("sounds", [])), *config.get("atlases", [])]:
                item["path"] = paths[item["path"]]
                if "emission" in item:
                    item["emission"] = paths[item["emission"]]
        write_json(manifest_path, admitted)
        return admitted

    def install(self, asset, space=None):
        if space: raise ValueError("Unity installation accepts admitted bank source only")
        from .installation import install
        return install(self, self.build(asset))
