"""Create new V2 impact and eyepiece materials. Existing packages are left intact."""
import unreal as ue

ROOT = "/Game/FPS/Materials/"
assets = ue.EditorAssetLibrary
edit = ue.MaterialEditingLibrary
props = ue.MaterialProperty
tools = ue.AssetToolsHelpers.get_asset_tools()


def create(name):
    return tools.create_asset(name, ROOT.rstrip("/"), ue.Material, ue.MaterialFactoryNew())


def node(material, cls, x, y, **fields):
    expr = edit.create_material_expression(material, cls, x, y)
    for field, value in fields.items():
        expr.set_editor_property(field, value)
    return expr


def link(src, dst, pin, output=""):
    if not edit.connect_material_expressions(src, output, dst, pin):
        raise RuntimeError(f"Unable to link {src} to {dst}.{pin}")


def output(src, prop, pin=""):
    if not edit.connect_material_property(src, pin, prop):
        raise RuntimeError(f"Unable to connect {prop}")


def save(material):
    edit.recompile_material(material)
    if not assets.save_loaded_asset(material, False):
        raise RuntimeError(f"Unable to save {material}")
    ue.log(f"V2 material saved {material.get_path_name()}")


def build_eyepiece():
    material = create("M_OcularNeutral")
    vertex = node(material, ue.MaterialExpressionVertexColor, -760, 30)
    weights = node(material, ue.MaterialExpressionConstant3Vector, -760, 280,
                   constant=ue.LinearColor(.2126, .7152, .0722, 1.))
    gray = node(material, ue.MaterialExpressionDotProduct, -380, 30)
    link(vertex, gray, "A")
    link(weights, gray, "B")
    output(gray, props.MP_BASE_COLOR)
    output(vertex, props.MP_METALLIC, "A")
    output(node(material, ue.MaterialExpressionConstant, -250, 320, r=.44), props.MP_ROUGHNESS)
    save(material)


# UV space spans the decal box. Keep a soft outer margin for chips and dust.
COMMON = """
float2 p = HoleUV * 2.0 - 1.0;
float phase = Seed.r * 6.283185;
float radius = length(p);
float2 dir = p / max(radius, 0.0001);
float angle = atan2(p.y, p.x + 0.00001);
float light = dot(dir, float2(-0.48, 0.86));
float2 q = p * 23.0 + phase;
float4 cells = floor(q).xyxy + float4(0,0,1,1);
float4 h = frac(sin(cells.xxzz * 31.17 + cells.ywyw * 73.79) * 15731.73);
float2 f = smoothstep(0.0, 1.0, frac(q));
float grit = lerp(lerp(h.x,h.z,f.x),lerp(h.y,h.w,f.x),f.y) - 0.5;
float facet = sin(5.0 * angle + phase) * 0.065 + sin(9.0 * angle - phase) * 0.055;
float chip = sin(17.0 * angle + phase + 2.0 * sin(7.0 * angle)) * 0.045 + grit * 0.17;
float edge = radius * (1.0 + facet + chip);
float fade = 1.0 - smoothstep(0.89, 1.0, radius);
float3 dark = float3(0.004, 0.0035, 0.003);
"""

CONCRETE = """
float pit = smoothstep(0.16, 0.26, edge);
float lip = smoothstep(0.31, 0.52, edge + grit * 0.13);
float3 stone = float3(0.39,0.37,0.33) * (0.68 + 0.49 * light + grit * 0.45);
float3 dust = float3(0.50,0.48,0.44) * (0.92 + grit * 0.50);
float3 color = lerp(dark, lerp(stone * 0.52, dust, lip), pit);
float crack = 1.0 - smoothstep(0.0,0.095,abs(sin(angle * 3.0 + phase + radius * 0.73 + grit * 0.22)));
crack *= smoothstep(0.32,0.48,edge) * (1.0 - smoothstep(0.58,0.92,edge));
float alpha = 1.0 - smoothstep(0.47,0.72,edge) * 0.76 - smoothstep(0.65,0.93,edge) * 0.24;
return float4(lerp(color,dark,crack), max(alpha,crack) * fade);
"""

METAL = """
float cut = radius * (1.0 + facet * 0.36 + chip * 0.54);
float pit = smoothstep(0.24,0.33,cut);
float rim = smoothstep(0.32,0.39,cut) * (1.0 - smoothstep(0.41,0.53,cut));
float peel = 1.0 - smoothstep(0.44,0.59,edge + grit * 0.19);
float glint = saturate(0.49 + light * 0.58 + grit * 0.65);
float3 steel = float3(0.76,0.81,0.86) * (0.11 + glint * (0.25 + 0.68 * rim));
float3 color = lerp(dark, lerp(float3(0.032,0.03,0.029),steel,peel),pit);
float score = pow(saturate(cos(angle * 8.0 + phase + sin(angle * 3.0))),32.0);
float alpha = 1.0 - smoothstep(0.50,0.81,edge - score * 0.19);
return float4(color,alpha * fade);
"""

WOOD = """
float fiber = sin(95.0 * p.x + phase + sin(p.y * 6.0) * 0.45);
float strands = sin(39.0 * p.x - phase) * 0.12 + fiber * 0.085 + grit * 0.08;
float split = length(p * float2(1.65,1.0)) * (1.0 + strands + facet);
float pit = smoothstep(0.20,0.32,edge + 0.15 * strands);
float3 grain = float3(0.57,0.32,0.144) * (0.75 + light * 0.35 + fiber * 0.20 + grit * 0.36);
float3 color = lerp(dark,grain * (0.37 + 0.83 * smoothstep(0.25,0.55,split)),pit);
float alpha = 1.0 - smoothstep(0.58,0.82,split);
return float4(color,alpha * fade);
"""


def build_hole(name, surface, roughness, metallic):
    material = create(name)
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("material_domain", ue.MaterialDomain.MD_DEFERRED_DECAL)
    uv = node(material, ue.MaterialExpressionTextureCoordinate, -1080, -50)
    seed = node(material, ue.MaterialExpressionDecalColor, -1080, 130)
    coord = ue.CustomInput()
    coord.set_editor_property("input_name", "HoleUV")
    variation = ue.CustomInput()
    variation.set_editor_property("input_name", "Seed")
    shader = node(material, ue.MaterialExpressionCustom, -810, -50,
                  inputs=[coord, variation], output_type=ue.CustomMaterialOutputType.CMOT_FLOAT4,
                  description=name, code=COMMON + surface)
    link(uv, shader, "HoleUV")
    link(seed, shader, "Seed")
    color = node(material, ue.MaterialExpressionComponentMask, -500, -80, r=True, g=True, b=True, a=False)
    alpha = node(material, ue.MaterialExpressionComponentMask, -500, 130, r=False, g=False, b=False, a=True)
    link(shader, color, "")
    link(shader, alpha, "")
    fade = node(material, ue.MaterialExpressionDecalLifetimeOpacity, -500, 300)
    opacity = node(material, ue.MaterialExpressionMultiply, -220, 180)
    link(alpha, opacity, "A")
    link(fade, opacity, "B")
    output(color, props.MP_BASE_COLOR)
    output(opacity, props.MP_OPACITY)
    output(node(material, ue.MaterialExpressionConstant, -240, -310, r=roughness), props.MP_ROUGHNESS)
    output(node(material, ue.MaterialExpressionConstant, -240, -200, r=metallic), props.MP_METALLIC)
    save(material)


if not assets.does_asset_exist(ROOT + "M_OcularNeutral"):
    build_eyepiece()
for spec in (("M_ImpactConcrete", CONCRETE, .91, 0.),
             ("M_ImpactMetal", METAL, .42, .58),
             ("M_ImpactWood", WOOD, .82, 0.)):
    if not assets.does_asset_exist(ROOT + spec[0]):
        build_hole(*spec)
