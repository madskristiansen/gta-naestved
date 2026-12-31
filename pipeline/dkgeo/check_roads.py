"""Can every road be driven? Goes along the middle of every road for cars in finished blocks (.dkb) and measures what a car
would meet: a step in the ground, water, a building across the road, a deck that hangs too low, a wall, fence or hedge across.
python -m dkgeo.check_roads <folder with 32/*.dkb> <out.json> [--workers n] [--box x0 y0 x1 y1 (blocks)]"""
import argparse, collections, gzip, json, math, os, struct, zlib
from concurrent.futures import ProcessPoolExecutor
from functools import lru_cache
from pathlib import Path
import numpy as np
import shapely
from shapely.geometry import LineString, Polygon
from shapely import STRtree

BLOCK, TILE, STEP = 5000, 500, 1.0
CAR = 1.7   # what must fit below a deck
SLAB = 1.2  # how thick the game makes a deck


def parts(d):
    at = 8; n = struct.unpack("<I", d[4:8])[0]
    for _ in range(n):
        t, l = d[at:at + 4], struct.unpack("<I", d[at + 4:at + 8])[0]; yield t, d[at + 8:at + 8 + l]; at += 8 + l


@lru_cache(6)
def block(root, b):
    p = Path(root) / "32" / f"{b[0]}_{b[1]}.dkb"
    if not p.exists(): return None
    r = p.read_bytes(); n = struct.unpack("<I", r[4:8])[0]; H = json.loads(gzip.decompress(r[8:8 + n])); body = r[8 + n:]; T = {}
    for k, (o, l) in H["tiles"].items():
        D = dict(parts(zlib.decompress(body[o + 4:o + l]))); X, Y = map(int, k.split("_"))
        n, base, sc = struct.unpack("<Iff", D[b"HGD "][:12]); q = np.frombuffer(D[b"HGD "][12:], np.uint8).reshape(2, -1); u = q[0].astype(np.int64) | (q[1].astype(np.int64) << 8); e = ((u >> 1) ^ -(u & 1)).reshape(n, n); h = (np.cumsum(np.cumsum(e, 0), 1) % 65536) * sc + base
        J = lambda t: json.loads(D[t]) if t in D and len(D[t]) else []
        T[X, Y] = (h.astype(np.float32), np.frombuffer(D[b"CLS "][4:], np.uint8).reshape(n, n), J(b"BLD "), J(b"LIN "))
    o, l = H["nav"]; return T, json.loads(gzip.decompress(body[o:o + l]))


def height(T, xy):
    """Ground and class at many places; not a number where there is no tile."""
    z = np.full(len(xy), np.nan); c = np.zeros(len(xy), int); K = np.floor(xy / TILE).astype(int)
    for k in {tuple(a) for a in K}:
        if k not in T: continue
        m = (K == k).all(1); h, cl = T[k][:2]; n = len(h); g = (xy[m] - np.array(k) * TILE) * (n - 1) / TILE; i = np.minimum(g.astype(int), n - 2); f = g - i; a, b, d, e = h[i[:, 1], i[:, 0]], h[i[:, 1], i[:, 0] + 1], h[i[:, 1] + 1, i[:, 0]], h[i[:, 1] + 1, i[:, 0] + 1]
        z[m] = np.where(f[:, 0] >= f[:, 1], a + (b - a) * f[:, 0] + (e - b) * f[:, 1], a + (e - d) * f[:, 0] + (d - a) * f[:, 1]); c[m] = cl[np.rint(g[:, 1]).astype(int), np.rint(g[:, 0]).astype(int)]
    return z, c


def check(job):
    root, b = job; B = block(root, b)
    if not B: return b, 0, []
    T = {}; nav = B[1]
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            Q = block(root, (b[0] + i, b[1] + j)) if (i or j) else B
            if Q: T.update({k: v for k, v in Q[0].items() if b[0] * 10 - 2 <= k[0] < b[0] * 10 + 12 and b[1] * 10 - 2 <= k[1] < b[1] * 10 + 12})
    decks, dz, houses, hid, bars, bk = [], [], [], [], [], []
    for (X, Y), (_, _, bl, li) in T.items():
        o = np.array((X, Y)) * TILE
        for x in bl:
            r = x.get("ring")
            if r and len(r) > 2 and not x.get("open"): houses.append(Polygon(np.array(r)[:, :2] + o)); hid.append(x.get("id"))
        for x in li:
            p = np.array([q[:2] for q in x["p"]]) + o
            if len(p) < 2: continue
            if x["k"] == "bridge" and len(x["p"][0]) > 2: decks.append(LineString(p)); dz.append((p, np.array([q[2] for q in x["p"]]), x.get("w", 6)))
            elif x["k"] in ("fence", "hedge", "wall", "guard", "guard_rail"): bars.append(LineString(p)); bk.append(x["k"])
    houses = [h if h.is_valid else h.buffer(0) for h in houses]; Dt, Ht, Bt = STRtree(decks), STRtree(houses), STRtree(bars); out = []; km = 0
    for e in nav["edges"]:
        if not e["car"] or len(e["p"]) < 2 or e.get("t"): continue
        P = np.array(e["p"], float); s = np.r_[0, np.cumsum(np.hypot(*np.diff(P, axis=0).T))]
        if s[-1] < 1: continue
        d = np.linspace(0, s[-1], max(2, int(s[-1] / STEP) + 1)); xy = np.column_stack([np.interp(d, s, P[:, 0]), np.interp(d, s, P[:, 1])]); km += s[-1] / 1000; z, c = height(T, xy); L = LineString(P); on = np.zeros(len(d), bool); low = []
        if np.isnan(z).all(): continue
        bad = lambda k, i, v: out.append((k, round(float(xy[i, 0]), 1), round(float(xy[i, 1]), 1), round(float(v), 2), e["c"], e["n"], e["id"], round(float(d[i])), round(float(s[-1]))))
        for i in Dt.query(L.buffer(5)):
            p, q, w = dz[i]; g = decks[i]; t = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]; at = shapely.line_locate_point(g, shapely.points(xy)); far = shapely.distance(g, shapely.points(xy)); h = np.interp(at, t, q); mine = (far < .5) & (shapely.length(shapely.intersection(L, g.buffer(.6))) > min(g.length, L.length) * .5)
            inside = (far < w / 2 + .5) & (at > .01) & (at < t[-1] - .01)
            if mine.any(): z = np.where(mine, np.maximum(h, np.where(on, z, -99)), z); on |= mine
            else: low.append((inside, h))
        for m, h in low:
            r = h - SLAB - z; k = np.where(m & (h > z + .35) & (r < CAR))[0]
            if len(k): i = k[np.argmin(r[k])]; bad("low", i, r[i])
        q = np.diff(z); step = np.where(np.abs(q) > .45 * (d[1] - d[0]) + .05)[0]
        if len(step): i = step[np.argmax(np.abs(q[step]))]; bad("step", i, q[i])
        w = np.where((c == 11) & ~on)[0]
        if len(w) > 2: bad("water", w[len(w) // 2], len(w) * (d[1] - d[0]))
        if (~on).any():
            for i in Ht.query(L, predicate="intersects"):
                x = L.intersection(houses[i])
                if x.length > 1: m = x.interpolate(.5, normalized=True) if x.geom_type == "LineString" else x.centroid; out.append(("house", round(m.x, 1), round(m.y, 1), round(x.length, 1), e["c"], e["n"], e["id"], hid[i], round(float(s[-1]))))
            for i in Bt.query(L, predicate="crosses"):
                m = L.intersection(bars[i]).centroid; v = shapely.line_locate_point(L, m)
                if 1 < v < s[-1] - 1: out.append((bk[i], round(m.x, 1), round(m.y, 1), 0, e["c"], e["n"], e["id"], round(v), round(float(s[-1]))))
    return b, km, out


if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("root"); a.add_argument("out"); a.add_argument("--workers", type=int, default=4); a.add_argument("--box", type=int, nargs=4); a = a.parse_args()
    J = sorted(tuple(map(int, f.stem.split("_"))) for f in (Path(a.root) / "32").glob("*.dkb")); J = [b for b in J if not a.box or a.box[0] <= b[0] <= a.box[2] and a.box[1] <= b[1] <= a.box[3]]; R, km, C = [], 0, collections.Counter()
    with ProcessPoolExecutor(a.workers) as P:
        for n, (b, k, o) in enumerate(P.map(check, [(a.root, b) for b in J], chunksize=8)):
            km += k; R += o; C.update(x[0] for x in o)
            if n % 200 == 0: print(n, len(J), f"{km:.0f} km", dict(C), flush=True)
    Path(a.out).write_text(json.dumps(R, ensure_ascii=False), "utf-8"); print(f"{km:.0f} km of road,", dict(C)); print("by class", collections.Counter((x[0], x[4]) for x in R).most_common(40))
