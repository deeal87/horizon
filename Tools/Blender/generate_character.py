"""HORIZON base character: low-poly body, rig, skin weights, build shape keys, locomotion actions.

Run (Blender 5.3, no UI):
  blender --background --factory-startup --python Tools/Blender/generate_character.py -- [out_dir]
Writes <out_dir>/SK_HorizonBody.fbx and .blend (default: Art/Characters next to this repo's Tools folder).
Import into UE with Tools/Unreal/import_character.py.

Conventions (match UHorizonAppearanceComponent's proxy so catalog parts sit on the same joints):
- Units: 1 Blender unit = 1 cm (scene scale 0.01). Soles at z = 0, character faces -Y, left side is +X.
- UE component space of the proxy: X forward, Y right, Z up, origin 88 cm above the soles.
  ue(x, y, z) maps to Blender (-y, -x, z + 88).
- Bones: root, pelvis, spine_01, spine_02, neck, head, clavicle_l/r, upperarm_l/r, lowerarm_l/r, hand_l/r,
  thigh_l/r, calf_l/r, foot_l/r. Bone origins sit exactly on the proxy joints:
  spine_01 = torso joint, head = head joint, upperarm = arm joint, thigh = leg joint.
- Material slots (colored at runtime from the appearance): Skin, Outfit, Accent, Legs.
- Shape keys Slim / Sturdy: body build (radial scale per limb); limb spacing is applied to the bones at runtime.
- Actions Idle (2 s), Walk (1 s), Run (0.6 s); 30 fps; phase 0 = legs passing, left leg forward at 25 %.
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Quaternion, Vector

FPS = 30
SLIM, STURDY = 0.85, 1.2


def ue(x, y, z):
    """Proxy/UE component space → Blender."""
    return Vector((-y, -x, z + 88.0))


# ---------------------------------------------------------------- scene

def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    scene.render.fps = FPS
    return scene


# ---------------------------------------------------------------- armature

# name: (parent, head (ue), tail (ue))
BONES = {
    "root": (None, (0, 0, -88), (0, 0, -70)),
    "pelvis": ("root", (0, 0, -31), (0, 0, -30)),
    "spine_01": ("pelvis", (0, 0, -30), (0, 0, -5)),
    "spine_02": ("spine_01", (0, 0, -5), (0, 0, 12)),
    "neck": ("spine_02", (0, 0, 12), (0, 0, 30)),
    "head": ("neck", (0, 0, 30), (0, 0, 54)),
}
for side, s in (("l", -1), ("r", 1)):
    BONES.update({
        f"clavicle_{side}": ("spine_02", (0, 0, 12), (0, 21 * s, 12)),
        f"upperarm_{side}": (f"clavicle_{side}", (0, 21 * s, 12), (0, 21 * s, -9)),
        f"lowerarm_{side}": (f"upperarm_{side}", (0, 21 * s, -9), (0, 21 * s, -29)),
        f"hand_{side}": (f"lowerarm_{side}", (0, 21 * s, -29), (0, 21 * s, -39)),
        f"thigh_{side}": ("pelvis", (0, 9 * s, -31), (0, 9 * s, -57)),
        f"calf_{side}": (f"thigh_{side}", (0, 9 * s, -57), (0, 9 * s, -80)),
        f"foot_{side}": (f"calf_{side}", (0, 9 * s, -80), (10, 9 * s, -86)),
    })


def build_armature():
    arm_data = bpy.data.armatures.new("Armature")
    arm = bpy.data.objects.new("Armature", arm_data)  # named "Armature" so UE does not add an extra root bone
    bpy.context.scene.collection.objects.link(arm)
    bpy.context.view_layer.objects.active = arm
    bpy.ops.object.mode_set(mode="EDIT")
    for name, (parent, head, tail) in BONES.items():
        b = arm_data.edit_bones.new(name)
        b.head, b.tail, b.roll = ue(*head), ue(*tail), 0.0
        if parent:
            b.parent = arm_data.edit_bones[parent]
            b.use_connect = False
    bpy.ops.object.mode_set(mode="OBJECT")
    return arm


# ---------------------------------------------------------------- mesh

class BodyBuilder:
    """Collects primitives into one bmesh; remembers bone and build-scaling axis per vertex."""

    def __init__(self):
        self.bm = bmesh.new()
        self.uv = self.bm.loops.layers.uv.new("UVMap")
        self.vert_info = {}  # BMVert -> (bone, axis_xy or None); resolved to mesh indices in finish()

    def _register(self, verts, bone, material, axis, smooth):
        faces = {f for v in verts for f in v.link_faces}
        for f in faces:
            f.material_index = material
            f.smooth = smooth
        for v in verts:
            self.vert_info[v] = (bone, axis)

    def cylinder(self, bone, material, center_ue, size_ue, z0, z1, axis="limb", segments=12):
        """Vertical cylinder; size_ue = (depth X, width Y) in cm, z in ue space."""
        res = bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segments,
                                    radius1=0.5, radius2=0.5, depth=1.0, calc_uvs=True)
        c = ue(center_ue[0], center_ue[1], (z0 + z1) / 2)
        m = Matrix.Translation(c) @ Matrix.Diagonal((size_ue[1], size_ue[0], abs(z1 - z0), 1.0))
        bmesh.ops.transform(self.bm, matrix=m, verts=res["verts"])
        self._register(res["verts"], bone, material, self._axis(axis, c), smooth=False)

    def sphere(self, bone, material, center_ue, size_ue, axis=None):
        res = bmesh.ops.create_uvsphere(self.bm, u_segments=12, v_segments=8, radius=0.5, calc_uvs=True)
        c = ue(*center_ue)
        m = Matrix.Translation(c) @ Matrix.Diagonal((size_ue[1], size_ue[0], size_ue[2], 1.0))
        bmesh.ops.transform(self.bm, matrix=m, verts=res["verts"])
        self._register(res["verts"], bone, material, self._axis(axis, c), smooth=True)

    @staticmethod
    def _axis(kind, center):
        if kind == "body":
            return (0.0, 0.0)
        if kind == "limb":
            return (center.x, center.y)
        return None


SKIN, OUTFIT, ACCENT, LEGS = range(4)


def build_body(arm):
    b = BodyBuilder()
    # Torso core slightly inside the catalog's outfit shells (they attach to spine_01 and cover it).
    b.cylinder("spine_01", OUTFIT, (0, 0), (24, 34), -30, 14, axis="body")
    b.cylinder("pelvis", ACCENT, (0, 0), (24, 32), -41, -27, axis="body")
    b.cylinder("neck", SKIN, (0, 0), (10, 10), 13, 25, axis=None)
    for side, s in (("l", -1), ("r", 1)):
        y = 21 * s
        b.sphere(f"upperarm_{side}", OUTFIT, (0, y, 10), (11, 11, 9), axis="limb")       # shoulder
        b.cylinder(f"upperarm_{side}", OUTFIT, (0, y), (11, 11), 13, -9)                  # sleeve
        b.cylinder(f"lowerarm_{side}", SKIN, (0, y), (8.4, 8.4), -7, -30)                 # forearm
        b.sphere(f"hand_{side}", SKIN, (0, y, -34), (10, 10, 10))
        y = 9 * s
        b.cylinder(f"thigh_{side}", LEGS, (0, y), (14, 14), -31, -57)
        b.sphere(f"calf_{side}", LEGS, (0, y, -56), (13.5, 13.5, 8), axis="limb")         # knee
        b.cylinder(f"calf_{side}", LEGS, (0, y), (13, 13), -56, -80)

    mesh = bpy.data.meshes.new("SK_HorizonBody")
    b.bm.verts.index_update()
    vert_info = [None] * len(b.bm.verts)
    for v, info in b.vert_info.items():
        vert_info[v.index] = info
    assert all(vert_info), "every vertex must belong to a primitive"
    b.bm.to_mesh(mesh)
    b.bm.free()
    obj = bpy.data.objects.new("SK_HorizonBody", mesh)
    bpy.context.scene.collection.objects.link(obj)

    for name, color in (("Skin", (0.9, 0.7, 0.55)), ("Outfit", (0.2, 0.7, 0.68)), ("Accent", (0.18, 0.19, 0.26)), ("Legs", (0.15, 0.15, 0.2))):
        mat = bpy.data.materials.new(name)
        mat.diffuse_color = (*color, 1.0)
        mesh.materials.append(mat)

    # Rigid skinning: every vertex belongs to exactly one bone.
    groups = {name: obj.vertex_groups.new(name=name) for name in BONES}
    for index, (bone, _) in enumerate(vert_info):
        groups[bone].add([index], 1.0, "REPLACE")

    # Build shape keys: radial scale around the body / limb axis.
    obj.shape_key_add(name="Basis", from_mix=False)
    for key_name, factor in (("Slim", SLIM), ("Sturdy", STURDY)):
        key = obj.shape_key_add(name=key_name, from_mix=False)
        key.value = 0.0
        for index, (_, axis) in enumerate(vert_info):
            if axis is None:
                continue
            co = key.data[index].co
            co.x = axis[0] + (co.x - axis[0]) * factor
            co.y = axis[1] + (co.y - axis[1]) * factor

    obj.parent = arm
    mod = obj.modifiers.new("Armature", "ARMATURE")
    mod.object = arm
    return obj


# ---------------------------------------------------------------- animation

def rest_rotation(arm, bone):
    return arm.data.bones[bone].matrix_local.to_quaternion()


def set_rot(arm, bone, axis, degrees):
    """Rotation about an armature-space axis (Blender coords), relative to the bone's rest pose."""
    rest = rest_rotation(arm, bone)
    q = Quaternion(axis, math.radians(degrees))
    pb = arm.pose.bones[bone]
    pb.rotation_mode = "QUATERNION"
    pb.rotation_quaternion = rest.inverted() @ q @ rest


def combine_rot(arm, bone, rotations):
    rest = rest_rotation(arm, bone)
    q = Quaternion()
    for axis, degrees in rotations:
        q = Quaternion(axis, math.radians(degrees)) @ q
    pb = arm.pose.bones[bone]
    pb.rotation_mode = "QUATERNION"
    pb.rotation_quaternion = rest.inverted() @ q @ rest


def set_loc(arm, bone, offset):
    rest = rest_rotation(arm, bone)
    arm.pose.bones[bone].location = rest.inverted() @ Vector(offset)


LATERAL = Vector((1, 0, 0))   # swing axis (forward swing = negative angle for hanging limbs)
FORWARD = Vector((0, 1, 0))   # Blender +Y is backwards; rotation about it tilts sideways
UP = Vector((0, 0, 1))


def pose_locomotion(arm, p, amp):
    s = math.sin(2 * math.pi * p)
    c = math.cos(2 * math.pi * p)
    # Legs: left forward when s > 0 (forward swing = negative angle).
    set_rot(arm, "thigh_l", LATERAL, -amp["thigh"] * s - amp["thigh_bias"])
    set_rot(arm, "thigh_r", LATERAL, amp["thigh"] * s - amp["thigh_bias"])
    set_rot(arm, "calf_l", LATERAL, amp["knee0"] + amp["knee"] * max(0.0, c))
    set_rot(arm, "calf_r", LATERAL, amp["knee0"] + amp["knee"] * max(0.0, -c))
    set_rot(arm, "foot_l", LATERAL, -0.4 * amp["knee"] * max(0.0, c))
    set_rot(arm, "foot_r", LATERAL, -0.4 * amp["knee"] * max(0.0, -c))
    # Arms opposite to legs, elbows bent forward.
    set_rot(arm, "upperarm_l", LATERAL, amp["arm"] * s)
    set_rot(arm, "upperarm_r", LATERAL, -amp["arm"] * s)
    set_rot(arm, "lowerarm_l", LATERAL, -amp["elbow"] - 0.3 * amp["elbow"] * max(0.0, -s))
    set_rot(arm, "lowerarm_r", LATERAL, -amp["elbow"] - 0.3 * amp["elbow"] * max(0.0, s))
    # Torso: lean forward, counter-twist, bob (highest when the legs pass).
    combine_rot(arm, "spine_01", [(LATERAL, amp["lean"]), (UP, amp["twist"] * s)])
    set_loc(arm, "pelvis", (0, 0, amp["bob"] * (abs(c) - 0.5)))
    set_rot(arm, "head", LATERAL, -0.5 * amp["lean"])


def key_pose(arm, frame):
    for pb in arm.pose.bones:
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        pb.keyframe_insert("location", frame=frame)


def clear_pose(arm):
    for pb in arm.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = Quaternion()
        pb.location = Vector()
        pb.scale = Vector((1, 1, 1))


def make_action(arm, name, frames, pose_fn):
    action = bpy.data.actions.new(name)
    action.use_fake_user = True
    arm.animation_data.action = action
    for f in range(frames + 1):  # last frame == first frame → seamless loop
        clear_pose(arm)
        pose_fn(f / frames)
        key_pose(arm, f)
    action.frame_range = (0, frames)
    return action


def build_actions(arm):
    arm.animation_data_create()
    walk = dict(thigh=24, thigh_bias=0, knee0=4, knee=38, arm=18, elbow=14, lean=3, twist=4, bob=1.6)
    run = dict(thigh=42, thigh_bias=6, knee0=12, knee=85, arm=38, elbow=75, lean=11, twist=7, bob=3.2)

    def idle(p):
        s = math.sin(2 * math.pi * p)
        set_rot(arm, "spine_01", LATERAL, 1.0 + 0.8 * s)
        set_loc(arm, "pelvis", (0, 0, 0.4 * s))
        set_rot(arm, "upperarm_l", FORWARD, -5 - 1.0 * s)
        set_rot(arm, "upperarm_r", FORWARD, 5 + 1.0 * s)
        set_rot(arm, "lowerarm_l", LATERAL, -10)
        set_rot(arm, "lowerarm_r", LATERAL, -10)
        set_rot(arm, "head", LATERAL, -0.8 * s)

    actions = [
        make_action(arm, "Idle", 2 * FPS, idle),
        make_action(arm, "Walk", FPS, lambda p: pose_locomotion(arm, p, walk)),
        make_action(arm, "Run", round(0.6 * FPS), lambda p: pose_locomotion(arm, p, run)),
    ]
    clear_pose(arm)
    arm.animation_data.action = None
    return actions


# ---------------------------------------------------------------- export

def export(out_dir):
    os.makedirs(out_dir, exist_ok=True)
    fbx = os.path.join(out_dir, "SK_HorizonBody.fbx")
    bpy.ops.export_scene.fbx(
        filepath=fbx,
        use_selection=False,
        object_types={"ARMATURE", "MESH"},
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE",
        mesh_smooth_type="FACE",
        use_mesh_modifiers=False,  # keep shape keys
        add_leaf_bones=False,
        use_armature_deform_only=False,
        primary_bone_axis="Y",
        secondary_bone_axis="X",
        bake_anim=True,
        bake_anim_use_all_bones=True,
        bake_anim_use_nla_strips=False,
        bake_anim_use_all_actions=True,
        bake_anim_force_startend_keying=True,
        bake_anim_simplify_factor=0.0,
    )
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(out_dir, "SK_HorizonBody.blend"))
    print(f"HORIZON: wrote {fbx}")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    repo = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    out_dir = argv[0] if argv else os.path.join(repo, "Art", "Characters")
    reset_scene()
    arm = build_armature()
    build_body(arm)
    actions = build_actions(arm)
    print("HORIZON: actions", [a.name for a in actions], "verts", len(bpy.data.meshes["SK_HorizonBody"].vertices))
    export(out_dir)


if __name__ == "__main__":
    main()
