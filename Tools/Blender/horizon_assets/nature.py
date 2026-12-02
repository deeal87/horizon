"""Island nature assets in the reference look: broad-leaf palms, chunky faceted rocks with grass caps,
fern bushes, dense grass, low-poly trees. See Docs/ART_DIRECTION.md (reference 1: stylized low-poly island)."""
from __future__ import annotations

import math

from mathutils import Vector

from .core import AssetBuilder, rotate, translate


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


def broad_leaf(b, slot, matrix, length, width, start_deg, end_deg, lobes=5, fold=0.45, twist=0.0,
               shade=(0.5, 0.92), wind=(0.1, 1.0)):
    """Broad, lobed leaf with a raised midrib: the chunky palm/fern leaf of the reference."""
    n = lobes * 2 + 1
    spine = _arc(length, start_deg, end_deg, points=n, curve=1.35)
    widths = []
    for i in range(n):
        u = i / (n - 1)
        w = width * math.sin(math.pi * min(u * 1.08, 1.0)) ** 0.55 * (1.0 - 0.2 * u)
        widths.append(w * (0.5 if i % 2 else 1.0))  # notches between lobes → jagged silhouette
    widths[0], widths[-1] = width * 0.06, 0.0
    return b.ribbon(slot, spine, widths, matrix @ rotate(roll=twist), fold=fold, shade=shade, wind=wind)


def grass_clump(b, centre, blades=7, height=0.35, spread=0.08, slot="Grass"):
    rng = b.rng
    for _ in range(blades):
        a = rng.uniform(0, 360)
        r = rng.uniform(0, spread)
        h = height * rng.uniform(0.55, 1.0)
        spine = _arc(h, rng.uniform(75, 88), rng.uniform(30, 60), points=4, curve=1.8)
        offset = Vector((math.cos(math.radians(a)) * r, math.sin(math.radians(a)) * r, 0))
        b.ribbon(slot, spine, [0.022, 0.018, 0.01, 0.0], translate(*(Vector(centre) + offset)) @ rotate(yaw=a),
                 shade=(0.58, 1.0), wind=(0.0, 1.0), back_shade=0.85)


def palm(name="SM_Palm_A", seed=1, height=5.4, lean=22.0, leaves=8):
    b = AssetBuilder(name, ["Bark", "Leaf", "Nut"], seed=seed, top_light=0.1)
    rng = b.rng
    segments, pos = 9, Vector((0, 0, 0))
    seg_len = height / segments
    yaw = rng.uniform(0, 360)
    for i in range(segments):
        t = i / (segments - 1)
        m_rot = rotate(pitch=lean * t ** 1.5, yaw=yaw)
        r = _lerp(0.2, 0.12, t)
        # Ring segments with a lip at the bottom → the banded trunk of stylized palms.
        b.cone("Bark", r * 1.18, r * 0.94, seg_len * 1.06, translate(*pos) @ m_rot @ rotate(yaw=rng.uniform(0, 60)),
               segments=6, shade=(0.5, 0.86))
        pos = pos + m_rot.to_3x3() @ Vector((0, 0, seg_len))
    top = pos
    b.cone("Bark", 0.17, 0.05, 0.32, translate(*top) @ rotate(pitch=lean * 0.8, yaw=yaw), segments=6, shade=(0.45, 0.7))

    for k in range(leaves):
        leaf_yaw = k * 360 / leaves + rng.uniform(-14, 14)
        broad_leaf(b, "Leaf", translate(*top) @ rotate(yaw=leaf_yaw), length=rng.uniform(2.0, 2.6),
                   width=rng.uniform(0.42, 0.55), start_deg=rng.uniform(28, 42), end_deg=-rng.uniform(50, 72),
                   lobes=5, twist=rng.uniform(-14, 14))
    for k in range(3):
        broad_leaf(b, "Leaf", translate(*top) @ rotate(yaw=k * 120 + 40), length=1.3, width=0.3,
                   start_deg=72, end_deg=40, lobes=3, shade=(0.62, 0.95), wind=(0.1, 0.6))
    for k in range(5):
        a = math.radians(k * 72 + 15)
        b.blob("Nut", 0.12, translate(top.x + math.cos(a) * 0.17, top.y + math.sin(a) * 0.17, top.z - 0.2),
               subdiv=1, roughness=0.12, shade=(0.6, 0.85))
    b.collision_cylinder(0.24, height * 0.7)
    return b


def broadleaf(name="SM_Tree_Broadleaf_A", seed=2, height=5.0):
    b = AssetBuilder(name, ["Bark", "Leaf"], seed=seed, ao_height=1.2, top_light=0.28, facet_jitter=0.1)
    rng = b.rng
    trunk_h = height * 0.45
    b.cone("Bark", 0.3, 0.17, trunk_h, segments=7, shade=(0.5, 0.85))
    b.cone("Bark", 0.48, 0.0, 0.55, segments=7, shade=(0.45, 0.7))  # root flare
    for branch_yaw in (rng.uniform(0, 120), rng.uniform(150, 260), rng.uniform(280, 340)):
        b.cone("Bark", 0.11, 0.05, 1.2, translate(z=trunk_h * 0.8) @ rotate(pitch=40, yaw=branch_yaw), segments=5, shade=(0.55, 0.85))
    crown_z = trunk_h + 0.4
    clumps = [(0, 0, crown_z + 0.5, 2.4, 2.2, 1.9)]
    for i in range(5):
        a = math.radians(i * 72 + rng.uniform(-20, 20))
        d = rng.uniform(0.9, 1.3)
        s = rng.uniform(1.5, 1.9)
        clumps.append((math.cos(a) * d, math.sin(a) * d, crown_z + rng.uniform(-0.2, 0.7), s, s * 0.9, s * 0.8))
    for x, y, z, sx, sy, sz in clumps:
        b.hull("Leaf", b.ellipsoid_points(16, sx, sy, sz, roughness=0.2), translate(x, y, z), shade=(0.55, 0.9),
               dissolve_deg=4, wind=0.35)
    b.collision_cylinder(0.32, trunk_h)
    return b


def rock(name="SM_Rock_A", seed=3, size=(1.9, 1.5, 1.2), pieces=2, grass=True):
    b = AssetBuilder(name, ["Rock", "Grass"], seed=seed, ao_height=0.5, facet_jitter=0.16, top_light=0.32)
    rng = b.rng
    sx, sy, sz = size
    main = b.ellipsoid_points(11, sx, sy, sz, min_z=0.0, roughness=0.42)
    faces = b.hull("Rock", main, shade=(0.6, 0.8), dissolve_deg=10)
    for _ in range(pieces - 1):
        s = rng.uniform(0.35, 0.55)
        a = math.radians(rng.uniform(0, 360))
        offset = translate(math.cos(a) * sx * 0.5, math.sin(a) * sy * 0.45, 0)
        faces |= b.hull("Rock", b.ellipsoid_points(10, sx * s, sy * s, sz * s * 1.1, min_z=0.0, roughness=0.42),
                        offset @ rotate(yaw=rng.uniform(0, 90)), shade=(0.58, 0.8), dissolve_deg=10)
    b.bm.normal_update()
    if grass:  # grass caps on the flattest top facets, as in the reference
        tops = sorted((f for f in faces if f.is_valid and f.normal.z > 0.8), key=lambda f: -f.calc_center_median().z)[:3]
        for centre in [f.calc_center_median() - Vector((0, 0, 0.02)) for f in tops]:
            grass_clump(b, centre, blades=9, height=0.3, spread=0.12)
    b.collision.append(main)
    return b


def fern(name="SM_Fern_A", seed=8, leaves=12, size=1.0, berries=False):
    b = AssetBuilder(name, ["Leaf", "Berry"] if berries else ["Leaf"], seed=seed, ao_height=0.3, top_light=0.12)
    rng = b.rng
    for k in range(leaves):
        yaw = k * 360 / leaves + rng.uniform(-12, 12)
        broad_leaf(b, "Leaf", translate(0, 0, 0.02) @ rotate(yaw=yaw), length=rng.uniform(0.7, 1.05) * size,
                   width=rng.uniform(0.17, 0.24) * size, start_deg=rng.uniform(55, 78), end_deg=rng.uniform(-25, 10),
                   lobes=4, fold=0.5, twist=rng.uniform(-18, 18), shade=(0.42, 0.95), wind=(0.0, 1.0))
    if berries:
        for _ in range(10):
            a, r = math.radians(rng.uniform(0, 360)), rng.uniform(0.1, 0.35) * size
            b.blob("Berry", 0.05, translate(math.cos(a) * r, math.sin(a) * r, rng.uniform(0.3, 0.55) * size),
                   subdiv=1, roughness=0.05, shade=(0.8, 1.0))
    b.collision_cylinder(0.45 * size, 0.7 * size)
    return b


def reed(name="SM_Reed_A", seed=5):
    b = AssetBuilder(name, ["Reed", "Cattail"], seed=seed, ao_height=0.3)
    rng = b.rng
    for _ in range(16):
        a = rng.uniform(0, 360)
        r = rng.uniform(0.0, 0.2)
        spine = _arc(rng.uniform(0.8, 1.5), 88, rng.uniform(50, 75), points=5, curve=1.5)
        b.ribbon("Reed", spine, [0.035, 0.03, 0.025, 0.015, 0.0],
                 translate(math.cos(math.radians(a)) * r, math.sin(math.radians(a)) * r, 0) @ rotate(yaw=a),
                 shade=(0.4, 0.95), wind=(0.0, 1.0), back_shade=0.85)
    for x, y, h in ((0.05, 0.02, 1.4), (-0.08, 0.06, 1.2), (0.1, -0.08, 1.05)):
        b.cone("Reed", 0.012, 0.01, h, translate(x, y, 0), segments=5, shade=(0.55, 0.9), wind=(0.0, 0.9))
        b.cone("Cattail", 0.038, 0.032, 0.22, translate(x, y, h - 0.05), segments=6, shade=(0.75, 1.0), wind=0.9)
    b.collision_cylinder(0.25, 1.0)
    return b


def grass_tuft(name="SM_GrassTuft_A", seed=6, blades=18, height=0.5):
    b = AssetBuilder(name, ["Grass"], seed=seed, ao_height=0.15, ao_strength=0.25, facet_jitter=0.05, top_light=0.0)
    grass_clump(b, (0, 0, 0), blades=blades, height=height, spread=0.1)
    return b


def flower(name="SM_Flower_A", seed=7, petals=6, height=0.34):
    b = AssetBuilder(name, ["Stem", "Petal", "Center"], seed=seed, ao_height=0.12, ao_strength=0.2)
    rng = b.rng
    stem = _arc(height, 90, 80, points=4)
    b.ribbon("Stem", stem, [0.012, 0.01, 0.008, 0.006], shade=(0.5, 0.9), wind=(0.0, 0.8))
    top = stem[-1]
    for k in range(2):
        broad_leaf(b, "Stem", translate(0, 0, 0.05 + k * 0.08) @ rotate(yaw=k * 180 + 30), length=0.16, width=0.05,
                   start_deg=45, end_deg=0, lobes=2, shade=(0.55, 0.9), wind=(0.1, 0.5))
    for k in range(petals):
        b.ribbon("Petal", _arc(0.075, 25, -10, points=4), [0.012, 0.032, 0.03, 0.006],
                 translate(*top) @ rotate(yaw=k * 360 / petals + rng.uniform(-8, 8)), fold=0.25, shade=(0.8, 1.0), wind=(0.8, 1.0))
    b.blob("Center", 0.024, translate(top.x, top.y, top.z + 0.006), subdiv=1, roughness=0.1, shade=(0.85, 1.0), wind=0.9)
    return b


ASSETS = {
    "SM_Palm_A": lambda: palm("SM_Palm_A", seed=11, height=5.4, lean=22, leaves=8),
    "SM_Palm_B": lambda: palm("SM_Palm_B", seed=12, height=6.4, lean=12, leaves=9),
    "SM_Tree_Broadleaf_A": lambda: broadleaf("SM_Tree_Broadleaf_A", seed=21),
    "SM_Tree_Broadleaf_B": lambda: broadleaf("SM_Tree_Broadleaf_B", seed=22, height=4.4),
    "SM_Rock_A": lambda: rock("SM_Rock_A", seed=31),
    "SM_Rock_B": lambda: rock("SM_Rock_B", seed=32, size=(2.4, 1.9, 0.9), pieces=1),
    "SM_Rock_C": lambda: rock("SM_Rock_C", seed=33, size=(1.5, 1.3, 1.7), pieces=2),
    "SM_RockCluster_A": lambda: rock("SM_RockCluster_A", seed=34, size=(4.2, 3.4, 3.6), pieces=4),
    "SM_RockSmall_A": lambda: rock("SM_RockSmall_A", seed=35, size=(0.8, 0.6, 0.45), pieces=1, grass=False),
    "SM_Fern_A": lambda: fern("SM_Fern_A", seed=81),
    "SM_Fern_B": lambda: fern("SM_Fern_B", seed=82, leaves=9, size=0.75),
    "SM_Bush_Berry_A": lambda: fern("SM_Bush_Berry_A", seed=41, leaves=11, size=0.9, berries=True),
    "SM_Reed_A": lambda: reed("SM_Reed_A", seed=51),
    "SM_GrassTuft_A": lambda: grass_tuft("SM_GrassTuft_A", seed=61, blades=18, height=0.5),
    "SM_GrassTuft_B": lambda: grass_tuft("SM_GrassTuft_B", seed=62, blades=24, height=0.34),
    "SM_Flower_A": lambda: flower("SM_Flower_A", seed=71),
}
