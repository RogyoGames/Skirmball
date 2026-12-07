"""Shared entry points for preparation, publication, admission and installation."""
import argparse
import json
from .files import ROOT, read_json, write_json
from .repository import Repository
import sys
sys.path.insert(0, str(ROOT / "temporary-tool"))
from temporary_spaces import SpaceError


def main(action):
    parser = argparse.ArgumentParser(description=action)
    if action != "publish":
        if action == "admit":
            parser.add_argument("--asset", required=True, nargs="+")
        else:
            parser.add_argument("--asset", required=True)
        parser.add_argument("--space-id")
    args = parser.parse_args()
    try:
        repository = Repository()
        if action == "publish":
            document = repository.publish()
            result = {"ok": True, "entries": len(document["entries"]), "revision": document["revision"]}
        elif action == "register":
            if not args.space_id:
                raise ValueError("Proposal requires --space-id")
            manifest = repository.build(args.asset, args.space_id)
            import sys
            sys.path.insert(0, str(ROOT / "assets-bank/viewer/backend"))
            from storage import ViewerStorage
            storage = ViewerStorage(ROOT / "local/viewer")
            with storage.transaction() as connection:
                connection.execute("INSERT OR REPLACE INTO publications VALUES(?,?,?)",
                    (args.space_id, args.asset, json.dumps(manifest)))
            result = {"ok": True, "registered": True, "asset": args.asset, "revision": manifest["revision"]}
        elif action == "admit":
            if not args.space_id:
                raise ValueError("Admission requires --space-id")
            manifests = repository.admit_many(args.asset, args.space_id)
            records = [{"asset": item["id"], "revision": item["revision"]} for item in manifests]
            result = {"ok": True, "admitted": True, **(records[0] if len(records) == 1 else {"assets": records})}
        elif action == "install":
            result = repository.install(args.asset, args.space_id)
        else:
            manifest = repository.build(args.asset, args.space_id)
            if not args.space_id:
                repository.publish()
            result = {"ok": True, "asset": args.asset, "revision": manifest["revision"],
                      "configurations": len(manifest["configurations"])}
    except (ValueError, OSError, KeyError, SpaceError) as error:
        result = {"ok": False, "error": str(error)}
    print(json.dumps(result))
    raise SystemExit(0 if result["ok"] else 1)
