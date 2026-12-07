"""Explicit repository paths shared by the viewer services."""
from pathlib import Path
import sys
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "assets-bank/tools"))
sys.path.insert(0, str(ROOT / "temporary-tool"))
from production.files import read_json, write_json, is_link, contained
from temporary_spaces import TemporarySpaces, SpaceError
LOCAL = ROOT / "local/viewer"
FRONT = ROOT / "builds/viewer"
