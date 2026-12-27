"""Turns the CLA Shooting Brake glTF (RADMATTER12, CC BY-SA 4.0) into three meshes for the game: body, glass and one wheel.
Output axes give Unreal X forward, Y right, Z up; origin on the ground midway between the axles. Run: python -I cla_build.py <src dir> <out dir>"""
import json, sys, os, numpy as np
from PIL import Image, ImageDraw, ImageFont
src, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True)
g = json.load(open(src + "/scene.gltf", encoding="utf8")); B = open(src + "/scene.bin", "rb").read(); A, V, N = g["accessors"], g["bufferViews"], g["nodes"]
def acc(i):
    a = A[i]; v = V[a["bufferView"]]; t = np.dtype({5126: "<f4", 5125: "<u4", 5123: "<u2"}[a["componentType"]]); k = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[a["type"]]
    return np.ndarray((a["count"], k), t, B, v.get("byteOffset", 0) + a.get("byteOffset", 0), (v.get("byteStride", 0) or k * t.itemsize, t.itemsize)).copy()
def loc(n):
    if "matrix" in n: return np.array(n["matrix"], float).reshape(4, 4).T
    assert "rotation" not in n; M = np.diag([*n.get("scale", [1, 1, 1]), 1.]); M[:3, 3] = n.get("translation", [0, 0, 0]); return M
CX, YG, ZF, ZR = 39.62, 2.65, -37.11, -142.62; S = 2.699 / (ZF - ZR); ZM = (ZF + ZR) / 2; YW = 14.43
SLOT = {5: "Paint", 37: "Rubber", 45: "Rim", 43: "RimDark", 48: "Rim", 51: "Rim", 52: "RimDark", 55: "RimDark", 46: "Disc", 38: "Disc", 41: "Caliper", 36: "Caliper", 40: "Caliper", 21: "Chrome", 42: "Chrome", 57: "Chrome", 28: "Chrome", 63: "Chrome", 32: "LensClear", 33: "LensClear", 16: "LensClear", 23: "LensClear", 34: "LensClear", 14: "LensRed", 30: "LensRed", 17: "Glass", 18: "Glass", 29: "Glass", 25: "LensRed", 6: "Trim", 12: "Trim", 10: "Trim", 13: "Trim", 3: "Inside"}
GL = {"Glass", "LensClear", "LensRed"}; WH = {37, 38, 42, 43, 45, 46, 48, 51, 52, 53, 54, 55, 57, 59}; PLATE = range(64, 71)
M3 = {"Body": {}, "Glass": {}, "Wheel": {}}; tw = []
def add(mesh, slot, P, Nn, UV, F):
    u, inv = np.unique(F, return_inverse=True); M3[mesh].setdefault(slot, []).append((P[u], Nn[u], UV[u], inv.reshape(-1, 3)))
def walk(i, M):
    n = N[i]; M = M @ loc(n)
    if "mesh" in n and i not in PLATE:
        for p in g["meshes"][n["mesh"]]["primitives"]:
            m = p["material"]
            if p.get("mode", 4) != 4 or m == 24: continue
            P = acc(p["attributes"]["POSITION"]) @ M[:3, :3].T + M[:3, 3]; Q = acc(p["attributes"]["NORMAL"]) @ np.linalg.inv(M[:3, :3]); Q /= np.maximum(np.linalg.norm(Q, axis=1, keepdims=True), 1e-9); F = acc(p["indices"]).reshape(-1, 3).astype(int)
            X = np.c_[P[:, 2] - ZM, P[:, 1] - YG, CX - P[:, 0]] * S; Y = np.c_[Q[:, 2], Q[:, 1], -Q[:, 0]]; UV = np.zeros((len(X), 2), np.float32); c = P[F].mean(1); s = SLOT.get(m, "Black")
            r = np.hypot(c[:, 2] - ZF, c[:, 1] - YW); rr = np.hypot(c[:, 2] - ZR, c[:, 1] - YW)
            if m in WH and i >= 34 and i <= 58:
                k = (r < 12.2) & (c[:, 0] > CX)   # one wheel, the front left: the other three are copies
                if k.any(): tw.append(X[F[k]].reshape(-1, 3)); add("Wheel", s, X, Y, UV, F[k])
                k = (r >= 12.2) & (rr >= 12.2)
                if k.any(): add("Body", s, X, Y, UV, F[k])
            else: add("Glass" if s in GL else "Body", s, X, Y, UV, F)
    for c in n.get("children", []): walk(c, M)
for r in g["scenes"][0]["nodes"]: walk(r, np.eye(4))
T = np.concatenate(tw); lo, hi = T.min(0), T.max(0); W = (lo + hi) / 2; print("wheel centre", W.round(4), "size", (hi - lo).round(4))
for s in M3["Wheel"]: M3["Wheel"][s] = [(P - W, Q, U, F) for P, Q, U, F in M3["Wheel"][s]]
def plate(z, y, sgn):
    x = (z - ZM) * S; yc = (y - YG) * S; w, h = .252, .06; P = np.array([[x, yc - h, -w * sgn], [x, yc - h, w * sgn], [x, yc + h, w * sgn], [x, yc + h, -w * sgn]]); F = np.array([[0, 1, 2], [0, 2, 3]])
    if np.cross(P[1] - P[0], P[2] - P[0])[0] * sgn < 0: P = P * [1, 1, -1]
    UV = np.array([[0, 1], [1, 1], [1, 0], [0, 0]], np.float32); add("Body", "Plate", P, np.tile([sgn, 0., 0.], (4, 1)), UV, F)
pl = np.concatenate([acc(p["attributes"]["POSITION"]) for i in (64,) for p in g["meshes"][N[i]["mesh"]]["primitives"]]); PZ = []
def wm(i, M, t):
    M = M @ loc(N[i])
    if i == t: return M
    for c in N[i].get("children", []):
        r = wm(c, M, t)
        if r is not None: return r
pl = pl @ (Mp := wm(g["scenes"][0]["nodes"][0], np.eye(4), 64))[:3, :3].T + Mp[:3, 3]
for sgn in (1, -1): q = pl[(pl[:, 2] > ZM) == (sgn > 0)]; print("plate", q.min(0).round(2), q.max(0).round(2)); plate((q[:, 2].max() + .25) if sgn > 0 else (q[:, 2].min() - .25), (q[:, 1].min() + q[:, 1].max()) / 2, sgn)
im = Image.new("RGB", (1008, 240), (200, 20, 30)); d = ImageDraw.Draw(im); d.rounded_rectangle((12, 12, 995, 227), 18, fill=(245, 245, 242)); d.rectangle((12, 12, 90, 227), fill=(0, 51, 153)); f = ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 190); d.text((545, 122), "XX 00 000", font=f, fill=(15, 15, 15), anchor="mm"); d.text((51, 185), "DK", font=ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", 50), fill="white", anchor="mm"); im.save(out + "/plate.png")
bb = bytearray(); J = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [], "materials": [], "accessors": [], "bufferViews": []}; mi = {}
def put(a, t, k, tgt):
    while len(bb) % 4: bb.append(0)
    J["bufferViews"].append({"buffer": 0, "byteOffset": len(bb), "byteLength": a.nbytes, "target": tgt}); bb.extend(a.tobytes()); q = {"bufferView": len(J["bufferViews"]) - 1, "componentType": t, "count": len(a), "type": k}
    if k == "VEC3": q["min"], q["max"] = a.min(0).tolist(), a.max(0).tolist()
    J["accessors"].append(q); return len(J["accessors"]) - 1
for nm, sl in M3.items():
    pr = []; al = []
    for s, L in sorted(sl.items()):
        o = 0; Fs = []
        for P, Q, U, F in L: Fs.append(F + o); o += len(P)
        P, Q, U = (np.concatenate([l[k] for l in L]).astype("<f4") for k in range(3)); F = np.concatenate(Fs).astype("<u4").reshape(-1); al.append(P)
        if s not in mi: mi[s] = len(mi); J["materials"].append({"name": s})
        pr.append({"attributes": {"POSITION": put(P, 5126, "VEC3", 34962), "NORMAL": put(Q, 5126, "VEC3", 34962), "TEXCOORD_0": put(U, 5126, "VEC2", 34962)}, "indices": put(F, 5125, "SCALAR", 34963), "material": mi[s]}); print(nm, s, len(F) // 3)
    P = np.concatenate(al); print(nm, P.min(0).round(3), P.max(0).round(3)); J["nodes"].append({"name": "CLA_" + nm, "mesh": len(J["meshes"])}); J["scenes"][0]["nodes"].append(len(J["nodes"]) - 1); J["meshes"].append({"name": "CLA_" + nm, "primitives": pr})
while len(bb) % 4: bb.append(0)
J["buffers"] = [{"byteLength": len(bb)}]; j = json.dumps(J).encode(); j += b" " * (-len(j) % 4)
with open(out + "/cla.glb", "wb") as f: f.write(b"glTF" + np.array([2, 28 + len(j) + len(bb), len(j)], "<u4").tobytes() + b"JSON" + j + np.array([len(bb)], "<u4").tobytes() + b"BIN\0" + bytes(bb))
