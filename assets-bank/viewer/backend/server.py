"""One authenticated Skirmball catalogue, frozen-review and level API."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from typing import cast
import hmac
import json
import mimetypes
import re
import sys
from urllib.parse import parse_qs, urlsplit
sys.dont_write_bytecode = True
from paths import ROOT, LOCAL, FRONT, read_json, contained
from storage import ViewerStorage
from catalog import Catalog
from wiki import read_wiki, WikiUnavailable
from remarks import Remarks, RemarkConflict
from production.levels import Levels, LevelConflict


class ViewerApplication:
    def __init__(self, root=ROOT, config=None):
        self.root = root
        self.config = config or read_json(root / "local/viewer/runtime/service.json")
        self.storage = ViewerStorage(root / "local/viewer")
        self.catalog = Catalog(root, self.storage, self.config["admin_token"])
        self.remarks = Remarks(self.storage)
        self.levels = Levels(root / "local/viewer/levels", root / "levels")


class ViewerHandler(BaseHTTPRequestHandler):
    @property
    def app(self):
        return cast("ViewerServer", self.server).application

    def log_message(self, format: str, *args: object) -> None:
        pass

    def respond(self, status, value):
        body = json.dumps(value, ensure_ascii=False, allow_nan=False).encode()
        self.headers_for(status, "application/json", len(body))
        if self.command != "HEAD":
            self.wfile.write(body)

    def headers_for(self, status, content_type, length, extra=None):
        self.send_response(status)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(length))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.send_header("Referrer-Policy", "no-referrer")
        origin = self.headers.get("Origin")
        if origin is not None and origin in self.app.config["origins"]:
            self.send_header("Access-Control-Allow-Origin", origin)
            self.send_header("Vary", "Origin")
            self.send_header("Access-Control-Allow-Headers", "Authorization,Content-Type,Range")
            self.send_header("Access-Control-Allow-Methods", "GET,HEAD,POST,DELETE,OPTIONS")
        for key, value in (extra or {}).items():
            self.send_header(key, str(value))
        self.end_headers()

    def authorized(self, admin=False):
        origin = self.headers.get("Origin")
        if origin and origin not in self.app.config["origins"]:
            self.respond(403, {"ok": False, "error": "Origin refused"})
            return False
        expected = self.app.config["admin_token" if admin else "token"]
        if not hmac.compare_digest(self.headers.get("Authorization", ""), "Bearer " + expected):
            self.respond(401, {"ok": False, "error": "Authentication required"})
            return False
        return True

    def do_OPTIONS(self):
        if self.headers.get("Origin") not in self.app.config["origins"]:
            return self.respond(403, {"error": "Origin refused"})
        self.headers_for(204, "text/plain", 0)

    def do_HEAD(self):
        self.do_GET()

    def do_GET(self):
        self.dispatch(False)

    def do_POST(self):
        self.dispatch(True)

    def do_DELETE(self):
        self.dispatch(True)

    def body(self):
        length = int(self.headers.get("Content-Length", "0"))
        if not 0 < length <= 24_000_000:
            raise ValueError("Bounded JSON body required")
        return json.loads(self.rfile.read(length))

    def dispatch(self, mutation):
        url = urlsplit(self.path)
        path = url.path
        query = {key: values[-1] for key, values in parse_qs(url.query).items()}
        try:
            if path == "/health" and not mutation:
                return self.respond(200, {"ok": True, "service": "skirmball-viewer", "medium": "2d"})
            if path.startswith("/media/") and not mutation:
                resource = self.app.catalog.media(path[7:], int(query.get("expires", "0")), query.get("signature", ""))
                return self.stream(resource)
            if not path.startswith("/api/"):
                return self.respond(404, {"error": "Route unavailable"})
            if not self.authorized():
                return
            if path == "/api/catalog" and not mutation:
                return self.respond(200, self.app.catalog.public())
            if path == "/api/wiki" and not mutation:
                return self.respond(200, read_wiki())
            if path.startswith("/api/resources/") and not mutation:
                return self.stream(self.app.catalog.resource(path[15:]))
            if path == "/api/remarks":
                if not mutation:
                    return self.respond(200, {"notes": self.app.remarks.list(query.get("asset"), query.get("namespace", "user"))})
                if self.command == "POST":
                    return self.respond(200, self.app.remarks.save(self.body()))
            match = re.fullmatch(r"/api/remarks/([a-f0-9-]+)(/capture)?", path)
            if match:
                if not mutation and match[2]:
                    return self.stream(self.app.remarks.capture(match[1], int(query.get("view", "0"))))
                if self.command == "DELETE" and not match[2]:
                    return self.respond(200, self.app.remarks.delete(match[1], int(query.get("version", "0"))))
            if path == "/api/levels":
                if not mutation:
                    return self.respond(200, {"levels": self.app.levels.list()})
                if self.command == "POST":
                    body = self.body()
                    return self.respond(200, self.app.levels.save(body["level"], body.get("expected")))
            if path.startswith("/api/levels/") and not mutation:
                return self.respond(200, self.app.levels.read(path[12:]))
            self.respond(404, {"error": "Route unavailable"})
        except WikiUnavailable:
            self.respond(503, {"error": "La base du wiki est indisponible."})
        except (RemarkConflict, LevelConflict) as error:
            self.respond(409, {"ok": False, "error": str(error)})
        except FileNotFoundError:
            self.respond(404, {"ok": False, "error": "Resource unavailable"})
        except (ValueError, KeyError, TypeError, OSError) as error:
            self.respond(400, {"ok": False, "error": str(error)})

    def stream(self, path):
        length = path.stat().st_size
        start, end, status = 0, length - 1, 200
        requested = self.headers.get("Range")
        if requested:
            match = re.fullmatch(r"bytes=(\d*)-(\d*)", requested)
            if not match or not any(match.groups()):
                return self.headers_for(416, "text/plain", 0, {"Content-Range": "bytes */" + str(length)})
            first, last = match.groups()
            if first:
                start = int(first)
                end = min(int(last), end) if last else end
            else:
                start = max(0, length - int(last))
            if start > end or start >= length:
                return self.headers_for(416, "text/plain", 0, {"Content-Range": "bytes */" + str(length)})
            status = 206
        extra = {"Accept-Ranges": "bytes"}
        if status == 206:
            extra["Content-Range"] = f"bytes {start}-{end}/{length}"
        self.headers_for(status, mimetypes.guess_type(path)[0] or "application/octet-stream", end - start + 1, extra)
        if self.command == "HEAD":
            return
        with path.open("rb") as stream:
            stream.seek(start)
            remaining = end - start + 1
            while remaining:
                block = stream.read(min(65536, remaining))
                if not block:
                    break
                self.wfile.write(block)
                remaining -= len(block)


class ViewerServer(ThreadingHTTPServer):
    application: ViewerApplication
    # One page of the selector can request up to 80 atlas thumbnails at once.
    request_queue_size = 128


if __name__ == "__main__":
    application = ViewerApplication()
    server = ViewerServer(("127.0.0.1", application.config["port"]), ViewerHandler)
    server.application = application
    server.serve_forever()
