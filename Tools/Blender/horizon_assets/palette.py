"""Material-slot colours (sRGB hex), single source for Blender previews and game data (Docs/ART_DIRECTION.md).

Pure Python on purpose: Tools/Content/generate_game_data.py imports it without Blender.
"""

SLOT_COLORS = {
    "Bark": "8A5A34",
    "Leaf": "5DB83C",
    "Nut": "7A5A2E",
    "Rock": "8C7A6E",
    "Moss": "5E9E3A",
    "Berry": "D0436B",
    "Reed": "9DBE55",
    "Cattail": "6B4426",
    "Grass": "7DC447",
    "Stem": "4E9A35",
    "Petal": "F4D35E",
    "Center": "E07A2E",
    "Wood": "B9824C",
    "WoodDark": "7A4E2A",
    "Straw": "EDBE5E",
    "Stone": "8F8A84",
    "Flame": "FF8A2A",
    "FlameCore": "FFE07A",
    "Glow": "FFE9A8",
    "Metal": "5C5852",
    "Rope": "C9A46A",
}


def srgb_to_linear(hex_color: str) -> tuple[float, float, float]:
    def channel(v: int) -> float:
        c = v / 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return tuple(round(channel(int(hex_color[i:i + 2], 16)), 4) for i in (0, 2, 4))
