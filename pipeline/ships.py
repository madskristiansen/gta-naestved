"""Working ships and the bridges that open for them -> data/world/regions/<region>/ships.json.gz. Swing bridges are the areas marked bridge:movable=swing in OpenStreetMap, their decks the ones in the finished tiles;
the way of a ship is found in the deep water of the tiles, from the quay nearest to its company's address, through the bridges, to the widest water it can reach. The timetable is in DkShip.cpp.
Run: .venv/Scripts/python.exe ships.py [region]"""
import sys, json, gzip, struct, zlib, heapq, math, numpy as np
from pathlib import Path
from scipy import ndimage as ndi
sys.path.insert(0, str(Path(__file__).resolve().parent)); from dkgeo import features, fetch; from dkgeo.region import Region, TO_UTM
# length, beam, draught: AIS registers; company address: OpenStreetMap; it really fetches its sand in Smaalandsfarvandet, which is outside the map
SHIPS = [dict(name="METTE PAN", home="NÆSTVED", kind="sand", l=48., b=9., d=2.6, at=(11.752139, 55.224683))]
W = Path(__file__).resolve().parent.parent / "data/world"; name = sys.argv[1] if len(sys.argv) > 1 else "sydsj"; reg = Region.load(name); ST = 4


def chunks(f):
    raw = zlib.decompress(f.read_bytes()[4:]); o = 8; C = {}
    for _ in range(struct.unpack_from("<I", raw, 4)[0]): l, = struct.unpack_from("<I", raw, o + 4); C[raw[o:o + 4]] = raw[o + 8:o + 8 + l]; o += 8 + l
    return C


def window(e, n, r):
    """Bed and water class round a place on a 4 m grid."""
    x0, y0 = int((e - r) // 500) * 500, int((n - r) // 500) * 500; k = int(2 * r // 500) + 2; Z = np.full((k * 125, k * 125), 9., "f4"); V = np.zeros(Z.shape, bool); L = []
    for i in range(k):
        for j in range(k):
            f = W / "tiles" / f"{x0 // 500 + i}_{y0 // 500 + j}.dkt"
            if not f.exists(): continue
            C = chunks(f); m, base, q = struct.unpack_from("<Iff", C[b"HGT "]); h = np.frombuffer(C[b"HGT "], "<u2", m * m, 12).reshape(m, m) * q + base; c = np.frombuffer(C[b"CLS "], np.uint8)[-m * m:].reshape(m, m) & 63
            Z[j * 125:j * 125 + 125, i * 125:i * 125 + 125] = h[:250:2, :250:2]; V[j * 125:j * 125 + 125, i * 125:i * 125 + 125] = c[:250:2, :250:2] == 11
            for q in json.loads(C.get(b"LIN ", b"[]") or b"[]"):
                if q["k"] == "bridge": L.append(dict(w=q["w"], l=q["l"], p=[(x0 + i * 500 + a[0], y0 + j * 500 + a[1], a[2]) for a in q["p"]]))
    return x0, y0, Z, V, L


F = features.parse(fetch.load_osm(reg)); swings = []
for f in F:
    if f.kind != "area" or f.t.get("bridge:movable") != "swing": continue
    c = f.g.centroid; box = np.array(f.g.minimum_rotated_rectangle.exterior.coords); e = max(((box[i + 1] - box[i]) for i in range(4)), key=lambda v: np.hypot(*v)); L = float(np.hypot(*e)); u = e / L; n = np.array([-u[1], u[0]]); C = np.array([c.x, c.y]); D = []
    for q in window(c.x, c.y, 260)[4]:   # its decks, put together again across the borders of the tiles
        P = np.array(q["p"]); s = (P[:, :2] - C) @ u; o = (P[:, :2] - C) @ n
        if abs(s).min() > L / 2 + 3 or abs(o).max() > 14 or abs((P[-1, :2] - P[0, :2]) @ u) < .9 * np.hypot(*(P[-1, :2] - P[0, :2])): continue
        k = next((d for d in D if abs(d["o"] - o.mean()) < 1 and d["w"] == q["w"]), None)
        if k is None: k = dict(w=q["w"], l=q["l"], o=float(o.mean()), s=[]); D.append(k)
        k["s"] += [(float(a), float(z)) for a, z in zip(s, P[:, 2])]
    S = [dict(w=d["w"], l=d["l"], o=round(d["o"], 2), a=round(min(d["s"])[0], 2), b=round(max(d["s"])[0], 2), za=round(min(d["s"])[1], 2), zb=round(max(d["s"])[1], 2)) for d in D]
    swings.append(dict(name=f.t.get("name", ""), e=round(c.x, 2), n=round(c.y, 2), dx=round(float(u[0]), 5), dy=round(float(u[1]), 5), len=round(L, 1), decks=S)); print(swings[-1])


def way(d, a, b, need):
    H, B = d.shape; best = {a: 0.}; pr = {}; q = [(0., a)]
    while q:
        g, u = heapq.heappop(q)
        if u == b: break
        if g > best[u]: continue
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                v = (u[0] + dy, u[1] + dx)
                if v == u or not (0 <= v[0] < H and 0 <= v[1] < B) or d[v] < need: continue
                k = g + math.hypot(dx, dy) * (1 + 60 / max(d[v], 1))
                if k < best.get(v, 1e18): best[v] = k; pr[v] = u; heapq.heappush(q, (k, v))
    P = [b]
    while P[-1] != a: P.append(pr[P[-1]])
    return P[::-1]


def smooth(P, sig=7):
    """Even steps of 5 m, corners rounded, ends kept."""
    P = np.asarray(P, float)
    for _ in range(2):
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(P, axis=0).T))]; t = np.linspace(0, s[-1], int(s[-1] / 5) + 1); P = np.c_[np.interp(t, s, P[:, 0]), np.interp(t, s, P[:, 1])]; e = P[[0, -1]].copy()
        P = np.r_[2 * e[:1] - P[sig * 4:0:-1], P, 2 * e[1:] - P[-2:-sig * 4 - 2:-1]]; P = ndi.gaussian_filter1d(P, sig, axis=0)[sig * 4:-sig * 4]; P[0], P[-1] = e
    return P


out = []
for s in SHIPS:
    ae, an = TO_UTM.transform(*s["at"]); x0, y0, Z, V, _ = window(ae, an, 4000); deep = ndi.distance_transform_edt(Z < -s["d"]) * ST; shore = ndi.distance_transform_edt(V) * ST; cell = lambda p: (int(round((p[1] - y0) / ST)), int(round((p[0] - x0) / ST))); en = lambda c: np.array([x0 + c[1] * ST, y0 + c[0] * ST], float)
    lab, k = ndi.label(deep >= 4); I = np.array(np.nonzero(deep >= 8)).T; I = I[lab[I[:, 0], I[:, 1]] == np.argmax(np.bincount(lab[lab > 0]))]; E = np.c_[x0 + I[:, 1] * ST, y0 + I[:, 0] * ST]; far = np.hypot(*(E - (ae, an)).T); near = E[far.argmin()]
    # the basin to turn in: the widest place within 200 m of the quay. The quay: the shore nearest to the company, its direction from the shoreline there
    m = np.hypot(*(E - near).T) < 200; T = E[m][np.argmax(shore[I[m][:, 0], I[m][:, 1]])]; edge = V & ~ndi.binary_erosion(V); J = np.array(np.nonzero(edge)).T; Q = np.c_[x0 + J[:, 1] * ST, y0 + J[:, 0] * ST]; q0 = Q[np.hypot(*(Q - near).T).argmin()]; Q = Q[np.hypot(*(Q - q0).T) < 32]; mid = Q.mean(0); u = np.linalg.svd(Q - mid)[2][0]; nrm = np.array([-u[1], u[0]]); nrm *= np.sign((T - mid) @ nrm)
    berth = mid + nrm * (s["b"] / 2 + 5); print(s["name"], "quay", mid.round(), "berth", berth.round(), "basin", T, "radius", shore[cell(T)])
    # where the sand is: the widest water in the same basin that lies inside the map
    inside = [reg.e0 + 300 < e < reg.e1 - 300 and reg.n0 + 300 < n < reg.n1 - 300 for e, n in E]; j = np.argmax(np.where(inside, np.minimum(deep[I[:, 0], I[:, 1]], 330) - far * .02, -1)); G = E[j]; stops = [T] + [np.array([b["e"], b["n"]]) for b in sorted(swings, key=lambda b: math.hypot(b["e"] - ae, b["n"] - an))] + [G]
    P = []
    for a, b in zip(stops, stops[1:]): P += [en(c) for c in way(deep, cell(a), cell(b), 3)][bool(P):]
    if (u @ (P[min(30, len(P) - 1)] - berth)) > 0: u = -u   # bow inwards, as it came in
    go = smooth(P); r = np.hypot(*(np.array(P) - berth).T); back = smooth([p for p, x in zip(P[::-1], r[::-1]) if x > 75 or np.hypot(*(p - T)) > 190] + [berth - u * 34, berth - u * 17, berth])
    for w, p in (("out", go), ("in", back)): print(w, len(p) * 5, "m, narrowest", min(deep[cell(c)] for c in p), "shore", min(shore[cell(c)] for c in p))
    g = lambda p, b: round(float(np.hypot(*(p - (b["e"], b["n"])).T).argmin() * np.hypot(*(p[1] - p[0]))), 1)
    out.append({**{k: s[k] for k in ("name", "home", "kind", "l", "b", "d")}, "berth": [round(float(berth[0]), 2), round(float(berth[1]), 2), round(math.degrees(math.atan2(u[1], u[0])), 2)], "out": [round(float(v), 2) for p in go for v in p], "in": [round(float(v), 2) for p in back for v in p], "gates": [[i, g(go, b), g(back, b)] for i, b in enumerate(swings)]})
o = W / "regions" / name / "ships.json.gz"
with gzip.GzipFile(o, "wb", mtime=0) as f: f.write(json.dumps(dict(ships=out, swings=swings), ensure_ascii=False).encode())
print(o.stat().st_size, "bytes", out[0]["gates"], out[0]["berth"])
if "--pic" in sys.argv:
    from PIL import Image, ImageDraw
    im = Image.fromarray(np.clip(90 + Z * 12, 0, 255).astype("u1")[::-1]).convert("RGB"); dr = ImageDraw.Draw(im); H = Z.shape[0]
    for k, c in (("out", (255, 80, 40)), ("in", (60, 220, 90))): p = np.array(out[0][k]).reshape(-1, 2); dr.line([((x - x0) / ST, H - 1 - (y - y0) / ST) for x, y in p], fill=c)
    im.save(sys.argv[sys.argv.index("--pic") + 1])
