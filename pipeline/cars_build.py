"""Turns the downloaded car models (assets_src/cars/<pack>/model.glb) into meshes for the game: turned to face X, in metres,
body and one wheel apart, paint separated from the rest of the texture so every car can have its own colour."""
import json, struct, io, os, sys
import numpy as np
from PIL import Image
SRC = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../assets_src/cars")); OUT = SRC + "/out"; os.makedirs(OUT, exist_ok=True)
CT = {5120: "i1", 5121: "u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}; NC = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}

class Src:
    def __init__(s, n):
        b = open(f"{SRC}/{n}/model.glb", "rb").read(); l = struct.unpack_from("<I", b, 12)[0]; s.J = json.loads(b[20:20 + l]); s.B = b[28 + l:]; s.P = []
        for r in s.J["scenes"][s.J.get("scene", 0)]["nodes"]: s.walk(r, np.eye(4), "")
    def acc(s, i):
        a = s.J["accessors"][i]; v = s.J["bufferViews"][a["bufferView"]]; t = np.dtype(CT[a["componentType"]]); n = NC[a["type"]]
        return np.ndarray((a["count"], n), t, s.B, v.get("byteOffset", 0) + a.get("byteOffset", 0), (v.get("byteStride") or t.itemsize * n, t.itemsize)).copy()
    def walk(s, i, P, par):
        q = s.J["nodes"][i]; m = np.eye(4)
        if "matrix" in q: m = np.array(q["matrix"]).reshape(4, 4).T
        else:
            x, y, z, w = q.get("rotation", [0, 0, 0, 1]); m[:3, :3] = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]) * np.array(q.get("scale", [1, 1, 1])); m[:3, 3] = q.get("translation", [0, 0, 0])
        W = P @ m
        if "mesh" in q:
            for r in s.J["meshes"][q["mesh"]]["primitives"]:
                I = s.acc(r["indices"])[:, 0].astype(int).reshape(-1, 3); A = r["attributes"]; V = s.acc(A["POSITION"]) @ W[:3, :3].T + W[:3, 3]; N = s.acc(A["NORMAL"]) @ np.linalg.inv(W[:3, :3]); N /= np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9); U = s.acc(A["TEXCOORD_0"]) if "TEXCOORD_0" in A else np.zeros((len(V), 2))
                if np.linalg.det(W[:3, :3]) < 0: I = I[:, ::-1]
                s.P.append(dict(par=par, mat=r["material"], name=s.J["materials"][r["material"]].get("name"), T=V[I], N=N[I], U=U[I].astype(float)))
        for k in q.get("children", []): s.walk(k, W, q.get("name", ""))
    def tex(s, mat):
        t = s.J["materials"][mat].get("pbrMetallicRoughness", {}).get("baseColorTexture"); 
        if not t: return None
        i = s.J["images"][s.J["textures"][t["index"]]["source"]]; v = s.J["bufferViews"][i["bufferView"]]; o = v.get("byteOffset", 0); return Image.open(io.BytesIO(s.B[o:o + v["byteLength"]])).convert("RGB")
    def col(s, mat): return s.J["materials"][mat].get("pbrMetallicRoughness", {}).get("baseColorFactor", [1, 1, 1, 1])

def smooth(T, deg=36):
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); a = np.linalg.norm(n, axis=1, keepdims=True); u = n / np.maximum(a, 1e-12); K = np.round(T.reshape(-1, 3) * 2000).astype(np.int64); _, inv = np.unique(K, axis=0, return_inverse=True); inv = inv.ravel(); o = np.argsort(inv, kind="stable"); st = np.r_[np.flatnonzero(np.r_[True, np.diff(inv[o]) > 0]), len(o)]; R = np.zeros((len(inv), 3)); c = np.cos(np.radians(deg))
    for x, y in zip(st[:-1], st[1:]):
        g = o[x:y]; f = g // 3; w = (u[f] @ u[f].T) > c; R[g] = w @ n[f]
    return (R / np.maximum(np.linalg.norm(R, axis=1, keepdims=True), 1e-12)).reshape(-1, 3, 3)

def paint(im, name, grey=None, sat=.28):
    """grey shade in RGB where the lacquer is, alpha = lacquer; everything else keeps its colour"""
    a = np.asarray(im).astype(float) / 255; mx = a.max(2); s = (mx - a.min(2)) / np.maximum(mx, 1e-6); m = np.clip((s - sat) / .25, 0, 1) * np.clip((mx - .035) / .05, 0, 1)
    if grey: m = np.clip((mx - grey[0]) / .02, 0, 1) * np.clip((grey[1] - mx) / .02, 0, 1) * (s < .3)
    top = np.percentile(mx[m > .5], 85); g = np.clip(mx / top, 0, 1) ** .55 * .97
    o = a * (1 - m[..., None]) + g[..., None] * m[..., None]; Image.fromarray((np.dstack([o, m]) * 255 + .5).astype("u1"), "RGBA").save(f"{OUT}/T_{name}.png")

MESH, SPEC, FLAT = {}, {}, {}
def emit(name, parts):
    d = {}
    for slot, T, N, U in parts: d.setdefault(slot, []).append((T, N, U))
    MESH[name] = {k: tuple(np.concatenate([q[i] for q in v]) for i in range(3)) for k, v in d.items()}
def frame(P, f):
    R = np.array([f, [0, 1, 0], np.cross(f, [0, 1, 0])])
    for p in P: p["T"] = p["T"] @ R.T; p["N"] = p["N"] @ R.T
def shift(P, o):
    for p in P: p["T"] = p["T"] + o
def box(P): V = np.concatenate([p["T"].reshape(-1, 3) for p in P]); return V.min(0), V.max(0)
def finish(name, body, wheels, slot, wslot):
    """body parts, four lists of wheel parts, functions that name the material slot"""
    C = np.array([np.mean(box(w), 0) for w in wheels]); lo = min(box(w)[0][1] for w in wheels); mid = np.array([(C[:, 0].max() + C[:, 0].min()) / 2, lo, C[:, 2].mean()])
    for g in [body] + wheels: shift(g, -mid)
    b0, b1 = box(body); cx = (b0[0] + b1[0]) / 2
    for g in [body] + wheels: shift(g, -np.array([cx, 0, 0]))
    C = np.array([np.mean(box(w), 0) for w in wheels]); b0, b1 = box(body); w = wheels[int(np.argmin(C[:, 0] * 10 + C[:, 2]))]; c = np.mean(box(w), 0); r = (box(w)[1][1] - box(w)[0][1]) / 2; shift(w, -c)
    if c[2] > 0: # wheels are stored as the left one: outside towards -Z
        for p in w: p["T"] = p["T"] * [-1, 1, -1]; p["N"] = p["N"] * [-1, 1, -1]
    emit(name, [(slot(p), p["T"], p["N"], p["U"]) for p in body]); emit(name + "Wheel", [(wslot(p), p["T"], p["N"], p["U"]) for p in w])
    gl = [p for p in body if slot(p) in ("GlassDark", "BGlass")]; g0, g1 = box(gl)
    SPEC[name] = dict((k, float(v)) for k, v in dict(gx0=round(g0[0] * 100, 1), gx1=round(g1[0] * 100, 1), gy=round(g0[1] * 100, 1), half=round((b1[0] - b0[0]) * 50, 1), wide=round(max(-b0[2], b1[2]) * 100, 1), high=round(b1[1] * 100, 1), low=round(b0[1] * 100, 1), front=round(C[C[:, 0] > C[:, 0].mean()][:, 0].mean() * 100, 1), back=round(C[C[:, 0] < C[:, 0].mean()][:, 0].mean() * 100, 1), track=round(np.abs(C[:, 2]).mean() * 100, 1), r=round(r * 100, 1), tris=sum(len(p["T"]) for p in body), wtris=sum(len(p["T"]) for p in w)).items()); print(name, SPEC[name])
def redfront(P, im):
    """from the lamps: which way is forward? red ones are at the back"""
    a = np.asarray(im).astype(float) / 255; T = np.concatenate([p["T"] for p in P]).mean(1); U = np.concatenate([p["U"] for p in P]).mean(1) % 1; q = a[(U[:, 1] * a.shape[0]).astype(int) % a.shape[0], (U[:, 0] * a.shape[1]).astype(int) % a.shape[1]]; red = (q[:, 0] > .25) & (q[:, 1] < q[:, 0] * .35); return T[~red].mean(0) - T[red].mean(0)

def pack():
    S = Src("pack"); names = {"Compact Body": "Kompakt", "Coupe Body": "Coupe", "Hatchback Body": "Hatchback", "minivan body": "Minibus", "Offroad Body": "Jeep", "Pickup Body": "Ladbil", "Sedan Body": "Sedan", "Sport body": "Sport", "SUV Body": "SUV", "Wagon Body": "Kombi"}; wheels = {}
    k = 0; prev = None
    for p in S.P:
        if not p["par"].startswith("Wheel"): prev = None; continue
        c = p["T"].reshape(-1, 3).mean(0)
        if prev is not None and np.linalg.norm(c - prev[1]) < .25: wheels[prev[0]].append(p); continue # the brake inside
        wheels[k] = [p]; prev = (k, c); k += 1
    opt = S.tex(next(p["mat"] for p in S.P if p["name"].startswith("Optics"))); opt.save(f"{OUT}/T_Lygter.png")
    for par, n in names.items():
        B = [p for p in S.P if p["par"] == par]; c = np.mean(box(B), 0); near = sorted(wheels.values(), key=lambda w: np.linalg.norm((np.mean(box(w), 0) - c)[[0, 2]]))[:4]; W = np.array([np.mean(box(w), 0) for w in near]); d = W[:, None] - W[None]; D = np.linalg.norm(d, axis=2) # the long side of the four wheels
        i = 0; o = np.argsort(D[0]); f = W[o[2]] - W[0] if D[0][o[2]] > D[0][o[1]] else W[o[1]] - W[0]; f[1] = 0; f /= np.linalg.norm(f); fr = redfront([p for p in B if p["name"].startswith("Optics")], opt); f = f if f @ fr > 0 else -f
        for g in [B] + near:
            frame(g, f)
            for p in g: p["T"] = p["T"] * 1.06 # the pack is drawn a little small beside the CLA
        bm = next(p["mat"] for p in B if p["name"].startswith("Body")); paint(S.tex(bm), n, (.012, .45) if n == "SUV" else None, .12 if n == "Kombi" else .28); S.tex(near[0][0]["mat"]).save(f"{OUT}/T_{n}Wheel.png")
        finish(n, B, near, lambda p: "Paint" if p["name"].startswith("Body") else "GlassDark" if p["name"].startswith("Glass") else "Lygter", lambda p: "Wheel" if p["name"].startswith("Whee") else "Dark")
def flat(pk, name, length, bodymat, glass, lamp, red, panel=-1):
    S = Src(pk); W = {}; B = []
    for p in S.P:
        p["T"] = p["T"] * [-1, 1, -1]; lo, hi = box([p]); c = (lo + hi) / 2 # the models face -X
        if p["par"][0] in "23":
            q = p["T"].reshape(-1, 3, 3); z = q.mean(1)[:, 2]
            for s in (-1, 1):
                if (z * s > 0).any(): W.setdefault((c[0] > 0, s), []).append(dict(p, T=q[z * s > 0], N=p["N"][z * s > 0], U=p["U"][z * s > 0]))
        else: B.append(p)
    L = [W[k] for k in sorted(W)]; assert len(L) == 4, W.keys(); a, b = box(B); k = length / (b[0] - a[0])
    for g in [B] + L:
        for p in g: p["T"] = p["T"] * k; p["N"] = smooth(p["T"])
    for p in [p for p in B if p["mat"] == panel]: # wings and boot lid share the black material with the grille
        n = np.cross(p["T"][:, 1] - p["T"][:, 0], p["T"][:, 2] - p["T"][:, 0]); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12); c = p["T"].mean(1); lo, hi = box(B); y = (c[:, 1] - lo[1]) / (hi[1] - lo[1]); q = (y > .22) & ((np.abs(n[:, 2]) > .6) | (n[:, 1] > .5)); B.append(dict(p, mat=bodymat, T=p["T"][q], N=p["N"][q], U=p["U"][q])); p.update(T=p["T"][~q], N=p["N"][~q], U=p["U"][~q])
    def slot(p):
        m = p["mat"]; n = "Paint" if m == bodymat else "GlassDark" if m == glass else "Lamp" if m == lamp else "Red" if m == red else None
        if n: return n
        c = S.col(m); n = "Chrome" if c[0] > .5 else "Black"; return n
    finish(name, B, L, slot, lambda p: "Chrome" if S.col(p["mat"])[0] > .5 else "Rubber")
def bus():
    S = Src("bus"); k = 11.6 / 130.7; W = []; B = []
    for p in S.P:
        p["T"] = p["T"] * k; m = p["name"]
        if m == "material": W.append([p])
        elif m != "material_4": B.append(p)
    rear = [[dict(p) for p in w] for w in W] # the back axle uses the same wheel
    for w in rear: shift(w, np.array([(-24.6 - 35.98) * k, 0, 0]))
    S.tex(next(p["mat"] for p in S.P if p["name"] == "material")).save(f"{OUT}/T_BybusWheel.png"); S.tex(0).save(f"{OUT}/T_BybusSkilt.png")
    def slot(p):
        if p["mat"] == 0: return "BusSkilt"
        if p["name"] == "glass": return "BGlass"
        c = S.col(p["mat"]); h = "F_%02x%02x%02x" % tuple(int(round(255 * max(0, x) ** (1 / 2.2))) for x in c[:3]); FLAT[h] = c[:3]; return h
    finish("Bybus", B, W + rear, slot, lambda p: "Wheel")

pack(); flat("octavia", "Octavia", 4.69, 2, 6, 7, 9, 0); flat("passat", "Passat", 4.77, 0, 3, 4, 7); bus()

# ---- a diesel train set of the kind DSB runs (own model): two end cars with the black rubber nose, a middle car, bogies, and level crossing barriers
class Part:
    def __init__(s): s.t = []
    def tri(s, slot, T): T = np.asarray(T, float).reshape(-1, 3, 3); s.t.append((slot, T))
    def quad(s, slot, a, b, c, d): s.tri(slot, [a, b, c, a, c, d])
    def box(s, slot, c, h):
        c, h = np.array(c, float), np.array(h, float)
        for ax in range(3):
            for g in (-1, 1):
                u, v = np.roll([1, 0, 0], ax + 1) * h, np.roll([1, 0, 0], ax + 2) * h; o = c + np.roll([1, 0, 0], ax) * h * g; q = [o - u - v, o + u - v, o + u + v, o - u + v]; s.quad(slot, *(q if g > 0 else q[::-1]))
    def out(s, name): emit(name, [(k, T, smooth(T, 30), np.zeros((len(T), 3, 2))) for k, T in s.t]); print(name, sum(len(T) for _, T in s.t), "triangles")
FLAT.update(F_tog=(.72, .73, .74), F_togdoer=(.42, .012, .016), F_toggraa=(.10, .115, .13), F_bomroed=(.55, .012, .012), F_bomhvid=(.75, .75, .73))
SEC = [(1.36, .42), (1.50, .62), (1.55, 1.05), (1.56, 1.95), (1.53, 2.78), (1.42, 3.30), (1.10, 3.66), (.55, 3.82), (0, 3.85)] # half width, height over the rail
def car(name, L, cab):
    m = Part(); h = L / 2; doors = [(-h + 1.5, -h + 2.8), (h - (4.4 if cab else 2.8), h - (3.1 if cab else 1.5))]; end = h - (.55 if cab else 0); X = sorted({-h, end, *(x for d in doors for x in d)}); wx = np.arange(-h + 3.4, end - (4.6 if cab else 3.2), 1.9); X = sorted(set(X) | {round(x, 3) for w in wx for x in (w, w + 1.62)})
    for x0, x1 in zip(X[:-1], X[1:]):
        c = (x0 + x1) / 2; door = any(a < c < b for a, b in doors); win = any(w < c < w + 1.62 for w in wx)
        for (w0, y0), (w1, y1) in zip(SEC[:-1], SEC[1:]):
            y = (y0 + y1) / 2; slot = "F_toggraa" if y < 1.05 and not (door and y > .8) else "F_togdoer" if door and y < 2.78 else "GlassDark" if win and 1.95 < y < 2.78 else "F_toggraa" if y > 3.4 else "Black" if 1.95 < y < 2.78 else "F_tog"
            if door and 1.95 < y < 2.78 and x1 - x0 < 1.5: slot = "GlassDark"
            for g in (1, -1):
                q = [(x0, y0, g * w0), (x1, y0, g * w0), (x1, y1, g * w1), (x0, y1, g * w1)]; m.quad(slot, *(q if g > 0 else q[::-1]))
    R = np.array([(w, y) for w, y in SEC] + [(-w, y) for w, y in SEC[::-1][1:]]); mid = np.array([0, 2.1])
    def cap(x, sgn, k, slot):
        P = mid + (R - mid) * k
        for i in range(len(P)): a, b = P[i], P[(i + 1) % len(P)]; q = [(x, mid[1], 0), (x, a[1], a[0]), (x, b[1], b[0])]; m.tri(slot, q if sgn < 0 else q[::-1])
    def rub(x, sgn, bulge): # the rubber ring
        th = np.linspace(0, np.pi, 7); prev = None
        for t in th:
            P = mid + (R - mid) * (.86 + .15 * np.cos(t)); X_ = x + sgn * bulge * np.sin(t); cur = [(X_, p[1], p[0]) for p in P]
            if prev:
                for i in range(len(P)): j = (i + 1) % len(P); q = [prev[i], cur[i], cur[j], prev[j]]; m.quad("Rubber", *(q if sgn > 0 else q[::-1]))
            prev = cur
    cap(-h, -1, .8, "Dark"); rub(-h, -1, .16)
    if cab:
        rub(end, 1, .55); cap(end + .06, 1, .74, "Black"); x = end + .1
        m.quad("GlassDark", (x, 1.95, 1.02), (x, 1.95, -1.02), (x, 3.12, -.92), (x, 3.12, .92)); m.quad("F_toggraa", (x, 1.0, 1.0), (x, 1.0, -1.0), (x, 1.86, -1.02), (x, 1.86, 1.02))
        for g in (-1, 1): m.box("Lamp", (x + .03, 1.38, g * .74), (.03, .11, .15)); m.box("Red", (x + .03, 1.16, g * .74), (.03, .06, .15))
        m.box("Dark", (end + .1, .55, 0), (.45, .16, 1.05))
    m.box("Dark", (0, .72, 0), (h - 5.2, .30, 1.2)); m.box("F_toggraa", (0, 3.9, 0), (2.4, .12, .9)); m.out(name)
car("TogEnde", 20.2, True); car("TogMidt", 18.4, False)
m = Part(); m.box("Dark", (0, .52, 0), (1.55, .16, .92)); a = np.linspace(0, 2 * np.pi, 25)
for x in (-1.2, 1.2):
    m.box("Dark", (x, .43, 0), (.07, .07, .75))
    for g in (-1, 1):
        for b0, b1 in zip(a[:-1], a[1:]):
            p, q = (np.array([np.cos(b), np.sin(b)]) * .43 for b in (b0, b1)); P = lambda v, z: (x + v[0], .43 + v[1], g * z); f = lambda *t: m.tri("Chrome" if t[0] else "Dark", t[1] if g > 0 else t[1][::-1]); f(1, [P((0, 0), .80), P(p, .80), P(q, .80)]); f(0, [P(p, .68), P(q, .68), P(q, .80), P(p, .68), P(q, .80), P(p, .80)])
m.out("Bogie")
m = Part() # a boom of one metre, stretched in the game; stripes by placing several
m.box("F_bomroed", (.25, 0, 0), (.25, .05, .03)); m.box("F_bomhvid", (.75, 0, 0), (.25, .05, .03)); m.out("Bom")
m = Part(); m.box("F_toggraa", (0, .55, 0), (.17, .55, .17)); m.box("Dark", (0, 1.7, -.25), (.05, 1.25, .05)); m.box("Black", (-.02, 2.35, -.25), (.05, .19, .42)); m.box("F_bomhvid", (-.05, 2.95, -.25), (.02, .09, .55)); m.box("F_bomroed", (-.065, 2.95, -.25), (.02, .045, .5)); m.out("BomStander")
m = Part(); m.box("Red", (-.09, 0, 0), (.03, .11, .11)); m.out("BomLys")
J = dict(asset=dict(version="2.0"), scene=0, scenes=[dict(nodes=list(range(len(MESH))))], nodes=[], meshes=[], materials=[], accessors=[], bufferViews=[], buffers=[]); bb = bytearray(); mats = {}
def put(a, t, k, tgt):
    a = np.asarray(a, "<u4" if t == 5125 else "<f4"); J["bufferViews"].append(dict(buffer=0, byteOffset=len(bb), byteLength=a.nbytes, target=tgt)); d = dict(bufferView=len(J["bufferViews"]) - 1, componentType=t, count=len(a) if a.ndim > 1 else a.size, type=k)
    if k == "VEC3": d["min"], d["max"] = a.min(0).tolist(), a.max(0).tolist()
    bb.extend(a.tobytes()); J["accessors"].append(d); return len(J["accessors"]) - 1
for n, M in MESH.items():
    pr = []
    for s, (T, N, U) in M.items():
        if s not in mats: mats[s] = len(mats); J["materials"].append(dict(name=s))
        V = np.concatenate([T.reshape(-1, 3), N.reshape(-1, 3), U.reshape(-1, 2)], 1).astype("<f4"); q, inv = np.unique(V, axis=0, return_inverse=True); pr.append(dict(attributes=dict(POSITION=put(q[:, :3], 5126, "VEC3", 34962), NORMAL=put(q[:, 3:6], 5126, "VEC3", 34962), TEXCOORD_0=put(q[:, 6:], 5126, "VEC2", 34962)), indices=put(inv.ravel(), 5125, "SCALAR", 34963), material=mats[s]))
    J["nodes"].append(dict(name="DKC_" + n, mesh=len(J["meshes"]))); J["meshes"].append(dict(name="DKC_" + n, primitives=pr))
J["buffers"] = [dict(byteLength=len(bb))]; j = json.dumps(J).encode(); j += b" " * (-len(j) % 4); bb += b"\0" * (-len(bb) % 4)
open(OUT + "/cars.glb", "wb").write(b"glTF" + np.array([2, 28 + len(j) + len(bb), len(j)], "<u4").tobytes() + b"JSON" + j + np.array([len(bb)], "<u4").tobytes() + b"BIN\0" + bytes(bb)); json.dump(dict(spec=SPEC, flat=FLAT), open(OUT + "/cars.json", "w"), indent=1)
