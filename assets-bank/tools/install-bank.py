"""Prepare the sole Unity skeleton's explicit admitted selection, without editor import."""
import json
from production.files import ROOT, read_json, write_json
from production.repository import Repository
selection = read_json(ROOT / "unity/bank-selection.json")
if selection.get("schema") != 1 or not isinstance(selection.get("assets"), list):
    raise SystemExit("Invalid bank selection")
repository = Repository()
results = [repository.install(asset) for asset in selection["assets"]]
receipt = ROOT / "unity/install-manifest.json"
if not receipt.exists():
    write_json(receipt, {"schema": 1, "assets": {}})
print(json.dumps({"ok": True, "installed": results, "editorValidated": False}))
