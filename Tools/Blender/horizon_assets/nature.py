"""Island nature assets: palms, broadleaf trees, rocks, bushes, reeds and ground cover."""
from __future__ import annotations

import math

from mathutils import Vector

from .core import AssetBuilder, rotate, scale, translate


def _lerp(a, b, t):
    return a + (b - a) * t


def _arc(length, start_deg, end_deg, points=7, curve=1.0):
    """Spine in the local XZ plane bending from start to end elevation (degrees)."""
    pts, p = [Vector((0, 0, 0))], Vector((0, 0, 0))
    for j in range(1, points):
        u = j / (points - 1)
        elev = math.radians(_lerp(start_deg, end_deg, u ** curve))
        p = p + Vector((math.cos(elev), 0, math.sin(elev))) * (length / (points - 1))
        pts.append(p.copy())
    return pts


def palm(name="SM_Palm_A", seed=1, height=4.8, lean=20.0, fronds=8):
    b = AssetBuilder(name, ["Bark", "Leaf", "Nut"], seed=seed)
    rng = b.rng
    segments, pos, direction = 7, Vector((0, 0, 0)), None
    seg_len = height / segments
    for i in range(segments):
        t = i / (segments - 1)
        m_rot = rotate(pitch=lean * t ** 1.6, yaw=rng.uniform(-4, 4))
        r = _lerp(0.2, 0.11, t)
        # Each ring flares at its base → the banded trunk typical for stylized palms.
        b.cone("Bark", r * 1.12, r * 0.9, seg_len * 1.04, translate(*pos) @ m_rot, segments=7, shade=(0.62, 1.0))
        direction = m_rot.to_3x3() @ Vector((0, 0, 1))
        pos = pos + direction * seg_len
    top = pos

    for k in range(fronds):
        yaw = k * 360 / fronds + rng.uniform(-12, 12)
        length = rng.uniform(1.9, 2.5)
        spine = _arc(length, rng.uniform(18, 30), -rng.uniform(32, 52), points=8, curve=1.3)
        widths = [0.03, 0.18, 0.28, 0.32, 0.3, 0.24, 0.14, 0.02]
        b.ribbon("Leaf", spine, widths, translate(*top) @ rotate(yaw=yaw), fold=0.35, serration=0.3,
                 shade=(0.55, 1.0), wind=(0.15, 1.0))
    for k in range(4):  # young upright fronds in the centre
        yaw = k * 90 + 45
        spine = _arc(rng.uniform(1.1, 1.4), 62, 30, points=6)
        b.ribbon("Leaf", spine, [0.02, 0.12, 0.17, 0.15, 0.1, 0.02], translate(*top) @ rotate(yaw=yaw),
                 fold=0.4, serration=0.25, shade=(0.7, 1.0), wind=(0.1, 0.7))
    for k in range(4):
        a = math.radians(k * 90 + 20)
        b.blob("Nut", 0.11, translate(top.x + math.cos(a) * 0.16, top.y + math.sin(a) * 0.16, top.z - 0.16),
               subdiv=1, roughness=0.08, shade=(0.7, 0.95))
    b.collision_cylinder(0.24, height * 0.7)
    return b


def broadleaf(name="SM_Tree_Broadleaf_A", seed=2, height=5.2):
    b = AssetBuilder(name, ["Bark", "Leaf"], seed=seed, ao_height=1.2)
    rng = b.rng
    trunk_h = height * 0.5
    b.cone("Bark", 0.3, 0.16, trunk_h, segments=8, shade=(0.6, 1.0))
    b.cone("Bark", 0.42, 0.0, 0.5, segments=8, shade=(0.55, 0.8))  # root flare
    for yaw in (rng.uniform(0, 120), rng.uniform(150, 260)):
        b.cone("Bark", 0.12, 0.05, 1.3, translate(z=trunk_h * 0.75) @ rotate(pitch=38, yaw=yaw), segments=6, shade=(0.7, 1.0))
    crown_z = trunk_h + 1.0
    clumps = [(0, 0, crown_z + 0.3, 1.35)]
    for i in range(6):
        a = math.radians(i * 60 + rng.uniform(-20, 20))
        d = rng.uniform(0.8, 1.2)
        clumps.append((math.cos(a) * d, math.sin(a) * d, crown_z + rng.uniform(-0.4, 0.6), rng.uniform(0.75, 1.05)))
    for x, y, z, r in clumps:
        b.blob("Leaf", r, translate(x, y, z) @ scale(1.0, 1.0, 0.82), subdiv=1, roughness=0.22, freq=1.2,
               shade=(0.55, 1.0), wind=(0.2, 0.8))
    b.collision_cylinder(0.32, trunk_h)
    return b


def rock(name="SM_Rock_A", seed=3, size=(1.9, 1.5, 1.1), secondary=True, pointy=False):
    b = AssetBuilder(name, ["Rock", "Moss"], seed=seed, ao_height=0.5, facet_jitter=0.1)
    sx, sy, sz = size
    lift = 0.35 * sz
    faces = b.blob("Rock", 1.0, translate(z=lift) @ scale(sx / 2, sy / 2, sz / 2 * (1.6 if pointy else 1.0)),
                   subdiv=2, roughness=0.3, freq=1.4, shade=(0.62, 1.0), flatten_bottom=0.35)
    b.bm.normal_update()
    hull = [v.co.copy() for f in faces for v in f.verts]
    if secondary:
        faces |= b.blob("Rock", 1.0, translate(sx * 0.42, sy * 0.3, 0.15) @ scale(sx * 0.28, sy * 0.25, sz * 0.3),
                        subdiv=1, roughness=0.25, shade=(0.6, 0.95), flatten_bottom=0.3)
    b.bm.normal_update()
    top = max(v.co.z for f in faces for v in f.verts)
    moss = b.slots.index("Moss")
    for f in faces:  # mossy caps on upward faces in the upper part (stylized cliff look)
        if f.normal.z > 0.88 and f.calc_center_median().z > top * 0.72:
            f.material_index = moss
    b.collision.append(hull)
    return b


def berry_bush(name="SM_Bush_Berry_A", seed=4):
    b = AssetBuilder(name, ["Leaf", "Berry"], seed=seed, ao_height=0.4)
    rng = b.rng
    clumps = [(0, 0, 0.42, 0.5), (0.38, 0.12, 0.32, 0.36), (-0.3, 0.28, 0.3, 0.34), (0.05, -0.38, 0.3, 0.33)]
    leaf_faces = set()
    for x, y, z, r in clumps:
        leaf_faces |= b.blob("Leaf", r, translate(x, y, z), subdiv=1, roughness=0.25, shade=(0.5, 1.0), wind=(0.0, 0.5))
    b.bm.normal_update()
    outward = sorted((f for f in leaf_faces if f.normal.z > -0.2), key=lambda f: rng.random())[:9]
    for f in outward:
        c = f.calc_center_median() + f.normal * 0.04
        b.blob("Berry", 0.055, translate(*c), subdiv=1, roughness=0.05, shade=(0.8, 1.0))
    b.collision_cylinder(0.55, 0.8)
    return b


def reed(name="SM_Reed_A", seed=5):
    b = AssetBuilder(name, ["Reed", "Cattail"], seed=seed, ao_height=0.3)
    rng = b.rng
    for i in range(13):
        a = rng.uniform(0, 360)
        r = rng.uniform(0.0, 0.18)
        length = rng.uniform(0.8, 1.4)
        spine = _arc(length, 88, rng.uniform(55, 75), points=5, curve=1.5)
        b.ribbon("Reed", spine, [0.035, 0.03, 0.025, 0.015, 0.003],
                 translate(math.cos(math.radians(a)) * r, math.sin(math.radians(a)) * r, 0) @ rotate(yaw=a),
                 shade=(0.45, 1.0), wind=(0.0, 1.0))
    for x, y, h in ((0.05, 0.02, 1.35), (-0.08, 0.06, 1.15)):
        b.cone("Reed", 0.012, 0.01, h, translate(x, y, 0), segments=5, shade=(0.6, 0.9), wind=(0.0, 0.9))
        b.cone("Cattail", 0.035, 0.03, 0.22, translate(x, y, h - 0.05), segments=6, shade=(0.8, 1.0), wind=0.9)
    b.collision_cylinder(0.25, 1.0)
    return b


def grass_tuft(name="SM_GrassTuft_A", seed=6, blades=9, height=0.45):
    b = AssetBuilder(name, ["Grass"], seed=seed, ao_height=0.15, ao_strength=0.2, facet_jitter=0.04)
    rng = b.rng
    for i in range(blades):
        a = i * 360 / blades + rng.uniform(-15, 15)
        r = rng.uniform(0.0, 0.07)
        h = height * rng.uniform(0.6, 1.0)
        spine = _arc(h, rng.uniform(78, 88), rng.uniform(35, 65), points=4, curve=1.8)
        b.ribbon("Grass", spine, [0.03, 0.026, 0.015, 0.002],
                 translate(math.cos(math.radians(a)) * r, math.sin(math.radians(a)) * r, 0) @ rotate(yaw=a),
                 shade=(0.45, 1.0), wind=(0.0, 1.0))
    return b


def flower(name="SM_Flower_A", seed=7, petals=5, height=0.34):
    b = AssetBuilder(name, ["Stem", "Petal", "Center"], seed=seed, ao_height=0.12, ao_strength=0.2)
    rng = b.rng
    stem = _arc(height, 90, 80, points=4)
    b.ribbon("Stem", stem, [0.012, 0.01, 0.008, 0.006], shade=(0.5, 0.9), wind=(0.0, 0.8))
    top = stem[-1]
    for k in range(2):  # leaves on the stem
        b.ribbon("Stem", _arc(0.14, 40, 5, points=4), [0.01, 0.03, 0.025, 0.003],
                 translate(0, 0, 0.06 + k * 0.08) @ rotate(yaw=k * 180 + 30), fold=0.4, shade=(0.6, 0.95), wind=(0.1, 0.5))
    for k in range(petals):
        b.ribbon("Petal", _arc(0.075, 25, -10, points=4), [0.012, 0.03, 0.028, 0.006],
                 translate(*top) @ rotate(yaw=k * 360 / petals + rng.uniform(-8, 8)), fold=0.25, shade=(0.8, 1.0), wind=(0.8, 1.0))
    b.blob("Center", 0.022, translate(top.x, top.y, top.z + 0.006), subdiv=1, roughness=0.1, shade=(0.85, 1.0), wind=0.9)
    return b


ASSETS = {
    "SM_Palm_A": lambda: palm("SM_Palm_A", seed=11, height=4.8, lean=20, fronds=8),
    "SM_Palm_B": lambda: palm("SM_Palm_B", seed=12, height=5.6, lean=30, fronds=9),
    "SM_Tree_Broadleaf_A": lambda: broadleaf("SM_Tree_Broadleaf_A", seed=21),
    "SM_Tree_Broadleaf_B": lambda: broadleaf("SM_Tree_Broadleaf_B", seed=22, height=4.4),
    "SM_Rock_A": lambda: rock("SM_Rock_A", seed=31),
    "SM_Rock_B": lambda: rock("SM_Rock_B", seed=32, size=(2.4, 1.8, 0.8), secondary=False),
    "SM_Rock_C": lambda: rock("SM_Rock_C", seed=33, size=(1.4, 1.2, 1.5), pointy=True),
    "SM_Bush_Berry_A": lambda: berry_bush("SM_Bush_Berry_A", seed=41),
    "SM_Reed_A": lambda: reed("SM_Reed_A", seed=51),
    "SM_GrassTuft_A": lambda: grass_tuft("SM_GrassTuft_A", seed=61, blades=9, height=0.45),
    "SM_GrassTuft_B": lambda: grass_tuft("SM_GrassTuft_B", seed=62, blades=14, height=0.32),
    "SM_Flower_A": lambda: flower("SM_Flower_A", seed=71),
}
