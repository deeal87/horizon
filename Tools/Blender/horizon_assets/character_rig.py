"""Player character rig: UE5-mannequin-compatible bone names, distance-based skinning, morphs, FBX export.

Bone names follow Epic's UE5 mannequin (root, pelvis, spine_01…, thigh_l…) so Unreal's IK Retargeter can map
Epic's free animation sets (e.g. the Game Animation Sample) onto this character later.
Geometry is authored in metres and scaled to centimetres (scene unit scale 0.01) for a clean Unreal import.
Character faces -Y in Blender; "_l" bones sit at +X (the character's left).
"""
from __future__ import annotations

import math

import bpy
import bmesh
from mathutils import Matrix, Vector

S = 100.0  # metres → Blender units (cm)

_ARM = Vector((math.cos(math.radians(40)), 0.0, -math.sin(math.radians(40))))  # A-pose arm direction (left)


def _side(v, side):
    return Vector((v[0] * side, v[1], v[2]))


def skeleton():
    """(name, parent, head, tail) in metres."""
    bones = [
        ("root", None, (0, 0, 0), (0, 0.12, 0)),
        ("pelvis", "root", (0, 0, 0.93), (0, 0, 1.03)),
        ("spine_01", "pelvis", (0, 0, 1.03), (0, 0, 1.13)),
        ("spine_02", "spine_01", (0, 0, 1.13), (0, 0, 1.24)),
        ("spine_03", "spine_02", (0, 0, 1.24), (0, 0, 1.38)),
        ("neck_01", "spine_03", (0, 0, 1.38), (0, 0, 1.47)),
        ("head", "neck_01", (0, 0, 1.47), (0, 0, 1.76)),
    ]
    shoulder = Vector((0.15, 0, 1.36))
    elbow = shoulder + _ARM * 0.27
    wrist = elbow + _ARM * 0.25
    hand_end = wrist + _ARM * 0.1
    for suffix, side in (("l", 1), ("r", -1)):
        bones += [
            (f"clavicle_{suffix}", "spine_03", _side((0.03, 0, 1.35), side), _side(shoulder, side)),
            (f"upperarm_{suffix}", f"clavicle_{suffix}", _side(shoulder, side), _side(elbow, side)),
            (f"lowerarm_{suffix}", f"upperarm_{suffix}", _side(elbow, side), _side(wrist, side)),
            (f"hand_{suffix}", f"lowerarm_{suffix}", _side(wrist, side), _side(hand_end, side)),
            (f"thigh_{suffix}", "pelvis", _side((0.09, 0, 0.9), side), _side((0.095, 0, 0.5), side)),
            (f"calf_{suffix}", f"thigh_{suffix}", _side((0.095, 0, 0.5), side), _side((0.095, 0.02, 0.1), side)),
            (f"foot_{suffix}", f"calf_{suffix}", _side((0.095, 0.02, 0.1), side), _side((0.095, -0.1, 0.03), side)),
            (f"ball_{suffix}", f"foot_{suffix}", _side((0.095, -0.1, 0.03), side), _side((0.095, -0.17, 0.03), side)),
        ]
    return bones


JOINTS = {
    "shoulder": Vector((0.16, 0, 1.36)),
    "elbow": Vector((0.15, 0, 1.36)) + _ARM * 0.27,
    "wrist": Vector((0.15, 0, 1.36)) + _ARM * 0.52,
    "hand": Vector((0.15, 0, 1.36)) + _ARM * 0.58,
    "hand_tip": Vector((0.15, 0, 1.36)) + _ARM * 0.63,
}


def create_armature(name="Armature"):
    """Named "Armature" so Unreal's FBX importer does not add it as an extra root bone."""
    data = bpy.data.armatures.new(name)
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.mode_set(mode="EDIT")
    for bone_name, parent, head, tail in skeleton():
        bone = data.edit_bones.new(bone_name)
        bone.head = Vector(head) * S
        bone.tail = Vector(tail) * S
        bone.roll = 0.0
        if parent:
            bone.parent = data.edit_bones[parent]
            bone.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return obj


# ---------------------------------------------------------------- geometry helpers (metres)

def skin_mesh(points, edges, subdiv=2, name="skin"):
    """Smooth tube network from a stick figure (Blender Skin modifier). points: [(pos, (rx, ry))]."""
    me = bpy.data.meshes.new(name)
    me.from_pydata([p for p, _ in points], edges, [])
    obj = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(obj)
    skin = obj.modifiers.new("Skin", "SKIN")
    skin.branch_smoothing = 0.6
    skin.use_smooth_shade = True
    for vertex, (_, radius) in zip(me.skin_vertices[0].data, points):
        vertex.radius = radius
    me.skin_vertices[0].data[0].use_root = True
    if subdiv:
        obj.modifiers.new("Subdiv", "SUBSURF").levels = subdiv
    depsgraph = bpy.context.evaluated_depsgraph_get()
    result = bpy.data.meshes.new_from_object(obj.evaluated_get(depsgraph))
    bpy.data.objects.remove(obj, do_unlink=True)
    bpy.data.meshes.remove(me)
    bm = bmesh.new()
    bm.from_mesh(result)
    bpy.data.meshes.remove(result)
    return bm


def mirror_points(points, edges):
    """Duplicates a left-side chain (x > 0) to the right side."""
    offset = len(points)
    mirrored = [(Vector((-p.x, p.y, p.z)), r) for p, r in points]
    return points + mirrored, edges + [(a + offset, b + offset) for a, b in edges]


class PartMesh:
    """One skinned character part: bmesh in metres + material slot per face, finalised into a rigged object."""

    def __init__(self, name, slots):
        self.name = name
        self.slots = list(slots)
        self.bm = bmesh.new()
        self.rigid: dict[int, str] = {}       # vert index → bone (rigid parts like eyes, hair)
        self.allowed: dict[int, tuple] = {}   # vert index → candidate bones for smooth weights
        self.build_morph = False              # adds a "Build" morph (sturdier body) derived from bone axes

    def add(self, other: bmesh.types.BMesh, slot, bone=None, bones=None, smooth=True):
        """Appends geometry. bone → rigid weights; bones → smooth weights over these candidates."""
        me = bpy.data.meshes.new("_tmp")
        other.to_mesh(me)
        self.bm.verts.ensure_lookup_table()
        first_vert, first_face = len(self.bm.verts), len(self.bm.faces)
        self.bm.from_mesh(me)
        bpy.data.meshes.remove(me)
        self.bm.verts.index_update()
        self.bm.faces.index_update()
        self.bm.verts.ensure_lookup_table()
        self.bm.faces.ensure_lookup_table()
        for f in list(self.bm.faces)[first_face:]:
            f.material_index = self.slots.index(slot)
            f.smooth = smooth
        for v in list(self.bm.verts)[first_vert:]:
            if bone:
                self.rigid[v.index] = bone
            else:
                self.allowed[v.index] = tuple(bones or ())
        other.free()

    def build(self, armature, colors, material_prefix="") -> bpy.types.Object:
        """material_prefix only for previews: exported slot names must stay clean ("Skin", "Hair"…)."""
        from .core import preview_material
        mesh = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(mesh)
        mesh.transform(Matrix.Scale(S, 4))
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        for slot in self.slots:
            material = preview_material(material_prefix + slot, colors.get(slot, (0.8, 0.8, 0.8)), vertex_colors=False)
            mesh.materials.append(material)
        self._weights(obj, armature)
        if self.build_morph:
            self._add_build_morph(obj, armature)
        obj.parent = armature
        mod = obj.modifiers.new("Armature", "ARMATURE")
        mod.object = armature
        self.bm.free()
        return obj

    def _weights(self, obj, armature):
        bones = {b.name: (b.head_local / S, b.tail_local / S) for b in armature.data.bones if b.name != "root"}
        groups = {name: obj.vertex_groups.new(name=name) for name in bones}
        for v in obj.data.vertices:
            if v.index in self.rigid:
                groups[self.rigid[v.index]].add([v.index], 1.0, "REPLACE")
                continue
            co = v.co / S
            candidates = self.allowed.get(v.index) or tuple(bones)
            scored = sorted(((_segment_distance(co, *bones[n]), n) for n in candidates if n in bones))[:3]
            total, weights = 0.0, []
            for d, n in scored:
                w = 1.0 / max(d, 0.004) ** 6  # steep falloff: clean joints, soft bends
                weights.append((n, w))
                total += w
            for n, w in weights:
                if w / total > 0.02:
                    groups[n].add([v.index], w / total, "REPLACE")


    # Sturdier build: push skin radially away from the nearest bone axis (same rule for body and clothes,
    # so garments stay outside the body at every morph weight).
    BUILD_SCALE = {"pelvis": 0.26, "spine_01": 0.3, "spine_02": 0.28, "spine_03": 0.24, "neck_01": 0.12,
                   "clavicle": 0.15, "upperarm": 0.24, "lowerarm": 0.2, "hand": 0.08, "thigh": 0.22, "calf": 0.18, "foot": 0.05}

    def _add_build_morph(self, obj, armature):
        bones = {b.name: (b.head_local / S, b.tail_local / S) for b in armature.data.bones if b.name not in ("root", "head")}
        obj.shape_key_add(name="Basis")
        key = obj.shape_key_add(name="Build")
        for v in obj.data.vertices:
            if v.index in self.rigid:
                continue
            co = v.co / S
            candidates = [n for n in (self.allowed.get(v.index) or bones) if n in bones]
            if not candidates:
                continue
            name = min(candidates, key=lambda n: _segment_distance(co, *bones[n]))
            a, b = bones[name]
            ab = b - a
            t = max(0.0, min(1.0, (co - a).dot(ab) / max(ab.length_squared, 1e-9)))
            axis = a + ab * t
            k = self.BUILD_SCALE.get(name.rsplit("_", 1)[0] if name[-2:] in ("_l", "_r") else name, 0.0)
            key.data[v.index].co = (axis + (co - axis) * (1.0 + k)) * S


def _segment_distance(p, a, b):
    ab = b - a
    t = max(0.0, min(1.0, (p - a).dot(ab) / max(ab.length_squared, 1e-9)))
    return (a + ab * t - p).length


def setup_scene_units():
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01  # 1 Blender unit = 1 cm → no 100× bone scale in Unreal
    scene.render.fps = 30


def export_skeletal(path, armature, meshes):
    for o in bpy.context.scene.objects:
        o.select_set(o is armature or o in meshes)
    bpy.context.view_layer.objects.active = armature
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"ARMATURE", "MESH"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", add_leaf_bones=False,
                             mesh_smooth_type="FACE", use_armature_deform_only=True, bake_anim=False,
                             colors_type="NONE", use_tspace=False)


def export_animation(path, armature):
    for o in bpy.context.scene.objects:
        o.select_set(o is armature)
    bpy.context.view_layer.objects.active = armature
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={"ARMATURE"},
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_NONE", add_leaf_bones=False,
                             bake_anim=True, bake_anim_use_all_bones=True, bake_anim_use_nla_strips=False,
                             bake_anim_use_all_actions=False, bake_anim_force_startend_keying=True,
                             bake_anim_simplify_factor=0.0)
