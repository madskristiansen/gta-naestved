"""Imports the player's silver CLA (made by pipeline/cla_build.py) and gives it its materials."""
import unreal, os
S = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src/cla/out")); D = "/Game/Vehicles/CLA"; EL = unreal.EditorAssetLibrary; ME = unreal.MaterialEditingLibrary; T = unreal.AssetToolsHelpers.get_asset_tools(); P = unreal.MaterialProperty
def imp(f, path, name=""):
    t = unreal.AssetImportTask(); t.filename = f; t.destination_path = path; t.destination_name = name; t.automated = t.replace_existing = t.save = True; T.import_asset_tasks([t])
imp(S + "/plate.png", D, "T_Plate"); 
if not EL.does_directory_exist(D + "/Import"): imp(S + "/cla.glb", D + "/Import")   # delete that folder to import the shape again
C = unreal.MaterialExpressionConstant3Vector; K = unreal.MaterialExpressionConstant
def mat(n, col, metal, rough, coat=None, glass=None, glow=0, tex=None):
    p = D + "/M_" + n
    if EL.does_asset_exist(p): EL.delete_asset(p)
    m = T.create_asset("M_" + n, D, unreal.Material, unreal.MaterialFactoryNew())
    if tex: c = ME.create_material_expression(m, unreal.MaterialExpressionTextureSampleParameter2D, -400, 0); c.set_editor_property("parameter_name", n); c.set_editor_property("texture", tex); o = "RGB"
    else: c = ME.create_material_expression(m, C, -400, 0); c.set_editor_property("constant", unreal.LinearColor(*col)); o = ""
    assert ME.connect_material_property(c, o, P.MP_BASE_COLOR)
    def k(v, q): e = ME.create_material_expression(m, K, -400, 200); e.set_editor_property("r", v); assert ME.connect_material_property(e, "", q)
    if glass is not None: m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING); k(glass, P.MP_OPACITY)
    else: m.set_editor_property("used_with_nanite", True)
    if coat is not None: m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT); k(1, P.MP_CUSTOM_DATA0); k(coat, P.MP_CUSTOM_DATA1)
    k(metal, P.MP_METALLIC); k(rough, P.MP_ROUGHNESS); ME.recompile_material(m); EL.save_loaded_asset(m); return m
M = {"Paint": mat("Paint", (.80, .81, .82), .85, .34, coat=.04), "Black": mat("Black", (.012, .012, .013), 0, .55), "Trim": mat("Trim", (.012, .012, .013), 0, .2), "Inside": mat("Inside", (.02, .02, .021), 0, .8), "Chrome": mat("Chrome", (.75, .75, .76), 1, .12), "Rim": mat("Rim", (.72, .73, .74), .9, .28), "RimDark": mat("RimDark", (.50, .51, .52), .9, .35), "Disc": mat("Disc", (.35, .34, .33), 1, .35), "Caliper": mat("Caliper", (.25, .25, .26), .6, .5), "Rubber": mat("Rubber", (.018, .018, .018), 0, .85),
     "Glass": mat("Glass", (.01, .012, .012), 0, .03, glass=.62), "LensClear": mat("LensClear", (.12, .12, .125), 0, .03, glass=.4), "LensRed": mat("LensRed", (.3, .004, .006), 0, .05, glass=.85), "Plate": mat("Plate", None, 0, .4, tex=unreal.load_asset(D + "/T_Plate"))}
n = 0
for a in EL.list_assets(D + "/Import", True):
    s = unreal.load_asset(a)
    if not isinstance(s, unreal.StaticMesh): continue
    n += 1; l = list(s.static_materials); q = []
    for x in l: nm = str(x.material_slot_name); x.material_interface = M[nm]; q.append(x)
    s.set_editor_property("static_materials", q); solid = "Glass" not in s.get_name(); ns = s.get_editor_property("nanite_settings"); ns.enabled = solid; s.set_editor_property("nanite_settings", ns); EL.save_loaded_asset(s, False); b = s.get_bounds()
    unreal.log_warning("DK cla %s origin %s half %s slots %s tris %d" % (a, b.origin, b.box_extent, [str(x.material_slot_name) for x in q], s.get_num_triangles(0)))
m = unreal.load_asset("/Game/Vehicles/SportsCar/SKM_SportsCar"); b = m.get_bounds(); unreal.log_warning("DK cla rig %s %s; imported %d" % (b.origin, b.box_extent, n))
