"""Serve the published inventory and real API with isolated writable test records."""
import argparse
import os
from pathlib import Path
import secrets
import sys
from urllib.parse import urlsplit

ROOT = Path(__file__).resolve().parents[3]
sys.path[:0] = [str(ROOT / "temporary-tool"), str(ROOT / "assets-bank/tools"), str(ROOT / "assets-bank/viewer/backend")]
from temporary_spaces import TemporarySpaces, write_json
from server import ViewerApplication, ViewerHandler, ViewerServer
from production.files import read_json

args = argparse.ArgumentParser()
args.add_argument("--space-id", required=True)
args.add_argument("--staged", action="store_true")
flags = args.parse_args()
space, _ = TemporarySpaces().read(flags.space_id, active_only=True)
frontend = (space if flags.staged else ROOT) / "builds/viewer"
files = set(read_json(frontend / "preview-share.json")["files"])

class Handler(ViewerHandler):
    def end_headers(self):
        self.send_header("Content-Security-Policy", "sandbox allow-scripts allow-same-origin allow-forms allow-pointer-lock allow-downloads; default-src 'self' data: blob: https: http:; script-src 'self' 'unsafe-inline' 'unsafe-eval' https: http:; style-src 'self' 'unsafe-inline' data: blob: https: http:; worker-src 'self' blob:; frame-src 'none'; form-action 'none'; frame-ancestors 'self'")
        super().end_headers()

    def do_GET(self):
        name = urlsplit(self.path).path.lstrip("/") or "index.html"
        if name == "connection.json":
            return self.respond(200, {"endpoint": endpoint, "token": config["token"]})
        if name in files:
            return self.stream(frontend / name)
        return super().do_GET()

server = ViewerServer(("127.0.0.1", 0), Handler)
endpoint = "http://127.0.0.1:" + str(server.server_port)
config = {"token": secrets.token_urlsafe(32), "admin_token": secrets.token_urlsafe(32), "origins": [endpoint]}
app = ViewerApplication(space / "work", config)
app.catalog.root = ROOT
app.levels.starters = ROOT / "levels"
server.application = app
write_json(space / "runtime/fixture-host.json", {"url": endpoint + "/", "pid": os.getpid()})
server.serve_forever()
