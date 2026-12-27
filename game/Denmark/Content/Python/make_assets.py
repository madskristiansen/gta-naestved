"""Imports textures and builds all game materials and the main level. Safe to rerun."""
import unreal, json, os
SRC = os.path.normpath(os.path.join(unreal.SystemLibrary.get_project_directory(), "../../assets_src/gen")); D = "/Game/Denmark"; EL = unreal.EditorAssetLibrary; ME = unreal.MaterialEditingLibrary; T = unreal.AssetToolsHelpers.get_asset_tools()
meta = json.load(open(SRC + "/meta.json")); tasks = []
for f in sorted(os.listdir(SRC)):
    if f.endswith((".png", ".jpg")):
        t = unreal.AssetImportTask(); t.filename = SRC + "/" + f; t.destination_path = D + "/Tex"; t.destination_name = "T_" + os.path.splitext(f)[0]; t.automated = t.replace_existing = t.save = True; tasks.append(t)
T.import_asset_tasks(tasks); tex = {}
for t in tasks:
    n = t.destination_name; a = unreal.load_asset(D + "/Tex/" + n); tex[n[2:]] = a
    if n.endswith("_N"): a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP); a.set_editor_property("srgb", False)
    elif n.endswith("_R"): a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS); a.set_editor_property("srgb", False)
    EL.save_loaded_asset(a)
P = unreal.MaterialProperty
def ex(m, c, x, y, **k):
    e = ME.create_material_expression(m, getattr(unreal, "MaterialExpression" + c), x, y)
    for a, v in k.items(): e.set_editor_property(a, v)
    return e
def con(a, o, b, i):
    single = i in ("Position", "Coordinate", "VectorInput")  # first input; its label differs between engine versions
    assert ME.connect_material_expressions(a, o, b, "" if single else i), (a.get_name(), o, b.get_name(), i, ME.get_material_expression_input_names(b))
WET = {"Asphalt": .16, "AsphaltLight": .18, "Cycle": .18, "Sidewalk": .28, "Gravel": .5, "Paving": .28, "Ballast": .5, "Concrete": .3, "Driveway": .28, "Marking": .2, "RoofTile": .3, "Eternit": .35, "Felt": .3, "Thatch": .7, "Terrain": .7, "Grass": .4, "Hedge": .55, "Leaves": .4}   # roughness when wet
mpc = D + "/MPC_Weather"
if EL.does_asset_exist(mpc): MPC = unreal.load_asset(mpc)
else:
    MPC = T.create_asset("MPC_Weather", D, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew()); L = []
    for n in ("Wet", "Snow"): q = unreal.CollectionScalarParameter(); q.set_editor_property("parameter_name", n); q.set_editor_property("default_value", 0.); L.append(q)
    MPC.set_editor_property("scalar_parameters", L); EL.save_loaded_asset(MPC)
def out(a, o, p):
    m = a.get_outer(); w = WET.get(m.get_name()[2:]) if isinstance(m, unreal.Material) else None
    if w is not None and p in (unreal.MaterialProperty.MP_BASE_COLOR, unreal.MaterialProperty.MP_ROUGHNESS):   # the weather lies on whatever faces the sky
        base = p == unreal.MaterialProperty.MP_BASE_COLOR; X, Y = 700, -900 if base else 900; nz = ex(m, "VertexNormalWS", X, Y); mk = ex(m, "ComponentMask", X + 150, Y, r=False, g=False, b=True, a=False); con(nz, "", mk, "Input" if False else "VectorInput"); g = ex(m, "SmoothStep", X + 300, Y, const_min=.25, const_max=.75); con(mk, "", g, "Value")
        def amount(n, y): c = ex(m, "CollectionParameter", X, y); c.set_editor_property("collection", MPC); c.set_editor_property("parameter_name", n); return op(m, "Multiply", c, g, X + 450, y)
        wet, sn = amount("Wet", Y + 150), amount("Snow", Y + 300); dark = op(m, "Multiply", a, ex(m, "Constant", X, Y + 450, r=.58), X + 200, Y + 450, o) if base else ex(m, "Constant", X, Y + 450, r=w); l = ex(m, "LinearInterpolate", X + 650, Y); con(a, o, l, "A"); con(dark, "", l, "B"); con(wet, "", l, "Alpha"); white = ex(m, "Constant3Vector", X + 450, Y + 450, constant=unreal.LinearColor(.80, .83, .88, 1)) if base else ex(m, "Constant", X + 450, Y + 450, r=.75); l2 = ex(m, "LinearInterpolate", X + 850, Y); con(l, "", l2, "A"); con(white, "", l2, "B"); con(sn, "", l2, "Alpha"); a, o = l2, ""
    assert ME.connect_material_property(a, o, p), (a.get_name(), o, p)
def op(m, c, a, b, x, y, ao="", bo=""): e = ex(m, c, x, y); con(a, ao, e, "A"); con(b, bo, e, "B"); return e
def new(n):
    p = D + "/M_" + n
    if EL.does_asset_exist(p): EL.delete_asset(p)
    return T.create_asset("M_" + n, D, unreal.Material, unreal.MaterialFactoryNew())
def done(m):
    m.set_editor_property("used_with_instanced_static_meshes", True)
    for e in ME.recompile_material(m) or []: unreal.log_warning("DK material error %s: %s" % (m.get_name(), e))
    EL.save_loaded_asset(m)
def sample(m, name, uv, y, kind="C"):
    st = {"C": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, "N": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, "R": unreal.MaterialSamplerType.SAMPLERTYPE_MASKS}[kind]; s = ex(m, "TextureSample", -900, y, texture=tex[name + "_" + kind], sampler_type=st); con(uv, "", s, "UVs"); return s
def ratio(m, s, name, y): c = meta[name]; k = ex(m, "Constant3Vector", -700, y + 150, constant=unreal.LinearColor(1 / max(c[0], .01), 1 / max(c[1], .01), 1 / max(c[2], .01), 1)); return op(m, "Multiply", s, k, -560, y, "RGB")
def uvs(m, metres, y, rot=False):
    c = ex(m, "TextureCoordinate", -1300, y, u_tiling=1 / metres, v_tiling=-1 / metres); return c
def macro(m, base, size, lo, hi, x, y):  # large-scale tone variation breaks up tiling
    w = ex(m, "WorldPosition", x - 700, y); s = ex(m, "Constant", x - 700, y + 80, r=1 / size); q = op(m, "Multiply", w, s, x - 560, y); n = ex(m, "Noise", x - 420, y, noise_function=unreal.NoiseFunction.NOISEFUNCTION_VALUE_ALU, levels=2, output_min=lo, output_max=hi, scale=1.0); con(q, "", n, "Position"); return op(m, "Multiply", base, n, x, y - 60)
def surface(name, t, metres, rough=1.0, spec=.35, var=(.86, 1.14), nstr=True, metal=0):
    m = new(name); uv = uvs(m, metres, 0); c = sample(m, t, uv, 0); vc = ex(m, "VertexColor", -700, -250); b = op(m, "Multiply", ratio(m, c, t, 0), vc, -400, 0, "", ""); b = macro(m, b, 900, var[0], var[1], -100, -500) if var else b; out(b, "", P.MP_BASE_COLOR)
    if nstr: n = sample(m, t, uv, 300, "N"); out(n, "RGB", P.MP_NORMAL)
    r = sample(m, t, uv, 600, "R"); k = ex(m, "Constant", -700, 760, r=rough); out(op(m, "Multiply", r, k, -400, 600, "R"), "", P.MP_ROUGHNESS); out(ex(m, "Constant", -300, 800, r=spec), "", P.MP_SPECULAR)
    if metal: out(ex(m, "Constant", -300, 900, r=metal), "", P.MP_METALLIC)
    done(m)
def flat(name, rough, spec=.5, metal=0): m = new(name); out(ex(m, "VertexColor", -300, 0), "", P.MP_BASE_COLOR); [out(ex(m, "Constant", -300, 200 + i * 80, r=v), "", p) for i, (v, p) in enumerate(((rough, P.MP_ROUGHNESS), (spec, P.MP_SPECULAR), (metal, P.MP_METALLIC)))]; done(m)
for a in (("Asphalt", "Asphalt031", 2.2, 1), ("AsphaltLight", "Asphalt031", 2.6, 1), ("Cycle", "Asphalt031", 1.8, 1), ("Sidewalk", "Slabs", 2.5, 1), ("Gravel", "Gravel043", 1.6, 1), ("Paving", "PavingStones070", 1.4, 1), ("Ballast", "Gravel043", 1.1, 1), ("Concrete", "Concrete034", 3, 1), ("Driveway", "Slabs", 1.6, 1),
          ("Brick", "Bricks105", 1.12, 1), ("Plaster", "Plaster001", 3, 1), ("Wood", "Boards", 1, 1), ("Cladding", "Cladding", 1.2, 1), ("RoofTile", "RoofingTiles010", 1.75, 1), ("Eternit", "Eternit", 1.2, 1), ("Felt", "Felt", 2, 1), ("Thatch", "Thatch", 1.5, 1), ("Hedge", "Hedge", .85, 1), ("Bark", "Bark012", 1.2, 1)): surface(*a)
flat("Marking", .7, .3); flat("Trim", .45); flat("Metal", .42, .5, .75); flat("Canopy", .95, .1)
# glass: dark, smooth, reflective
m = new("Glass"); out(ex(m, "VertexColor", -300, 0), "", P.MP_BASE_COLOR); out(ex(m, "Constant", -300, 200, r=.04), "", P.MP_ROUGHNESS); out(ex(m, "Constant", -300, 300, r=1.0), "", P.MP_SPECULAR); done(m)
# water: two scrolling noise normals
m = new("Water"); out(ex(m, "VertexColor", -300, 0), "", P.MP_BASE_COLOR); out(ex(m, "Constant", -300, 200, r=.06), "", P.MP_ROUGHNESS); out(ex(m, "Constant", -300, 280, r=.6), "", P.MP_SPECULAR); ns = []
for i, (sc, vx, vy) in enumerate(((7., .012, .008), (3.1, -.015, .011))): c = ex(m, "TextureCoordinate", -1300, 400 + i * 260, u_tiling=1 / sc, v_tiling=1 / sc); p = ex(m, "Panner", -1100, 400 + i * 260, speed_x=vx, speed_y=vy); con(c, "", p, "Coordinate"); ns.append(sample(m, "Plaster001", p, 400 + i * 260, "N"))
a = op(m, "Add", ns[0], ns[1], -600, 500, "RGB", "RGB"); k = ex(m, "Constant3Vector", -600, 640, constant=unreal.LinearColor(.6, .6, 1, 1)); mm = op(m, "Multiply", a, k, -450, 500); z = ex(m, "Constant3Vector", -450, 640, constant=unreal.LinearColor(0, 0, .8, 1)); a2 = op(m, "Add", mm, z, -300, 500); nn = ex(m, "Normalize", -160, 500); con(a2, "", nn, "VectorInput"); out(nn, "", P.MP_NORMAL); done(m)
# leaves: masked two-sided foliage
m = new("Leaves"); m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED); m.set_editor_property("two_sided", True); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE); uv = ex(m, "TextureCoordinate", -1300, 0); s = sample(m, "Leaves", uv, 0); vc = ex(m, "VertexColor", -700, -250); b = op(m, "Multiply", ratio(m, s, "Leaves", 0), vc, -400, 0); pi = ex(m, "PerInstanceRandom", -700, 300); lp = ex(m, "LinearInterpolate", -500, 300, const_a=.78, const_b=1.18); con(pi, "", lp, "Alpha"); b = op(m, "Multiply", b, lp, -200, 0); out(b, "", P.MP_BASE_COLOR); out(s, "A", P.MP_OPACITY_MASK)
sc = ex(m, "Constant3Vector", -300, 450, constant=unreal.LinearColor(1.1, 1.25, .5, 1)); out(op(m, "Multiply", b, sc, -80, 400), "", P.MP_SUBSURFACE_COLOR); out(ex(m, "Constant", -300, 600, r=.65), "", P.MP_ROUGHNESS); out(ex(m, "Constant", -300, 680, r=.25), "", P.MP_SPECULAR); done(m)
# grass blades: ground colour per tuft, darker at the root, moving a little in the wind
m = new("Grass"); m.set_editor_property("two_sided", True); m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE); vc = ex(m, "VertexColor", -900, 0); pc = ex(m, "PerInstanceCustomData3Vector", -900, -250, const_default_value=unreal.LinearColor(.08, .13, .035, 1)); b = op(m, "Multiply", vc, pc, -600, 0); k = ex(m, "Constant3Vector", -600, 150, constant=unreal.LinearColor(1.45, 1.5, 1.3, 1)); b = op(m, "Multiply", b, k, -400, 0); out(b, "", P.MP_BASE_COLOR)
k = ex(m, "Constant3Vector", -400, 250, constant=unreal.LinearColor(.9, 1.1, .45, 1)); out(op(m, "Multiply", b, k, -200, 200), "", P.MP_SUBSURFACE_COLOR); out(ex(m, "Constant", -300, 400, r=.6), "", P.MP_ROUGHNESS); out(ex(m, "Constant", -300, 480, r=.2), "", P.MP_SPECULAR)
w = ex(m, "WorldPosition", -1300, 700); f = ex(m, "Constant3Vector", -1300, 850, constant=unreal.LinearColor(.011, .007, 0, 1)); dt = ex(m, "DotProduct", -1100, 700); con(w, "", dt, "A"); con(f, "", dt, "B"); tm = ex(m, "Time", -1100, 850); a = op(m, "Add", dt, tm, -900, 700); sn = ex(m, "Sine", -760, 700, period=3.2); con(a, "", sn, "VectorInput"); q = op(m, "Multiply", sn, vc, -600, 700, "", "A"); dr = ex(m, "Constant3Vector", -600, 850, constant=unreal.LinearColor(1.1, .7, 0, 1)); out(op(m, "Multiply", q, dr, -400, 700), "", P.MP_WORLD_POSITION_OFFSET); done(m)
# terrain: vertex colour tint, alpha blends grass -> soil/gravel
m = new("Terrain"); uv = uvs(m, 2.4, 0); g = ratio(m, sample(m, "Grass004", uv, 0), "Grass004", 0); u2 = uvs(m, 2.0, 400); d = ratio(m, sample(m, "Ground103", u2, 400), "Ground103", 400); vc = ex(m, "VertexColor", -700, -250); l = ex(m, "LinearInterpolate", -350, 100); con(g, "", l, "A"); con(d, "", l, "B"); con(vc, "A", l, "Alpha"); b = op(m, "Multiply", l, vc, -200, 0); b = macro(m, b, 1700, .74, 1.24, 100, -500); b = macro(m, b, 260, .88, 1.12, 300, -800); out(b, "", P.MP_BASE_COLOR)
n1 = sample(m, "Grass004", uv, 800, "N"); n2 = sample(m, "Ground103", u2, 1100, "N"); ln = ex(m, "LinearInterpolate", -350, 900); con(n1, "RGB", ln, "A"); con(n2, "RGB", ln, "B"); con(vc, "A", ln, "Alpha"); out(ln, "", P.MP_NORMAL); out(ex(m, "Constant", -300, 1300, r=.92), "", P.MP_ROUGHNESS); out(ex(m, "Constant", -300, 1380, r=.15), "", P.MP_SPECULAR); done(m)
if not EL.does_asset_exist(D + "/Main"): w = unreal.EditorLoadingAndSavingUtils.new_blank_map(False); unreal.EditorLoadingAndSavingUtils.save_map(w, D + "/Main")
unreal.log_warning("DK assets done: %d textures, %d materials, level %s" % (len(tex), len([a for a in EL.list_assets(D, False) if "/M_" in a]), EL.does_asset_exist(D + "/Main")))
