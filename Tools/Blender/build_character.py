"""Builds the modular stylized player character (skeletal parts + animations) as FBX for Unreal.

    blender --background --python Tools/Blender/build_character.py -- [--out DIR] [--preview DIR] [--skip-anims]

Output: <out>/Character/SKM_*.fbx (one skinned part per customization option, shared skeleton),
<out>/Character/Anims/A_*.fbx and <out>/Character/manifest.json for Tools/Unreal/import_horizon_character.py.
"""
import argparse
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402

from horizon_assets import character_rig as rig  # noqa: E402
from horizon_assets import core  # noqa: E402
from horizon_assets.character_parts import PART_FAMILIES  # noqa: E402

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

# Default preview colours (linear) – the game colours slots from the player's appearance.
PREVIEW = {
    "Skin": (0.62, 0.36, 0.22), "EyeWhite": (0.92, 0.92, 0.9), "Iris": (0.05, 0.25, 0.42), "Pupil": (0.01, 0.01, 0.012),
    "Lip": (0.42, 0.12, 0.1), "Hair": (0.08, 0.04, 0.02), "Outfit": (0.9, 0.32, 0.06), "Accent": (0.2, 0.32, 0.1),
    "Shoes": (0.25, 0.12, 0.05), "Sole": (0.85, 0.82, 0.75), "Detail": (0.05, 0.04, 0.03), "Gold": (0.9, 0.6, 0.15),
}


def parse_args():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=os.path.join(REPO, "Art", "Export"))
    parser.add_argument("--preview", default=None)
    parser.add_argument("--skip-anims", action="store_true")
    return parser.parse_args(argv)


def fresh_scene():
    core.reset_scene()
    rig.setup_scene_units()
    return rig.create_armature()


def main():
    args = parse_args()
    out = os.path.join(args.out, "Character")
    os.makedirs(os.path.join(out, "Anims"), exist_ok=True)
    manifest = {"version": 1, "skeleton_source": "SKM_Body", "parts": {}, "animations": []}

    for family, builders in PART_FAMILIES.items():
        manifest["parts"][family] = []
        for builder in builders:
            if builder is None:
                manifest["parts"][family].append(None)
                continue
            armature = fresh_scene()
            part = builder()
            obj = part.build(armature, PREVIEW)
            rig.export_skeletal(os.path.join(out, f"{part.name}.fbx"), armature, [obj])
            manifest["parts"][family].append({"name": part.name, "slots": part.slots,
                                              "morphs": [k.name for k in obj.data.shape_keys.key_blocks[1:]] if obj.data.shape_keys else []})
            print(f"[HORIZON] {part.name}: {len(obj.data.polygons)} faces, slots {part.slots}")

    if not args.skip_anims:
        from horizon_assets import character_anims
        for name, length in character_anims.export_all(out, fresh_scene):
            manifest["animations"].append({"name": name, "file": f"Anims/{name}.fbx", "frames": length})
            print(f"[HORIZON] {name}: {length} frames")

    with open(os.path.join(out, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, indent=2)

    if args.preview:
        from horizon_assets import character_preview
        character_preview.render_lineup(fresh_scene, args.preview)


if __name__ == "__main__":
    main()
