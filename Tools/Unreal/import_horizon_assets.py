"""Imports the Blender-generated HORIZON meshes into /Game/Horizon/Meshes (Unreal Editor 5.8).

Run in the editor: Tools → Execute Python Script → this file
(or Output Log → Cmd: py "<Projekt>/Tools/Unreal/import_horizon_assets.py").

Reads Art/Export/manifest.json written by Tools/Blender/build_assets.py, imports every FBX with
vertex colours, UCX collision and named material slots, then generates LODs. Re-running replaces
the meshes in place; the game picks them up automatically (with primitive fallbacks when missing).
"""
import json
import os

import unreal

DESTINATION = "/Game/Horizon/Meshes"
EXPORT_DIR = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "Export")
FBX_CVAR = "Interchange.FeatureFlags.Import.FBX"

# (screen size, triangle percent) per LOD; low-poly art needs only gentle reduction.
LODS = {
    "nature": [(1.0, 1.0), (0.4, 0.5), (0.15, 0.25)],
    "groundcover": [(1.0, 1.0), (0.12, 0.4)],
    "building": [(1.0, 1.0), (0.25, 0.6)],
}


def legacy_fbx_options():
    """Classic FBX importer options: keep vertex colours, slot names and UCX collision."""
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = ui.static_mesh_import_data
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    data.set_editor_property("generate_lightmap_u_vs", True)
    return ui


def set_lods(mesh, category):
    subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    options = unreal.StaticMeshReductionOptions()
    options.set_editor_property("auto_compute_lod_screen_size", False)
    settings = []
    for screen, percent in LODS.get(category, LODS["nature"]):
        s = unreal.StaticMeshReductionSettings()
        s.set_editor_property("percent_triangles", percent)
        s.set_editor_property("screen_size", screen)
        settings.append(s)
    options.set_editor_property("reduction_settings", settings)
    subsystem.set_lods(mesh, options)


def main():
    manifest_path = os.path.join(EXPORT_DIR, "manifest.json")
    if not os.path.exists(manifest_path):
        unreal.log_error(f"HORIZON: {manifest_path} not found – run Tools/Blender/build_assets.py first.")
        return
    with open(manifest_path, encoding="utf-8") as f:
        assets = json.load(f)["assets"]

    # The legacy FBX path honours FbxImportUI (UCX, vertex colours); restore Interchange afterwards.
    previous = unreal.SystemLibrary.get_console_variable_bool_value(FBX_CVAR)
    unreal.SystemLibrary.execute_console_command(None, f"{FBX_CVAR} 0")
    try:
        tasks = []
        for asset in assets:
            task = unreal.AssetImportTask()
            task.set_editor_property("filename", os.path.join(EXPORT_DIR, asset["file"]))
            task.set_editor_property("destination_path", DESTINATION)
            task.set_editor_property("destination_name", asset["name"])
            task.set_editor_property("replace_existing", True)
            task.set_editor_property("automated", True)
            task.set_editor_property("save", False)
            task.set_editor_property("options", legacy_fbx_options())
            tasks.append(task)
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    finally:
        unreal.SystemLibrary.execute_console_command(None, f"{FBX_CVAR} {1 if previous else 0}")

    for asset in assets:
        path = f"{DESTINATION}/{asset['name']}"
        mesh = unreal.EditorAssetLibrary.load_asset(path)
        if not mesh:
            unreal.log_error(f"HORIZON: import failed for {asset['name']}")
            continue
        set_lods(mesh, asset["category"])
        size = mesh.get_bounding_box().max - mesh.get_bounding_box().min
        expected = asset["size_cm"]
        if abs(size.z - expected[2]) > max(5.0, expected[2] * 0.1):
            unreal.log_warning(f"HORIZON: {asset['name']} height {size.z:.0f} cm, expected {expected[2]:.0f} cm (unit scale?)")
        unreal.EditorAssetLibrary.save_asset(path)
        unreal.log(f"HORIZON: imported {asset['name']} ({asset['triangles']} tris, slots {asset['slots']})")


main()
