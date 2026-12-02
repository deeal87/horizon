"""Creates HORIZON's master materials in the editor (Docs/ART_DIRECTION.md §5).

Run once in Unreal Editor 5.8: Tools → Execute Python Script → this file
(or Output Log → Cmd → `py "<Projekt>/Tools/Unreal/create_horizon_materials.py"`).
Re-running overwrites the assets. The game picks them up automatically via
Project Settings → Horizon Look (SurfaceMaterial / FoliageMaterial / EmissiveMaterial / WaterMaterial); without them it falls back to engine materials.
"""
import unreal

FOLDER = "/Game/Horizon/Materials"
MEL = unreal.MaterialEditingLibrary
ASSETS = unreal.EditorAssetLibrary


def new_material(name):
    path = f"{FOLDER}/{name}"
    if ASSETS.does_asset_exist(path):
        ASSETS.delete_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())


def node(mat, cls, x, y, **props):
    expr = MEL.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        expr.set_editor_property(key, value)
    return expr


def vector(mat, name, rgb, x, y):
    return node(mat, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(*rgb, 1.0))


def scalar(mat, name, value, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def link(src, dst, dst_input, src_output=""):
    MEL.connect_material_expressions(src, src_output, dst, dst_input)


def finish(mat):
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    ASSETS.save_loaded_asset(mat)
    unreal.log(f"HORIZON: created {mat.get_path_name()}")


WIND_FUNCTION = "/Engine/Functions/Engine_MaterialFunctions01/WorldPositionOffset/SimpleGrassWind.SimpleGrassWind"


def stylized(name, foliage=False):
    """Matte stylized PBR: BaseColor = Color × vertex colour (baked AO/gradients from Tools/Blender), soft fresnel rim.

    Foliage variant: two-sided, wind via SimpleGrassWind weighted by vertex alpha (0 at the base, 1 at the tips).
    """
    mat = new_material(name)
    color = vector(mat, "Color", (1.0, 1.0, 1.0), -900, 0)
    vertex = node(mat, unreal.MaterialExpressionVertexColor, -900, 150)
    base = node(mat, unreal.MaterialExpressionMultiply, -650, 50)
    link(color, base, "A")
    link(vertex, base, "B")
    rough = scalar(mat, "Roughness", 0.82 if not foliage else 0.7, -600, 200)
    rim_strength = scalar(mat, "RimStrength", 0.12, -900, 450)
    fresnel = node(mat, unreal.MaterialExpressionFresnel, -700, 450, exponent=4.0, base_reflect_fraction=0.0)
    rim = node(mat, unreal.MaterialExpressionMultiply, -450, 400)
    link(fresnel, rim, "A")
    link(rim_strength, rim, "B")
    rim_color = node(mat, unreal.MaterialExpressionMultiply, -250, 350)
    link(rim, rim_color, "A")
    link(base, rim_color, "B")
    spec = node(mat, unreal.MaterialExpressionConstant, -250, 150, r=0.25 if not foliage else 0.35)

    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.connect_material_property(rim_color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    if foliage:
        mat.set_editor_property("two_sided", True)
        wind = node(mat, unreal.MaterialExpressionMaterialFunctionCall, -450, 650)
        wind.set_editor_property("material_function", unreal.load_asset(WIND_FUNCTION))  # PostEditChange rebuilds the pins
        link(scalar(mat, "WindIntensity", 0.25, -900, 600), wind, "WindIntensity")
        link(scalar(mat, "WindSpeed", 0.6, -900, 700), wind, "WindSpeed")
        link(vertex, wind, "WindWeight", "A")
        link(node(mat, unreal.MaterialExpressionConstant3Vector, -900, 800), wind, "AdditionalWPO")
        MEL.connect_material_property(wind, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    finish(mat)


def stylized_surface():
    stylized("M_HorizonStylized")


def stylized_foliage():
    stylized("M_HorizonFoliage", foliage=True)


def emissive():
    """Glowing slots (lantern glass, flames): emissive = Color × vertex colour × Glow with a soft candle flicker."""
    mat = new_material("M_HorizonEmissive")
    color = vector(mat, "Color", (1.0, 0.7, 0.35), -900, 0)
    vertex = node(mat, unreal.MaterialExpressionVertexColor, -900, 150)
    tint = node(mat, unreal.MaterialExpressionMultiply, -650, 50)
    link(color, tint, "A")
    link(vertex, tint, "B")
    sine = node(mat, unreal.MaterialExpressionSine, -900, 350, period=0.9)
    link(node(mat, unreal.MaterialExpressionTime, -1100, 350), sine, "Input")
    wobble = node(mat, unreal.MaterialExpressionMultiply, -700, 350, const_b=0.12)
    link(sine, wobble, "A")
    flicker = node(mat, unreal.MaterialExpressionAdd, -550, 350, const_b=0.88)
    link(wobble, flicker, "A")
    glow = node(mat, unreal.MaterialExpressionMultiply, -400, 250)
    link(scalar(mat, "Glow", 8.0, -700, 250), glow, "A")
    link(flicker, glow, "B")
    emission = node(mat, unreal.MaterialExpressionMultiply, -250, 100)
    link(tint, emission, "A")
    link(glow, emission, "B")
    MEL.connect_material_property(tint, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(emission, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.connect_material_property(node(mat, unreal.MaterialExpressionConstant, -250, 300, r=0.6), "", unreal.MaterialProperty.MP_ROUGHNESS)
    finish(mat)


def depth_water():
    """Translucent water: lagoon → deep color by scene depth, white foam where it meets terrain/props."""
    mat = new_material("M_HorizonWater")
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)

    shallow = vector(mat, "ShallowColor", (0.05, 0.62, 0.67), -900, -200)
    deep = vector(mat, "DeepColor", (0.013, 0.16, 0.48), -900, 0)
    foam = vector(mat, "FoamColor", (0.9, 0.97, 0.95), -900, 200)
    depth_range = scalar(mat, "DepthRange", 650.0, -900, 400)
    foam_width = scalar(mat, "FoamWidth", 40.0, -900, 550)
    opacity_shallow = scalar(mat, "OpacityShallow", 0.45, -900, 700)
    opacity_deep = scalar(mat, "OpacityDeep", 0.93, -900, 850)

    depth = node(mat, unreal.MaterialExpressionDepthFade, -650, 400)
    link(depth_range, depth, "FadeDistance")
    contact = node(mat, unreal.MaterialExpressionDepthFade, -650, 550)
    link(foam_width, contact, "FadeDistance")
    foam_mask = node(mat, unreal.MaterialExpressionOneMinus, -480, 550)
    link(contact, foam_mask, "")
    foam_sharp = node(mat, unreal.MaterialExpressionPower, -330, 550)
    link(foam_mask, foam_sharp, "Base")
    link(node(mat, unreal.MaterialExpressionConstant, -480, 650, r=2.5), foam_sharp, "Exp")

    water_color = node(mat, unreal.MaterialExpressionLinearInterpolate, -450, -100)
    link(shallow, water_color, "A")
    link(deep, water_color, "B")
    link(depth, water_color, "Alpha")
    final_color = node(mat, unreal.MaterialExpressionLinearInterpolate, -150, 0)
    link(water_color, final_color, "A")
    link(foam, final_color, "B")
    link(foam_sharp, final_color, "Alpha")

    opacity = node(mat, unreal.MaterialExpressionLinearInterpolate, -450, 750)
    link(opacity_shallow, opacity, "A")
    link(opacity_deep, opacity, "B")
    link(depth, opacity, "Alpha")
    final_opacity = node(mat, unreal.MaterialExpressionLinearInterpolate, -150, 700)
    link(opacity, final_opacity, "A")
    link(node(mat, unreal.MaterialExpressionConstant, -300, 850, r=1.0), final_opacity, "B")
    link(foam_sharp, final_opacity, "Alpha")

    MEL.connect_material_property(final_color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(final_opacity, "", unreal.MaterialProperty.MP_OPACITY)
    MEL.connect_material_property(node(mat, unreal.MaterialExpressionConstant, -150, 300, r=0.06), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(node(mat, unreal.MaterialExpressionConstant, -150, 400, r=0.6), "", unreal.MaterialProperty.MP_SPECULAR)
    finish(mat)


stylized_surface()
stylized_foliage()
emissive()
depth_water()
