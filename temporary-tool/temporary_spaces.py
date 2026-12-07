"""Create and delete owned temporary spaces without interpreting their contents."""
from datetime import datetime, timezone
import json
import os
from pathlib import Path
import stat
import uuid


PROJECT_ROOT = Path(__file__).resolve().parents[1]


class SpaceError(Exception):
    def __init__(self, code, message, **details):
        super().__init__(message)
        self.code = code
        self.details = details

    def result(self):
        return {"ok": False, "error": {"code": self.code, "message": str(self), **self.details}}


def write_json(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    staging = path.with_name(path.name + ".writing")
    if staging.exists() and is_link(staging):
        raise SpaceError("UNSAFE_STAGING", "The JSON staging file cannot be a link.")
    with staging.open("w", encoding="utf-8", newline="\n") as stream:
        json.dump(value, stream, ensure_ascii=False, indent=2)
        stream.write("\n")
        stream.flush()
        os.fsync(stream.fileno())
    os.replace(staging, path)


def is_link(path):
    info = Path(path).lstat()
    return stat.S_ISLNK(info.st_mode) or bool(getattr(info, "st_file_attributes", 0) & 0x400)


class TemporarySpaces:
    def __init__(self, project_root=PROJECT_ROOT):
        self.project_root = Path(project_root).resolve()
        self.root = self.project_root / "tmp"

    def path(self, identifier):
        try:
            if str(uuid.UUID(identifier)) != identifier:
                raise ValueError("Noncanonical UUID")
        except (ValueError, TypeError, AttributeError):
            raise SpaceError("INVALID_ID", "Expected a canonical UUID space id.")
        if self.root.exists() and is_link(self.root):
            raise SpaceError("UNSAFE_ROOT", "The temporary root cannot be a link.")
        target = self.root / identifier
        if target.parent.resolve() != self.root or not self.root.resolve().is_relative_to(self.project_root):
            raise SpaceError("UNSAFE_ROOT", "The temporary root escaped the project.")
        if target.exists() and is_link(target):
            raise SpaceError("UNSAFE_SPACE", "The space root cannot be a link.")
        return target

    def read(self, identifier, active_only=False):
        target = self.path(identifier)
        marker = target / "space.json"
        try:
            if is_link(marker):
                raise ValueError("Linked ownership marker")
            record = json.loads(marker.read_text(encoding="utf-8"))
            if not isinstance(record, dict) or record.get("schema") != 1 or record.get("space_id") != identifier:
                raise ValueError("Ownership mismatch")
            if record.get("state") not in ("active", "deleting") or not record.get("purpose"):
                raise ValueError("Invalid ownership record")
        except (OSError, ValueError, TypeError) as error:
            raise SpaceError("UNOWNED_SPACE", "Missing or invalid space ownership marker.", path=str(target)) from error
        if active_only and record["state"] != "active":
            raise SpaceError("SPACE_DELETING", "The space is being deleted.", space_id=identifier)
        return target, record

    def create(self, purpose, identifier=None):
        if not isinstance(purpose, str) or not purpose.strip():
            raise SpaceError("INVALID_PURPOSE", "A nonempty purpose is required.")
        identifier = identifier or str(uuid.uuid4())
        target = self.path(identifier)
        if target.exists():
            _, record = self.read(identifier, active_only=True)
            if record["purpose"] != purpose.strip():
                raise SpaceError("PURPOSE_CONFLICT", "The retained id belongs to another purpose.")
            status = "already_exists"
        else:
            target.mkdir(parents=True)
            record = {"schema": 1, "space_id": identifier, "purpose": purpose.strip(),
                      "created_at": datetime.now(timezone.utc).isoformat(), "state": "active"}
            try:
                write_json(target / "space.json", record)
            except OSError:
                for child in target.iterdir():
                    if child.name == "space.json.writing":
                        child.unlink()
                target.rmdir()
                raise
            status = "created"
        return {"ok": True, "space_id": identifier, "path": str(target), "status": status}

    def delete(self, identifier):
        target = self.path(identifier)
        if not target.exists():
            return {"ok": True, "space_id": identifier, "path": str(target),
                    "status": "already_absent", "removed_bytes": 0}
        _, record = self.read(identifier)
        record["state"] = "deleting"
        removed = 0
        try:
            write_json(target / "space.json", record)
            for child in target.iterdir():
                if child.name != "space.json":
                    removed += self._remove(child, target)
            marker = target / "space.json"
            removed += marker.stat().st_size
            marker.unlink()
            try:
                target.rmdir()
            except OSError:
                write_json(marker, record)
                raise
        except (OSError, SpaceError) as error:
            remaining = []
            if target.exists():
                remaining = [str(item.relative_to(target)) for item in target.iterdir()][:50]
            raise SpaceError("DELETE_INCOMPLETE", "Space deletion did not complete; retry the same id.",
                             space_id=identifier, path=str(target), remaining=remaining,
                             removed_bytes=removed, reason=str(error)) from error
        if target.exists():
            raise SpaceError("DELETE_INCOMPLETE", "Space still exists.", path=str(target))
        return {"ok": True, "space_id": identifier, "path": str(target),
                "status": "deleted", "removed_bytes": removed}

    def _remove(self, path, target):
        if is_link(path) or not path.resolve().is_relative_to(target):
            raise SpaceError("UNSAFE_CHILD", "Refusing to follow a link or escaped path.", path=str(path))
        if path.is_dir():
            count = sum(self._remove(child, target) for child in path.iterdir())
            path.rmdir()
            return count
        size = path.stat().st_size
        path.unlink()
        return size
