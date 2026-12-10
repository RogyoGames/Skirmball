"""Cook the full-court art and the linear data maps used by the stadium lighting desk."""
import importlib
from pathlib import Path
from typing import Any

ue: Any = importlib.import_module("unreal")
root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
folder = "/Game/StadiumMaterials"
for name in ("Court", "Markings", "LightCircuits", "WallFixtures"):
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
    texture.set_editor_property("srgb", name == "Court")
    data_map = name in ("LightCircuits", "WallFixtures")
    texture.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_NO_MIPMAPS if data_map else ue.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    texture.set_editor_property("filter", ue.TextureFilter.TF_BILINEAR if data_map else ue.TextureFilter.TF_TRILINEAR)
    texture.set_editor_property("address_x", ue.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", ue.TextureAddress.TA_CLAMP)
    texture.set_editor_property("never_stream", True)
    if not ue.EditorAssetLibrary.save_loaded_asset(texture, False):
        raise RuntimeError("Could not save court layer " + name)
    ue.log("Skirmball saved court layer " + texture.get_path_name())
