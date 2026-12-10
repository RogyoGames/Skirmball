"""Import the playable arena's bank WAVs into platform-cookable Unreal sound waves."""
import importlib
import os
from pathlib import Path
from typing import Any

ue: Any = importlib.import_module("unreal")
root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())).parent
bank = root / "assets-bank/assets/audio/shutout-arena"
folder = "/Game/StadiumSound"
names = ["stands", "crowd-swell", "gate", "salvo", "plasma", "dash",
         *(f"rifle-{n}" for n in range(1, 4)), *(f"armor-{n}" for n in range(1, 4)),
         *(f"rapid-{n}" for n in range(1, 3)), *(f"heavy-{n}" for n in range(1, 3))]
missing_only = os.environ.get("SKIRMBALL_IMPORT_MISSING_ONLY") == "1"
tasks = []
for name in names:
    if missing_only and ue.EditorAssetLibrary.does_asset_exist(folder + "/" + name.replace("-", "_")):
        continue
    task = ue.AssetImportTask()
    task.filename = str(bank / (name + ".wav"))
    task.destination_path = folder
    task.destination_name = name.replace("-", "_")
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)
ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name in names:
    asset = ue.load_asset(folder + "/" + name.replace("-", "_"))
    if not isinstance(asset, ue.SoundWave):
        raise RuntimeError("Missing cooked sound wave for " + name)
    if asset.get_editor_property("looping") != (name == "stands"):
        asset.set_editor_property("looping", name == "stands")
        ue.EditorAssetLibrary.save_loaded_asset(asset)
ue.log("Skirmball match sound bank imported")
