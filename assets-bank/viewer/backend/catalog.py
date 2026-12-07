"""Read published metadata and active proposals; never build or hash on GET."""
import base64
import hashlib
import hmac
import json
import os
from pathlib import Path
from threading import Lock
import time
from urllib.parse import urlencode
from production.files import contained, read_json
from temporary_spaces import TemporarySpaces, SpaceError


class Catalog:
    def __init__(self, root, storage, secret):
        self.root = Path(root)
        self.storage = storage
        self.secret = secret
        self.bank_file_lock = Lock()
        self.bank_catalog_stamp = None
        self.bank_files = frozenset()

    def entries(self):
        path = self.root / "builds/viewer/catalog.json"
        bank = read_json(path)["entries"] if path.exists() else []
        return [{**entry, "source": "bank"} for entry in bank] + list(self.proposals())

    def proposals(self):
        for row in self.storage.publications():
            try:
                TemporarySpaces(self.root).read(row["space_id"], active_only=True)
                entry = json.loads(row["body"])
                yield {**entry, "source": "proposal"}
            except (SpaceError, ValueError, OSError):
                continue

    def published_bank_files(self):
        # Publication atomically replaces the catalogue. Pin one file handle
        # while reading so its identity and its contents describe the same revision.
        catalog = self.root / "builds/viewer/catalog.json"
        with self.bank_file_lock:
            try:
                stream = catalog.open("rb")
            except FileNotFoundError:
                return frozenset()
            with stream:
                stat = os.fstat(stream.fileno())
                stamp = (stat.st_dev, stat.st_ino, stat.st_mtime_ns, stat.st_size)
                if self.bank_catalog_stamp == stamp:
                    return self.bank_files
                data = stream.read()
            self.bank_files = frozenset(path for entry in json.loads(data)["entries"] for path in entry["files"])
            self.bank_catalog_stamp = stamp
            return self.bank_files

    def resource_key(self, relative):
        return base64.urlsafe_b64encode(relative.encode()).decode().rstrip("=")

    def public(self):
        entries = self.entries()
        organisation_path = self.root / "assets-bank/asset-organisation.json"
        organisation = read_json(organisation_path).get("assets", {}) if organisation_path.exists() else {}
        for entry in entries:
            entry["organisation"] = organisation.get(entry["id"], {})
            entry.pop("inputs", None)
            entry.pop("files", None)
            entry.pop("delivery", None)
            if 'package' in entry:
                entry['packageUrl']='/api/resources/'+self.resource_key(entry.pop('package'))
            for configuration in entry["configurations"]:
                for item in [*configuration.get("frames", configuration.get("sounds", [])), *configuration.get("atlases", [])]:
                    key = self.resource_key(item.pop("path"))
                    item["url"] = "/api/resources/" + key
                    if "emission" in item:
                        item["emissionUrl"] = "/api/resources/" + self.resource_key(item.pop("emission"))
                    if entry["kind"] == "audio":
                        expires = int(time.time()) + 8 * 3600
                        signature = self.signature(key, expires)
                        item["url"] = "/media/" + key + "?" + urlencode({"expires": expires, "signature": signature})
        return {"schema": 1, "entries": entries}

    def resource(self, key):
        try:
            relative = base64.b64decode(key + "=" * (-len(key) % 4), altchars=b"-_", validate=True).decode("utf-8")
        except Exception as error:
            raise ValueError("Invalid resource key") from error
        # Only the externally published inventory is exposed. Source and private
        # manifests cannot be fetched, even if they share a generated directory.
        parts = Path(relative).parts
        if parts[:2] == ("builds", "assets"):
            published = relative in self.published_bank_files()
        elif len(parts) > 4 and parts[0] == "tmp" and parts[2:4] == ("builds", "assets"):
            published = any(relative in entry["files"] for entry in self.proposals())
        else:
            published = False
        if not published:
            raise FileNotFoundError("Resource not published")
        if Path(relative).suffix not in (".png", ".wav", ".zip"):
            raise ValueError("Unsupported resource")
        return contained(self.root, relative)

    def signature(self, key, expires):
        return hmac.new(self.secret.encode(), (key + ":" + str(expires)).encode(), hashlib.sha256).hexdigest()

    def media(self, key, expires, signature):
        if not int(time.time()) <= expires <= int(time.time()) + 8 * 3600:
            raise ValueError("Audio link expired")
        if not hmac.compare_digest(self.signature(key, expires), signature):
            raise ValueError("Audio signature refused")
        path = self.resource(key)
        if path.suffix != ".wav":
            raise ValueError("Audio resource required")
        return path
