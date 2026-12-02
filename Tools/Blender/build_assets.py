"""Builds HORIZON's stylized low-poly assets and exports them as FBX for Unreal.

Usage (Blender 4.2+ / 5.x, no UI needed):
    blender --background --python Tools/Blender/build_assets.py -- [--out DIR] [--only SM_Palm_A ...] [--preview DIR]

Writes <out>/<Asset>.fbx (+ UCX_ collision) and <out>/manifest.json, which
Tools/Unreal/import_horizon_assets.py reads to import everything into /Game/Horizon/Meshes.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402

from horizon_assets import buildings, core, nature  # noqa: E402
from horizon_assets.palette import SLOT_COLORS, srgb_to_linear  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
CATEGORIES = {
    **{name: "nature" for name in nature.ASSETS},
    **{name: "building" for name in buildings.ASSETS},
    "SM_GrassTuft_A": "groundcover",
    "SM_GrassTuft_B": "groundcover",
    "SM_Flower_A": "groundcover",
}
BUILDERS = {**nature.ASSETS, **buildings.ASSETS}


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", default=os.path.join(REPO, "Art", "Export"))
    parser.add_argument("--only", nargs="*", default=None)
    parser.add_argument("--preview", default=None, help="render a contact sheet PNG into this directory")
    return parser.parse_args(argv)


def preview_colors():
    return {slot: srgb_to_linear(hex_color) for slot, hex_color in SLOT_COLORS.items()}


def main():
    args = parse_args()
    os.makedirs(args.out, exist_ok=True)
    names = args.only or list(BUILDERS)
    unknown = [n for n in names if n not in BUILDERS]
    if unknown:
        raise SystemExit(f"Unknown assets: {unknown}. Known: {sorted(BUILDERS)}")

    manifest = []
    for name in names:
        core.reset_scene()
        builder = BUILDERS[name]()
        objects = builder.build(preview_colors())
        mesh_obj = objects[0]
        dims = mesh_obj.dimensions
        path = os.path.join(args.out, f"{name}.fbx")
        core.export_fbx(path, objects)
        manifest.append({
            "name": name,
            "file": f"{name}.fbx",
            "category": CATEGORIES.get(name, "nature"),
            "slots": builder.slots,
            "size_cm": [round(d * 100, 1) for d in dims],
            "triangles": sum(len(p.vertices) - 2 for p in mesh_obj.data.polygons),
            "collision_pieces": len(objects) - 1,
        })
        print(f"[HORIZON] {name}: {manifest[-1]['triangles']} tris, size {manifest[-1]['size_cm']} cm")

    manifest_path = os.path.join(args.out, "manifest.json")
    if args.only and os.path.exists(manifest_path):  # merge partial rebuilds
        with open(manifest_path, encoding="utf-8") as f:
            previous = {a["name"]: a for a in json.load(f)["assets"]}
        previous.update({a["name"]: a for a in manifest})
        manifest = list(previous.values())
    with open(manifest_path, "w", encoding="utf-8") as f:
        json.dump({"version": 1, "assets": manifest}, f, indent=2)

    if args.preview:
        from horizon_assets import preview
        preview.render_contact_sheet(names, BUILDERS, preview_colors(), args.preview)


if __name__ == "__main__":
    main()
