"""Build the two optional, local-only materials for the weapon effects mesh."""
import unreal as ue

ROOT = "/Game/FPS/Materials"
edit = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary

LIGHT = """
float2 p = UV * 2.0 - 1.0;
float power = max(0., Shape.y);
float d = abs(p.y);
float3 hot = float3(1., .77, .40);
float3 warm = float3(1., .29, .038);
if(Shape.x < .5)
{
    float across = exp2(-9.0*d*d);
    float core = exp2(-55.0*d*d);
    float along = smoothstep(0., .8, UV.x) * (1. - smoothstep(.91, 1., UV.x));
    return float4((across * warm * 2. + core * hot * 9.) * along, power);
}
if(Shape.x < 1.5)
{
    float x = saturate(UV.x);
    float jitter = sin(35. * p.x + 11. * p.y) * sin(17. * p.y - 12. * p.x);
    float cone = .10 + .39 * sin(3.14159 * pow(x, .67)) + .06 * jitter;
    float blend = exp2(-3.4 * pow(d / max(.04, cone), 2.));
    float tips = smoothstep(0., .05, x) * (1. - smoothstep(.24, 1., x + .08*jitter));
    float3 color = lerp(warm, float3(1., .96, .71), blend * (1. - x));
    return float4(color * tips * blend * 14., power);
}
float r2 = dot(p,p);
float3 halo = exp2(-6.5 * r2) * warm + exp2(-70. * r2) * hot * 9.;
return float4(halo * saturate(1. - r2), power);
"""

VAPOR = """
float2 p = UV * 2.0 - 1.0;
float2 q = p * 2.5 + Shape.x;
float noise = 0.;
float a = .56;
[unroll]
for (int i=0; i<3; ++i)
{
    float2 t = floor(q);
    float2 f = smoothstep(0.,1.,frac(q));
    float4 b = t.xyxy + float4(0,0,1,1);
    float4 h = frac(sin(b.xxzz*31.17 + b.ywyw*73.79)*15731.73);
    noise += a * lerp(lerp(h.x,h.z,f.x),lerp(h.y,h.w,f.x),f.y);
    q = float2(1.56*q.x - 1.37*q.y,1.37*q.x + 1.56*q.y) - Shape.x*.2;
    a *= .5;
}
float soft = 1. - smoothstep(.06, .98, length(p) + (noise - .5) * .32);
float3 tint = lerp(float3(.19,.215,.24), float3(.54,.56,.58), noise);
return float4(tint, saturate(soft * noise * Shape.y));
"""


def build(name, blend, code):
    path = ROOT + "/" + name
    if assets.does_asset_exist(path):
        ue.log("Preserved existing package " + path)
        return
    factory = ue.AssetToolsHelpers.get_asset_tools()
    mat = factory.create_asset(name, ROOT, ue.Material, ue.MaterialFactoryNew())
    if not mat:
        raise RuntimeError("Material creation failed " + path)
    mat.set_editor_property("blend_mode", blend)
    mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    inputs = []
    for label in ("UV", "Shape"):
        item = ue.CustomInput()
        item.set_editor_property("input_name", label)
        inputs.append(item)
    shader = edit.create_material_expression(mat, ue.MaterialExpressionCustom, -610, 0)
    shader.set_editor_property("inputs", inputs)
    shader.set_editor_property("output_type", ue.CustomMaterialOutputType.CMOT_FLOAT4)
    shader.set_editor_property("description", name)
    shader.set_editor_property("code", code)
    for i, label in enumerate(("UV", "Shape")):
        uv = edit.create_material_expression(mat, ue.MaterialExpressionTextureCoordinate, -920, 160 * i)
        uv.set_editor_property("coordinate_index", i)
        if not edit.connect_material_expressions(uv, "", shader, label):
            raise RuntimeError("Input missing " + label)
    for i, target in enumerate((ue.MaterialProperty.MP_EMISSIVE_COLOR, ue.MaterialProperty.MP_OPACITY)):
        mask = edit.create_material_expression(mat, ue.MaterialExpressionComponentMask, -290, 210 * i)
        for channel in "rgba":
            mask.set_editor_property(channel, (channel == "a") == (i == 1))
        if not edit.connect_material_expressions(shader, "", mask, "") or not edit.connect_material_property(mask, "", target):
            raise RuntimeError("Output missing " + name)
    edit.recompile_material(mat)
    if not assets.save_loaded_asset(mat, False):
        raise RuntimeError("Save failed " + name)
    ue.log("Shot material ready " + path)


build("M_DepotShotLight", ue.BlendMode.BLEND_ADDITIVE, LIGHT)
build("M_DepotShotVapor", ue.BlendMode.BLEND_TRANSLUCENT, VAPOR)
