"""Mends finished blocks so that every road in them can be driven, without building them again. For each road for cars the
ground along its middle is made even: up to the ends of bridges, which the builder set at the bottom of the ditch they cross,
through what the elevation model has piled up, down under decks that hang too low, up out of the water. Houses that stand
across a road are parted, fences and hedges get a gap. check_roads.py measures before and after.
All is worked out from the blocks as they were, with a margin, so that neighbours agree at the seam.
python -m dkgeo.mend <folder> <new folder> [--workers n] [--box x0 y0 x1 y1] [--signs folder with the ferries]"""
import argparse, collections, copy, gzip, json, math, os, shutil, struct, time, zlib
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path
import numpy as np
import scipy.sparse as sp
from scipy.sparse.csgraph import dijkstra
from scipy.spatial import cKDTree
import shapely
from shapely.geometry import LineString, Polygon
from shapely import STRtree
import mapbox_earcut as earcut
from .check_roads import parts, TILE, BLOCK, SLAB

BIG = ("motorway", "trunk", "primary", "secondary"); PAVED = 1
TUBE = 5.4   # the ceiling of a tunnel above its floor
GO = ("tree", "bollard", "gate", "rock", "pole", "lamp", "flagpole", "bench", "post_box", "statue")


def unplane(b, n, size): return np.frombuffer(b, np.uint8, n * size).reshape(size, n).T.copy().view(f"<u{size}").ravel()
def unzig(u): u = u.astype(np.int64); return (u >> 1) ^ -(u & 1)
def zig(d): i = d.astype("<i2"); return ((i << 1) ^ (i >> 15)).astype("<u2")


def heights(d):
    n, base, sc = struct.unpack("<Iff", d[:12]); e = unzig(unplane(d[12:], n * n, 2)).reshape(n, n); return (np.cumsum(np.cumsum(e, 0), 1) % 65536) * sc + base, sc


def packed(h, sc):
    b = float(h.min()); q = max(sc, float(h.max() - b) / 65000); u = np.pad(np.rint((h - b) / q).astype(np.int64), ((1, 0), (1, 0))); e = zig((u[1:, 1:] - u[:-1, 1:] - u[1:, :-1] + u[:-1, :-1]).ravel()); return struct.pack("<Iff", len(h), b, q) + e.view(np.uint8).reshape(-1, 2).T.tobytes()


def water(d):
    nv, nt, b = struct.unpack("<2If", d[:12])
    if not nv: return np.zeros((0, 2)), np.zeros(0)
    v = np.cumsum(unzig(unplane(d[12:], nv * 2, 2)).reshape(2, nv), 1) % 65536; z = np.cumsum(unzig(unplane(d[12 + nv * 4:], nv, 2))) % 65536
    z = b + z / 100; return (v.T / 100 - 50), np.where((z > -2.2) & (z < .6), .03, z)


@lru_cache(12)
def read(root, b):
    p = Path(root) / "32" / f"{b[0]}_{b[1]}.dkb"
    if not p.exists(): return None
    r = p.read_bytes(); n = struct.unpack("<I", r[4:8])[0]; H = json.loads(gzip.decompress(r[8:8 + n])); body = r[8 + n:]; T = {}
    for k, (o, l) in H["tiles"].items(): T[tuple(map(int, k.split("_")))] = body[o:o + l]
    return H, body, T


@lru_cache(260)
def tile(root, k):
    B = read(root, (k[0] // 10, k[1] // 10))
    if not B or k not in B[2]: return None
    P = list(parts(zlib.decompress(B[2][k][4:]))); D = dict(P); h, sc = heights(D[b"HGD "]); n = len(h); J = lambda t: json.loads(D[t]) if D.get(t) else []
    return dict(P=P, h=h, sc=sc, c=np.frombuffer(D[b"CLS "][4:], np.uint8).reshape(n, n), B=J(b"BLD "), L=J(b"LIN "), R=J(b"PRP "), w=D.get(b"WAD "))


@lru_cache(12)
def nav(root, b):
    B = read(root, b)
    if not B: return []
    o, l = B[0]["nav"]; return [e for e in json.loads(gzip.decompress(B[1][o:o + l]))["edges"] if e["car"] and len(e["p"]) > 1 and not e.get("t")]


def height(T, xy):
    z = np.full(len(xy), np.nan); c = np.zeros(len(xy), int); K = np.floor(xy / TILE).astype(int)
    for k in {tuple(a) for a in K}:
        if k not in T: continue
        m = (K == k).all(1); h, cl = T[k]["h"], T[k]["c"]; n = len(h); g = (xy[m] - np.array(k) * TILE) * (n - 1) / TILE; i = np.minimum(g.astype(int), n - 2); f = g - i; a, b, d, e = h[i[:, 1], i[:, 0]], h[i[:, 1], i[:, 0] + 1], h[i[:, 1] + 1, i[:, 0]], h[i[:, 1] + 1, i[:, 0] + 1]
        z[m] = np.where(f[:, 0] >= f[:, 1], a + (b - a) * f[:, 0] + (e - b) * f[:, 1], a + (e - d) * f[:, 0] + (d - a) * f[:, 1]); c[m] = cl[np.rint(g[:, 1]).astype(int), np.rint(g[:, 0]).astype(int)]
    return z, c


def spread(G, src, val, limit=np.inf):
    """The least of val + way over all sources, for every sample: slopes no steeper than the cost of the links."""
    n = G.shape[0]
    if not len(src): return np.full(n, np.inf)
    lo = val.min(); S = sp.csr_matrix((val - lo + 1e-3, (np.zeros(len(src), int), src)), (1, n)); A = sp.bmat([[None, S], [sp.csr_matrix((n, 1)), G]], format="csr"); d = dijkstra(A, indices=0, limit=limit)[1:]; return d + lo - 1e-3


def outline(h, o):
    """The ground plan of a house without its yards."""
    f = lambda P: P if P.is_valid else P.buffer(0)
    P = f(Polygon(np.array(h["ring"])[:, :2] + o)); H = [f(Polygon(np.array(q)[:, :2] + o)) for q in h.get("holes") or [] if len(q) > 2]; return P.difference(shapely.unary_union(H)) if H else P


def piece(h, g, o, n, **kw):
    """A house of ground plan g (one polygon) made of what is known of h; n: the number of the piece."""
    g = shapely.geometry.polygon.orient(g); R = [np.round(np.asarray(r.coords)[:-1, :2] - o, 2) for r in (g.exterior, *g.interiors)]; V = np.concatenate(R)
    e = {**h, "ring": R[0].tolist(), "holes": [r.tolist() for r in R[1:]], "cap": [V.tolist(), earcut.triangulate_float64(V, np.cumsum([len(r) for r in R]).astype(np.uint32)).tolist()], "party": [], "roof": "flat", "rects": None, "inset": None, "tower": None, "id": h["id"] if n == 0 else -(abs(int(h["id"])) * 8 + n) % 2 ** 48, **kw}
    for q in ("skirt", "top"): e.pop(q, None)
    return e


def simple(g, r=.3):
    """The polygons of g, the largest first, without slivers."""
    if r: g = g.buffer(-r, join_style="mitre").buffer(r, join_style="mitre")
    return sorted((v for v in (g.geoms if hasattr(g, "geoms") else [g]) if v.geom_type == "Polygon" and v.area >= 7), key=lambda v: -v.area)


def roofed(h, P):
    """Does the roof fit the walls? It did not where a house had been parted for a road: the old one lay across."""
    v, i = h["cap"]; v = np.array(v, float)[:, :2]; t = v[np.array(i, int).reshape(-1, 3)]; a, b = t[:, 1] - t[:, 0], t[:, 2] - t[:, 0]; return abs(np.abs(a[:, 0] * b[:, 1] - a[:, 1] * b[:, 0]).sum() / 2 - P.area) < max(2, .02 * P.area)


def tubes(T, b, out, done):
    """A tunnel for cars goes under a house: its walls reach down to the lowest ground, straight through the tube. The part above the
    tube is made a piece of its own that begins over the ceiling. Paths laid out as bridges inside the tube lose what is in there."""
    U = []
    for k, t in T.items():
        for l in t["L"]:
            if l["k"] == "tunnel" and len(l["p"]) > 1:
                p = np.array(l["p"], float); g = LineString(p[:, :2] + np.array(k) * TILE)
                if g.length > .5: U.append((g, p[:, 2], np.r_[0, np.cumsum(np.hypot(*np.diff(p[:, :2], axis=0).T))], l.get("w", 7)))
    tr = STRtree([u[0] for u in U])
    def above(u, P):   # the highest floor of the tube within P
        a = shapely.line_locate_point(u[0], shapely.points(shapely.get_coordinates(u[0].intersection(P)))); s = np.r_[a, u[2][(u[2] > a.min()) & (u[2] < a.max())]]; return float(np.interp(s, u[2], u[1]).max())
    for k, t in T.items():
        if not (b[0] * 10 <= k[0] < b[0] * 10 + 10 and b[1] * 10 <= k[1] < b[1] * 10 + 10): continue
        o = np.array(k) * TILE; NB = []; hit = False
        for h in out.get(k, {}).get("B", t["B"]):
            r = h.get("ring")
            if not r or len(r) < 3 or "zmin" not in h or h.get("open") or h.get("own"): NB.append(h); continue
            P = outline(h, o); S = []
            for q in tr.query(P, predicate="intersects"):
                u = U[q]
                if u[0].intersection(P).length < .5: continue
                up = above(u, P) + TUBE + .7
                if h["zmin"] - .6 < up - .4: S.append((u[0].buffer(u[3] / 2 + 1.3, cap_style="flat"), up))
            if not S:
                if h.get("cap") and len(h["cap"][1]) and not roofed(h, P) and (G := simple(P, 0)): NB.append(piece(h, G[0], o, 0, id=h["id"])); hit = True; done["roof"] += 1
                else: NB.append(h)
                continue
            hit = True; done["tube"] += 1; left = P; n = 0; Q = []
            for g, up in sorted(S, key=lambda v: -v[1]): Q.append((left.intersection(g), up)); left = left.difference(g)
            for g in simple(left): NB.append(piece(h, g, o, n)); n += 1
            for G, up in Q:
                top = h["z"] + h.get("eave", 3); z = max(h["z"], up)
                if top - z < 2.2: continue   # lower than the tunnel: nothing is left over it
                for g in simple(G, 0): NB.append(piece(h, g, o, n, zmin=round(up + .6, 2), z=round(z, 2), eave=round(top - z, 2), fl=max(1, min(h.get("fl", 1), int((top - z) / 2.6))))); n += 1
        if hit: out.setdefault(k, {})["B"] = NB
        NL = []; hit = False
        for l in out.get(k, {}).get("L", t["L"]):
            if l["k"] != "bridge" or l.get("w", 6) >= 3 or len(l["p"]) < 2 or len(l["p"][0]) < 3: NL.append(l); continue
            p = np.array(l["p"], float); g = LineString(p[:, :2] + o); cut = []
            if g.length < .2: NL.append(l); continue
            for q in tr.query(g, predicate="intersects"):
                f = above(U[q], g.buffer(.5)); m = shapely.line_locate_point(g, g.intersection(U[q][0]).representative_point()); z = np.interp(m, np.r_[0, np.cumsum(np.hypot(*np.diff(p[:, :2], axis=0).T))], p[:, 2])
                if f - 1.5 < z < f + TUBE + .4: cut.append(U[q][0].buffer(U[q][3] / 2 + .5, cap_style="flat"))
            if not cut: NL.append(l); continue
            hit = True; done["path"] += 1; q = LineString(np.column_stack([p[:, :2] + o, p[:, 2]])).difference(shapely.unary_union(cut))
            for v in (q.geoms if hasattr(q, "geoms") else [q]):
                if v.length > 1: c = np.array(v.coords); c[:, :2] -= o; NL.append({**{a: w for a, w in l.items() if a != "x"}, "p": np.round(c, 2).tolist()})
        if hit: out.setdefault(k, {})["L"] = NL


def work(root, b, quays, only=False):
    """Changed tiles of a block: {tile: dict(h, B, L, R)} and what was done."""
    T = {}; done = collections.Counter()
    for x in range(b[0] * 10 - 1, b[0] * 10 + 11):
        for y in range(b[1] * 10 - 1, b[1] * 10 + 11):
            if t := tile(root, (x, y)): T[x, y] = t
    if only: out = {}; tubes(T, b, out, done); return out, done
    lo_, hi_ = np.array(b) * BLOCK - TILE, np.array(b) * BLOCK + BLOCK + TILE; E = []
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            for e in nav(root, (b[0] + i, b[1] + j)):
                p = np.array(e["p"])[:, :2]
                if (p.max(0) > lo_).all() and (p.min(0) < hi_).all(): E.append((e, p))
    if not E: return {}, done
    decks = []   # [line, points, heights, width, tile, index]
    for k, t in T.items():
        for i, l in enumerate(t["L"]):
            if l["k"] == "bridge" and len(l["p"]) > 1 and len(l["p"][0]) > 2: p = np.array(l["p"], float); q = p[:, :2] + np.array(k) * TILE; math.dist(q.min(0), q.max(0)) > .1 and decks.append([LineString(q), q, p[:, 2].copy(), l.get("w", 6), k, i])
    near = [q for q in quays if (np.array(q) > lo_).all() and (np.array(q) < hi_).all()]
    for d in decks:   # a deck that ends at a quay above another road is the way to the upper car deck
        for q in near:
            for end in (0, -1):
                if math.dist(d[1][end], q) < 1.5 and sum(min(math.dist(p[0], q), math.dist(p[-1], q)) < 1.5 for _, p in E) > 1 and d[2][end] < 9:
                    s = np.r_[0, np.cumsum(np.hypot(*np.diff(d[1], axis=0).T))] / max(.1, d[0].length); s = 1 - s if end == 0 else s; d[2] += (9.6 - d[2][end]) * s; d.append(True); done["quay"] += 1
    # samples a metre apart along all roads, joined where the roads are
    X, Z0, C0, cost, A, B_, W, on, dk, da, ei, nid, deg = [], [], [], [], [], [], [], [], [], [], [], {}, collections.Counter(); base = 0; Dt = STRtree([d[0] for d in decks]); lines = []
    for n, (e, p) in enumerate(E):
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
        if s[-1] < .3: lines.append(None); continue
        d = np.linspace(0, s[-1], max(2, int(round(s[-1])) + 1)); xy = np.column_stack([np.interp(d, s, p[:, 0]), np.interp(d, s, p[:, 1])]); L = LineString(p); lines.append(L); m = .14 if e["c"].replace("_link", "") in BIG else .2; k = np.full(len(d), -1); at = np.zeros(len(d))
        for i in Dt.query(L.buffer(1)):
            g = decks[i][0]
            if L.intersection(g.buffer(.6)).length < min(g.length, L.length) * .5: continue
            P = shapely.points(xy); a = shapely.line_locate_point(g, P); mine = (shapely.distance(g, P) < .5) & (k < 0); k[mine] = i; at[mine] = a[mine]
        X.append(xy); on.append(k); da.append(at); W.append(np.full(len(d), max(2.5, e["w"]))); ei.append(np.full(len(d), n)); r = np.arange(len(d)) + base; A.append(r[:-1]); B_.append(r[1:]); cost.append(np.full(len(d) - 1, m * (d[1] - d[0])))
        for q, j in ((0, r[0]), (-1, r[-1])):
            quay = any(math.dist(p[q], w) < 1.5 for w in near); key = (round(p[q][0], 1), round(p[q][1], 1), quay and k[q] >= 0); deg[key] += 1; nid.setdefault(key, []).append(j)
        base += len(d)
    if not base: return {}, done
    X, on, da, W, ei, A, B_, cost = map(np.concatenate, (X, on, da, W, ei, A, B_, cost)); g, cl = height(T, X); ok = ~np.isnan(g); g = np.where(ok, g, 0.)
    jn = [(v[0], j) for v in nid.values() for j in v[1:]]; ja = np.array(jn, int).reshape(-1, 2); a = np.r_[A, ja[:, 0]]; c = np.r_[B_, ja[:, 1]]; w = np.r_[cost, np.full(len(ja), 1e-4)]; G = sp.csr_matrix((np.r_[w, w], (np.r_[a, c], np.r_[c, a])), (base, base)); way = np.r_[np.full(len(A), 1.), np.full(len(ja), 1e-4)]; M = sp.csr_matrix((np.r_[way, way], (np.r_[a, c], np.r_[c, a])), (base, base)); dead = {j for v in nid.values() if len(v) == 1 for j in v}
    od = on >= 0; z = g.copy()
    for i in set(on[od].tolist()): m = on == i; q = decks[i][1]; s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]; z[m] = np.interp(da[m], s, decks[i][2])
    # out of the water
    wet = np.where((cl == 11) & ~od & ok)[0]
    if len(wet):
        V = [(v + np.array(k) * TILE, h) for k, t in T.items() if t["w"] for v, h in [water(t["w"])] if len(v)]
        if V:
            q = cKDTree(np.concatenate([v for v, _ in V])); lv = np.concatenate([h for _, h in V])[q.query(X[wet])[1]]; up = np.maximum(z[wet], lv + .6); done["water"] += int((up > z[wet] + .05).sum()); z[wet] = up
    # the road at a quay lies low over the last metres
    for q in near:
        m = (np.hypot(*(X - np.array(q)).T) < 14) & ~od
        if m.any() and any(len(d) > 6 and min(math.dist(d[1][0], q), math.dist(d[1][-1], q)) < 1.5 for d in decks): z[m] = np.minimum(z[m], 2.6)
    src = np.where(ok)[0]; hi = -spread(G, src, -z[src]); gs = np.where(ok & ~od)[0]; lo = spread(G, gs, z[gs]); lo = np.where(np.isfinite(lo), lo, hi)
    nd = spread(M, np.where(od)[0], np.zeros(int(od.sum())), 40); f = np.clip((32 - nd) / 10, 0, 1); f = np.where(np.isfinite(f), f, 0); p = hi * f + (hi + lo) / 2 * (1 - f)
    p = np.where(ok & np.isfinite(p), p, g)
    # decks: raised to where the road goes on
    joint = collections.Counter((round(d[1][q][0]), round(d[1][q][1])) for d in decks for q in (0, -1)); newd = {}
    for i, d in enumerate(decks):
        m = np.where(on == i)[0]
        if not len(m) or len(d) > 6: continue
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(d[1], axis=0).T))]; c = [0., 0.]
        for q in (0, 1):
            j = m[np.argmin(np.abs(da[m] - (s[-1] if q else 0)))]
            if abs(da[j] - (s[-1] if q else 0)) < 1.5: c[q] = float(hi[j] - d[2][-1 if q else 0])
        if max(c) > .12 and max(c) < 9: newd[i] = np.round(d[2] + np.interp(s, [0, s[-1]], np.maximum(c, 0)), 2); done["deck"] += 1
    for i, h in newd.items(): decks[i][2] = h
    for i, d in enumerate(decks):
        if len(d) > 6: newd[i] = np.round(d[2], 2)
    # under what hangs too low
    cap, cv = [], []; K = cKDTree(X)
    for i, d in enumerate(decks):
        if d[2].max() < -50: continue
        c = np.array(sorted({j for q in K.query_ball_point(shapely.get_coordinates(d[0].segmentize(3)), d[3] / 2 + 3) for j in q}), int)
        if not len(c): continue
        c = c[(on[c] != i)]; P = shapely.points(X[c]); at = shapely.line_locate_point(d[0], P); s = np.r_[0, np.cumsum(np.hypot(*np.diff(d[1], axis=0).T))]; h = np.interp(at, s, d[2]); m = (shapely.distance(d[0], P) < d[3] / 2 + .8) & ~od[c] & (h > p[c] + .35) & (h - SLAB - p[c] < 2.1); c, h = c[m], h[m]
        if not len(c): continue
        own = np.where(on == i)[0]; far = spread(M, own, np.zeros(len(own)), 45) if len(own) else np.full(base, np.inf); m = ~np.isfinite(far[c]) | (far[c] > 35)
        if m.any(): cap += c[m].tolist(); cv += (h[m] - SLAB - 2.7).tolist(); done["low"] += 1
    if cap:
        top = spread(G, np.array(cap), np.array(cv)); p = np.minimum(p, np.where(od, np.inf, top))
    # the ends of a deck lie on ground that comes up to it
    for i in set(on[od].tolist()):
        m = np.where(on == i)[0]; L = decks[i][0].length; s = np.r_[0, np.cumsum(np.hypot(*np.diff(decks[i][1], axis=0).T))]; e = decks[i][1]
        for q, v in ((0, 0.), (-1, L)):
            if joint[round(e[q][0]), round(e[q][1])] < 2: j = m[np.abs(da[m] - v) < 2.6]; p[j] = np.interp(da[j], s, decks[i][2]) - .07; od[j] = False; z[j] = np.where(ok[j], g[j], 0)
    ch = np.where(~od & ok & (np.abs(p - g) > .07))[0]; done["metres"] += len(ch); out = {}
    if len(ch):
        # the last 60 m of a way down to a tunnel: a street beside or above it, made even here, must not lift the ground in its lane
        mo = np.array([np.array(l["p"][0][:2], float) + np.array(k) * TILE for k, t in T.items() for l in t["L"] if l["k"] == "portal"]).reshape(-1, 2); dn = []
        for n, (e, q) in enumerate(E if len(mo) else []):
            for v in (q[0], q[-1]):
                if not e.get("t") and np.hypot(*(mo - v).T).min() < 1.5: c = np.where(ei == n)[0]; dn += c[np.hypot(*(X[c] - v).T) < 60].tolist()
        dn = np.array(sorted(set(dn)), int); Kd = cKDTree(X[dn]) if len(dn) else None
        fl = np.where(~od)[0]; Q = cKDTree(X[fl]); chg = np.zeros(base, bool); chg[ch] = True; Kc = cKDTree(X[ch])
        for k, t in T.items():
            if not (b[0] * 10 <= k[0] < b[0] * 10 + 10 and b[1] * 10 <= k[1] < b[1] * 10 + 10): continue
            n = len(t["h"]); st = TILE / (n - 1); o = np.array(k) * TILE; c = ch[((X[ch] > o - 14) & (X[ch] < o + TILE + 14)).all(1)]
            if not len(c): continue
            I = np.arange(n) * st; gx, gy = np.meshgrid(I + o[0], I + o[1]); P = np.column_stack([gx.ravel(), gy.ravel()]); m = Kc.query(P, distance_upper_bound=16)[0] < 16; ix = np.where(m)[0]; dist, j = Q.query(P[ix]); j = fl[j]; use = chg[j] & (dist < W[j] / 2 + 5.5); ix, dist, j = ix[use], dist[use], j[use]
            if not len(ix): continue
            h = t["h"].copy().ravel(); f = np.clip((dist - W[j] / 2 - 1.2) / 4.2, 0, 1); f = f * f * (3 - 2 * f); v = p[j] * (1 - f) + h[ix] * f
            if Kd is not None: dd, jd = Kd.query(P[ix], distance_upper_bound=12); q = np.isfinite(dd); jd = dn[np.where(q, jd, 0)]; q &= dd < W[jd] / 2 + 1.8; done["way down"] += int((q & (v > np.maximum(h[ix], p[jd]) + .05)).sum()); v = np.where(q, np.minimum(v, np.maximum(h[ix], p[jd])), v)
            h[ix] = v; out.setdefault(k, {})["h"] = h.reshape(n, n)
    for i, h in newd.items():
        k, n = decks[i][4:6]
        if b[0] * 10 <= k[0] < b[0] * 10 + 10 and b[1] * 10 <= k[1] < b[1] * 10 + 10:
            L = out.setdefault(k, {}).setdefault("L", copy.deepcopy(T[k]["L"]))
            for q, v in zip(L[n]["p"], h): q[2] = float(v)
    # what stands across
    keep = [i for i, l in enumerate(lines) if l is not None]; Rt = STRtree([lines[i] for i in keep])
    for k, t in T.items():
        if not (b[0] * 10 <= k[0] < b[0] * 10 + 10 and b[1] * 10 <= k[1] < b[1] * 10 + 10): continue
        o = np.array(k) * TILE; NB = []; hit = False
        for h in t["B"]:
            r = h.get("ring")
            if not r or len(r) < 3 or h.get("open"): NB.append(h); continue
            P = outline(h, o); cut = []
            for q in Rt.query(P, predicate="intersects"):
                L = lines[keep[q]]; x = L.intersection(P)
                if x.length < 1: continue
                s = np.where(ei == keep[q])[0]; ins = s[shapely.contains_xy(P, X[s])]
                if len(ins) and (set(ins.tolist()) & dead): continue   # into a garage: that is where it goes
                cut.append(x.buffer(min(W[s[0]] / 2, 2.2) + .3, cap_style="square"))
            if not cut: NB.append(h); continue
            hit = True; done["house"] += 1; NB += [piece(h, g, o, n) for n, g in enumerate(simple(P.difference(shapely.unary_union(cut))))]
        if hit: out.setdefault(k, {})["B"] = NB
        S = out.get(k, {}).get("L", t["L"]); NL = []; hit = False
        for l in S:
            if l["k"] not in ("fence", "hedge", "wall", "guard", "guard_rail") or len(l["p"]) < 2: NL.append(l); continue
            q = LineString(np.array(l["p"])[:, :2] + o); cut = [lines[keep[v]].buffer(max(2.5, E[keep[v]][0]["w"]) / 2 + .5) for v in Rt.query(q, predicate="crosses")]
            if not cut: NL.append(l); continue
            hit = True; done["fence"] += 1; q = q.difference(shapely.unary_union(cut))
            for v in (q.geoms if hasattr(q, "geoms") else [q]):
                if v.length > .8: NL.append({**l, "p": np.round(shapely.get_coordinates(v) - o, 2).tolist()})
        if hit: out.setdefault(k, {})["L"] = NL
        R = [r for r in t["R"] if not (r["k"] in GO and K.query([r["x"] + o[0], r["y"] + o[1]])[0] < 1.3)]
        if len(R) < len(t["R"]): done["thing"] += len(t["R"]) - len(R); out.setdefault(k, {})["R"] = R
    tubes(T, b, out, done)
    return out, done


def block(job):
    root, new, b, quays, only = job; t0 = time.time()
    try:
        B = read(root, b); src = Path(root) / "32" / f"{b[0]}_{b[1]}.dkb"; dst = Path(new) / "32" / src.name; out, done = work(root, b, quays, only)
        if not out and only: return b, done, None
        if not out:
            if dst.exists(): dst.unlink()
            try: os.link(src, dst)
            except OSError: shutil.copyfile(src, dst)
            return b, done, None
        H, body, T = B; J = lambda o: json.dumps(o, ensure_ascii=False, separators=(",", ":")).encode(); nb, tab = b"", {}
        for k, raw in T.items():
            if q := out.get(k):
                P = tile(root, k)["P"]; sc = tile(root, k)["sc"]; P = [(t, packed(q["h"], sc) if t == b"HGD " and "h" in q else J(q["B"]) if t == b"BLD " and "B" in q else J(q["L"]) if t == b"LIN " and "L" in q else J(q["R"]) if t == b"PRP " and "R" in q else d) for t, d in P]; r = b"DKT1" + struct.pack("<I", len(P)) + b"".join(t + struct.pack("<I", len(d)) + d for t, d in P); raw = struct.pack("<I", len(r)) + zlib.compress(r, 9)
            tab[f"{k[0]}_{k[1]}"] = [len(nb), len(raw)]; nb += raw
        H = {**H, "tiles": tab}
        for k in ("nav", "find"): o, l = B[0][k]; H[k] = [len(nb), l]; nb += body[o:o + l]
        h = gzip.compress(J(H), 9, mtime=0); q = dst.with_suffix(".part"); q.write_bytes(b"DKB1" + struct.pack("<I", len(h)) + h + nb); q.replace(dst); return b, done, None
    except Exception:
        import traceback; return b, collections.Counter(), traceback.format_exc()[-700:]


if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("root"); a.add_argument("new"); a.add_argument("--workers", type=int, default=4); a.add_argument("--box", type=int, nargs=4); a.add_argument("--signs"); a.add_argument("--tubes", action="store_true", help="only houses over tunnels, in blocks that are mended already; writes the changed ones"); a = a.parse_args(); quays = set()
    for f in Path(a.signs).rglob("*") if a.signs else []:
        if f.is_file():
            try: J = json.loads(gzip.decompress(f.read_bytes()[8:]))
            except Exception: continue
            for c in J.get("f", []):
                if c["l"] > 100: quays.update(tuple(r[0]) for r in c["r"])
    (Path(a.new) / "32").mkdir(parents=True, exist_ok=True); J = sorted(tuple(map(int, f.stem.split("_"))) for f in (Path(a.root) / "32").glob("*.dkb")); J = [b for b in J if not a.box or a.box[0] <= b[0] <= a.box[2] and a.box[1] <= b[1] <= a.box[3]]; D = collections.Counter(); bad = 0; t0 = time.time()
    with ProcessPoolExecutor(a.workers) as P:
        for n, (b, d, err) in enumerate(P.map(block, [(a.root, a.new, b, sorted(quays), a.tubes) for b in J], chunksize=4)):
            D += d; bad += err is not None
            if err: print(b, "FAILED", err, flush=True)
            if n % 200 == 0: print(f"{time.time() - t0:.0f} s", n, len(J), dict(D), flush=True)
    print("done", len(J), "blocks,", bad, "failed,", len(quays), "quays", dict(D))
