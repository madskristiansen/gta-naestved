"""Imports the Rocketbox people: one shared skeleton, morph targets for the mouth, one masked material each."""
import unreal, os
S = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src/rb/people")); D = "/Game/People"; EL = unreal.EditorAssetLibrary; ME = unreal.MaterialEditingLibrary; T = unreal.AssetToolsHelpers.get_asset_tools(); P = unreal.MaterialProperty
unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
def imp(f, path, name, o=None):
    t = unreal.AssetImportTask(); t.filename = f; t.destination_path = path; t.destination_name = name; t.automated = t.replace_existing = t.save = True
    if o: t.options = o
    T.import_asset_tasks([t]); return unreal.load_asset(path + "/" + name)
def con(a, o, b, i): assert ME.connect_material_expressions(a, o, b, i), (o, i)
ONLY = os.environ.get("DK_ONLY"); mp = D + "/M_Person"
if not ONLY and EL.does_asset_exist(mp): EL.delete_asset(mp)
def tp(n, y, k): e = ME.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -500, y); e.set_editor_property("parameter_name", n); e.set_editor_property("sampler_type", k); return e
people = sorted(x for x in os.listdir(S) if x.startswith("p") and (not ONLY or x == ONLY)); tex = {}
for w in people:
    for f in sorted(os.listdir(S + "/" + w)):
        if f.endswith(".png"):
            a = imp(S + "/" + w + "/" + f, D + "/Tex", "T_" + w + "_" + f[:-4]); tex[w, f[:-4]] = a
            if f.endswith("_N.png"): a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP); a.set_editor_property("srgb", False); a.set_editor_property("flip_green_channel", True)
            EL.save_loaded_asset(a)
if ONLY: m = unreal.load_asset(mp)
else:
    m = T.create_asset("M_Person", D, unreal.Material, unreal.MaterialFactoryNew()); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED); m.set_editor_property("two_sided", True)
    for u in ("used_with_skeletal_mesh", "used_with_morph_targets"): m.set_editor_property(u, True)
    c = tp("Color", 0, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR); c.set_editor_property("texture", tex[people[0], "body_C"]); n = tp("Normal", 300, unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL); n.set_editor_property("texture", tex[people[0], "body_N"])
    r = ME.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -300, 550); r.set_editor_property("parameter_name", "Rough"); r.set_editor_property("default_value", .8); al = ME.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -500, 650); al.set_editor_property("parameter_name", "Cut"); al.set_editor_property("default_value", 0)
    one = ME.create_material_expression(m, unreal.MaterialExpressionConstant, -500, 750); one.set_editor_property("r", 1.); l = ME.create_material_expression(m, unreal.MaterialExpressionLinearInterpolate, -200, 700); con(one, "", l, "A"); con(c, "A", l, "B"); con(al, "", l, "Alpha")
    assert ME.connect_material_property(c, "RGB", P.MP_BASE_COLOR) and ME.connect_material_property(n, "RGB", P.MP_NORMAL) and ME.connect_material_property(r, "", P.MP_ROUGHNESS) and ME.connect_material_property(l, "", P.MP_OPACITY_MASK); ME.recompile_material(m); EL.save_loaded_asset(m)
sk = unreal.load_asset(D + "/SK_p02").skeleton if ONLY else None
for w in people:
    o = unreal.FbxImportUI(); o.import_mesh = o.import_as_skeletal = True; o.import_animations = o.import_materials = o.import_textures = o.create_physics_asset = False; o.mesh_type_to_import = unreal.FBXImportType.FBXIT_SKELETAL_MESH; o.skeletal_mesh_import_data.set_editor_property("import_morph_targets", True)
    o.skeletal_mesh_import_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    if sk: o.skeleton = sk
    a = imp(S + "/" + w + "/person.fbx", D, "SK_" + w, o); assert a, w; sk = sk or a.skeleton; EL.save_loaded_asset(sk, False); ms = list(a.materials); out = []
    for s in ms:
        nm = str(s.material_slot_name).lower(); k = "head" if "head" in nm else "opacity" if "opac" in nm or "hair" in nm else "body"; q = "MI_%s_%s" % (w, k)
        if EL.does_asset_exist(D + "/" + q): mi = unreal.load_asset(D + "/" + q)
        else: mi = T.create_asset(q, D, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        ME.set_material_instance_parent(mi, m); ME.set_material_instance_texture_parameter_value(mi, "Color", tex[w, k + "_C"]); ME.set_material_instance_texture_parameter_value(mi, "Normal", tex.get((w, k + "_N"), tex[w, "head_N"]) if k != "opacity" else tex[w, "head_N"]); ME.set_material_instance_scalar_parameter_value(mi, "Cut", 1 if k == "opacity" or w == "p90" and k == "head" else 0); ME.set_material_instance_scalar_parameter_value(mi, "Rough", .55 if k == "head" else .85); EL.save_loaded_asset(mi)
        s.material_interface = mi; out.append(s)
    a.set_editor_property("materials", out); EL.save_loaded_asset(a); b = a.get_bounds(); mt = [str(x) for x in a.get_all_morph_target_names()]; unreal.log("DK person %s slots %s half %s centre %s morphs %d %s" % (w, [str(s.material_slot_name) for s in ms], b.box_extent, b.origin, len(mt), mt[:60] if w == people[0] else ""))
for f in [] if ONLY else sorted(os.listdir(S + "/anim")):
    o = unreal.FbxImportUI(); o.import_mesh = False; o.import_animations = True; o.import_materials = o.import_textures = False; o.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION; o.skeleton = sk; o.automated_import_should_detect_type = False
    a = imp(S + "/anim/" + f, D, "A_" + f[:-4], o); EL.save_loaded_asset(a, False); EL.save_loaded_asset(sk, False); unreal.log("DK anim %s %s" % (f, a and a.get_play_length()))
unreal.log("DK people done")
