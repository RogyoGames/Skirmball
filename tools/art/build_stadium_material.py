"""Build the cooked Canvas material from the versioned stadium shader in Unreal Editor."""
import importlib
from pathlib import Path
from typing import Any

# Unreal supplies these reflected classes inside the running editor.
ue: Any = importlib.import_module("unreal")
lib = ue.MaterialEditingLibrary
package = "/Game/StadiumMaterials"
name = "M_StadiumLook"
material = ue.load_asset(package + "/" + name)
if material is None:
    material = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, package, ue.Material, ue.MaterialFactoryNew())
if material is None:
    raise RuntimeError("Could not create the stadium material")
lib.delete_all_material_expressions(material)
material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("two_sided", True)
custom = lib.create_material_expression(material, ue.MaterialExpressionCustom, 0, 0)
custom.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT4)
source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "Shaders" / "StadiumLook.hlsl"
custom.set_editor_property("code", source.read_text(encoding="utf-8"))
names = ["UV", "Art", "Stage", "Field", "Rect", "CueData", "TeamColor", "Mode"]
ports = []
for key in names:
    port = ue.CustomInput()
    port.set_editor_property("input_name", key)
    ports.append(port)
custom.set_editor_property("inputs", ports)
for index, key in enumerate(names):
    cls = (ue.MaterialExpressionTextureCoordinate if key == "UV" else
           ue.MaterialExpressionTextureObjectParameter if key in ("Art", "Stage", "Field") else
           ue.MaterialExpressionScalarParameter if key == "Mode" else ue.MaterialExpressionVectorParameter)
    node = lib.create_material_expression(material, cls, -500, index * 130)
    if key != "UV":
        node.set_editor_property("parameter_name", key)
    if key in ("Art", "Stage", "Field"):
        node.set_editor_property("texture", ue.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
    output = "RGBA" if key in ("Rect", "CueData") else ""
    if not lib.connect_material_expressions(node, output, custom, key):
        raise RuntimeError("Could not connect " + key)
for prop, alpha in [(ue.MaterialProperty.MP_EMISSIVE_COLOR, False), (ue.MaterialProperty.MP_OPACITY, True)]:
    mask = lib.create_material_expression(material, ue.MaterialExpressionComponentMask, 350, 170 if alpha else 0)
    for channel in "rgba":
        mask.set_editor_property(channel, (channel == "a") == alpha)
    if not lib.connect_material_expressions(custom, "", mask, ""):
        raise RuntimeError("Could not connect the custom colour output")
    if not lib.connect_material_property(mask, "", prop):
        raise RuntimeError("Could not connect the material output")
lib.recompile_material(material)
if not ue.EditorAssetLibrary.save_loaded_asset(material, only_if_is_dirty=False):
    raise RuntimeError("Could not save " + name)
ue.log("Skirmball stadium material saved")
