"""Bounded source paths, stable JSON and atomic authored/generated writes."""
import hashlib
import json
import os
from pathlib import Path
import re
import tempfile

ROOT = Path(__file__).resolve().parents[3]
FAMILIES = ("buildings", "vehicles", "characters", "props", "boats", "planes", "terrain", "effects", "audio", "ui")


def identifier(value):
    if not isinstance(value, str) or not re.fullmatch(r"[a-z0-9]+(?:-[a-z0-9]+)*", value):
        raise ValueError("Expected a lower-case kebab identifier")
    return value


def asset_id(value):
    pieces = value.split("/") if isinstance(value, str) else []
    if len(pieces) != 2 or pieces[0] not in FAMILIES:
        raise ValueError("Expected family/asset")
    identifier(pieces[1])
    return value


def contained(root, relative, exists=True):
    if is_link(Path(root)):
        raise ValueError("Linked production root refused")
    root = Path(root).resolve()
    candidate = root / relative
    if Path(relative).is_absolute() or ".." in Path(relative).parts:
        raise ValueError("Relative contained path required")
    current = candidate
    while current != root:
        if is_link(current):
            raise ValueError("Linked production paths are refused")
        current = current.parent
    resolved = candidate.resolve()
    if not resolved.is_relative_to(root) or (exists and not resolved.is_file()):
        raise ValueError("Production file unavailable")
    return resolved


def read_json(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def encoded(value):
    return json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False, indent=2).encode("utf-8") + b"\n"


def fingerprint(value):
    return hashlib.sha256(encoded(value)).hexdigest()


def digest(path):
    result = hashlib.sha256()
    with Path(path).open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(block)
    return result.hexdigest()


def is_link(path):
    try:
        return bool(path.lstat().st_file_attributes & 0x400) if os.name == "nt" else path.is_symlink()
    except FileNotFoundError:
        return False


def write_json(path, value):
    atomic_write(path, encoded(value))


def atomic_write(path, content):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    handle, temporary = tempfile.mkstemp(prefix=path.name + "-", suffix=".writing", dir=path.parent)
    try:
        with os.fdopen(handle, "wb") as stream:
            stream.write(content)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
    finally:
        Path(temporary).unlink(missing_ok=True)
