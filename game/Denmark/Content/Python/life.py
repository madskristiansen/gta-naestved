"""Blood decals and drops, a repaintable car paint, and simple bodies (for falling) for the people."""
import unreal, os
R = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src")); D = "/Game/Life"; EL = unreal.EditorAssetLibrary; ME = unreal.MaterialEditingLibrary; T = unreal.AssetToolsHelpers.get_asset_tools(); P = unreal.MaterialProperty
if EL.does_directory_exist(D): EL.delete_directory(D)
tex = []
for k in range(8):
    t = unreal.AssetImportTask(); t.filename = R + "/blood/blood%d.png" % k; t.destination_path = D; t.destination_name = "T_Blood%d" % k; t.automated = t.replace_existing = t.save = True; T.import_asset_tasks([t]); a = unreal.load_asset(D + "/T_Blood%d" % k); a.set_editor_property("srgb", False); a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS); EL.save_loaded_asset(a); tex.append(a)
def new(n): return T.create_asset(n, D, unreal.Material, unreal.MaterialFactoryNew())
def ex(m, k, y=0, **q):
    e = ME.create_material_expression(m, getattr(unreal, "MaterialExpression" + k), -500, y)
    for a, b in q.items(): e.set_editor_property(a, b)
    return e
def con(a, o, b, i): assert ME.connect_material_expressions(a, o, b, i), (o, i)
def out(a, o, p): assert ME.connect_material_property(a, o, p), p
m = new("M_BloodDecal"); m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
s = ex(m, "TextureSampleParameter2D", 0, parameter_name="Splat", texture=tex[0], sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS); c = ex(m, "Constant3Vector", 200, constant=unreal.LinearColor(.16, .004, .003, 1)); u = ex(m, "Multiply", 300); con(c, "", u, "A"); con(s, "G", u, "B"); out(u, "", P.MP_BASE_COLOR); out(s, "R", P.MP_OPACITY); out(ex(m, "Constant", 400, r=.16), "", P.MP_ROUGHNESS); ME.recompile_material(m); EL.save_loaded_asset(m)
m = new("M_BloodDrop"); m.set_editor_property("used_with_instanced_static_meshes", True); out(ex(m, "Constant3Vector", 0, constant=unreal.LinearColor(.17, .004, .003, 1)), "", P.MP_BASE_COLOR); out(ex(m, "Constant", 200, r=.12), "", P.MP_ROUGHNESS); ME.recompile_material(m); EL.save_loaded_asset(m)
m = new("M_CarPaint"); m.set_editor_property("used_with_nanite", True); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT); out(ex(m, "VectorParameter", 0, parameter_name="Color", default_value=unreal.LinearColor(.4, .4, .42, 1)), "", P.MP_BASE_COLOR); out(ex(m, "ScalarParameter", 150, parameter_name="Metal", default_value=.5), "", P.MP_METALLIC); out(ex(m, "Constant", 250, r=.36), "", P.MP_ROUGHNESS); out(ex(m, "Constant", 300, r=1.), "", P.MP_CUSTOM_DATA0); out(ex(m, "Constant", 350, r=.05), "", P.MP_CUSTOM_DATA1); ME.recompile_material(m); EL.save_loaded_asset(m)
m = new("M_Beacon"); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT); q = ex(m, "Multiply"); con(ex(m, "Constant3Vector", 0, constant=unreal.LinearColor(1, .03, .015, 1)), "", q, "A"); con(ex(m, "ScalarParameter", 200, parameter_name="Glow", default_value=20.), "", q, "B"); out(q, "", P.MP_EMISSIVE_COLOR); ME.recompile_material(m); EL.save_loaded_asset(m)
E = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem); n = 0
for a in sorted(EL.list_assets("/Game/People", False)):
    b = unreal.load_asset(a)
    if isinstance(b, unreal.SkeletalMesh) and not a.split(".")[-1].endswith("p90"):
        p = E.create_physics_asset(b); assert p, a; b.set_editor_property("physics_asset", p); EL.save_loaded_asset(p, False); EL.save_loaded_asset(b, False); n += 1; unreal.log_warning("DK life body %s %s" % (b.get_name(), p.get_path_name()))
unreal.log_warning("DK life done %d people" % n)
