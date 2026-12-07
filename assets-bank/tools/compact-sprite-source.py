"""Prepare optimized SVG/JSON in an owned space, preserving the original study."""
import argparse
import json
import sys
from pathlib import Path
from production.files import ROOT, contained, read_json
from production.source_compaction import compact_source
sys.path.insert(0, str(ROOT / "temporary-tool"))
from temporary_spaces import TemporarySpaces

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--source", required=True, type=Path)
parser.add_argument("--space-id", required=True)
parser.add_argument("--staging", action="store_true")
parser.add_argument("--visual", action="store_true", help="Normalize rigid paths with mandatory visible-error checks")
args = parser.parse_args()
space, _ = TemporarySpaces().read(args.space_id, active_only=True)
source = args.source.resolve(strict=True)
if not source.is_relative_to(ROOT): raise ValueError("Source must be owned by the production workspace")
body = read_json(contained(source, "asset.json"))
from production.files import asset_id
asset_id(body["id"])
destination = space / ("work/compact-source/staging" if args.staging else "sources") / body["id"]
report = compact_source(source, destination, visual=args.visual)
print(json.dumps({"ok": True, "source": str(destination), **report}))
