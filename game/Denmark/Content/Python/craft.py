"""Imports the aeroplane, boats, hangar and wind sock made by pipeline/craft_build.py and gives them materials."""
import unreal, os
ONLY = os.environ.get("DK_MESH")  # comma list: bring in just these and leave the rest as it is
S = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src/craft")); D = "/Game/Craft"; EL = unreal.EditorAssetLibrary; ME = unreal.MaterialEditingLibrary; T = unreal.AssetToolsHelpers.get_asset_tools(); P = unreal.MaterialProperty
if EL.does_directory_exist(D) and not ONLY: EL.delete_directory(D)
t = unreal.AssetImportTask(); t.filename = S + "/craft.glb"; t.destination_path = D + "/Import"; t.automated = t.replace_existing = t.save = True; T.import_asset_tasks([t])
def mat(n, col, metal, rough, coat=None, glass=None):
    if ONLY and EL.does_asset_exist(D + "/M_" + n): return unreal.load_asset(D + "/M_" + n)
    m = T.create_asset("M_" + n, D, unreal.Material, unreal.MaterialFactoryNew()); c = ME.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -400, 0); c.set_editor_property("constant", unreal.LinearColor(*col)); assert ME.connect_material_property(c, "", P.MP_BASE_COLOR)
    def k(v, q): e = ME.create_material_expression(m, unreal.MaterialExpressionConstant, -400, 200); e.set_editor_property("r", v); assert ME.connect_material_property(e, "", q)
    if glass is not None: m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT); m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING); k(glass, P.MP_OPACITY)
    if coat is not None: m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT); k(1, P.MP_CUSTOM_DATA0); k(coat, P.MP_CUSTOM_DATA1)
    if n in ("Rain", "Snow"): m.set_editor_property("two_sided", True)
    k(metal, P.MP_METALLIC); k(rough, P.MP_ROUGHNESS); ME.recompile_material(m); EL.save_loaded_asset(m); return m
V = {"White": ((.78, .78, .76), 0, .35, .08), "Blue": ((.02, .07, .30), 0, .35, .08), "Navy": ((.01, .018, .06), 0, .35, .1), "Red": ((.45, .015, .02), 0, .35, .08), "Dark": ((.05, .05, .052), 0, .7), "Black": ((.012, .012, .013), 0, .4), "Rubber": ((.018, .018, .018), 0, .85), "Metal": ((.6, .6, .61), 1, .28), "Teak": ((.28, .13, .05), 0, .5, .3), "Cream": ((.68, .62, .48), 0, .6), "Yellow": ((.7, .45, .02), 0, .4), "Green": ((.02, .3, .05), 0, .3), "Orange": ((.8, .16, .01), 0, .8), "Sheet": ((.10, .15, .11), .3, .5), "RoofSheet": ((.22, .22, .225), .4, .5), "Door": ((.05, .085, .06), .3, .5)}
M = {k: mat(k, *v) for k, v in V.items()}; M["PGlass"] = mat("PGlass", (.03, .04, .045), 0, .03, glass=.28); M["BGlass"] = mat("BGlass", (.05, .07, .08), 0, .03, glass=.25); M["BGlassDark"] = mat("BGlassDark", (.008, .01, .012), 0, .08); M["Rain"] = mat("Rain", (.75, .78, .82), 0, .3, glass=.16); M["Snow"] = mat("Snow", (.95, .95, .95), 0, .9); M["Concrete"] = mat("Concrete", (.27, .255, .23), 0, .9); M["ConcreteLight"] = mat("ConcreteLight", (.36, .35, .32), 0, .85); M["HairBrown"] = mat("HairBrown", (.045, .021, .011), 0, .62); M["Lilac"] = mat("Lilac", (.50, .32, .58), 0, .6); M["Knit"] = mat("Knit", (.62, .55, .47), 0, .95); M["Pink"] = mat("Pink", (.75, .25, .33), 0, .5); M["Teal"] = mat("Teal", (.012, .34, .32), 0, .5); M["Cloth"] = mat("Cloth", (.012, .012, .015), 0, .75); M["Paint"] = mat("Paint", (.3, .3, .32), .4, .36, .05); M["GlassDark"] = mat("GlassDark", (.006, .008, .01), 0, .06); M["Lamp"] = mat("Lamp", (.8, .8, .78), .3, .1); M["TailLamp"] = mat("TailLamp", (.35, .005, .005), 0, .15); M["PlateWhite"] = mat("PlateWhite", (.8, .8, .78), 0, .4); M["BusYellow"] = mat("BusYellow", (.75, .42, .01), 0, .35, .08); M["BusBlue"] = mat("BusBlue", (.01, .05, .25), 0, .35, .08); M["Blur"] = mat("Blur", (.05, .05, .05), 0, .6, glass=.13); n = 0
for a in EL.list_assets(D + "/Import", True):
    s = unreal.load_asset(a)
    if not isinstance(s, unreal.StaticMesh): continue
    n += 1; q = []
    for x in list(s.static_materials): x.material_interface = M[str(x.material_slot_name)]; q.append(x)
    s.set_editor_property("static_materials", q); ns = s.get_editor_property("nanite_settings"); ns.enabled = False;
    if "Paddehatten" in a: s.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    s.set_editor_property("nanite_settings", ns); EL.save_loaded_asset(s, False); b = s.get_bounds(); unreal.log_warning("DK craft %s origin %s half %s" % (a.split(".")[-1], b.origin.to_tuple(), b.box_extent.to_tuple()))
unreal.log_warning("DK craft imported %d" % n)
