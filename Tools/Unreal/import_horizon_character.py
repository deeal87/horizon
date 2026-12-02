"""Imports the modular HORIZON player character into /Game/Horizon/Characters (Unreal Editor 5.8).

Run in the editor: Tools → Execute Python Script → this file.
Reads Art/Export/Character/manifest.json (Tools/Blender/build_character.py): imports SKM_Body first (creates the
skeleton), every other part onto that skeleton (with the "Build" morph target), then all animations.
Re-running replaces the assets in place. The game picks them up via Project Settings → Horizon Character.
"""
import json
import os

import unreal

DESTINATION = "/Game/Horizon/Characters"
SOURCE = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Art", "Export", "Character")
FBX_CVAR = "Interchange.FeatureFlags.Import.FBX"


def options(kind, skeleton=None):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    if kind == "mesh":
        ui.set_editor_property("import_mesh", True)
        ui.set_editor_property("import_as_skeletal", True)
        ui.set_editor_property("import_animations", False)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
        data = ui.skeletal_mesh_import_data
        data.set_editor_property("import_morph_targets", True)
        data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    else:
        ui.set_editor_property("import_mesh", False)
        ui.set_editor_property("import_animations", True)
        ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
        ui.set_editor_property("original_import_type", unreal.FBXImportType.FBXIT_ANIMATION)
        ui.anim_sequence_import_data.set_editor_property("import_bone_tracks", True)
        ui.anim_sequence_import_data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    if skeleton:
        ui.set_editor_property("skeleton", skeleton)
    return ui


def run(tasks):
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)


def task(file, name, path, opts):
    t = unreal.AssetImportTask()
    t.set_editor_property("filename", os.path.join(SOURCE, file))
    t.set_editor_property("destination_path", path)
    t.set_editor_property("destination_name", name)
    t.set_editor_property("replace_existing", True)
    t.set_editor_property("automated", True)
    t.set_editor_property("save", True)
    t.set_editor_property("options", opts)
    return t


def main():
    manifest_path = os.path.join(SOURCE, "manifest.json")
    if not os.path.exists(manifest_path):
        unreal.log_error(f"HORIZON: {manifest_path} missing – run Tools/Blender/build_character.py first.")
        return
    with open(manifest_path, encoding="utf-8") as f:
        manifest = json.load(f)

    previous = unreal.SystemLibrary.get_console_variable_bool_value(FBX_CVAR)
    unreal.SystemLibrary.execute_console_command(None, f"{FBX_CVAR} 0")  # legacy path honours FbxImportUI
    try:
        run([task("SKM_Body.fbx", "SKM_Body", DESTINATION, options("mesh"))])
        body = unreal.EditorAssetLibrary.load_asset(f"{DESTINATION}/SKM_Body")
        if not body:
            unreal.log_error("HORIZON: SKM_Body import failed")
            return
        skeleton = body.get_editor_property("skeleton")
        parts = [p for family, items in manifest["parts"].items() if family != "Body" for p in items if p]
        run([task(f"{p['name']}.fbx", p["name"], DESTINATION, options("mesh", skeleton)) for p in parts])
        run([task(a["file"], a["name"], f"{DESTINATION}/Anims", options("anim", skeleton)) for a in manifest["animations"]])
    finally:
        unreal.SystemLibrary.execute_console_command(None, f"{FBX_CVAR} {1 if previous else 0}")

    missing = [p["name"] for family, items in manifest["parts"].items() for p in items
               if p and not unreal.EditorAssetLibrary.does_asset_exist(f"{DESTINATION}/{p['name']}")]
    missing += [a["name"] for a in manifest["animations"] if not unreal.EditorAssetLibrary.does_asset_exist(f"{DESTINATION}/Anims/{a['name']}")]
    if missing:
        unreal.log_error(f"HORIZON: not imported: {missing}")
    else:
        unreal.log(f"HORIZON: character imported ({len(parts) + 1} parts, {len(manifest['animations'])} animations)")


main()
