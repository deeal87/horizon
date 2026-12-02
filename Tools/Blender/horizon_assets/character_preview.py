"""Line-up render of several customized characters (Cycles CPU) to review the modular parts."""
import math
import os

import bpy
from mathutils import Vector

from . import character_rig as rig
from . import core
from .character_parts import PART_FAMILIES

LOOKS = [
    # head, eyes, nose, mouth, hair, outfit, shoes, accessory, build, colours
    (0, 2, 0, 0, 3, 0, 0, 0, 0.2, {"Skin": (0.85, 0.6, 0.45), "Hair": (0.55, 0.22, 0.06), "Iris": (0.1, 0.35, 0.15),
                                   "Outfit": (0.06, 0.45, 0.5), "Accent": (0.35, 0.28, 0.18)}),
    (2, 0, 1, 1, 1, 2, 1, 1, 0.8, {"Skin": (0.32, 0.17, 0.09), "Hair": (0.02, 0.015, 0.01), "Iris": (0.12, 0.06, 0.02),
                                   "Outfit": (0.55, 0.42, 0.2), "Accent": (0.12, 0.2, 0.08)}),
    (3, 1, 3, 2, 4, 1, 0, 4, 0.4, {"Skin": (0.7, 0.42, 0.26), "Hair": (0.75, 0.18, 0.35), "Iris": (0.25, 0.1, 0.45),
                                   "Outfit": (0.75, 0.18, 0.1), "Accent": (0.08, 0.1, 0.2)}),
    (1, 3, 2, 3, 7, 3, 2, 2, 0.5, {"Skin": (0.45, 0.25, 0.13), "Hair": (0.06, 0.03, 0.015), "Iris": (0.05, 0.2, 0.4),
                                   "Outfit": (0.9, 0.7, 0.15), "Accent": (0.5, 0.12, 0.05)}),
    (0, 0, 0, 0, 5, 0, 0, 5, 0.0, {"Skin": (0.95, 0.75, 0.6), "Hair": (0.9, 0.75, 0.4), "Iris": (0.15, 0.4, 0.7),
                                   "Outfit": (0.3, 0.6, 0.25), "Accent": (0.6, 0.55, 0.45)}),
]
FAMILY_ORDER = ["Head", "Eyes", "Nose", "Mouth", "Hair", "Outfit", "Shoes", "Accessory"]


def render_lineup(fresh_scene, out_dir, spacing=95.0):
    from build_character import PREVIEW
    fresh_scene()
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    scene = bpy.context.scene
    for c, look in enumerate(LOOKS):
        colors = {**PREVIEW, **look[9]}
        armature = rig.create_armature("Armature")
        prefix = f"c{c}_"
        parts = [PART_FAMILIES["Body"][0]()]
        for family, index in zip(FAMILY_ORDER, look[:8]):
            builder = PART_FAMILIES[family][index]
            if builder:
                parts.append(builder())
        for part in parts:
            obj = part.build(armature, colors, material_prefix=prefix)
            if obj.data.shape_keys:
                obj.data.shape_keys.key_blocks["Build"].value = look[8]
        armature.location.x = (c - (len(LOOKS) - 1) / 2) * spacing
        armature.rotation_euler.z = math.radians(-12 + c * 6)

    ground = bpy.data.meshes.new("Ground")
    ground.from_pydata([(-2000, -2000, 0), (2000, -2000, 0), (2000, 2000, 0), (-2000, 2000, 0)], [], [(0, 1, 2, 3)])
    ground_obj = bpy.data.objects.new("Ground", ground)
    scene.collection.objects.link(ground_obj)
    mat = bpy.data.materials.new("_Ground")
    if hasattr(mat, "use_nodes") and not mat.use_nodes:
        mat.use_nodes = True
    mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.75, 0.62, 0.4, 1)
    ground.materials.append(mat)

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = 50
    cam_data.clip_end = 10000
    cam = bpy.data.objects.new("Cam", cam_data)
    cam.location = (0, -820, 175)
    cam.rotation_euler = (Vector((0, 0, 95)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam
    sun_data = bpy.data.lights.new("Sun", "SUN")
    sun_data.energy = 4.5
    sun_data.angle = math.radians(5)
    sun = bpy.data.objects.new("Sun", sun_data)
    sun.rotation_euler = (math.radians(50), 0, math.radians(-30))
    scene.collection.objects.link(sun)
    world = bpy.data.worlds.new("Sky")
    scene.world = world
    if hasattr(world, "use_nodes") and not world.use_nodes:
        world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.75, 0.95, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = 1.0
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 32
    scene.render.resolution_x, scene.render.resolution_y = 1500, 700
    os.makedirs(out_dir, exist_ok=True)
    scene.render.filepath = os.path.join(out_dir, "horizon_character_lineup.png")
    bpy.ops.render.render(write_still=True)
    print(f"[HORIZON] character preview → {scene.render.filepath}")
