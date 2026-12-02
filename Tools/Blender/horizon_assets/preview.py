"""Optional contact-sheet render (Cycles CPU, works headless) for reviewing the generated assets."""
import math
import os

import bpy
from mathutils import Vector

from . import core


def render_contact_sheet(names, builders, colors, out_dir, columns=5, cell=5.0):
    core.reset_scene()
    scene = bpy.context.scene
    for i, name in enumerate(names):
        objects = builders[name]().build(colors)
        for o in objects[1:]:
            bpy.data.objects.remove(o, do_unlink=True)  # hide collision in previews
        mesh = objects[0]
        size = max(mesh.dimensions) or 1.0
        factor = 3.6 / size  # normalise every asset to the cell for review
        mesh.scale = (factor, factor, factor)
        mesh.location = ((i % columns) * cell, -(i // columns) * cell, 0)

    rows = (len(names) + columns - 1) // columns
    centre = Vector(((columns - 1) * cell / 2, -(rows - 1) * cell / 2, 1.2))
    ground = bpy.data.meshes.new("Ground")
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=1, y_segments=1, size=200)
    bm.to_mesh(ground)
    bm.free()
    ground_obj = bpy.data.objects.new("Ground", ground)
    ground_obj.location = centre * Vector((1, 1, 0))
    scene.collection.objects.link(ground_obj)
    ground_mat = bpy.data.materials.new("_Ground")
    if hasattr(ground_mat, "use_nodes") and not ground_mat.use_nodes:
        ground_mat.use_nodes = True
    ground_mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.55, 0.47, 0.3, 1.0)
    ground.materials.append(ground_mat)

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = 35
    cam = bpy.data.objects.new("Cam", cam_data)
    distance = max(columns, rows) * cell * 0.9
    cam.location = centre + Vector((distance * 0.08, -distance * 0.8, distance * 0.5))
    cam.rotation_euler = (centre - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam

    sun_data = bpy.data.lights.new("Sun", "SUN")
    sun_data.energy = 4.0
    sun_data.angle = math.radians(3)
    sun = bpy.data.objects.new("Sun", sun_data)
    sun.rotation_euler = (math.radians(45), 0, math.radians(35))
    scene.collection.objects.link(sun)

    world = bpy.data.worlds.new("Sky")
    scene.world = world
    if hasattr(world, "use_nodes") and not world.use_nodes:
        world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.55, 0.75, 0.95, 1.0)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.9

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 24
    scene.render.resolution_x, scene.render.resolution_y = 1600, int(1600 * rows / columns * 0.75) + 200
    scene.view_settings.view_transform = "Standard"
    os.makedirs(out_dir, exist_ok=True)
    scene.render.filepath = os.path.join(out_dir, "horizon_assets_preview.png")
    bpy.ops.render.render(write_still=True)
    print(f"[HORIZON] preview → {scene.render.filepath}")
