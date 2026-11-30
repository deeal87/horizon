"""Creates (or resets) HORIZON's character customization catalog asset.

Editor: Tools → Execute Python Script → this file.
Headless (editor closed):
  UnrealEditor-Cmd.exe Horizon.uproject -run=pythonscript -script="<Projekt>/Tools/Unreal/create_customization_catalog.py"

The asset is filled with the prototype proxy (primitive shapes) from
UHorizonCustomizationCatalog::ResetToPrototypeDefaults. Re-running resets hand edits, so after
editing the asset in the editor, don't run this again unless you want the defaults back.
Option order is saved in profiles: only append options, never reorder or remove them.
"""
import unreal

FOLDER = "/Game/Horizon/Characters"
NAME = "DA_CustomizationCatalog"
PATH = f"{FOLDER}/{NAME}"
ASSETS = unreal.EditorAssetLibrary

if ASSETS.does_asset_exist(PATH):
    catalog = ASSETS.load_asset(PATH)
    unreal.log(f"Resetting existing {PATH}")
else:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.HorizonCustomizationCatalog)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    catalog = tools.create_asset(NAME, FOLDER, unreal.HorizonCustomizationCatalog, factory)
    unreal.log(f"Created {PATH}")

catalog.reset_to_prototype_defaults()
if not ASSETS.save_loaded_asset(catalog, only_if_is_dirty=False):
    raise RuntimeError(f"Could not save {PATH}")
unreal.log(f"Saved {PATH}")
