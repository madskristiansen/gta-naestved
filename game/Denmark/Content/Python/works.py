"""Imports the pictures from pipeline/works_tex.py and makes the materials of the council's road crew."""
import unreal, os, glob
S = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src/works")); D = "/Game/Works"; EL = unreal.EditorAssetLibrary; ME = unreal.MaterialEditingLibrary; T = unreal.AssetToolsHelpers.get_asset_tools(); P = unreal.MaterialProperty
if EL.does_directory_exist(D): EL.delete_directory(D)
def load(f): t = unreal.AssetImportTask(); t.filename = f; t.destination_path = D; t.automated = t.replace_existing = t.save = True; return t
T.import_asset_tasks([load(f.replace("\\", "/")) for f in glob.glob(S + "/T_*.png")])
def ex(m, c, y, **k):
    e = ME.create_material_expression(m, getattr(unreal, "MaterialExpression" + c), -500, y)
    for a, v in k.items(): e.set_editor_property(a, v)
    return e
def con(a, o, b, i): assert ME.connect_material_expressions(a, o, b, i), (o, i)
def out(a, o, p): assert ME.connect_material_property(a, o, p), p
def new(n): return T.create_asset(n, D, unreal.Material, unreal.MaterialFactoryNew())
def done(m): ME.recompile_material(m); EL.save_loaded_asset(m)
for n in ("Vest", "Side"):
    m = new("M_Work" + n); m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    s = ex(m, "TextureSample", 0, texture=unreal.load_asset(D + "/T_Work" + n)); out(s, "RGB", P.MP_BASE_COLOR); out(s, "A", P.MP_OPACITY); out(ex(m, "Constant", 300, r=.6), "", P.MP_ROUGHNESS); done(m)
m = new("M_WorkAmber"); out(ex(m, "Constant3Vector", 0, constant=unreal.LinearColor(.6, .16, .01, 1)), "", P.MP_BASE_COLOR); out(ex(m, "Constant", 100, r=.12), "", P.MP_ROUGHNESS); u = ex(m, "Multiply", 200); con(ex(m, "Constant3Vector", 250, constant=unreal.LinearColor(1., .3, .01, 1)), "", u, "A"); con(ex(m, "ScalarParameter", 300, parameter_name="Glow", default_value=0.), "", u, "B"); out(u, "", P.MP_EMISSIVE_COLOR); done(m)
m = new("M_WorkCone"); out(ex(m, "Constant3Vector", 0, constant=unreal.LinearColor(.9, .1, .01, 1)), "", P.MP_BASE_COLOR); out(ex(m, "Constant", 100, r=.5), "", P.MP_ROUGHNESS); done(m)
print("DK craft works", len(EL.list_assets(D)))
