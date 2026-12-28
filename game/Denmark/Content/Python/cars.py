"""Imports the cars made by pipeline/cars_build.py. Needs /Game/Craft (its plain materials) to be there."""
import unreal, os, json, glob
S = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src/cars/out")); D = "/Game/Vehicles/Pack"; EL = unreal.EditorAssetLibrary; ME = unreal.MaterialEditingLibrary; T = unreal.AssetToolsHelpers.get_asset_tools(); P = unreal.MaterialProperty; F = json.load(open(S + "/cars.json"))
if EL.does_directory_exist(D): EL.delete_directory(D)
def load(f, d): t = unreal.AssetImportTask(); t.filename = f; t.destination_path = d; t.automated = t.replace_existing = t.save = True; return t
T.import_asset_tasks([load(S + "/cars.glb", D + "/Import")] + [load(f.replace("\\", "/"), D + "/Tex") for f in glob.glob(S + "/T_*.png")])
tex = {a.split(".")[-1][2:]: unreal.load_asset(a) for a in EL.list_assets(D + "/Tex", True) if isinstance(unreal.load_asset(a), unreal.Texture2D)}
def ex(m, c, y, **k):
    e = ME.create_material_expression(m, getattr(unreal, "MaterialExpression" + c), -500, y)
    for a, v in k.items(): e.set_editor_property(a, v)
    return e
def con(a, o, b, i): assert ME.connect_material_expressions(a, o, b, i), (a, o, b, i)
def out(a, o, p): assert ME.connect_material_property(a, o, p), p
def new(n, coat=False):
    m = T.create_asset(n, D, unreal.Material, unreal.MaterialFactoryNew())
    if coat: m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
    return m
def done(m): ME.recompile_material(m); EL.save_loaded_asset(m); return m
# lacquer: RGB of the texture times the car's colour where alpha says so
m = new("M_CarTex", True); t = ex(m, "TextureSampleParameter2D", 0, parameter_name="Tex", texture=tex["Sedan"]); c = ex(m, "VectorParameter", 200, parameter_name="Color", default_value=unreal.LinearColor(.4, .4, .42, 1)); u = ex(m, "Multiply", 100); con(t, "RGB", u, "A"); con(c, "", u, "B")
l = ex(m, "LinearInterpolate", 150); con(t, "RGB", l, "A"); con(u, "", l, "B"); con(t, "A", l, "Alpha"); out(l, "", P.MP_BASE_COLOR); k = ex(m, "ScalarParameter", 300, parameter_name="Metal", default_value=.5); q = ex(m, "Multiply", 320); con(k, "", q, "A"); con(t, "A", q, "B"); out(q, "", P.MP_METALLIC)
r = ex(m, "LinearInterpolate", 400, const_a=.55, const_b=.36); con(t, "A", r, "Alpha"); out(r, "", P.MP_ROUGHNESS); out(t, "A", P.MP_CUSTOM_DATA0); out(ex(m, "Constant", 500, r=.05), "", P.MP_CUSTOM_DATA1); CT = done(m)
def plain(n, x, rough, metal=0.): m = new("M_" + n); out(ex(m, "TextureSample", 0, texture=tex[x]), "RGB", P.MP_BASE_COLOR); out(ex(m, "Constant", 200, r=rough), "", P.MP_ROUGHNESS); out(ex(m, "Constant", 300, r=metal), "", P.MP_METALLIC); return done(m)
def colour(n, c, rough, metal=0., coat=False):
    m = new("M_" + n, coat); out(ex(m, "Constant3Vector", 0, constant=unreal.LinearColor(*[min(.8, x) for x in c], 1)), "", P.MP_BASE_COLOR); out(ex(m, "Constant", 200, r=rough), "", P.MP_ROUGHNESS); out(ex(m, "Constant", 300, r=metal), "", P.MP_METALLIC)
    if coat: out(ex(m, "Constant", 400, r=1.), "", P.MP_CUSTOM_DATA0); out(ex(m, "Constant", 450, r=.07), "", P.MP_CUSTOM_DATA1)
    return done(m)
M = {k: colour(k, v, .4, 0, True) for k, v in F["flat"].items()}; M["Lygter"] = plain("Lygter", "Lygter", .12); M["BusSkilt"] = plain("BusSkilt", "BybusSkilt", .4)
for n, a in {"Chrome": ((.62, .62, .63), .2, 1.), "Lamp": ((.75, .76, .78), .1, .3), "Red": ((.45, .01, .01), .12, 0.), "Dark": ((.05, .05, .052), .6, .4), "Black": ((.012, .012, .013), .4, 0.), "Rubber": ((.018, .018, .018), .85, 0.)}.items(): M[n] = colour(n, *a)
for n in ("GlassDark", "BGlass"): M[n] = unreal.load_asset("/Game/Craft/M_" + n); assert M[n], n
W, I, n = {}, {}, 0
for a in EL.list_assets(D + "/Import", True):
    s = unreal.load_asset(a)
    if not isinstance(s, unreal.StaticMesh): continue
    nm = s.get_name()[4:]; q = []; n += 1
    for x in list(s.static_materials):
        k = str(x.material_slot_name)
        if k == "Wheel": x.material_interface = plain("W_" + nm, nm, .5, .15)
        elif k == "Paint" and nm in tex:
            i = T.create_asset("MI_" + nm, D, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew()); ME.set_material_instance_parent(i, CT); assert ME.set_material_instance_texture_parameter_value(i, "Tex", tex[nm]) is not None; ME.update_material_instance(i); EL.save_loaded_asset(i); x.material_interface = i
        elif k == "Paint": x.material_interface = unreal.load_asset("/Game/Life/M_CarPaint")
        else: x.material_interface = M[k]
        q.append(x)
    s.set_editor_property("static_materials", q); ns = s.get_editor_property("nanite_settings"); ns.enabled = False; s.set_editor_property("nanite_settings", ns); EL.save_loaded_asset(s, False); b = s.get_bounds(); unreal.log_warning("DK craft %s origin %s half %s" % (a, b.origin.to_tuple(), b.box_extent.to_tuple()))
unreal.log_warning("DK craft cars imported %d, textures %d" % (n, len(tex)))
