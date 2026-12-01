"""Creates HORIZON's master materials in the editor (Docs/ART_DIRECTION.md §5).

Run once in Unreal Editor 5.8: Tools → Execute Python Script → this file
(or Output Log → Cmd → `py "<Projekt>/Tools/Unreal/create_horizon_materials.py"`).
Re-running overwrites both assets. The game picks them up automatically via
Project Settings → Horizon Look (SurfaceMaterial / WaterMaterial); without them it falls back to engine materials.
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


def stylized_surface():
    """Opaque, matte stylized PBR with a soft fresnel rim. Parameter 'Color' is set per prop at runtime."""
    mat = new_material("M_HorizonStylized")
    # Also used by the skeletal character body (skinning + build morph targets).
    mat.set_editor_property("used_with_skeletal_mesh", True)
    mat.set_editor_property("used_with_morph_targets", True)
    color = vector(mat, "Color", (1.0, 1.0, 1.0), -600, 0)
    rough = scalar(mat, "Roughness", 0.82, -600, 200)
    rim_strength = scalar(mat, "RimStrength", 0.12, -600, 400)
    fresnel = node(mat, unreal.MaterialExpressionFresnel, -400, 400, exponent=4.0, base_reflect_fraction=0.0)
    rim = node(mat, unreal.MaterialExpressionMultiply, -200, 350)
    link(fresnel, rim, "A")
    link(rim_strength, rim, "B")
    rim_color = node(mat, unreal.MaterialExpressionMultiply, -50, 300)
    link(rim, rim_color, "A")
    link(color, rim_color, "B")
    spec = node(mat, unreal.MaterialExpressionConstant, -200, 150, r=0.25)

    MEL.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.connect_material_property(rim_color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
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
depth_water()
