"""Create the engine assets the game needs: materials and the instanced cube mesh.

Run headless:
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script="<this file>" -unattended -nosplash
Safe to re-run: existing assets are replaced.
"""
import unreal

MAT_DIR = "/Game/Totalled/Materials"
MESH_DIR = "/Game/Totalled/Meshes"

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty


def fresh_material(name):
    path = f"{MAT_DIR}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = asset_tools.create_asset(name, MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    if mat is None:
        raise RuntimeError(f"could not create {path}")
    return mat


def expr(mat, cls, x, y):
    return mel.create_material_expression(mat, cls, x, y)


def finish(mat):
    mel.layout_material_expressions(mat)
    mel.recompile_material(mat)
    eal.save_asset(mat.get_path_name(), only_if_is_dirty=False)
    unreal.log(f"TOTALLED_ASSET saved {mat.get_path_name()}")


def build_voxel_material(name="M_Voxel", fade=False):
    """Vertex colour (sRGB bytes) is the albedo, UV0 = (roughness, metallic), vertex alpha = emissive."""
    mat = fresh_material(name)

    vc = expr(mat, unreal.MaterialExpressionVertexColor, -1400, 0)
    to_linear = expr(mat, unreal.MaterialExpressionPower, -1100, 0)
    to_linear.set_editor_property("const_exponent", 2.2)
    mel.connect_material_expressions(vc, "", to_linear, "Base")

    # Voxel grid shading: a faint line at every voxel edge plus a small per-voxel brightness change,
    # so big flat greedy-meshed faces still read as individual cubes.
    world_pos = expr(mat, unreal.MaterialExpressionWorldPosition, -1700, 400)
    local_pos = expr(mat, unreal.MaterialExpressionTransformPosition, -1450, 400)
    local_pos.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    local_pos.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    mel.connect_material_expressions(world_pos, "", local_pos, "")

    normal_ws = expr(mat, unreal.MaterialExpressionVertexNormalWS, -1700, 560)
    local_n = expr(mat, unreal.MaterialExpressionTransform, -1450, 560)
    local_n.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD)
    local_n.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_LOCAL)
    mel.connect_material_expressions(normal_ws, "", local_n, "")

    cam_pos = expr(mat, unreal.MaterialExpressionCameraPositionWS, -1700, 720)
    dist = expr(mat, unreal.MaterialExpressionDistance, -1450, 720)
    mel.connect_material_expressions(world_pos, "", dist, "A")
    mel.connect_material_expressions(cam_pos, "", dist, "B")

    grid = expr(mat, unreal.MaterialExpressionCustom, -1150, 500)
    grid.set_editor_property("description", "VoxelGrid")
    grid.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    inputs = []
    for input_name in ("LocalPos", "LocalNormal", "Dist"):
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", input_name)
        inputs.append(ci)
    grid.set_editor_property("inputs", inputs)
    grid.set_editor_property("code", "\n".join([
        "float3 n = normalize(LocalNormal);",
        "float3 p = (LocalPos - n * 1.5) / 15.0;",
        "float3 c = floor(p);",
        "float3 f = frac(LocalPos / 15.0 + 0.0001);",
        "float3 d = abs(f - 0.5) * 2.0;",
        "float3 w = 1.0 - abs(n);",
        "float edge = max(d.x * w.x, max(d.y * w.y, d.z * w.z));",
        "float fade = saturate(1.0 - Dist / 3500.0);",
        "float ln = smoothstep(0.86, 0.985, edge) * fade;",
        "float h = frac(sin(dot(c, float3(12.9898, 78.233, 37.719))) * 43758.5453);",
        "return (1.0 - 0.15 * ln) * (0.95 + 0.10 * h);",
    ]))
    mel.connect_material_expressions(local_pos, "", grid, "LocalPos")
    mel.connect_material_expressions(local_n, "", grid, "LocalNormal")
    mel.connect_material_expressions(dist, "", grid, "Dist")

    albedo = expr(mat, unreal.MaterialExpressionMultiply, -800, 100)
    mel.connect_material_expressions(to_linear, "", albedo, "A")
    mel.connect_material_expressions(grid, "", albedo, "B")
    mel.connect_material_property(albedo, "", MP.MP_BASE_COLOR)

    uv = expr(mat, unreal.MaterialExpressionTextureCoordinate, -1400, 900)
    rough = expr(mat, unreal.MaterialExpressionComponentMask, -1100, 880)
    rough.set_editor_property("r", True)
    rough.set_editor_property("g", False)
    rough.set_editor_property("b", False)
    rough.set_editor_property("a", False)
    metal = expr(mat, unreal.MaterialExpressionComponentMask, -1100, 1020)
    metal.set_editor_property("r", False)
    metal.set_editor_property("g", True)
    metal.set_editor_property("b", False)
    metal.set_editor_property("a", False)
    mel.connect_material_expressions(uv, "", rough, "")
    mel.connect_material_expressions(uv, "", metal, "")
    mel.connect_material_property(rough, "", MP.MP_ROUGHNESS)
    mel.connect_material_property(metal, "", MP.MP_METALLIC)

    emis_scale = expr(mat, unreal.MaterialExpressionScalarParameter, -1100, 250)
    emis_scale.set_editor_property("parameter_name", "EmissiveScale")
    emis_scale.set_editor_property("default_value", 14.0)
    emis_a = expr(mat, unreal.MaterialExpressionMultiply, -850, 300)
    mel.connect_material_expressions(vc, "A", emis_a, "A")
    mel.connect_material_expressions(emis_scale, "", emis_a, "B")
    emis = expr(mat, unreal.MaterialExpressionMultiply, -600, 300)
    mel.connect_material_expressions(to_linear, "", emis, "A")
    mel.connect_material_expressions(emis_a, "", emis, "B")
    mel.connect_material_property(emis, "", MP.MP_EMISSIVE_COLOR)

    if fade:
        # Buildings between the camera and the crash dither away. Fade comes per component (custom primitive data 0).
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        fade_p = expr(mat, unreal.MaterialExpressionScalarParameter, -1100, 500)
        fade_p.set_editor_property("parameter_name", "Fade")
        fade_p.set_editor_property("default_value", 0.0)
        fade_p.set_editor_property("use_custom_primitive_data", True)
        fade_p.set_editor_property("primitive_data_index", 0)
        keep = expr(mat, unreal.MaterialExpressionOneMinus, -850, 500)
        mel.connect_material_expressions(fade_p, "", keep, "")
        dither = expr(mat, unreal.MaterialExpressionCustom, -600, 500)
        dither.set_editor_property("description", "FadeDither")
        dither.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", "Keep")
        dither.set_editor_property("inputs", [ci])
        # Interleaved gradient noise, shifted every frame so temporal anti-aliasing blends it into a smooth see-through.
        dither.set_editor_property("code", "\n".join([
            "float2 p = Parameters.SvPosition.xy + float(View.StateFrameIndexMod8) * float2(5.588238, 3.1173);",
            "float n = frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715))));",
            "return Keep >= 0.999 ? 1.0 : (Keep > n ? 1.0 : 0.0);",
        ]))
        mel.connect_material_expressions(keep, "", dither, "Keep")
        mel.connect_material_property(dither, "", MP.MP_OPACITY_MASK)

    finish(mat)


def build_crumb_material():
    """Instanced cubes: per instance custom data = linear R, G, B, emissive strength."""
    mat = fresh_material("M_VoxelCrumb")
    mel.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)

    color = expr(mat, unreal.MaterialExpressionPerInstanceCustomData3Vector, -900, 0)
    color.set_editor_property("data_index", 0)
    color.set_editor_property("const_default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    mel.connect_material_property(color, "", MP.MP_BASE_COLOR)

    emis_k = expr(mat, unreal.MaterialExpressionPerInstanceCustomData, -900, 250)
    emis_k.set_editor_property("data_index", 3)
    emis_k.set_editor_property("const_default_value", 0.0)
    emis = expr(mat, unreal.MaterialExpressionMultiply, -600, 200)
    mel.connect_material_expressions(color, "", emis, "A")
    mel.connect_material_expressions(emis_k, "", emis, "B")
    mel.connect_material_property(emis, "", MP.MP_EMISSIVE_COLOR)

    rough = expr(mat, unreal.MaterialExpressionConstant, -600, 400)
    rough.set_editor_property("r", 0.6)
    mel.connect_material_property(rough, "", MP.MP_ROUGHNESS)

    finish(mat)


def build_ground_material():
    """Ground plane: a texture painted at one texel per voxel (nearest filtered). Alpha is roughness."""
    mat = fresh_material("M_Ground")

    tex = expr(mat, unreal.MaterialExpressionTextureSampleParameter2D, -900, 0)
    tex.set_editor_property("parameter_name", "GroundTex")
    mel.connect_material_property(tex, "RGB", MP.MP_BASE_COLOR)
    mel.connect_material_property(tex, "A", MP.MP_ROUGHNESS)

    finish(mat)


def build_cube_mesh():
    path = f"{MESH_DIR}/SM_Cube"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mesh = eal.duplicate_asset("/Engine/BasicShapes/Cube", path)
    if mesh is None:
        raise RuntimeError("could not duplicate the engine cube")
    crumb = eal.load_asset(f"{MAT_DIR}/M_VoxelCrumb")
    mesh.set_material(0, crumb)
    eal.save_asset(path, only_if_is_dirty=False)
    unreal.log(f"TOTALLED_ASSET saved {path}")


def main():
    eal.make_directory(MAT_DIR)
    eal.make_directory(MESH_DIR)
    build_voxel_material()
    build_voxel_material("M_VoxelFade", True)
    build_crumb_material()
    build_ground_material()
    build_cube_mesh()
    unreal.log("TOTALLED_ASSET build complete")


main()
