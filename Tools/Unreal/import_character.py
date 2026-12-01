"""Imports the Blender base character (Art/Characters/SK_HorizonBody.fbx) into /Game/Horizon/Characters/Body
and wires it into the customization catalog.

Headless (editor closed):
  UnrealEditor-Cmd.exe Horizon.uproject -run=pythonscript -script="<Projekt>/Tools/Unreal/import_character.py"
Regenerate the FBX first with Tools/Blender/generate_character.py.
"""
import os

import unreal

FOLDER = "/Game/Horizon/Characters/Body"
CATALOG = "/Game/Horizon/Characters/DA_CustomizationCatalog"
SURFACE = "/Game/Horizon/Materials/M_HorizonStylized"
ASSETS = unreal.EditorAssetLibrary

repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
fbx = os.path.join(repo, "Art", "Characters", "SK_HorizonBody.fbx")
if not os.path.exists(fbx):
    raise RuntimeError(f"Missing {fbx} – run Tools/Blender/generate_character.py first")

# Fresh import: removing old assets avoids stale animations/morphs from earlier runs.
if ASSETS.does_directory_exist(FOLDER):
    ASSETS.delete_directory(FOLDER)

task = unreal.AssetImportTask()
task.filename = fbx
task.destination_path = FOLDER
task.automated = True
task.replace_existing = True
task.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

found = {}
for path in ASSETS.list_assets(FOLDER, recursive=True, include_folder=False):
    asset = ASSETS.load_asset(path)
    cls = asset.get_class().get_name()
    unreal.log(f"HORIZON import: {cls:16s} {path}")
    found.setdefault(cls, []).append(asset)

mesh = (found.get("SkeletalMesh") or [None])[0]
if not mesh:
    raise RuntimeError("Import produced no SkeletalMesh")


def find_anim(name):
    for anim in found.get("AnimSequence", []):
        if anim.get_name().lower().endswith(name.lower()):
            return anim
    raise RuntimeError(f"Animation '{name}' not found in {[a.get_name() for a in found.get('AnimSequence', [])]}")


idle, walk, run = find_anim("Idle"), find_anim("Walk"), find_anim("Run")
for anim in (idle, walk, run):
    anim.set_editor_property("enable_root_motion", False)
    ASSETS.save_loaded_asset(anim)

# The shared surface material must support skinning and morph targets, otherwise skeletal meshes render with the default material.
surface = ASSETS.load_asset(SURFACE) if ASSETS.does_asset_exist(SURFACE) else None
if surface:
    surface.set_editor_property("used_with_skeletal_mesh", True)
    surface.set_editor_property("used_with_morph_targets", True)
    unreal.MaterialEditingLibrary.recompile_material(surface)
    ASSETS.save_loaded_asset(surface)

# Wire into the catalog (C++ properties on UHorizonCustomizationCatalog).
catalog = ASSETS.load_asset(CATALOG) if ASSETS.does_asset_exist(CATALOG) else None
if not catalog:
    unreal.log_warning(f"HORIZON import: {CATALOG} missing – run create_customization_catalog.py, then this script again")
else:
    body = catalog.get_editor_property("body")
    body.set_editor_property("mesh", mesh)
    body.set_editor_property("idle", idle)
    body.set_editor_property("walk", walk)
    body.set_editor_property("run", run)
    catalog.set_editor_property("body", body)
    ASSETS.save_loaded_asset(catalog, only_if_is_dirty=False)
    unreal.log(f"HORIZON import: catalog body set to {mesh.get_path_name()}")

skeleton = mesh.get_editor_property("skeleton")
morphs = [m.get_name() for m in mesh.get_editor_property("morph_targets")]
unreal.log(f"HORIZON import: skeleton {skeleton.get_path_name()}, morph targets {morphs}")
if sorted(morphs) != ["Slim", "Sturdy"]:
    unreal.log_warning("HORIZON import: expected morph targets Slim and Sturdy")
unreal.log("HORIZON import: done")
