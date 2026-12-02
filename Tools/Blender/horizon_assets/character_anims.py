"""Procedural keyframed animation set for the player rig (in place, 30 fps).

Rotations are given in degrees about armature axes relative to the rest pose (character faces -Y),
applied in Y → X → Z order (arms are lowered from the A-pose first, then swung):
  Y  arms towards the body: left +Y, right -Y
  X  forward swing of legs/arms is negative; knee flexion: calf +X; spine/head lean forward +X
  Z  twist (yaw)
  flex  elbow flexion about the true hinge axis of the A-posed forearm (positive = bend forward)
Loops are periodic in their phase so they cycle seamlessly in Unreal.
"""
from __future__ import annotations

import math
import os

import bpy
from mathutils import Euler, Matrix, Vector

from . import character_rig as rig

TAU = 2 * math.pi
_ARM_L = Vector((math.cos(math.radians(40)), 0, -math.sin(math.radians(40))))
HINGES = {  # forearm direction × forward (-Y): positive rotation bends the forearm forward
    "lowerarm_l": _ARM_L.cross(Vector((0, -1, 0))).normalized(),
    "lowerarm_r": Vector((-_ARM_L.x, 0, _ARM_L.z)).cross(Vector((0, -1, 0))).normalized(),
}


def _pose(armature, rotations, pelvis_offset=0.0):
    """rotations: bone → (x, y, z) degrees about armature axes; pelvis_offset in cm (up)."""
    for pb in armature.pose.bones:
        pb.rotation_mode = "QUATERNION"
        pb.rotation_quaternion = (1, 0, 0, 0)
        pb.location = (0, 0, 0)
    for name, (x, y, z, flex) in rotations.items():
        pb = armature.pose.bones[name]
        rest = pb.bone.matrix_local.to_3x3()
        world = Euler((math.radians(x), math.radians(y), math.radians(z)), "YXZ").to_matrix()
        if flex and name in HINGES:
            world = world @ Matrix.Rotation(math.radians(flex), 3, HINGES[name])
        pb.rotation_quaternion = (rest.inverted() @ world @ rest).to_quaternion()
    armature.pose.bones["pelvis"].location = (0, pelvis_offset, 0)  # pelvis bone points up: local Y = up


def _key(armature, frame):
    for pb in armature.pose.bones:
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        pb.keyframe_insert("location", frame=frame)


def _add(target, bone, x=0.0, y=0.0, z=0.0, flex=0.0):
    ox, oy, oz, of = target.get(bone, (0.0, 0.0, 0.0, 0.0))
    target[bone] = (ox + x, oy + y, oz + z, of + flex)


def relaxed(arm_down=34.0, elbow=14.0):
    """Base standing pose: arms from the A-pose down to the sides, soft elbows."""
    pose = {}
    _add(pose, "upperarm_l", y=arm_down)
    _add(pose, "upperarm_r", y=-arm_down)
    _add(pose, "lowerarm_l", flex=elbow)
    _add(pose, "lowerarm_r", flex=elbow)
    return pose


def gait(phase, stride, knee, lean, arm_swing, elbow, bob, twist=4.0, arm_down=30.0):
    """Shared walk/run/sprint cycle. phase 0..1."""
    p = relaxed(arm_down, elbow)
    for side, offset, sign in (("l", 0.0, 1), ("r", math.pi, -1)):
        a = TAU * phase + offset
        thigh = -stride * math.sin(a)                       # negative = forward
        swing = max(0.0, math.sin(a + math.pi / 2))         # leg travelling forward → knee lifts
        calf = 6.0 + knee * swing ** 1.5
        _add(p, f"thigh_{side}", x=thigh - knee * 0.25 * swing)
        _add(p, f"calf_{side}", x=calf)
        _add(p, f"foot_{side}", x=-(thigh + calf) * 0.55 + 10.0 * max(0.0, -math.sin(a)))
        _add(p, f"upperarm_{side}", x=arm_swing * math.sin(a), z=sign * 4.0)
    _add(p, "spine_01", x=lean * 0.4, z=twist * math.sin(TAU * phase))
    _add(p, "spine_03", x=lean * 0.6, z=twist * 0.6 * math.sin(TAU * phase))
    _add(p, "pelvis", z=-twist * math.sin(TAU * phase))
    _add(p, "head", x=-lean * 0.6)
    offset = -bob * math.cos(2 * TAU * phase)
    return p, offset


def idle(t):
    p = relaxed()
    breath = math.sin(TAU * t)
    _add(p, "spine_03", x=-1.5 * breath)
    _add(p, "upperarm_l", y=-1.5 * breath)
    _add(p, "upperarm_r", y=1.5 * breath)
    _add(p, "head", x=1.5 * math.sin(TAU * t + 1), z=4 * math.sin(TAU * t * 0.5 * 2))
    return p, -0.4 * breath


def jump(t):
    """Crouch → push off (one-shot)."""
    crouch = math.sin(math.pi * min(t / 0.55, 1.0)) if t < 0.55 else 0.0
    extend = max(0.0, (t - 0.45) / 0.55)
    p = relaxed(30 - 60 * extend, 20)
    for s in ("l", "r"):
        _add(p, f"thigh_{s}", x=-38 * crouch + 8 * extend)
        _add(p, f"calf_{s}", x=70 * crouch)
        _add(p, f"foot_{s}", x=-32 * crouch + 20 * extend)
        _add(p, f"upperarm_{s}", x=25 * crouch - 70 * extend)
    _add(p, "spine_01", x=18 * crouch)
    return p, -14 * crouch + 3 * extend


def fall(t):
    p = relaxed(-35, 30)
    flail = math.sin(TAU * t)
    for s, sign in (("l", 1), ("r", -1)):
        _add(p, f"thigh_{s}", x=-30 + 8 * flail * sign)
        _add(p, f"calf_{s}", x=45 - 6 * flail * sign)
        _add(p, f"upperarm_{s}", x=-20 + 10 * flail * sign)
    _add(p, "spine_03", x=-6)
    return p, 0.0


def land(t):
    impact = math.sin(math.pi * min(t / 0.7, 1.0)) * (1 - t * 0.3)
    p = relaxed(20, 25)
    for s in ("l", "r"):
        _add(p, f"thigh_{s}", x=-40 * impact)
        _add(p, f"calf_{s}", x=75 * impact)
        _add(p, f"foot_{s}", x=-35 * impact)
        _add(p, f"upperarm_{s}", x=-25 * impact)
    _add(p, "spine_01", x=20 * impact)
    return p, -16 * impact


def swim(t):
    """Head-above-water breaststroke with frog kick (torso leaned forward)."""
    a = TAU * t
    p = {}
    _add(p, "spine_01", x=22)
    _add(p, "spine_03", x=18)
    _add(p, "head", x=-35)
    reach = 0.5 - 0.5 * math.cos(a)
    for s, sign in (("l", 1), ("r", -1)):
        _add(p, f"upperarm_{s}", x=-70 - 30 * reach, y=sign * (-25 + 55 * reach))
        _add(p, f"lowerarm_{s}", flex=60 * (1 - reach))
        kick = 0.5 - 0.5 * math.cos(a + math.pi)
        _add(p, f"thigh_{s}", x=-25 * kick, y=sign * -12 * kick)
        _add(p, f"calf_{s}", x=20 + 80 * kick)
        _add(p, f"foot_{s}", x=30)
    return p, 2 * math.sin(a)


def harvest(t):
    """Two-handed overhead chop (axe/pickaxe), impact at ~60 %."""
    raise_ = math.sin(math.pi * min(t / 0.5, 1.0)) if t < 0.5 else 0.0
    strike = math.sin(math.pi * min(max(t - 0.45, 0) / 0.4, 1.0))
    p = relaxed(30, 25)
    for s, sign in (("l", 1), ("r", -1)):
        _add(p, f"upperarm_{s}", x=-160 * raise_ - 55 * strike, y=sign * -8)
        _add(p, f"lowerarm_{s}", flex=45 * raise_)
    _add(p, "spine_01", x=-10 * raise_ + 22 * strike)
    _add(p, "spine_03", x=-8 * raise_ + 15 * strike)
    for s in ("l", "r"):
        _add(p, f"thigh_{s}", x=-10 * strike)
        _add(p, f"calf_{s}", x=18 * strike)
    return p, -4 * strike


def hammer(t):
    """One-handed hammer strikes (building)."""
    a = TAU * t * 2
    up = 0.5 + 0.5 * math.sin(a)
    p = relaxed()
    _add(p, "upperarm_r", x=-95 * up - 35)
    _add(p, "lowerarm_r", flex=70 * up + 15)
    _add(p, "upperarm_l", x=-40)
    _add(p, "lowerarm_l", flex=70)
    _add(p, "spine_03", x=8 + 6 * (1 - up))
    return p, 0.0


def wave(t):
    """Raised hand waving hello (forearm swings in front of the shoulder)."""
    a = TAU * t * 2.5
    lift = math.sin(math.pi * min(t / 0.25, 1.0)) if t < 0.25 else (1.0 if t < 0.8 else math.cos(math.pi * (t - 0.8) / 0.4))
    p = relaxed()
    _add(p, "upperarm_r", x=-125 * lift, y=-10 * lift)
    _add(p, "lowerarm_r", flex=(25 + 30 * (0.5 + 0.5 * math.sin(a))) * lift)
    _add(p, "spine_03", z=-6 * lift)
    _add(p, "head", z=-8 * lift, x=-4 * lift)
    return p, 0.0


# name: (frames, function, loop)
CLIPS = {
    "A_Idle": (60, idle, True),
    "A_Walk": (32, lambda t: gait(t, stride=26, knee=42, lean=4, arm_swing=22, elbow=18, bob=1.6), True),
    "A_Run": (22, lambda t: gait(t, stride=42, knee=90, lean=12, arm_swing=40, elbow=80, bob=3.5, twist=7), True),
    "A_Sprint": (18, lambda t: gait(t, stride=54, knee=108, lean=20, arm_swing=58, elbow=90, bob=4.5, twist=9, arm_down=26), True),
    "A_Jump": (12, jump, False),
    "A_Fall": (24, fall, True),
    "A_Land": (12, land, False),
    "A_Swim": (36, swim, True),
    "A_Harvest": (24, harvest, False),
    "A_Hammer": (20, hammer, False),
    "A_Wave": (40, wave, False),
}


def bake(armature, name):
    frames, function, loop = CLIPS[name]
    armature.animation_data_create()
    action = bpy.data.actions.new(name)
    armature.animation_data.action = action
    last = frames if loop else frames - 1   # loops repeat frame 0 at the end for seamless cycling
    for frame in range(last + 1):
        t = frame / frames if loop else frame / max(frames - 1, 1)
        rotations, pelvis = function(t)
        _pose(armature, rotations, pelvis)
        _key(armature, frame)
    bpy.context.scene.frame_start, bpy.context.scene.frame_end = 0, last
    return last + 1


def export_all(out_dir, fresh_scene):
    for name in CLIPS:
        armature = fresh_scene()
        length = bake(armature, name)
        rig.export_animation(os.path.join(out_dir, "Anims", f"{name}.fbx"), armature)
        yield name, length
