"""Save/edit/delete exact revision-bound remarks and their frozen captures."""
import base64
from datetime import datetime, timezone
import hashlib
import json
import math
from pathlib import Path
import re
import struct
import uuid
from paths import write_json


class RemarkConflict(ValueError):
    pass


class Remarks:
    VIEW_FIELDS = ("asset", "revision", "configuration", "view", "contours", "source_hash", "space_id", "entry", "label")

    def __init__(self, storage):
        self.storage = storage
        self.root = storage.directory / "attachments"
        self.reconcile()

    def list(self, asset=None, namespace="user"):
        notes = [self._public(row) for row in self.storage.remarks(namespace=namespace)]
        return [note for note in notes if not asset or any(view.get("asset") == asset or
                any(actor.get("asset") == asset for actor in view.get("view", {}).get("characters", []))
                for view in note.get("views", [note]))]

    def _public(self, row):
        body = json.loads(row["body"])
        if "views" in body:
            body["views"] = [{**view, "capture_url": "/api/remarks/" + row["id"] + "/capture?view=" + str(index)}
                             for index, view in enumerate(body["views"])]
        return {**body, "version": row["version"], "updated_at": row["updated"],
                "capture_url": "/api/remarks/" + row["id"] + "/capture"}

    def validate(self, note):
        if not isinstance(note, dict):
            raise ValueError("Invalid remark")
        if str(uuid.UUID(note.get("id", ""))) != note["id"]:
            raise ValueError("Invalid remark id")
        if note.get("namespace", "user") not in ("user", "automation"):
            raise ValueError("Invalid remark namespace")
        if not re.fullmatch(r"[a-z0-9-]+(?:/[a-z0-9-]+)+", note.get("asset", "")):
            raise ValueError("Invalid asset")
        if not re.fullmatch(r"[a-f0-9]{64}", note.get("revision", "")):
            raise ValueError("Exact delivered revision required")
        text = note.get("text", "")
        if not isinstance(text, str) or len(text) > 6000:
            raise ValueError("Invalid optional text")
        contours = note.get("contours")
        if not isinstance(contours, list) or not 1 <= len(contours) <= 64:
            raise ValueError("At least one contour required")
        for contour in contours:
            if not isinstance(contour, dict):
                raise ValueError("Invalid contour")
            points = contour.get("points")
            if not re.fullmatch(r"#[0-9a-fA-F]{6}", contour.get("color", "")):
                raise ValueError("Invalid contour color")
            if not isinstance(points, list) or not 3 <= len(points) <= 3000:
                raise ValueError("Invalid contour points")
            if any(not isinstance(point, list) or len(point) != 2 or
                   any(type(value) not in (int, float) or not math.isfinite(value) or not 0 <= value <= 1
                       for value in point) for point in points):
                raise ValueError("Contour coordinates must be normalized")
        view = note.get("view", {})
        if not isinstance(view, dict):
            raise ValueError("Invalid frozen view")
        if view.get("projection") != "2d" or not isinstance(view.get("viewport"), dict):
            raise ValueError("Frozen 2D projection and viewport required")
        if any(type(view["viewport"].get(key)) not in (int, float) or
               not math.isfinite(view["viewport"][key]) or not 0 < view["viewport"][key] <= 4096
               for key in ("width", "height")):
            raise ValueError("Invalid frozen viewport")
        image = base64.b64decode(note.get("capture", ""), validate=True)
        if not 64 <= len(image) <= 4_000_000 or image[:8] != b"\x89PNG\r\n\x1a\n":
            raise ValueError("A bounded PNG capture is required")
        width, height = struct.unpack(">II", image[16:24])
        if not 1 <= width <= 4096 or not 1 <= height <= 4096:
            raise ValueError("Capture dimensions exceed limits")
        import io
        from PIL import Image
        try:
            with Image.open(io.BytesIO(image)) as capture:
                capture.load()
        except (OSError, ValueError) as error:
            raise ValueError("PNG capture could not be decoded") from error
        return image

    def save(self, note):
        if not isinstance(note, dict):
            raise ValueError("Invalid remark")
        grouped = "views" in note
        snapshots = note.get("views", [note])
        if not isinstance(snapshots, list) or not 1 <= len(snapshots) <= 32 or any(not isinstance(view, dict) for view in snapshots):
            raise ValueError("A remark requires between 1 and 32 annotated views")
        images = []
        views = []
        for snapshot in snapshots:
            fields = {key: snapshot[key] for key in self.VIEW_FIELDS if key in snapshot}
            image = self.validate({**note, **fields, "capture": snapshot.get("capture", "")})
            images.append(image)
            views.append({**fields, "capture_sha256": hashlib.sha256(image).hexdigest()})
        if sum(map(len, images)) > 16_000_000:
            raise ValueError("Remark captures exceed the combined size limit")
        if grouped:
            for key in self.VIEW_FIELDS:
                if key in note and note[key] != views[0].get(key):
                    raise ValueError("Primary remark view does not match its first capture")
            note = {**note, **{key: value for key, value in views[0].items() if key != "capture_sha256"}}
        namespace = note.get("namespace", "user")
        body = {key: value for key, value in note.items() if key not in {"capture", "version", "capture_url", "capture_path", "updated_at", "views"}}
        if grouped:
            body["views"] = views
        body["namespace"] = namespace
        encoded = json.dumps(body, ensure_ascii=False, sort_keys=True, allow_nan=False)
        relatives = [Path(namespace) / note["id"] / (view["capture_sha256"] + ".png") for view in views]
        relative = relatives[0]
        old_captures = set()
        with self.storage.transaction() as database:
            old = database.execute("SELECT * FROM remarks WHERE id=?", (note["id"],)).fetchone()
            if old and old["body"] == encoded and old["capture"] == relative.as_posix():
                return {"ok": True, "saved": True, "id": old["id"], "version": old["version"], "unchanged": True}
            expected = note.get("version", 0)
            if (old and expected != old["version"]) or (not old and expected != 0):
                raise RemarkConflict("Remark changed since it was read")
            if old:
                previous = json.loads(old["body"])
                if any(previous.get(key) != body.get(key) for key in ("namespace", "asset", "revision", "configuration", "view", "source_hash", "space_id", "entry", "views")):
                    raise RemarkConflict("An existing remark cannot be rebound to another view or namespace")
            for path, image in zip(relatives, images):
                target = self.root / path
                target.parent.mkdir(parents=True, exist_ok=True)
                if not target.exists():
                    staging = target.with_suffix(".writing")
                    with staging.open("wb") as stream:
                        stream.write(image)
                        stream.flush()
                        import os
                        os.fsync(stream.fileno())
                    staging.replace(target)
            version = old["version"] + 1 if old else 1
            updated = datetime.now(timezone.utc).isoformat()
            database.execute("INSERT OR REPLACE INTO remarks VALUES(?,?,?,?,?,?,?)",
                             (note["id"], note["asset"], namespace, version, encoded, relative.as_posix(), updated))
            if old:
                old_captures = self._capture_paths(old)
        for path in old_captures - {path.as_posix() for path in relatives}:
            (self.root / path).unlink(missing_ok=True)
        return {"ok": True, "saved": True, "id": note["id"], "version": version,
                "capture_sha256": views[0]["capture_sha256"], "capture_count": len(views)}

    def delete(self, identifier, version):
        if str(uuid.UUID(identifier)) != identifier:
            raise ValueError("Invalid remark id")
        with self.storage.transaction() as database:
            row = database.execute("SELECT * FROM remarks WHERE id=?", (identifier,)).fetchone()
            if row and row["version"] != version:
                raise RemarkConflict("Remark changed since it was read")
            if row:
                database.execute("DELETE FROM remarks WHERE id=?", (identifier,))
            # A retry after a locked capture still owns this exact UUID folder,
            # even when the earlier SQL deletion was already committed.
            from paths import is_link
            remaining = []
            for namespace in ("user", "automation"):
                folder = self.root / namespace / identifier
                if not folder.exists():
                    continue
                if is_link(folder):
                    raise ValueError("Linked remark folder cannot be deleted")
                for path in folder.iterdir():
                    if is_link(path) or not re.fullmatch(r"[a-f0-9]{64}\.(png|writing)", path.name):
                        raise ValueError("Unexpected remark attachment")
                    try:
                        path.unlink()
                    except OSError:
                        remaining.append(path.relative_to(self.root).as_posix())
                if not any(folder.iterdir()):
                    folder.rmdir()
            if remaining:
                return {"ok": False, "deleted": False, "id": identifier,
                        "error": "Capture deletion incomplete; retry this remark id", "remaining": remaining}
        return {"ok": True, "deleted": True, "id": identifier, "already_absent": row is None}

    def _capture_paths(self, row):
        body = json.loads(row["body"])
        paths = {row["capture"]}
        for view in body.get("views", []):
            fingerprint = view.get("capture_sha256", "")
            if not re.fullmatch(r"[a-f0-9]{64}", fingerprint):
                raise ValueError("Invalid stored capture fingerprint")
            paths.add((Path(row["namespace"]) / row["id"] / (fingerprint + ".png")).as_posix())
        return paths

    def capture(self, identifier, index=0):
        with self.storage.lock:
            row = self.storage.connection.execute("SELECT * FROM remarks WHERE id=?", (identifier,)).fetchone()
        if not row:
            raise FileNotFoundError("Remark unavailable")
        views = json.loads(row["body"]).get("views")
        if type(index) is not int or index < 0 or index >= (len(views) if views else 1):
            raise ValueError("Remark capture index unavailable")
        if index == 0:
            return self.root / row["capture"]
        path = Path(row["namespace"]) / row["id"] / (views[index]["capture_sha256"] + ".png")
        if path.as_posix() not in self._capture_paths(row):
            raise ValueError("Invalid remark capture")
        return self.root / path

    def reconcile(self):
        with self.storage.lock:
            keep = set()
            for row in self.storage.connection.execute("SELECT * FROM remarks"):
                keep.update(self._capture_paths(row))
        if self.root.exists():
            for namespace in ("user", "automation"):
                directory = self.root / namespace
                if directory.exists():
                    for path in directory.glob("*/*"):
                        if path.is_file() and path.relative_to(self.root).as_posix() not in keep:
                            path.unlink()
                    for folder in directory.iterdir():
                        if folder.is_dir() and not any(folder.iterdir()):
                            folder.rmdir()
