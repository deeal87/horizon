"""Look-development render: a small island diorama built from the HORIZON assets (compare with Docs/ART_DIRECTION.md).

    blender --background --python Tools/Blender/render_lookdev.py -- [--out lookdev.png] [--samples 64] [--size 1280 720]

Cycles CPU, so it also runs headless on machines without a GPU.
"""
import argparse
import math
import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import bpy  # noqa: E402  (must precede bmesh when Blender runs as a Python module)
import bmesh  # noqa: E402
from mathutils import Euler, Vector, noise  # noqa: E402

from build_assets import BUILDERS, preview_colors  # noqa: E402
from horizon_assets import core  # noqa: E402

SAND, WET_SAND, GRASS, GRASS_DARK, SEABED = (0.86, 0.72, 0.45), (0.66, 0.55, 0.36), (0.22, 0.5, 0.1), (0.12, 0.33, 0.06), (0.82, 0.74, 0.52)
RADIUS = 7.5


def island_height(x, y):
    r = math.hypot(x, y)
    warp = 1.0 + 0.18 * noise.noise(Vector((x * 0.12, y * 0.12, 3.1)))
    t = max(0.0, min(1.0, (r / (RADIUS * warp) - 0.5) / 0.55))
    land = 1.0 - t * t * (3 - 2 * t)
    hills = max(0.0, noise.noise(Vector((x * 0.18, y * 0.18, 7.7))) + 0.2) * 0.9 * land ** 3
    shelf = 1.0 - max(0.0, min(1.0, (r / (RADIUS * warp) - 1.0) / 0.45))  # shallow sandy lagoon ring
    base = -2.6 + 2.15 * (shelf * shelf * (3 - 2 * shelf)) + 0.95 * land
    return base + hills


def make_terrain():
    bm = bmesh.new()
    bmesh.ops.create_grid(bm, x_segments=140, y_segments=140, size=22)
    for v in bm.verts:
        v.co.z = island_height(v.co.x, v.co.y)
    mesh = bpy.data.meshes.new("Island")
    bm.to_mesh(mesh)
    bm.free()
    colors = mesh.color_attributes.new("Col", "BYTE_COLOR", "CORNER")
    for poly in mesh.polygons:
        poly.use_smooth = True
        for li in poly.loop_indices:
            co = mesh.vertices[mesh.loops[li].vertex_index].co
            patch = noise.noise(Vector((co.x * 0.4, co.y * 0.4, 1.3)))
            if co.z < -0.05:
                c = SEABED
            elif co.z < 0.12:
                c = WET_SAND
            elif co.z < 0.42 + 0.12 * patch:
                c = SAND
            else:
                c = GRASS if patch > -0.15 else GRASS_DARK
            colors.data[li].color = (*c, 1.0)
    obj = bpy.data.objects.new("Island", mesh)
    bpy.context.scene.collection.objects.link(obj)
    mat = bpy.data.materials.new("Island")
    if hasattr(mat, "use_nodes") and not mat.use_nodes:
        mat.use_nodes = True
    nodes = mat.node_tree.nodes
    attr = nodes.new("ShaderNodeVertexColor")
    attr.layer_name = "Col"
    bsdf = nodes["Principled BSDF"]
    mat.node_tree.links.new(attr.outputs["Color"], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = 0.95
    mesh.materials.append(mat)
    return obj


def make_water():
    """Closed water volume: transmissive surface + absorption → lagoon turquoise to deep blue by depth."""
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * 4000, v.co.y * 4000, (v.co.z - 0.5) * 6.0))
    mesh = bpy.data.meshes.new("Water")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("Water", mesh)
    bpy.context.scene.collection.objects.link(obj)
    mat = bpy.data.materials.new("Water")
    if hasattr(mat, "use_nodes") and not mat.use_nodes:
        mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    bsdf = nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (0.9, 1.0, 0.98, 1)
    bsdf.inputs["Roughness"].default_value = 0.03
    bsdf.inputs["IOR"].default_value = 1.33
    for name in ("Transmission Weight", "Transmission"):
        if name in bsdf.inputs:
            bsdf.inputs[name].default_value = 1.0
    wave = nodes.new("ShaderNodeTexNoise")
    wave.inputs["Scale"].default_value = 1.6
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = 0.08
    links.new(wave.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    absorb = nodes.new("ShaderNodeVolumeAbsorption")
    absorb.inputs["Color"].default_value = (0.16, 0.74, 0.82, 1)
    absorb.inputs["Density"].default_value = 0.5
    links.new(absorb.outputs[0], nodes["Material Output"].inputs["Volume"])
    mesh.materials.append(mat)

    # Sandy sea floor under the open water, so depth reads as lagoon → deep blue (not sky seen through).
    floor = bpy.data.meshes.new("SeaFloor")
    fb = bmesh.new()
    bmesh.ops.create_grid(fb, x_segments=1, y_segments=1, size=4000)
    fb.to_mesh(floor)
    fb.free()
    floor_obj = bpy.data.objects.new("SeaFloor", floor)
    floor_obj.location.z = -4.5
    bpy.context.scene.collection.objects.link(floor_obj)
    floor_mat = bpy.data.materials.new("SeaFloor")
    if hasattr(floor_mat, "use_nodes") and not floor_mat.use_nodes:
        floor_mat.use_nodes = True
    floor_mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*SEABED, 1)
    floor.materials.append(floor_mat)


def shore_radius(angle):
    """Distance from the centre where the island meets sea level along a ray (binary search)."""
    lo, hi = 0.0, RADIUS * 2
    for _ in range(24):
        mid = (lo + hi) / 2
        if island_height(math.cos(angle) * mid, math.sin(angle) * mid) > 0.0:
            lo = mid
        else:
            hi = mid
    return lo


def make_foam(terrain=None):
    """Soft, smooth surf band following the shoreline, wobbling in width (stylized foam)."""
    bm = bmesh.new()
    steps = 360
    inner, outer = [], []
    for i in range(steps):
        a = 2 * math.pi * i / steps
        r = shore_radius(a)
        width = 0.16 + 0.12 * noise.noise(Vector((math.cos(a) * 2.0, math.sin(a) * 2.0, 5.5)))
        inner.append(bm.verts.new((math.cos(a) * (r - 0.06), math.sin(a) * (r - 0.06), 0.012)))
        outer.append(bm.verts.new((math.cos(a) * (r + width), math.sin(a) * (r + width), 0.012)))
    for i in range(steps):
        j = (i + 1) % steps
        bm.faces.new((inner[i], inner[j], outer[j], outer[i]))
    mesh = bpy.data.meshes.new("Foam")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new("Foam", mesh)
    bpy.context.scene.collection.objects.link(obj)
    mat = bpy.data.materials.new("Foam")
    if hasattr(mat, "use_nodes") and not mat.use_nodes:
        mat.use_nodes = True
    bsdf = mat.node_tree.nodes["Principled BSDF"]
    bsdf.inputs["Base Color"].default_value = (0.95, 0.98, 0.97, 1)
    bsdf.inputs["Alpha"].default_value = 0.8
    bsdf.inputs["Roughness"].default_value = 0.6
    mesh.materials.append(mat)


def place(source, x, y, yaw=0.0, s=1.0, z_offset=0.0, tilt=0.0, rng=None):
    obj = source.copy()
    bpy.context.scene.collection.objects.link(obj)
    obj.location = (x, y, island_height(x, y) + z_offset)
    tx = rng.uniform(-tilt, tilt) if rng else 0.0
    ty = rng.uniform(-tilt, tilt) if rng else 0.0
    obj.rotation_euler = Euler((math.radians(tx), math.radians(ty), math.radians(yaw)))
    obj.scale = (s, s, s)
    return obj


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--out", default=os.path.abspath("lookdev.png"))
    parser.add_argument("--samples", type=int, default=64)
    parser.add_argument("--size", type=int, nargs=2, default=(1280, 720))
    args = parser.parse_args(argv)

    core.reset_scene()
    scene = bpy.context.scene
    rng = random.Random(7)
    library = {}
    for name in ("SM_Palm_A", "SM_Palm_B", "SM_RockCluster_A", "SM_Rock_A", "SM_Rock_B", "SM_Rock_C", "SM_RockSmall_A",
                 "SM_Fern_A", "SM_Fern_B", "SM_GrassTuft_A", "SM_GrassTuft_B", "SM_Flower_A", "SM_Hut_A"):
        objects = BUILDERS[name]().build(preview_colors())
        for o in objects[1:]:
            bpy.data.objects.remove(o, do_unlink=True)
        library[name] = objects[0]
        objects[0].location = (0, 0, -100)  # templates parked below the scene

    terrain = make_terrain()
    make_water()
    make_foam(terrain)

    place(library["SM_Hut_A"], -0.6, 0.4, yaw=-35)
    for x, y, yaw, s in ((-4.6, -2.2, 140, 1.0), (3.6, 2.6, 20, 1.15)):
        place(library["SM_RockCluster_A"], x, y, yaw=yaw, s=s, z_offset=-0.25)
    for name, x, y, s in (("SM_Palm_A", -4.8, 1.8, 1.0), ("SM_Palm_B", -2.4, 3.9, 0.95), ("SM_Palm_A", 1.2, 4.6, 1.1),
                          ("SM_Palm_B", 4.6, -0.6, 1.0), ("SM_Palm_A", 2.4, -3.4, 0.9), ("SM_Palm_B", 5.3, 3.9, 0.85),
                          ("SM_Palm_A", -5.6, -0.6, 0.8)):
        place(library[name], x, y, yaw=rng.uniform(0, 360), s=s, z_offset=-0.05)
    for x, y in ((1.4, 0.4), (-2.6, 1.8), (2.6, 3.4), (-3.0, -3.6), (3.4, -1.6), (0.4, 3.0), (-4.2, 0.2), (4.6, 1.2)):
        place(library[rng.choice(("SM_Fern_A", "SM_Fern_B"))], x, y, yaw=rng.uniform(0, 360), s=rng.uniform(0.9, 1.5))
    for _ in range(14):  # rocks in the shallows, partly submerged
        a, d = rng.uniform(0, 2 * math.pi), rng.uniform(RADIUS * 0.95, RADIUS * 1.6)
        name = rng.choice(("SM_Rock_A", "SM_Rock_B", "SM_Rock_C", "SM_RockSmall_A", "SM_RockSmall_A"))
        place(library[name], math.cos(a) * d, math.sin(a) * d, yaw=rng.uniform(0, 360), s=rng.uniform(0.7, 1.6),
              z_offset=-0.35, tilt=12, rng=rng)
    placed = 0
    while placed < 320:  # dense grass and a few flowers on the grass zone
        x, y = rng.uniform(-7, 7), rng.uniform(-7, 7)
        h = island_height(x, y)
        if h < 0.45 or math.hypot(x + 0.6, y - 0.4) < 2.6:
            continue
        name = "SM_Flower_A" if rng.random() < 0.06 else rng.choice(("SM_GrassTuft_A", "SM_GrassTuft_B"))
        place(library[name], x, y, yaw=rng.uniform(0, 360), s=rng.uniform(0.8, 1.5), z_offset=-0.02)
        placed += 1

    sun_data = bpy.data.lights.new("Sun", "SUN")
    sun_data.energy = 6.0
    sun_data.angle = math.radians(4)
    sun_data.color = (1.0, 0.95, 0.86)
    sun = bpy.data.objects.new("Sun", sun_data)
    sun.rotation_euler = (math.radians(42), math.radians(8), math.radians(-35))
    scene.collection.objects.link(sun)

    world = bpy.data.worlds.new("Sky")
    scene.world = world
    if hasattr(world, "use_nodes") and not world.use_nodes:
        world.use_nodes = True
    nodes, links = world.node_tree.nodes, world.node_tree.links
    background = nodes["Background"]
    coords = nodes.new("ShaderNodeTexCoord")
    split = nodes.new("ShaderNodeSeparateXYZ")
    ramp = nodes.new("ShaderNodeValToRGB")
    links.new(coords.outputs["Generated"], split.inputs["Vector"])  # world "Generated" = view direction
    links.new(split.outputs["Z"], ramp.inputs["Fac"])
    ramp.color_ramp.elements[0].position = 0.0
    ramp.color_ramp.elements[0].color = (0.62, 0.82, 0.98, 1)  # hazy horizon
    ramp.color_ramp.elements[1].position = 0.6
    ramp.color_ramp.elements[1].color = (0.22, 0.52, 0.92, 1)  # zenith
    links.new(ramp.outputs["Color"], background.inputs["Color"])
    background.inputs["Strength"].default_value = 1.1

    cam_data = bpy.data.cameras.new("Cam")
    cam_data.lens = 30
    cam = bpy.data.objects.new("Cam", cam_data)
    cam.location = (13.0, -16.5, 8.2)
    cam.rotation_euler = (Vector((0.0, 1.8, 1.0)) - cam.location).to_track_quat("-Z", "Y").to_euler()
    scene.collection.objects.link(cam)
    scene.camera = cam

    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = args.samples
    scene.cycles.transmission_bounces = 8
    scene.cycles.transparent_max_bounces = 8
    scene.cycles.volume_bounces = 1
    try:
        scene.cycles.use_denoising = True
    except AttributeError:
        pass
    scene.render.resolution_x, scene.render.resolution_y = args.size
    for look in ("AgX - Punchy", "AgX - Medium High Contrast", "Punchy"):
        try:
            scene.view_settings.look = look
            break
        except TypeError:
            continue
    scene.render.filepath = args.out
    bpy.ops.render.render(write_still=True)
    print(f"[HORIZON] lookdev → {args.out}")


if __name__ == "__main__":
    main()
