"""Cook the full-court artwork with trilinear mip chains for the moving match camera."""
import importlib
from pathlib import Path
from typing import Any

ue: Any = importlib.import_module("unreal")
root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
folder = "/Game/StadiumMaterials"
for name in ("Court", "Markings"):
    task = ue.AssetImportTask()
    task.set_editor_property("filename", str(root / "Content" / "StadiumMedia" / (name + ".png")))
    task.set_editor_property("destination_path", folder)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    texture = ue.load_asset(folder + "/" + name)
    if texture is None:
        raise RuntimeError("Court layer import failed for " + name)
    texture.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_EDITOR_ICON)
    texture.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    texture.set_editor_property("filter", ue.TextureFilter.TF_TRILINEAR)
    texture.set_editor_property("address_x", ue.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", ue.TextureAddress.TA_CLAMP)
    texture.set_editor_property("never_stream", True)
    if not ue.EditorAssetLibrary.save_loaded_asset(texture, False):
        raise RuntimeError("Could not save mipmapped court layer " + name)
    ue.log("Skirmball saved court layer " + texture.get_path_name())
