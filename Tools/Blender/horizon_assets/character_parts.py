"""Modular stylized player character: every customization option is its own skinned part on one skeleton.

Part families map 1:1 to FHorizonAppearance slots (FaceShape → Head, Eyes, Nose, Mouth, HairStyle → Hair,
Outfit, Shoes, Accessory). Slot names are coloured at runtime from the appearance (Skin, Hair, Iris, Outfit, Accent…).
"""
from __future__ import annotations

import math

import bmesh
from mathutils import Matrix, Vector

from .character_rig import JOINTS, PartMesh, skin_mesh

HEAD_C = Vector((0.0, 0.0, 1.625))
HEAD_R = Vector((0.135, 0.14, 0.148))
LIMB_BONES = ("upperarm", "lowerarm", "hand", "thigh", "calf", "foot", "clavicle")
TORSO = ("pelvis", "spine_01", "spine_02", "spine_03", "neck_01")


def both(*names):
    return tuple(f"{n}_{s}" for n in names for s in ("l", "r"))


ALL_BODY = TORSO + both(*LIMB_BONES) + ("head",)


# ---------------------------------------------------------------- primitives (metres, return bmesh)

def ellipsoid(center, radii, segments=24, rings=14, box=0.0):
    """UV ellipsoid; box > 0 pushes it towards a rounded box (superellipsoid)."""
    bm = bmesh.new()
    bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=rings, radius=1.0)
    for v in bm.verts:
        d = v.co.copy()
        if box:
            d = Vector([math.copysign(abs(c) ** (1.0 - box), c) for c in d])
        v.co = Vector((d.x * radii[0], d.y * radii[1], d.z * radii[2])) + Vector(center)
    return bm


def tube(points, subdiv=1):
    """Smooth tube through [(pos, radius or (rx, ry))]."""
    pts = [(Vector(p), (r, r) if isinstance(r, (int, float)) else r) for p, r in points]
    return skin_mesh(pts, [(i, i + 1) for i in range(len(pts) - 1)], subdiv=subdiv)


def loop(center, radii, z_tilt=0.0, count=14, thickness=0.008):
    """Closed ring (glasses rims, belts, headbands)."""
    pts = []
    for i in range(count):
        a = 2 * math.pi * i / count
        pts.append((Vector((center[0] + math.cos(a) * radii[0], center[1] + math.sin(a) * radii[1],
                            center[2] + math.sin(a) * z_tilt)), (thickness, thickness)))
    edges = [(i, (i + 1) % count) for i in range(count)]
    return skin_mesh(pts, edges, subdiv=1)


def head_surface_y(x, z, radii=HEAD_R):
    t = 1.0 - (x / radii[0]) ** 2 - ((z - HEAD_C.z) / radii[2]) ** 2
    return -radii[1] * math.sqrt(max(t, 0.0))


# ---------------------------------------------------------------- body & clothing

def _figure(torso, left, attach_left, build, kt=0.28, kl=0.22):
    """Builds symmetric skin graphs: torso chain + mirrored left chains attached to torso indices."""
    t, l = 1 + kt * build, 1 + kl * build
    pts = [(Vector(p), (r[0] * t, r[1] * t)) for p, r in torso]
    edges = [(i, i + 1) for i in range(len(torso) - 1)]
    for side in (1, -1):
        for chain, anchor in zip(left, attach_left):
            prev = anchor
            for p, r in chain:
                pts.append((Vector((p[0] * side, p[1], p[2])), (r[0] * l, r[1] * l)))
                edges.append((prev, len(pts) - 1))
                prev = len(pts) - 1
    return pts, edges


def _skinned(part, slot, torso, chains, anchors, subdiv=2, bones=ALL_BODY):
    part.add(skin_mesh(*_figure(torso, chains, anchors, 0.0), subdiv=subdiv), slot, bones=bones)
    part.build_morph = True


def _arm_chain(kind, radius_scale=1.0):
    """Arm skin graph from shoulder: "skin" (bare arm with mitten hand), "short" or "long" sleeve."""
    j = JOINTS
    if kind == "skin":
        chain = [(j["shoulder"], 0.058), (j["elbow"], 0.044), (j["wrist"], 0.036), (j["hand"], (0.055, 0.04)), (j["hand_tip"], (0.04, 0.03))]
    elif kind == "short":
        chain = [(j["shoulder"], 0.066), (j["shoulder"] + (j["elbow"] - j["shoulder"]) * 0.55, 0.06)]
    else:
        chain = [(j["shoulder"], 0.066), (j["elbow"], 0.054), (j["wrist"] - (j["wrist"] - j["elbow"]) * 0.08, 0.05)]
    out = []
    for p, r in chain:
        rx, ry = (r, r) if isinstance(r, (int, float)) else r
        out.append((p, (rx * radius_scale, ry * radius_scale)))
    return out


def body():
    part = PartMesh("SKM_Body", ["Skin"])
    torso = [((0, 0, 0.95), (0.145, 0.105)), ((0, 0, 1.08), (0.128, 0.098)), ((0, 0, 1.24), (0.152, 0.106)),
             ((0, 0, 1.34), (0.148, 0.1)), ((0, 0, 1.43), (0.052, 0.052)), ((0, 0, 1.53), (0.048, 0.048))]
    arm = _arm_chain("skin")
    leg = [((0.09, 0, 0.9), (0.085, 0.085)), ((0.095, 0, 0.5), (0.06, 0.06)), ((0.095, 0.02, 0.1), (0.045, 0.045))]
    _skinned(part, "Skin", torso, [arm, leg], [3, 0])
    for side, s in ((1, "l"), (-1, "r")):
        h = JOINTS["hand"]
        base = Vector((h.x * side, h.y - 0.03, h.z + 0.01))
        part.add(tube([(base, 0.018), (base + Vector((0.012 * side, -0.04, -0.01)), 0.015)]), "Skin", bone=f"hand_{s}")
    return part


def outfit(index):
    """0 shirt, 1 hoodie, 2 explorer jacket, 3 tunic — top (Outfit) + baggy 3/4 pants (Accent)."""
    part = PartMesh(f"SKM_Outfit_{index}", ["Outfit", "Accent", "Detail"])
    pants_torso = [((0, 0, 1.1), (0.14, 0.106)), ((0, 0, 0.93), (0.158, 0.118))]
    leg = [((0.09, 0, 0.88), (0.096, 0.096)), ((0.095, 0, 0.5), (0.076, 0.076)), ((0.095, 0.012, 0.2), (0.072, 0.072))]
    _skinned(part, "Accent", pants_torso, [leg], [1])

    puff = 1.08 if index == 1 else 1.0
    top = [((0, 0, 0.9), (0.172 * puff, 0.13 * puff)), ((0, 0, 0.98), (0.166 * puff, 0.124 * puff)),
           ((0, 0, 1.08), (0.145 * puff, 0.112 * puff)),
           ((0, 0, 1.24), (0.163 * puff, 0.115 * puff)), ((0, 0, 1.34), (0.158 * puff, 0.108 * puff)),
           ((0, 0, 1.43), (0.066, 0.066))]
    if index == 3:  # tunic flares below the waist
        top = [((0, 0, 0.72), (0.22, 0.175))] + top
    sleeve = _arm_chain("short" if index in (0, 3) else "long", radius_scale=puff)
    _skinned(part, "Outfit", top, [sleeve], [len(top) - 2])

    if index == 1:  # hood + pouch pocket + drawstrings
        part.add(ellipsoid((0, 0.095, 1.46), (0.115, 0.075, 0.085)), "Outfit", bones=("neck_01", "spine_03"))
        part.add(ellipsoid((0, -0.118, 1.07), (0.09, 0.03, 0.055), box=0.35), "Outfit", bones=("spine_01", "spine_02"))
        for x in (-0.03, 0.03):
            part.add(tube([((x, -0.11, 1.42), 0.006), ((x, -0.128, 1.3), 0.006)]), "Detail", bones=("spine_03",))
    if index == 2:  # collar, chest pockets, belt
        for side in (-1, 1):
            part.add(ellipsoid((0.06 * side, -0.075, 1.42), (0.05, 0.035, 0.035), box=0.4), "Accent", bones=("spine_03", "neck_01"))
            part.add(ellipsoid((0.075 * side, -0.115, 1.27), (0.045, 0.02, 0.04), box=0.5), "Accent", bones=("spine_03",))
        part.add(loop((0, 0, 1.0), (0.16, 0.121), thickness=0.018), "Detail", bones=("pelvis", "spine_01"))
    if index == 3:
        part.add(loop((0, 0, 0.99), (0.165, 0.124), thickness=0.022), "Accent", bones=("pelvis", "spine_01"))
    return part


def shoes(index):
    """0 sneakers, 1 boots, 2 sandals."""
    part = PartMesh(f"SKM_Shoes_{index}", ["Shoes", "Sole", "Skin"])
    for side, s in ((1, "l"), (-1, "r")):
        x = 0.095 * side
        feet = (f"foot_{s}", f"ball_{s}")
        if index == 2:
            part.add(ellipsoid((x, -0.05, 0.035), (0.045, 0.11, 0.035), box=0.3), "Skin", bones=feet)
            part.add(ellipsoid((x, -0.05, 0.008), (0.055, 0.125, 0.012), box=0.6), "Sole", bones=feet)
            for y in (-0.1, 0.0):
                part.add(tube([((x - 0.05, y, 0.015), 0.009), ((x, y - 0.01, 0.06), 0.009), ((x + 0.05, y, 0.015), 0.009)]), "Shoes", bones=feet)
            continue
        part.add(ellipsoid((x, -0.045, 0.058), (0.06, 0.13, 0.058), box=0.35), "Shoes", bones=feet)
        part.add(ellipsoid((x, -0.045, 0.012), (0.064, 0.136, 0.016), box=0.6), "Sole", bones=feet)
        if index == 1:
            part.add(tube([((x, 0.02, 0.06), 0.066), ((x, 0.02, 0.27), 0.064)]), "Shoes", bones=(f"calf_{s}", f"foot_{s}"))
            part.add(loop((x, 0.02, 0.27), (0.068, 0.068), thickness=0.014), "Sole", bones=(f"calf_{s}",))
    return part


def head(index):
    """0 round, 1 oval, 2 square jaw, 3 heart — includes ears."""
    part = PartMesh(f"SKM_Head_{index}", ["Skin"])
    radii = [(0.135, 0.14, 0.148), (0.126, 0.135, 0.16), (0.138, 0.14, 0.146), (0.137, 0.14, 0.15)][index]
    bm = ellipsoid(HEAD_C, radii, segments=32, rings=20, box=0.18 if index == 2 else 0.0)
    if index == 3:  # heart: tapered chin
        for v in bm.verts:
            t = max(0.0, (HEAD_C.z - v.co.z) / radii[2])
            v.co.x *= 1.0 - 0.32 * t * t
    part.add(bm, "Skin", bone="head")
    for side in (1, -1):
        part.add(ellipsoid((side * radii[0] * 0.97, 0.005, 1.615), (0.022, 0.034, 0.045)), "Skin", bone="head")
    return part


def eyes(index):
    """0 round, 1 almond, 2 big, 3 narrow — big stylized eyes with iris, pupil, highlight and brows."""
    part = PartMesh(f"SKM_Eyes_{index}", ["EyeWhite", "Iris", "Pupil", "Hair"])
    sx, sz = [(1.0, 1.0), (1.12, 0.76), (1.22, 1.22), (1.06, 0.56)][index]
    for side in (1, -1):
        x = 0.05 * side
        part.add(ellipsoid((x, -0.115, 1.628), (0.03 * sx, 0.022, 0.036 * sz)), "EyeWhite", bone="head")
        part.add(ellipsoid((x, -0.133, 1.626), (0.02 * min(sx, 1.1), 0.006, 0.024 * sz)), "Iris", bone="head")
        part.add(ellipsoid((x, -0.138, 1.626), (0.011, 0.004, 0.013 * max(sz, 0.7))), "Pupil", bone="head")
        part.add(ellipsoid((x + 0.007 * side, -0.142, 1.636), (0.005, 0.002, 0.005), segments=8, rings=6), "EyeWhite", bone="head")
        lift = 0.004 if index == 1 else 0.0
        brow = [((side * 0.024, -0.13, 1.672 + 0.04 * (sz - 1) * 0.5), 0.006), ((side * 0.05, -0.134, 1.683 + lift), 0.007),
                ((side * 0.076, -0.124, 1.676), 0.005)]
        part.add(tube(brow), "Hair", bone="head")
    return part


def nose(index):
    part = PartMesh(f"SKM_Nose_{index}", ["Skin"])
    shapes = [((0, -0.146, 1.597), (0.019, 0.016, 0.017)), ((0, -0.148, 1.6), (0.014, 0.024, 0.028)),
              ((0, -0.144, 1.593), (0.03, 0.016, 0.016)), ((0, -0.144, 1.596), (0.012, 0.011, 0.011))]
    part.add(ellipsoid(*shapes[index], segments=12, rings=8), "Skin", bone="head")
    return part


def mouth(index):
    """0 soft smile, 1 wide grin, 2 full lips, 3 small."""
    part = PartMesh(f"SKM_Mouth_{index}", ["Lip"])
    width, curve, radius = [(0.05, 0.008, 0.005), (0.076, 0.015, 0.006), (0.056, 0.006, 0.009), (0.032, 0.005, 0.005)][index]
    pts = []
    for i in range(7):
        u = -1 + 2 * i / 6
        x = u * width / 2
        z = 1.556 + curve * u * u
        pts.append(((x, head_surface_y(x, z) - 0.002, z), radius))
    part.add(tube(pts), "Lip", bone="head")
    return part


def _hair_shell(offset, cut_z, fringe_z, face_window=0.09):
    radii = (0.138 + offset, 0.142 + offset, 0.162 + offset)
    bm = ellipsoid(HEAD_C, radii, segments=32, rings=18)
    doomed = [v for v in bm.verts if v.co.z < cut_z or (v.co.y < -0.06 and v.co.z < fringe_z and abs(v.co.x) < face_window + 0.06)]
    bmesh.ops.delete(bm, geom=doomed, context="VERTS")
    return bm


def hair(index):
    """0 buzz, 1 short, 2 bob, 3 long, 4 ponytail, 5 bun, 6 mohawk, 7 curly."""
    part = PartMesh(f"SKM_Hair_{index}", ["Hair"])
    add = lambda bm: part.add(bm, "Hair", bone="head")  # noqa: E731
    if index == 0:
        add(_hair_shell(0.006, 1.6, 1.7))
    elif index == 1:
        add(_hair_shell(0.022, 1.58, 1.69))
        for x in (-0.05, 0.0, 0.05):
            add(ellipsoid((x, -0.12, 1.715), (0.05, 0.032, 0.026)))
    elif index in (2, 3):
        add(_hair_shell(0.03, 1.5, 1.68))
        add(ellipsoid((0, -0.118, 1.72), (0.12, 0.04, 0.03)))  # fringe
        if index == 3:
            add(tube([((0, 0.12, 1.62), (0.13, 0.06)), ((0, 0.14, 1.45), (0.12, 0.05)), ((0, 0.13, 1.3), (0.09, 0.035))]))
    elif index == 4:
        add(_hair_shell(0.02, 1.57, 1.69))
        add(tube([((0, 0.15, 1.68), 0.04), ((0, 0.2, 1.6), 0.045), ((0, 0.21, 1.48), 0.032), ((0, 0.19, 1.38), 0.012)]))
    elif index == 5:
        add(_hair_shell(0.018, 1.57, 1.69))
        add(ellipsoid((0, 0.06, 1.81), (0.075, 0.075, 0.07)))
    elif index == 6:
        add(_hair_shell(0.004, 1.6, 1.71))
        for i in range(7):
            a = math.radians(-50 + i * 22)
            p = HEAD_C + Vector((0, math.sin(a) * 0.15, math.cos(a) * 0.17))
            add(ellipsoid(p, (0.018, 0.045, 0.06)))
    elif index == 7:
        add(_hair_shell(0.03, 1.56, 1.69))
        for i in range(26):
            a, el = i * 2.39996, math.asin(1 - (i + 0.5) / 26 * 0.8)
            d = Vector((math.cos(a) * math.cos(el), math.sin(a) * math.cos(el), math.sin(el)))
            if d.y < -0.55 and d.z < 0.6:
                continue  # keep the face free
            add(ellipsoid(HEAD_C + Vector((d.x * 0.17, d.y * 0.17, d.z * 0.185)), (0.05, 0.05, 0.05), segments=12, rings=8))
    return part


def accessory(index):
    """1 glasses, 2 sun hat, 3 scarf, 4 earrings, 5 headband (0 = none, no mesh)."""
    part = PartMesh(f"SKM_Accessory_{index}", ["Accent", "Detail", "Gold"])
    if index == 1:
        for side in (1, -1):
            part.add(loop((0.05 * side, -0.143, 1.628), (0.034, 0.03), count=14, thickness=0.004), "Detail", bone="head")
            part.add(tube([((0.085 * side, -0.14, 1.635), 0.004), ((0.132 * side, -0.05, 1.64), 0.004), ((0.134 * side, 0.02, 1.62), 0.004)]), "Detail", bone="head")
        part.add(tube([((-0.016, -0.149, 1.635), 0.004), ((0.016, -0.149, 1.635), 0.004)]), "Detail", bone="head")
    elif index == 2:
        brim = bmesh.new()
        bmesh.ops.create_cone(brim, cap_ends=True, segments=32, radius1=0.3, radius2=0.29, depth=0.014,
                              matrix=Matrix.Translation((0, 0, 1.745)) @ Matrix.Rotation(math.radians(-6), 4, "X"))
        part.add(brim, "Accent", bone="head")
        part.add(ellipsoid((0, 0.005, 1.78), (0.19, 0.195, 0.12)), "Accent", bone="head")
        part.add(loop((0, 0.005, 1.755), (0.188, 0.193), thickness=0.014), "Detail", bone="head")
    elif index == 3:
        part.add(loop((0, 0.0, 1.43), (0.075, 0.07), count=12, thickness=0.032), "Accent", bones=("neck_01", "spine_03"))
        part.add(tube([((0.04, -0.07, 1.42), (0.03, 0.012)), ((0.06, -0.12, 1.32), (0.032, 0.012)), ((0.06, -0.125, 1.2), (0.03, 0.01))]),
                 "Accent", bones=("spine_03", "spine_02"))
    elif index == 4:
        for side in (1, -1):
            part.add(ellipsoid((side * 0.14, -0.003, 1.57), (0.011, 0.011, 0.011), segments=10, rings=6), "Gold", bone="head")
    elif index == 5:
        part.add(loop((0, 0.0, 1.69), (0.15, 0.156), z_tilt=0.015, count=18, thickness=0.013), "Accent", bone="head")
    return part


PART_FAMILIES = {
    "Body": [body],
    "Head": [lambda i=i: head(i) for i in range(4)],
    "Eyes": [lambda i=i: eyes(i) for i in range(4)],
    "Nose": [lambda i=i: nose(i) for i in range(4)],
    "Mouth": [lambda i=i: mouth(i) for i in range(4)],
    "Hair": [lambda i=i: hair(i) for i in range(8)],
    "Outfit": [lambda i=i: outfit(i) for i in range(4)],
    "Shoes": [lambda i=i: shoes(i) for i in range(3)],
    "Accessory": [None] + [lambda i=i: accessory(i) for i in range(1, 6)],
}
