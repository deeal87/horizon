#!/usr/bin/env python3
"""Generates the [/Script/Horizon.HorizonGameData] section of Config/DefaultGame.ini and the content
gameplay tags in Config/DefaultGameplayTags.ini.

Prototype props are composed from engine primitives in the art-direction palette (Docs/ART_DIRECTION.md).
Edit the tables below, run `python3 Tools/Content/generate_game_data.py`, commit script + ini together.
"""
import json
import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "Tools" / "Blender"))
from horizon_assets.palette import SLOT_COLORS  # noqa: E402  (pure Python, no Blender needed)

MESH_DIR = "/Game/Horizon/Meshes"
CHARACTER_DIR = "/Game/Horizon/Characters"
MATERIAL_DIR = "/Game/Horizon/Materials"
MESH = {k: f"/Engine/BasicShapes/{v}.{v}" for k, v in {"cube": "Cube", "sphere": "Sphere", "cyl": "Cylinder", "cone": "Cone"}.items()}

# Palette (sRGB hex) – keep in sync with Docs/ART_DIRECTION.md
BARK, BARK_DARK = "8A5A34", "6B4426"
LEAF, LEAF_DARK, LEAF_LIGHT = "5FBF3A", "3E9B35", "8BD14E"
ROCK, ROCK_DARK, ROCK_LIGHT = "6F6A66", "57534F", "8A8580"
WOOD, WOOD_DARK, STRAW = "B07A45", "7A4E2A", "E2B45A"
BERRY, REED, FLAME, FLAME_CORE = "D0436B", "A8C95A", "FF8A2A", "FFD36B"


def linear(hex_color):
    def channel(v):
        v /= 255
        return v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
    return tuple(round(channel(int(hex_color[i:i + 2], 16)), 4) for i in (0, 2, 4))


def vec(x, y, z):
    return f"(X={round(x, 2)},Y={round(y, 2)},Z={round(z, 2)})"


def part(mesh, loc, size_cm, color, rot=(0, 0, 0), collision=True):
    """Primitive part; size in cm (engine shapes are 100 cm). rot = (pitch, yaw, roll)."""
    r, g, b = linear(color)
    text = f'(Mesh="{MESH[mesh]}",Location={vec(*loc)},Scale={vec(*(s / 100 for s in size_cm))},Color=(R={r},G={g},B={b},A=1)'
    if rot != (0, 0, 0):
        text += f",Rotation=(Pitch={rot[0]},Yaw={rot[1]},Roll={rot[2]})"
    if not collision:
        text += ",bCollision=False"
    return text + ")"


def slot_colors(slots, overrides=None):
    colors = {**SLOT_COLORS, **(overrides or {})}
    entries = []
    for slot in slots:
        r, g, b = linear(colors[slot])
        entries.append(f'(Slot="{slot}",Color=(R={r},G={g},B={b},A=1))')
    return "(" + ",".join(entries) + ")"


def manifest_slots():
    """Slot names per Blender asset (Art/Export/manifest.json) so colours always match the meshes."""
    path = ROOT / "Art" / "Export" / "manifest.json"
    return {a["name"]: a["slots"] for a in json.loads(path.read_text(encoding="utf-8"))["assets"]}


def asset(name, variant=0, overrides=None):
    """Authored mesh part (Tools/Blender → Tools/Unreal/import_horizon_assets.py)."""
    return (f'(Mesh="{MESH_DIR}/{name}.{name}",SlotColors={slot_colors(manifest_slots()[name], overrides)},'
            f"Variant={variant})")


def tag(name):
    return f'(TagName="{name}")'


def loc_text(key, german):
    return f'NSLOCTEXT("HorizonData","{key}","{german}")'


# ---------------------------------------------------------------- Props

def palm():
    parts, x, z = [], 0.0, 0.0
    for i, lean in enumerate((3, 8, 13, 18)):
        length, a = 115, math.radians(lean)
        cx, cz = x + math.sin(a) * length / 2, z + math.cos(a) * length / 2
        parts.append(part("cyl", (cx, 0, cz), (30 - i * 3, 30 - i * 3, length + 6), BARK if i % 2 else BARK_DARK, (-lean, 0, 0), i == 0))
        x, z = x + math.sin(a) * length, z + math.cos(a) * length
    for tier, (count, length, droop, lift) in enumerate(((7, 210, 26, 4), (5, 150, 8, 14))):
        for k in range(count):
            yaw = k * 360 / count + 10 + tier * 36
            reach = length * 0.46
            cx = x + math.cos(math.radians(yaw)) * reach
            cy = math.sin(math.radians(yaw)) * reach
            cz = z + lift - math.sin(math.radians(droop + 4 * (k % 2))) * reach
            color = (LEAF if k % 2 else LEAF_DARK) if tier == 0 else LEAF_LIGHT
            parts.append(part("cube", (cx, cy, cz), (length, 58 - tier * 10, 6), color, (-(droop + 4 * (k % 2)), yaw, 0), False))
    for k in range(3):
        a = math.radians(k * 120)
        parts.append(part("sphere", (x + math.cos(a) * 14, math.sin(a) * 14, z - 18), (22, 22, 24), "7A5A2E", collision=False))
    return parts


def broadleaf():
    return [
        part("cyl", (0, 0, 130), (44, 44, 260), BARK),
        part("cube", (0, 0, 330), (230, 230, 190), LEAF_DARK, (18, 30, 12)),
        part("cube", (60, 40, 390), (160, 160, 140), LEAF, (-22, 65, 30), False),
        part("cube", (-55, -30, 300), (150, 150, 120), LEAF, (30, 10, -18), False),
        part("cube", (10, -70, 410), (110, 110, 100), LEAF_LIGHT, (40, 50, 10), False),
    ]


def rock():
    return [
        part("cube", (0, 0, 30), (170, 130, 110), ROCK, (14, 32, 9)),
        part("cube", (62, 34, 18), (95, 85, 75), ROCK_DARK, (-21, 71, 17)),
        part("cube", (-48, 40, 12), (60, 55, 45), ROCK_LIGHT, (25, 15, -30), False),
    ]


def berry_bush():
    parts = [
        part("cube", (0, 0, 32), (90, 90, 70), LEAF_DARK, (20, 35, 15)),
        part("cube", (45, -20, 40), (70, 70, 60), LEAF, (-25, 70, 30), False),
        part("cube", (-35, 30, 36), (65, 65, 55), LEAF_LIGHT, (30, 10, -20), False),
    ]
    for x, y, z in ((62, 18, 58), (-52, 48, 52), (20, -62, 50), (-30, -40, 70), (8, 30, 82)):
        parts.append(part("sphere", (x, y, z), (17, 17, 17), BERRY, collision=False))
    return parts


def reed():
    parts = [part("cone", (0, 0, 60), (18, 18, 120), REED)]
    for k in range(5):
        a = math.radians(k * 72 + 20)
        parts.append(part("cone", (math.cos(a) * 22, math.sin(a) * 22, 48), (14, 14, 96), REED if k % 2 else LEAF_LIGHT, (8 * math.sin(a), 0, -8 * math.cos(a)), False))
    return parts


def hut():
    w, h, roof_pitch = 400, 260, 45
    half = w / 2
    span = half + 40                       # eave overhang
    slab = span / math.cos(math.radians(roof_pitch))
    rise = span * math.tan(math.radians(roof_pitch))
    parts = [part("cube", (0, 0, 10), (w + 40, w + 40, 20), WOOD_DARK)]
    # Side and back walls
    parts += [
        part("cube", (-half, 0, h / 2 + 20), (20, w, h), WOOD),
        part("cube", (0, half, h / 2 + 20), (w, 20, h), WOOD),
        part("cube", (0, -half, h / 2 + 20), (w, 20, h), WOOD),
    ]
    # Front wall (+X) with a walk-in door opening 120 × 200
    side = (w - 120) / 2
    parts += [
        part("cube", (half, -(60 + side / 2), h / 2 + 20), (20, side, h), WOOD),
        part("cube", (half, 60 + side / 2, h / 2 + 20), (20, side, h), WOOD),
        part("cube", (half, 0, 220 + (h - 200) / 2), (20, 120, h - 200), WOOD),
        part("cube", (half + 14, 0, 120), (8, 130, 210), WOOD_DARK, collision=False),  # door frame
    ]
    # Corner posts
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts.append(part("cube", (sx * half, sy * half, (h + 40) / 2), (30, 30, h + 40), WOOD_DARK))
    # Gable roof: two straw slabs + gable triangles (rotated squares hidden below the wall top)
    for sy in (-1, 1):
        parts.append(part("cube", (0, sy * span / 2, h + 20 + rise / 2), (w + 80, slab + 10, 16), STRAW, (0, 0, roof_pitch * sy)))
    for sx in (-1, 1):
        parts.append(part("cube", (sx * (half - 4), 0, h + 20), (12, span * math.sqrt(2), span * math.sqrt(2)), WOOD, (0, 0, 45), False))
    parts.append(part("cyl", (0, 0, h + 20 + rise + 4), (22, 22, w + 90), WOOD_DARK, (90, 0, 0), False))  # ridge beam
    # Porch steps
    parts.append(part("cube", (half + 55, 0, 6), (70, 150, 12), WOOD_DARK))
    return parts


def floor():
    return [part("cube", (0, (i - 1) * 100, 10), (300, 96, 20), WOOD if i % 2 else WOOD_DARK) for i in range(3)]


def wall():
    return [
        part("cube", (0, 0, 125), (300, 16, 250), WOOD),
        part("cube", (0, -150, 135), (26, 26, 270), WOOD_DARK),
        part("cube", (0, 150, 135), (26, 26, 270), WOOD_DARK),
        part("cube", (0, 0, 250), (310, 24, 18), WOOD_DARK, collision=False),
    ]


def crate():
    parts = [part("cube", (0, 0, 40), (120, 80, 80), WOOD)]
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts.append(part("cube", (sx * 56, sy * 36, 40), (10, 10, 82), WOOD_DARK, collision=False))
    parts.append(part("cube", (0, 0, 82), (126, 86, 8), WOOD_DARK, collision=False))
    return parts


def workbench():
    parts = [part("cube", (0, 0, 90), (200, 100, 14), WOOD)]
    parts += [part("cube", (x, y, 42), (12, 12, 84), WOOD_DARK) for x in (-90, 90) for y in (-40, 40)]
    parts.append(part("cube", (0, 0, 30), (180, 80, 8), WOOD_DARK, collision=False))
    parts.append(part("cube", (60, 0, 112), (40, 26, 30), ROCK, (0, 15, 0), False))
    return parts


def campfire():
    parts = []
    for k in range(8):
        a = math.radians(k * 45)
        parts.append(part("cube", (math.cos(a) * 46, math.sin(a) * 46, 8), (28, 24, 18), ROCK if k % 2 else ROCK_DARK, (10, k * 45, 15)))
    parts.append(part("cyl", (0, 0, 14), (14, 14, 84), BARK_DARK, (0, 0, 72), False))
    parts.append(part("cyl", (0, 0, 14), (14, 14, 84), BARK, (0, 90, 72), False))
    parts.append(part("cone", (0, 0, 42), (52, 52, 70), FLAME, collision=False))
    parts.append(part("cone", (0, 0, 40), (28, 28, 48), FLAME_CORE, collision=False))
    return parts


def lantern():
    return [
        part("cyl", (0, 0, 110), (12, 12, 220), WOOD_DARK),
        part("cube", (22, 0, 212), (56, 8, 8), WOOD_DARK, collision=False),
        part("cube", (44, 0, 186), (26, 26, 34), FLAME_CORE, (0, 45, 0), False),
        part("cone", (44, 0, 210), (34, 34, 16), WOOD_DARK, collision=False),
    ]


WOODI, STONEI, FIBERI, BERRYI = "Item.Resource.Wood", "Item.Resource.Stone", "Item.Resource.Fiber", "Item.Resource.Berries"
PLANKS, ROPE = "Item.Material.Planks", "Item.Material.Rope"
AXE, PICKAXE = "Item.Tool.StoneAxe", "Item.Tool.StonePickaxe"

# id, key, name, icon colour, tool (boosted node tag, bonus yield per hit) or None
ITEMS = [
    (WOODI, "Wood", "Holz", "A06A3C", None),
    (STONEI, "Stone", "Stein", "9AA0A6", None),
    (FIBERI, "Fiber", "Fasern", "B8C95A", None),
    (BERRYI, "Berries", "Beeren", BERRY, None),
    (PLANKS, "Planks", "Bretter", "D6A66A", None),
    (ROPE, "Rope", "Seil", "C9B27C", None),
    (AXE, "StoneAxe", "Steinaxt", "7E8A93", ("Node.Tree", 2)),
    (PICKAXE, "StonePickaxe", "Steinspitzhacke", "5F6B75", ("Node.Rock", 2)),
]

# id, key, inputs, output (item, count), station tag or None (by hand) – production chain of the vertical slice
WORKBENCH = "Build.Workbench"
RECIPES = [
    ("Recipe.Planks", "Planks", [(WOODI, 3)], (PLANKS, 2), WORKBENCH),
    ("Recipe.Rope", "Rope", [(FIBERI, 3)], (ROPE, 1), None),
    ("Recipe.StoneAxe", "StoneAxe", [(WOODI, 3), (STONEI, 2), (ROPE, 1)], (AXE, 1), WORKBENCH),
    ("Recipe.StonePickaxe", "StonePickaxe", [(WOODI, 3), (STONEI, 3), (ROPE, 1)], (PICKAXE, 1), WORKBENCH),
]

# id, key, name, yield, per hit, hits, regrow s, weight, height range, fallback parts, authored variants
NODES = [
    ("Node.Tree.Palm", "Palm", "Palme", WOODI, 2, 4, 300, 1.4, (100, 900), palm(), ["SM_Palm_A", "SM_Palm_B"]),
    ("Node.Tree.Broadleaf", "Broadleaf", "Laubbaum", WOODI, 3, 5, 420, 0.9, (350, 2600), broadleaf(), ["SM_Tree_Broadleaf_A", "SM_Tree_Broadleaf_B"]),
    ("Node.Rock", "Rock", "Felsen", STONEI, 2, 5, 480, 1.0, (80, 4000), rock(), ["SM_Rock_A", "SM_Rock_B", "SM_Rock_C"]),
    ("Node.Bush.Berry", "BerryBush", "Beerenstrauch", BERRYI, 1, 3, 200, 0.6, (120, 1600), berry_bush(), ["SM_Bush_Berry_A"]),
    ("Node.Grass.Reed", "Reed", "Schilfgras", FIBERI, 2, 2, 150, 0.9, (100, 800), reed(), ["SM_Reed_A"]),
]

def light(candela, offset, radius, color="FFB566"):
    r, g, b = linear(color)
    return (f"LightIntensity={candela},LightColor=(R={r},G={g},B={b},A=1),LightOffset={vec(*offset)},"
            f"LightRadius={radius}")


# id, key, name, cost, fallback parts, half extent, grid, max slope, authored mesh, extra fields (use, light)
BUILDABLES = [
    ("Build.Floor", "Floor", "Holzplattform", [(PLANKS, 4)], floor(), (150, 150, 20), 100, 30, "SM_Floor_A", ""),
    ("Build.Wall", "Wall", "Holzwand", [(PLANKS, 3)], wall(), (160, 14, 130), 100, 25, "SM_Wall_A", ""),
    ("Build.Hut", "Hut", "Hütte", [(PLANKS, 10), (STONEI, 4), (ROPE, 2)], hut(), (240, 240, 260), 100, 22, "SM_Hut_A", ""),
    ("Build.Storage", "Storage", "Lagerkiste", [(PLANKS, 4)], crate(), (62, 42, 46), 50, 30, "SM_Crate_A", "Use=Storage"),
    (WORKBENCH, "Workbench", "Werkbank", [(WOODI, 8), (STONEI, 3)], workbench(), (100, 50, 60), 50, 20, "SM_Workbench_A", "Use=Crafting"),
    ("Build.Campfire", "Campfire", "Lagerfeuer", [(WOODI, 3), (STONEI, 3)], campfire(), (64, 64, 30), 50, 20, "SM_Campfire_A",
     light(60, (0, 0, 60), 1400, "FF9A45")),
    ("Build.Lantern", "Lantern", "Laterne", [(PLANKS, 1), (ROPE, 1)], lantern(), (30, 20, 115), 50, 35, "SM_Lantern_A",
     light(25, (50, 0, 180), 1000)),
    ("Build.Barrel", "Barrel", "Fass", [(PLANKS, 3), (ROPE, 1)], [part("cyl", (0, 0, 40), (60, 60, 80), WOOD)], (32, 32, 42), 50, 30,
     "SM_Barrel_A", ""),
]

# Instanced ground cover and decoration (densities per m² at Epic foliage quality)
GRASS = dict(height=(130, 2600), slope=30, cull=4500)
ROCKS_IN_WATER = dict(height=(-260, 30), slope=60, collision=True, tilt=15, z=-35, shadow=True, threshold=-1.0, cull=25000)
GROUND_COVER = [
    dict(mesh="SM_GrassTuft_A", density=1.6, scale=(0.8, 1.4), colors={"Grass": "7DC447"}, threshold=-0.35, **GRASS),
    dict(mesh="SM_GrassTuft_B", density=1.1, scale=(0.9, 1.5), colors={"Grass": "9BD159"}, threshold=-0.1, **GRASS),
    dict(mesh="SM_GrassTuft_A", density=0.5, scale=(0.7, 1.1), colors={"Grass": "5EA83A"}, threshold=0.15, **GRASS),
    dict(mesh="SM_Fern_A", density=0.05, scale=(0.9, 1.5), threshold=0.0, shadow=True, height=(140, 2200), slope=28, cull=9000),
    dict(mesh="SM_Fern_B", density=0.07, scale=(0.8, 1.4), threshold=-0.2, shadow=True, height=(140, 2200), slope=28, cull=8000),
    dict(mesh="SM_Flower_A", density=0.1, scale=(0.9, 1.3), colors={"Petal": "F4D35E"}, threshold=0.1, height=(140, 2400), slope=30, cull=3500),
    dict(mesh="SM_Flower_A", density=0.07, scale=(0.9, 1.2), colors={"Petal": "F7F3EA", "Center": "F2B33D"}, threshold=0.2, height=(140, 2400), slope=30, cull=3500),
    dict(mesh="SM_Flower_A", density=0.05, scale=(0.9, 1.2), colors={"Petal": "E86FA0"}, threshold=0.3, height=(140, 2400), slope=30, cull=3500),
    dict(mesh="SM_Rock_A", density=0.006, scale=(0.6, 1.6), **ROCKS_IN_WATER),
    dict(mesh="SM_Rock_C", density=0.004, scale=(0.6, 1.4), **ROCKS_IN_WATER),
    dict(mesh="SM_RockSmall_A", density=0.02, scale=(0.6, 1.8), **ROCKS_IN_WATER),
    dict(mesh="SM_RockCluster_A", density=0.0012, scale=(0.7, 1.4), height=(10, 900), slope=45, collision=True, tilt=8, z=-40,
         shadow=True, threshold=0.1, cull=40000),
]

STARTING_ITEMS = [(WOODI, 5), (STONEI, 2)]


def stacks(items):
    return "(" + ",".join(f"(ItemId={tag(i)},Count={n})" for i, n in items) + ")"


def build_section():
    lines = [
        "[/Script/Horizon.HorizonGameData]",
        "GameplayMap=/Engine/Maps/Entry.Entry",
        "MenuMap=/Engine/Maps/Entry.Entry",
        "MaxPlayers=4",
        "ResourceNodeCount=200",
        "DayLengthMinutes=24",
        "StartHour=9",
    ]
    for t, key, name, color, tool in ITEMS:
        r, g, b = linear(color)
        boost = f",BoostsNodes={tag(tool[0])},BonusYield={tool[1]}" if tool else ""
        lines.append(f"+Items=(Id={tag(t)},DisplayName={loc_text(key, name)},MaxStack={10 if tool else 999},"
                     f"IconColor=(R={r},G={g},B={b},A=1){boost})")
    for t, key, inputs, (out, count), station in RECIPES:
        where = f",Station={tag(station)}" if station else ""
        lines.append(f"+Recipes=(Id={tag(t)},Inputs={stacks(inputs)},Output=(ItemId={tag(out)},Count={count}){where})")
    for t, key, name, item, per_hit, hits, regrow, weight, hr, parts, variants in NODES:
        assets = ",".join(asset(mesh, variant=i + 1) for i, mesh in enumerate(variants))
        lines.append(f"+ResourceNodes=(Id={tag(t)},DisplayName={loc_text(key, name)},YieldItem={tag(item)},YieldPerHit={per_hit},Hits={hits},"
                     f"RegrowSeconds={regrow},SpawnWeight={weight},SpawnHeightRange=(X={hr[0]},Y={hr[1]}),Parts=({','.join(parts)}),"
                     f"AssetParts=({assets}),AssetVariants={len(variants)})")
    for t, key, name, cost, parts, he, grid, slope, mesh, extra in BUILDABLES:
        lines.append(f"+Buildables=(Id={tag(t)},DisplayName={loc_text(key, name)},Cost={stacks(cost)},Parts=({','.join(parts)}),"
                     f"AssetParts=({asset(mesh)}),HalfExtent={vec(*he)},GridSize={grid},MaxSlopeDegrees={slope}"
                     f"{',' + extra if extra else ''})")
    lines += [f"+StartingItems=(ItemId={tag(i)},Count={n})" for i, n in STARTING_ITEMS]
    return "\r\n".join(lines) + "\r\n"


def visual_section():
    lines = [
        "[/Script/Horizon.HorizonVisualSettings]",
        "; Materials come from Tools/Unreal/create_horizon_materials.py; missing assets fall back to engine materials.",
        f"SurfaceMaterial={MATERIAL_DIR}/M_HorizonStylized.M_HorizonStylized",
        f"FoliageMaterial={MATERIAL_DIR}/M_HorizonFoliage.M_HorizonFoliage",
        f"EmissiveMaterial={MATERIAL_DIR}/M_HorizonEmissive.M_HorizonEmissive",
        f"WaterMaterial={MATERIAL_DIR}/M_HorizonWater.M_HorizonWater",
    ]
    slots = manifest_slots()
    for c in GROUND_COVER:
        mesh = c["mesh"]
        lines.append(f'+GroundCover=(Mesh="{MESH_DIR}/{mesh}.{mesh}",SlotColors={slot_colors(slots[mesh], c.get("colors"))},'
                     f'Density={c["density"]},ScaleRange=(X={c["scale"][0]},Y={c["scale"][1]}),'
                     f'HeightRange=(X={c["height"][0]},Y={c["height"][1]}),MaxSlopeDegrees={c["slope"]},NoiseScale=0.0011,'
                     f'NoiseThreshold={c["threshold"]},CullDistance={c["cull"]},bCastShadow={c.get("shadow", False)},'
                     f'bCollision={c.get("collision", False)},MaxTiltDegrees={c.get("tilt", 0)},ZOffset={c.get("z", -2)})')
    return "\r\n".join(lines) + "\r\n"


def character_section():
    """Player character parts and animations (Tools/Blender/build_character.py manifest)."""
    manifest = json.loads((ROOT / "Art" / "Export" / "Character" / "manifest.json").read_text(encoding="utf-8"))
    ref = lambda name, sub="": f'"{CHARACTER_DIR}{sub}/{name}.{name}"'  # noqa: E731
    lines = ["[/Script/Horizon.HorizonCharacterSettings]", f"Body={CHARACTER_DIR}/SKM_Body.SKM_Body"]
    for family, parts in manifest["parts"].items():
        if family == "Body":
            continue
        meshes = ",".join(ref(p["name"]) if p else '""' for p in parts)
        lines.append(f'+Families=(Name="{family}",Meshes=({meshes}))')
    clips = {a["name"]: a for a in manifest["animations"]}
    for field, clip in (("Idle", "A_Idle"), ("Walk", "A_Walk"), ("Run", "A_Run"), ("Sprint", "A_Sprint"), ("Jump", "A_Jump"),
                        ("Fall", "A_Fall"), ("Land", "A_Land"), ("Swim", "A_Swim")):
        if clip in clips:
            lines.append(f"{field}={CHARACTER_DIR}/Anims/{clip}.{clip}")
    for action, clip in (("Harvest", "A_Harvest"), ("Hammer", "A_Hammer"), ("Wave", "A_Wave")):
        if clip in clips:
            lines.append(f'+Actions=(Name="{action}",Clip={ref(clip, "/Anims")})')
    return "\r\n".join(lines) + "\r\n"


def replace_section(path, header, body):
    with path.open(encoding="utf-8-sig", newline="") as f:  # keep CRLF as-is
        text = f.read()
    pattern = re.compile(rf"^{re.escape(header)}\r?\n(?:(?!^\[).*\r?\n?)*", re.M)
    text = pattern.sub(lambda _: body + "\r\n", text) if pattern.search(text) else text.rstrip() + "\r\n\r\n" + body
    path.write_text(text, encoding="utf-8-sig", newline="")


def main():
    replace_section(ROOT / "Config/DefaultGame.ini", "[/Script/Horizon.HorizonGameData]", build_section())
    replace_section(ROOT / "Config/DefaultGame.ini", "[/Script/Horizon.HorizonVisualSettings]", visual_section())
    replace_section(ROOT / "Config/DefaultGame.ini", "[/Script/Horizon.HorizonCharacterSettings]", character_section())
    tags = [i[0] for i in ITEMS] + [r[0] for r in RECIPES] + [n[0] for n in NODES] + [b[0] for b in BUILDABLES]
    tags += sorted({i[4][0] for i in ITEMS if i[4]} - set(tags))  # boosted node categories (parents of node tags)
    body = "[/Script/GameplayTags.GameplayTagsSettings]\r\nImportTagsFromConfig=True\r\nWarnOnInvalidTags=True\r\n" + \
        "".join(f'+GameplayTagList=(Tag="{t}",DevComment="")\r\n' for t in tags)
    replace_section(ROOT / "Config/DefaultGameplayTags.ini", "[/Script/GameplayTags.GameplayTagsSettings]", body)
    print(f"{len(ITEMS)} items, {len(RECIPES)} recipes, {len(NODES)} nodes, {len(BUILDABLES)} buildables, {len(tags)} tags")


if __name__ == "__main__":
    main()
