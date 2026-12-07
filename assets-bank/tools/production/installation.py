"""Prepare an ignored Unity copy from admitted bank deliveries; no editor launch."""
import uuid
from .files import atomic_write, digest, read_json, write_json

# Stable package namespace keeps meta identity independent of delivery revision.
IDENTITY = uuid.UUID("55c1245a-ea99-4cb5-a4bb-911d5883b4fa")


def install(repository, manifest):
    root = repository.root
    directory = root / "unity/Assets/InstalledBank"
    receipt_path = root / "unity/install-manifest.json"
    receipt = read_json(receipt_path) if receipt_path.exists() else {"schema": 1, "assets": {}}
    asset = manifest["id"]
    prior = receipt["assets"].get(asset, {})
    files = {}
    output = (root / manifest["delivery"]).parent
    pages = [page for config in manifest["configurations"] for page in config.get("atlases", [])]
    emission = {page["emission"] for page in pages if "emission" in page}
    texture_limits = {page[key]: max(2048, 1 << (max(page["width"], page["height"])-1).bit_length())
                      for page in pages
                      for key in ("path", "emission") if key in page}
    for path in sorted(manifest["files"]):
        if path==manifest.get('package'):continue
        source = root / path
        relative = asset + "/" + source.relative_to(output).as_posix()
        target = directory / relative
        atomic_write(target, source.read_bytes())
        guid = uuid.uuid5(IDENTITY, relative).hex
        meta = "fileFormatVersion: 2\nguid: " + guid + "\n"
        if source.suffix == ".png":
            linear = "    sRGBTexture: 0\n" if path in emission else ""
            transparency = 0 if path in emission else 1
            meta += ("TextureImporter:\n  serializedVersion: 13\n  mipmaps:\n    enableMipMap: 0\n"
                     + linear + "  isReadable: 0\n  textureType: 0\n  spriteMode: 0\n"
                     f"  npotScale: 0\n  textureCompression: 0\n  alphaIsTransparency: {transparency}\n")
            if path in texture_limits:
                # Unity 6 uses the default platform entry when importing the actual texture.
                limit = texture_limits[path]
                meta += (f"  maxTextureSize: {limit}\n  platformSettings:\n"
                         "  - serializedVersion: 4\n    buildTarget: DefaultTexturePlatform\n"
                         f"    maxTextureSize: {limit}\n    textureFormat: -1\n"
                         "    textureCompression: 0\n    overridden: 0\n")
        atomic_write(target.with_name(target.name + ".meta"), meta.encode())
        files[relative] = {"sha256": digest(target), "guid": guid}
    # Remove only previously receipted obsolete paths of this same asset.
    for relative in set(prior.get("files", {})) - set(files):
        from .files import contained
        target = contained(directory, relative, exists=False)
        target.unlink(missing_ok=True)
        target.with_name(target.name + ".meta").unlink(missing_ok=True)
    receipt["assets"][asset] = {"revision": manifest["revision"], "files": files}
    write_json(receipt_path, receipt)
    return {"ok": True, "asset": asset, "revision": manifest["revision"], "files": len(files), "editorValidated": False}
