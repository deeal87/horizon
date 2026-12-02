"""Buildable assets: thatched hut, plank floor/wall, crate, workbench, campfire, lantern.

Convention: front (doors, porches) faces +X, pivot at ground centre, metres.
"""
from __future__ import annotations

import math

from .core import AssetBuilder, rotate, scale, translate

BEVEL = 0.012


def _boards_with_openings(b, slot, length, height, thickness, board_h, place, openings=(), shade=(0.78, 1.0)):
    """Horizontal plank wall along local X (centred), skipping rectangular openings (centre, bottom, width, height).

    place(x_center, z_bottom, seg_len) → Matrix placing a board segment. Random offsets give a hand-built look.
    """
    rows = int(round(height / board_h))
    for r in range(rows):
        z0, z1 = r * board_h, (r + 1) * board_h
        cuts = [(c - w / 2, c + w / 2) for c, bottom, w, h in openings if z0 < bottom + h and z1 > bottom]
        start = -length / 2
        segments = []
        for lo, hi in sorted(cuts) + [(length / 2, length / 2)]:
            if lo - start > 0.05:
                segments.append((start, lo))
            start = max(start, hi)
        for lo, hi in segments:
            seg = hi - lo
            jitter = b.rng.uniform(-0.012, 0.012)
            tint = b.rng.uniform(0.86, 1.0)
            b.box(slot, seg, thickness + jitter, board_h * 0.94, place((lo + hi) / 2, z0, seg),
                  shade=(shade[0] * tint, shade[1] * tint), bevel=BEVEL)


def _vertical_planks(b, slot, length, height, place, openings=(), board=0.2, thickness=0.07, shade=(0.62, 0.92)):
    """Vertical board wall along local X (centred), with gaps, uneven tops and rectangular openings."""
    n = int(length / board)
    for i in range(n):
        x0 = -length / 2 + i * length / n
        xc = x0 + length / n / 2
        h = height + b.rng.uniform(-0.05, 0.03)
        spans = [(0.0, h)]
        for c, bottom, w, oh in openings:
            if abs(xc - c) < w / 2:
                spans = [(0.0, bottom), (bottom + oh, h)]
        tint = b.rng.uniform(0.82, 1.0)
        for z0, z1 in spans:
            if z1 - z0 > 0.04:
                b.box(slot, length / n - 0.018, thickness, z1 - z0, place(xc, z0), shade=(shade[0] * tint, shade[1] * tint), bevel=0.01)


def barrel(b, matrix, height=0.8, radius=0.3):
    b.cone("Wood", radius * 0.85, radius, height / 2, matrix, segments=10, shade=(0.55, 0.85))
    b.cone("Wood", radius, radius * 0.85, height / 2, matrix @ translate(z=height / 2), segments=10, shade=(0.8, 0.95))
    for z in (0.08, height / 2 - 0.04, height - 0.12):
        r = radius * (0.9 if z < 0.2 or z > height - 0.2 else 1.0) + 0.015
        b.cone("Metal", r, r, 0.05, matrix @ translate(z=z), segments=10, shade=(0.6, 0.8))


def rope_coil(b, matrix, radius=0.22, turns=3):
    for t in range(turns):
        r = radius - t * 0.05
        for k in range(10):
            a = 2 * math.pi * k / 10
            b.cone("Rope", 0.025, 0.025, 2 * math.pi * r / 10 * 1.15,
                   matrix @ translate(math.cos(a) * r, math.sin(a) * r, 0.03 + t * 0.045) @ rotate(pitch=90, yaw=math.degrees(a) + 90)
                   @ translate(z=-math.pi * r / 10), segments=5, shade=(0.7, 0.9))


def hut(name="SM_Hut_A", seed=101):
    """Cosy stilt hut: vertical planks, layered thatch, X-braced door, porch with barrel and rope (reference 1)."""
    b = AssetBuilder(name, ["Wood", "WoodDark", "Straw", "Stone", "Metal", "Rope"], seed=seed, ao_height=0.7, top_light=0.14)
    lx, ly, wall_h, deck = 3.2, 3.0, 2.3, 0.32
    hx, hy = lx / 2, ly / 2
    pitch, overhang = 38.0, 0.55
    span = hx + overhang
    rise = span * math.tan(math.radians(pitch))
    top = deck + wall_h
    porch = 1.3

    # Stilts on stone footings, beams, deck (boards run along X) incl. porch
    for x in (-hx, 0.0, hx, hx + porch - 0.1):
        for y in (-hy, hy):
            b.blob("Stone", 0.17, translate(x, y, 0.03) @ scale(1, 1, 0.6), subdiv=1, roughness=0.25, shade=(0.6, 0.9))
            b.box("WoodDark", 0.16, 0.16, deck - 0.08, translate(x, y, 0.06), bevel=0.02)
    for y in (-hy, 0.0, hy):
        b.box("WoodDark", lx + porch + 0.2, 0.16, 0.12, translate(porch / 2, y, deck - 0.2), bevel=0.015)
    boards = 14
    for i in range(boards):
        y = -hy - 0.1 + (i + 0.5) * (ly + 0.2) / boards
        tint = b.rng.uniform(0.82, 1.0)
        b.box("Wood", lx + porch + 0.25 + b.rng.uniform(-0.06, 0.06), (ly + 0.2) / boards - 0.02, 0.07,
              translate(porch / 2 + b.rng.uniform(-0.03, 0.03), y, deck - 0.08), shade=(0.7 * tint, 0.95 * tint), bevel=0.01)
    for i, (depth, h) in enumerate(((0.38, deck - 0.12), (0.34, (deck - 0.12) / 2))):
        b.box("WoodDark", depth, 1.1, h, translate(hx + porch + 0.1 + depth / 2 + i * 0.3, 0, 0), bevel=0.015)

    # Walls: vertical planks; door on the front (+X), window on +Y
    door = (0.0, 0.0, 0.95, 1.95)
    window = (0.45, 1.0, 0.8, 0.65)
    _vertical_planks(b, "Wood", ly, wall_h, lambda c, z: translate(hx, c, deck + z) @ rotate(yaw=90), [door])
    _vertical_planks(b, "Wood", ly, wall_h, lambda c, z: translate(-hx, c, deck + z) @ rotate(yaw=90))
    _vertical_planks(b, "Wood", lx, wall_h, lambda c, z: translate(c, hy, deck + z), [window])
    _vertical_planks(b, "Wood", lx, wall_h, lambda c, z: translate(c, -hy, deck + z))
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box("WoodDark", 0.2, 0.2, wall_h + 0.1, translate(sx * hx, sy * hy, deck - 0.02), bevel=0.03)
    for z in (deck, top - 0.12):  # sill and top plate
        b.box("WoodDark", 0.14, ly, 0.12, translate(hx + 0.02, 0, z), bevel=0.015)
        b.box("WoodDark", 0.14, ly, 0.12, translate(-hx - 0.02, 0, z), bevel=0.015)
        b.box("WoodDark", lx, 0.14, 0.12, translate(0, hy + 0.02, z), bevel=0.015)
        b.box("WoodDark", lx, 0.14, 0.12, translate(0, -hy - 0.02, z), bevel=0.015)

    # Door: frame + half-open panel with X brace
    for y in (-0.55, 0.55):
        b.box("WoodDark", 0.14, 0.12, 2.05, translate(hx + 0.04, y, deck), bevel=0.015)
    b.box("WoodDark", 0.14, 1.22, 0.12, translate(hx + 0.04, 0, deck + 1.98), bevel=0.015)
    hinge = translate(hx + 0.05, -0.47, deck + 0.04) @ rotate(yaw=-55)
    for i in range(4):
        b.box("Wood", 0.05, 0.22, 1.88, hinge @ translate(0, 0.12 + i * 0.235, 0), shade=(0.65, 0.9), bevel=0.008)
    for a in (40, -40):
        b.box("WoodDark", 0.05, 0.08, 1.25, hinge @ translate(0.05, 0.47, 0.3) @ rotate(roll=a), bevel=0.008)

    # Window frame, cross bars and open shutters
    wx, wz = 0.45, deck + 1.0
    for x in (wx - 0.45, wx + 0.45):
        b.box("WoodDark", 0.1, 0.12, 0.8, translate(x, hy + 0.05, wz - 0.07), bevel=0.01)
    for z in (wz - 0.08, wz + 0.67):
        b.box("WoodDark", 1.0, 0.12, 0.1, translate(wx, hy + 0.05, z), bevel=0.01)
    b.box("WoodDark", 0.05, 0.06, 0.65, translate(wx, hy + 0.02, wz))
    b.box("WoodDark", 0.8, 0.06, 0.05, translate(wx, hy + 0.02, wz + 0.3))
    for x, yaw in ((wx - 0.42, 120), (wx + 0.42, -120)):
        b.box("Wood", 0.42, 0.04, 0.66, translate(x, hy + 0.08, wz) @ rotate(yaw=yaw) @ translate(0.21, 0, 0), bevel=0.008)

    # Gable ends (±Y): vertical planks up to the roof line
    for sy in (-1, 1):
        n = 12
        for i in range(n):
            x = -hx + (i + 0.5) * lx / n
            h = rise * (1 - abs(x) / span) - 0.06
            b.box("Wood", lx / n - 0.02, 0.07, h, translate(x, sy * (hy - 0.01), top), shade=(0.62, 0.9), bevel=0.008)

    # Layered thatch: overlapping rows per side → ridged straw lines, ragged fringe at the eaves
    slab = span / math.cos(math.radians(pitch))
    rows = 6
    row_len = slab / rows * 1.45
    for side in (-1, 1):
        # Slab frame: local X runs along the slope (towards the eave for side +1), Y along the ridge.
        frame = translate(side * span / 2, 0, top + rise / 2) @ rotate(pitch=side * pitch)
        for r in range(rows):
            d = slab / 2 - (r + 0.5) * slab / rows  # r = 0 is the eave row
            tint = 0.8 + 0.2 * (r / (rows - 1))
            # Higher rows sit on top of lower ones (shingle overlap) → stepped straw ridges.
            b.box("Straw", row_len, ly + 2 * overhang - 0.04 * r, 0.14, frame @ translate(side * d, 0, 0.04 * r),
                  shade=(0.62 * tint, 0.95 * tint))
        eave = frame @ translate(side * slab / 2, 0, 0.05)
        y = -(ly / 2 + overhang) + 0.1
        while y < ly / 2 + overhang - 0.05:
            hang = b.rng.uniform(0.14, 0.28)
            b.box("Straw", hang, b.rng.uniform(0.16, 0.26), 0.08,
                  eave @ translate(side * hang * 0.3, y, 0) @ rotate(pitch=side * b.rng.uniform(8, 20), yaw=b.rng.uniform(-8, 8)),
                  shade=(0.55, 0.85))
            y += b.rng.uniform(0.15, 0.22)
        b.collision_box(slab, ly + 2 * overhang, 0.3, frame)
    b.cone("Straw", 0.2, 0.2, ly + 2 * overhang + 0.1, translate(0, -(ly / 2 + overhang + 0.05), top + rise + 0.04) @ rotate(roll=-90),
           segments=8, shade=(0.7, 0.95))
    for sy in (-1, 1):  # crossed poles at the gable tips
        for a in (35, -35):
            b.box("WoodDark", 0.07, 0.07, 1.0, translate(0, sy * (ly / 2 + overhang - 0.1), top + rise - 0.25) @ rotate(pitch=a), bevel=0.01)

    # Props on the porch
    barrel(b, translate(hx + 0.55, hy - 0.45, deck))
    barrel(b, translate(hx + 0.85, hy - 0.95, deck) @ scale(0.8))
    rope_coil(b, translate(hx + 0.9, -hy + 0.55, deck))

    # Collision: deck, walls (door gap kept free), roof slabs added above
    b.collision_box(lx + porch + 0.3, ly + 0.2, deck, translate(porch / 2, 0, 0))
    b.collision_box(0.16, ly, wall_h, translate(-hx, 0, deck))
    for sy in (-1, 1):
        b.collision_box(lx, 0.16, wall_h, translate(0, sy * hy, deck))
        b.collision_box(0.16, hy - 0.5, wall_h, translate(hx, sy * (0.5 + (hy - 0.5) / 2), deck))
    b.collision_box(0.16, 1.0, wall_h - 1.95, translate(hx, 0, deck + 1.95))
    return b


def plank_floor(name="SM_Floor_A", seed=102, size=3.0):
    b = AssetBuilder(name, ["Wood", "WoodDark"], seed=seed, ao_height=0.3)
    for sx in (-1, 0, 1):
        b.box("WoodDark", 0.2, size, 0.17, translate(sx * (size / 2 - 0.15), 0, 0), bevel=BEVEL)
    n = 10
    for i in range(n):
        x = -size / 2 + (i + 0.5) * size / n
        tint = b.rng.uniform(0.84, 1.0)
        b.box("Wood", size / n - 0.012, size + b.rng.uniform(-0.04, 0.04), 0.08, translate(x, 0, 0.17), shade=(0.8 * tint, tint), bevel=BEVEL)
    b.collision_box(size, size, 0.25)
    return b


def plank_wall(name="SM_Wall_A", seed=103, length=3.0, height=2.4):
    b = AssetBuilder(name, ["Wood", "WoodDark"], seed=seed, ao_height=0.5)
    _vertical_planks(b, "Wood", length, height, lambda c, z: translate(c, 0, z), board=0.22, thickness=0.08)
    for z in (0.35, height - 0.45):
        b.box("WoodDark", length + 0.1, 0.1, 0.14, translate(0, -0.08, z), bevel=0.015)
    for sx in (-1, 1):
        b.box("WoodDark", 0.2, 0.2, height + 0.15, translate(sx * length / 2, 0, 0), bevel=0.025)
    b.collision_box(length + 0.2, 0.24, height + 0.1)
    return b


def crate(name="SM_Crate_A", seed=104, sx=1.2, sy=0.8, sz=0.8):
    b = AssetBuilder(name, ["Wood", "WoodDark"], seed=seed, ao_height=0.35)
    b.box("Wood", sx - 0.06, sy - 0.06, sz - 0.04, translate(0, 0, 0.02), shade=(0.75, 1.0))
    t = 0.08
    for x in (-1, 1):
        for y in (-1, 1):
            b.box("WoodDark", t, t, sz, translate(x * (sx - t) / 2, y * (sy - t) / 2, 0), bevel=BEVEL)
    for z in (0.0, sz - t):
        for y in (-1, 1):
            b.box("WoodDark", sx, t, t, translate(0, y * (sy - t) / 2, z), bevel=BEVEL)
        for x in (-1, 1):
            b.box("WoodDark", t, sy, t, translate(x * (sx - t) / 2, 0, z), bevel=BEVEL)
    b.box("WoodDark", math.hypot(sx, sz) * 0.92, 0.05, t, translate(0, sy / 2, sz / 2) @ rotate(pitch=-math.degrees(math.atan2(sz, sx))) @ translate(z=-t / 2))
    b.collision_box(sx, sy, sz)
    return b


def workbench(name="SM_Workbench_A", seed=105):
    b = AssetBuilder(name, ["Wood", "WoodDark", "Stone"], seed=seed, ao_height=0.5)
    for i in range(4):
        b.box("Wood", 2.0, 0.245, 0.1, translate(0, -0.375 + i * 0.25, 0.82), shade=(0.82, 1.0), bevel=BEVEL)
    for x in (-0.88, 0.88):
        for y in (-0.4, 0.4):
            b.box("WoodDark", 0.12, 0.12, 0.82, translate(x, y, 0), bevel=BEVEL)
    for i in range(3):
        b.box("Wood", 1.8, 0.27, 0.05, translate(0, -0.29 + i * 0.29, 0.22), shade=(0.7, 0.9), bevel=BEVEL)
    b.box("Stone", 0.28, 0.2, 0.18, translate(0.75, 0.2, 0.92), bevel=0.02)                    # vise block
    b.box("WoodDark", 0.4, 0.04, 0.04, translate(-0.3, -0.1, 0.92) @ rotate(yaw=25))            # hammer handle
    b.box("Stone", 0.08, 0.16, 0.07, translate(-0.12, -0.02, 0.92) @ rotate(yaw=25), bevel=0.01)  # hammer head
    b.collision_box(2.0, 1.0, 0.92)
    return b


def campfire(name="SM_Campfire_A", seed=106):
    b = AssetBuilder(name, ["Stone", "WoodDark", "Flame", "FlameCore"], seed=seed, ao_height=0.2)
    for k in range(9):
        a = math.radians(k * 40 + b.rng.uniform(-6, 6))
        b.blob("Stone", 0.15, translate(math.cos(a) * 0.5, math.sin(a) * 0.5, 0.06) @ scale(1.1, 0.9, 0.75), subdiv=1, roughness=0.25)
    for k in range(5):  # tepee of logs
        a = k * 72 + b.rng.uniform(-10, 10)
        b.cone("WoodDark", 0.06, 0.04, 0.62, rotate(yaw=a) @ translate(0.3, 0, 0) @ rotate(pitch=-55), segments=6, shade=(0.5, 0.9))
    b.blob("Flame", 0.2, translate(0, 0, 0.32) @ scale(1, 1, 2.0), subdiv=1, roughness=0.35, freq=2.0, shade=(0.9, 1.0))
    b.blob("FlameCore", 0.12, translate(0, 0, 0.26) @ scale(1, 1, 1.8), subdiv=1, roughness=0.25, freq=2.0, shade=(0.95, 1.0))
    b.collision_cylinder(0.6, 0.3)
    return b


def lantern(name="SM_Lantern_A", seed=107):
    b = AssetBuilder(name, ["WoodDark", "Glow"], seed=seed, ao_height=0.4)
    b.box("WoodDark", 0.14, 0.14, 2.25, bevel=0.02)
    b.box("WoodDark", 0.62, 0.08, 0.08, translate(0.27, 0, 2.08), bevel=BEVEL)
    hang = translate(0.5, 0, 1.68)
    b.box("Glow", 0.2, 0.2, 0.28, hang @ translate(z=0.04), shade=(1.0, 1.0))
    for x in (-1, 1):
        for y in (-1, 1):
            b.box("WoodDark", 0.035, 0.035, 0.36, hang @ translate(x * 0.11, y * 0.11, 0))
    b.cone("WoodDark", 0.2, 0.02, 0.14, hang @ translate(z=0.36), segments=4, shade=(0.7, 1.0))
    b.box("WoodDark", 0.24, 0.24, 0.04, hang)
    b.collision_box(0.2, 0.2, 2.2)
    return b


def barrel_asset(name="SM_Barrel_A", seed=108):
    b = AssetBuilder(name, ["Wood", "Metal"], seed=seed, ao_height=0.3)
    barrel(b, translate())
    b.collision_cylinder(0.31, 0.8)
    return b


ASSETS = {
    "SM_Hut_A": lambda: hut(),
    "SM_Barrel_A": lambda: barrel_asset(),
    "SM_Floor_A": lambda: plank_floor(),
    "SM_Wall_A": lambda: plank_wall(),
    "SM_Crate_A": lambda: crate(),
    "SM_Workbench_A": lambda: workbench(),
    "SM_Campfire_A": lambda: campfire(),
    "SM_Lantern_A": lambda: lantern(),
}
