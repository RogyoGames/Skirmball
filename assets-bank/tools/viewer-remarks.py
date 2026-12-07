"""Read persistent remarks or delete only the exact processed version."""
import argparse
import json
import sys
sys.dont_write_bytecode = True
from production.files import ROOT
sys.path.insert(0, str(ROOT / "assets-bank/viewer/backend"))
from storage import ViewerStorage
from remarks import Remarks
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("action", choices=["list", "delete"])
parser.add_argument("--asset")
parser.add_argument("--namespace", default="user", choices=["user", "automation"])
parser.add_argument("--id")
parser.add_argument("--version", type=int)
args = parser.parse_args()
storage = ViewerStorage()
try:
    service = Remarks(storage)
    if args.action == "list":
        result = {"ok": True, "notes": service.list(args.asset, args.namespace)}
    else:
        if not args.id or not args.version: raise ValueError("Exact --id and --version required")
        result = service.delete(args.id, args.version)
    print(json.dumps(result, ensure_ascii=False))
finally:
    storage.connection.close()
