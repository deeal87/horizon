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


def hut(name="SM_Hut_A", seed=101):
    b = AssetBuilder(name, ["Wood", "WoodDark", "Straw", "Stone"], seed=seed, ao_height=0.9)
    w, wall_h, deck = 4.0, 2.6, 0.25
    half = w / 2
    pitch, overhang = 40.0, 0.45
    span = half + overhang
    rise = span * math.tan(math.radians(pitch))
    top = deck + wall_h

    # Stone footings, beams and plank deck
    for sx in (-1, 1):
        for sy in (-1, 1):
            b.blob("Stone", 0.22, translate(sx * (half - 0.05), sy * (half - 0.05), 0.05) @ scale(1, 1, 0.7), subdiv=1, roughness=0.2)
    for y in (-half + 0.2, 0.0, half - 0.2):
        b.box("WoodDark", w + 0.4, 0.2, 0.17, translate(0, y, 0), bevel=BEVEL)
    boards = 15
    for i in range(boards):
        y = -half - 0.2 + (i + 0.5) * (w + 0.4) / boards
        tint = b.rng.uniform(0.85, 1.0)
        b.box("Wood", w + 0.4 + b.rng.uniform(-0.05, 0.05), (w + 0.4) / boards - 0.012, 0.08,
              translate(b.rng.uniform(-0.03, 0.03), y, 0.17), shade=(0.8 * tint, tint), bevel=BEVEL)

    # Walls: back (-X), sides (±Y, window on +Y), front (+X) with door
    door = (0.0, 0.0, 1.2, 2.05)
    window = (0.6, 1.0, 0.9, 0.75)
    _boards_with_openings(b, "Wood", w, wall_h, 0.12, 0.29, lambda c, z, l: translate(-half, c, deck + z) @ rotate(yaw=90))
    _boards_with_openings(b, "Wood", w, wall_h, 0.12, 0.29, lambda c, z, l: translate(c, -half, deck + z))
    _boards_with_openings(b, "Wood", w, wall_h, 0.12, 0.29, lambda c, z, l: translate(c, half, deck + z), [window])
    _boards_with_openings(b, "Wood", w, wall_h, 0.12, 0.29, lambda c, z, l: translate(half, c, deck + z) @ rotate(yaw=90), [door])

    for sx in (-1, 1):
        for sy in (-1, 1):
            b.box("WoodDark", 0.26, 0.26, wall_h + deck + 0.1, translate(sx * half, sy * half, 0), bevel=0.03)
    # Door frame and window frame + open shutters
    for y in (-0.66, 0.66):
        b.box("WoodDark", 0.2, 0.14, 2.15, translate(half + 0.02, y, deck), bevel=BEVEL)
    b.box("WoodDark", 0.22, 1.5, 0.16, translate(half + 0.02, 0, deck + 2.05), bevel=BEVEL)
    for x in (0.12, 1.08):
        b.box("WoodDark", 0.1, 0.18, 0.85, translate(x, half + 0.03, deck + 0.95), bevel=BEVEL)
    b.box("WoodDark", 1.1, 0.18, 0.1, translate(0.6, half + 0.03, deck + 0.95), bevel=BEVEL)
    b.box("WoodDark", 1.1, 0.18, 0.1, translate(0.6, half + 0.03, deck + 1.78), bevel=BEVEL)
    for x, yaw in ((0.08, 115), (1.12, -115)):
        b.box("Wood", 0.45, 0.05, 0.74, translate(x, half + 0.08, deck + 1.0) @ rotate(yaw=yaw) @ translate(0.23, 0, 0), bevel=BEVEL)

    # Gable ends: vertical boards up to the roof line
    count = 11
    for sx in (-1, 1):
        for i in range(count):
            y = -span + (i + 0.5) * 2 * span / count
            if abs(y) > half:
                continue
            h = rise * (1 - abs(y) / span) - 0.05
            b.box("Wood", 0.08, 2 * span / count - 0.02, h, translate(sx * (half - 0.02), y, top), bevel=BEVEL)

    # Layered thatch roof (three tiers per side) + ridge bundle
    slab_w = span / math.cos(math.radians(pitch))
    for side in (-1, 1):
        for tier in range(3):
            width = slab_w * (1.0 - tier * 0.3)
            lift = 0.12 * tier
            frame = translate(0, side * span / 2, top + rise / 2) @ rotate(roll=-side * pitch)
            offset = translate(0, side * (slab_w - width) / 2 * -1, lift)
            length = w + 2 * overhang + 0.1 - tier * 0.08
            b.box("Straw", length, width, 0.2, frame @ offset, shade=(0.72 + 0.1 * tier, 1.0), bevel=0.05)
            # Ragged straw fringe along the down-slope edge of each tier (thatch silhouette).
            down = 1 if side == 1 else -1
            x = -length / 2 + 0.1
            while x < length / 2 - 0.05:
                hang = b.rng.uniform(0.18, 0.34) * (1.0 if tier == 0 else 0.7)
                bundle = offset @ translate(x, down * (width / 2 + hang * 0.3), b.rng.uniform(0.0, 0.06)) \
                    @ rotate(yaw=b.rng.uniform(-7, 7), roll=down * b.rng.uniform(4, 14))
                b.box("Straw", b.rng.uniform(0.18, 0.28), hang, 0.09, frame @ bundle, shade=(0.62, 0.95))
                x += b.rng.uniform(0.17, 0.24)
        b.collision_box(w + 2 * overhang, slab_w, 0.3, translate(0, side * span / 2, top + rise / 2) @ rotate(roll=-side * pitch))
    b.cone("Straw", 0.22, 0.22, w + 2 * overhang + 0.2, translate(-(w / 2 + overhang + 0.1), 0, top + rise + 0.05) @ rotate(pitch=90),
           segments=8, shade=(0.8, 1.0))

    # Porch steps
    for i, (depth, h) in enumerate(((0.75, 0.17), (0.4, 0.08))):
        b.box("WoodDark", depth, 1.5, h + 0.08 * (1 - i), translate(half + 0.2 + depth / 2 + i * 0.05, 0, 0), bevel=BEVEL)

    # Collision: deck, back + side walls, front pieces around the door, roof slabs (above)
    b.collision_box(w + 0.4, w + 0.4, deck)
    b.collision_box(0.2, w, wall_h, translate(-half, 0, deck))
    for sy in (-1, 1):
        b.collision_box(w, 0.2, wall_h, translate(0, sy * half, deck))
        b.collision_box(0.2, half - 0.6, wall_h, translate(half, sy * (0.6 + (half - 0.6) / 2), deck))
    b.collision_box(0.2, 1.2, wall_h - 2.05, translate(half, 0, deck + 2.05))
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


def plank_wall(name="SM_Wall_A", seed=103, length=3.0, height=2.5):
    b = AssetBuilder(name, ["Wood", "WoodDark"], seed=seed, ao_height=0.5)
    _boards_with_openings(b, "Wood", length, height - 0.1, 0.12, 0.27, lambda c, z, l: translate(c, 0, z))
    for sx in (-1, 1):
        b.box("WoodDark", 0.24, 0.24, height + 0.15, translate(sx * length / 2, 0, 0), bevel=0.025)
    b.box("WoodDark", length + 0.3, 0.2, 0.16, translate(0, 0, height - 0.1), bevel=BEVEL)
    b.collision_box(length + 0.24, 0.24, height + 0.1)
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


ASSETS = {
    "SM_Hut_A": lambda: hut(),
    "SM_Floor_A": lambda: plank_floor(),
    "SM_Wall_A": lambda: plank_wall(),
    "SM_Crate_A": lambda: crate(),
    "SM_Workbench_A": lambda: workbench(),
    "SM_Campfire_A": lambda: campfire(),
    "SM_Lantern_A": lambda: lantern(),
}
