"""Real heights and roofs from official 3D models of buildings (CityGML, level of detail 2) put into blocks that are made already.
python -m dkgeo.roofs <folder with blocks> <new folder> <folder with .gml or packed models> [--blocks x_y ...]
python -m dkgeo.roofs --list <file with one address a line> <folder for the packed models> [--workers n]
The models give the height of every wall and the slope of every roof; the outline stays the one of OpenStreetMap, so that houses go on fitting their streets.
A tower on a low building becomes two houses, each with its own height."""
import argparse, collections, gzip, json, math, struct, zlib
from pathlib import Path
from xml.etree.ElementTree import iterparse
import numpy as np
import shapely
from shapely import STRtree
from shapely.geometry import Polygon
from . import mend as M
from .buildings import roof_rects

TILE = 500
SPLIT = 5.5   # m between the heights of two parts: more than that and they are two houses


def read(f):
    """[(outline, ground, eave, top, share of sloped roof, its pitch, direction the largest slope faces, hipped)] of every part of every building"""
    out = []
    for _, e in iterparse(f):
        t = e.tag.rsplit("}", 1)[-1]
        if t not in ("Building", "BuildingPart"): continue
        if t == "Building" and any(c.tag.endswith("consistsOfBuildingPart") for c in e): e.clear(); continue
        g, r, kind = [], [], ""
        for x in e.iter():
            n = x.tag.rsplit("}", 1)[-1]
            if n == "roofType": kind = x.text or ""
            elif n in ("GroundSurface", "RoofSurface"):
                for p in x.iter():
                    if p.tag.endswith("}posList"): (g if n[0] == "G" else r).append(np.array(p.text.split(), float).reshape(-1, 3))
        e.clear()
        if not g or not r: continue
        z = min(q[:, 2].min() for q in g); F = []
        for q in r:
            c = q - q[0]; v = np.cross(c[:-1], c[1:]).sum(0) / 2; a = float(np.linalg.norm(v))
            if a > 1: F.append((a, math.degrees(math.acos(min(1, abs(v[2]) / a))), math.atan2(v[1] * np.sign(v[2] or 1), v[0] * np.sign(v[2] or 1)), float(q[:, 2].min()) - z, float(q[:, 2].max()) - z))
        if not F: continue
        F = np.array(F); s = (F[:, 1] > 9) & (F[:, 1] < 75); w = F[:, 0]; share = float(w[s].sum() / w.sum()); big = F[s][w[s].argmax()] if s.any() else None; P = shapely.union_all([Polygon(q[:, :2]).buffer(0) for q in g if len(q) > 3])
        if P.area < 4: continue
        eave = float(np.average(F[s][:, 3], weights=w[s])) if share > .5 else float(np.average((F[:, 3] + F[:, 4]) / 2, weights=w))
        out.append((P, z, eave, float(F[:, 4].max()), share, float(np.average(F[s][:, 1], weights=w[s])) if s.any() else 0., float(big[2]) if s.any() else 0., kind in ("3200", "3300", "3500")))
    return out


def keep(parts):
    """The little that is needed of a model, packed: about a hundredth of the CityGML"""
    return gzip.compress(json.dumps([[shapely.to_wkb(shapely.set_precision(q[0], .01), hex=True), *[round(float(v), 2) for v in q[1:7]], int(q[7])] for q in parts]).encode(), 6)


def load(f): return [(shapely.from_wkb(q[0]), *q[1:7], bool(q[7])) for q in json.loads(gzip.decompress(Path(f).read_bytes()))]


def fetch(job):
    """One file of a list: fetched, read, packed, thrown away"""
    import tempfile, time, urllib.request
    url, dst = job; dst = Path(dst)
    if dst.exists(): return 0
    for n in range(4):
        try:
            with tempfile.NamedTemporaryFile(dir="/dev/shm" if Path("/dev/shm").exists() else None, suffix=".gml", delete=False) as t:
                with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "map-builder/1.0"}), timeout=90) as r:
                    while b := r.read(1 << 20): t.write(b)
            try: d = keep(read(t.name))
            finally: Path(t.name).unlink()
            q = dst.with_suffix(".part"); q.write_bytes(d); q.replace(dst); return 1
        except Exception as e: err = e; time.sleep(5 * 3 ** n)
    print("failed", url, repr(err)[:120], flush=True); return -1


def dress(h, o, L, P):
    """One house (or a piece of it) gets the height and roof of the parts [(area in common, part)]"""
    a = np.array([x[0] for x in L]); m = L[int(a.argmax())][1]; eave = float(np.average([x[1][2] for x in L], weights=a)); top = float(np.average([x[1][3] for x in L], weights=a)); slope = float(np.average([x[1][4] for x in L], weights=a)); rects = None
    if eave < 1.8 and top < 2.2: return None
    if slope > .5 and not h.get("open"):
        rects = roof_rects(P)
        if rects and max(q[3] for q in rects) > (14 if h["use"] == "barn" else 9.5): rects = None
    h = {**h, "src": {**h["src"], "height": "official"}}
    if rects:
        x, y, hl, hw, ang = rects[0]
        if len(rects) == 1 and abs(math.cos(m[6] - ang)) > .8 and hl < 9.5: hl, hw, ang = hw, hl, ang + math.pi / 2; rects = [(x, y, hl, hw, ang)]   # the ridge runs across
        h["roof"] = "hip" if m[7] else "gable"; h["pitch"] = round(min(60, max(8, math.degrees(math.atan2(m[3] - m[2], max(1., hw))))), 1); h["rects"] = [[round(q[0] - o[0], 2), round(q[1] - o[1], 2), round(q[2], 2), round(q[3], 2), round(q[4], 4)] for q in rects]
        if h["rmat"] in ("felt", "concrete"): h["rmat"] = "tile_red" if h["seed"] % 10 < 6 else "tile_black"
    elif slope > .5 and h["roof"] == "skirt": h["pitch"] = h["pitch"]
    else: h["roof"] = "flat"; h["rects"] = None; eave = (eave + top) / 2 if slope > .5 else eave; h["rmat"] = h["rmat"] if h["rmat"] in ("glass", "concrete") else "felt"
    if h["roof"] != "skirt":
        h["inset"] = None; h.pop("skirt", None); h.pop("top", None)
        if "cap" not in h: h["cap"] = M.piece(h, P, o, 0)["cap"]
    h["eave"] = round(max(2., eave), 2)
    if h["use"] not in ("hall", "barn", "shed", "tank"): h["fl"] = max(1, round((h["eave"] - .2) / 3.05))
    return h


def work(root, b, parts, done):
    T = STRtree([q[0] for q in parts]); out = {}
    for k in M.read(root, b)[2]:
        t = M.tile(root, k); o = np.array(k) * TILE; N = []; hit = False
        for h in t["B"]:
            r = h.get("ring")
            if not r or len(r) < 3 or h.get("tower") or h["use"] in ("church", "tank"): N.append(h); continue
            P = M.outline(h, o); done["houses"] += 1; L = [(parts[i][0].intersection(P).area, parts[i]) for i in T.query(P, predicate="intersects")]; L = [x for x in L if x[0] > 2]
            if sum(x[0] for x in L) < .5 * P.area: N.append(h); continue
            L.sort(key=lambda x: x[1][2]); G = [[L[0]]]
            for x in L[1:]: G.append([x]) if x[1][2] - G[-1][-1][1][2] > SPLIT else G[-1].append(x)
            G = [g for g in G if sum(x[0] for x in g) > 45]; new = []
            if len(G) > 1 and not h.get("open"):
                rest = P
                for n, g in enumerate(reversed(G)):   # the tall ones take their ground, the lowest gets what is left
                    A = shapely.union_all([x[1][0].buffer(.05, join_style="mitre") for x in g]); q = rest if n == len(G) - 1 else rest.intersection(A); rest = rest.difference(A.buffer(.02))
                    for s in M.simple(q):
                        if s.area > 25 and (e := dress(M.piece(h, s, o, len(new)), o, g, s)): new.append(e)
                done["split"] += len(new) > 1
            elif e := dress(h, o, L, P): new = [e]
            if new: hit = True; done["real"] += 1; N += new
            else: N.append(h)
        if hit: out[k] = N
    return out


def write(root, new, b, out):
    H, body, T = M.read(root, b); J = lambda o: json.dumps(o, ensure_ascii=False, separators=(",", ":")).encode(); nb, tab = b"", {}
    for k, raw in T.items():
        if k in out: P = [(t, J(out[k]) if t == b"BLD " else d) for t, d in M.tile(root, k)["P"]]; r = b"DKT1" + struct.pack("<I", len(P)) + b"".join(t + struct.pack("<I", len(d)) + d for t, d in P); raw = struct.pack("<I", len(r)) + zlib.compress(r, 9)
        tab[f"{k[0]}_{k[1]}"] = [len(nb), len(raw)]; nb += raw
    H = {**H, "tiles": tab}
    for k in ("nav", "find"): o, l = M.read(root, b)[0][k]; H[k] = [len(nb), l]; nb += body[o:o + l]
    h = gzip.compress(J(H), 9, mtime=0); dst = Path(new) / "32" / f"{b[0]}_{b[1]}.dkb"; dst.parent.mkdir(parents=True, exist_ok=True); q = dst.with_suffix(".part"); q.write_bytes(b"DKB1" + struct.pack("<I", len(h)) + h + nb); q.replace(dst)


if __name__ == "__main__":
    a = argparse.ArgumentParser(); a.add_argument("root"); a.add_argument("new"); a.add_argument("gml", nargs="?"); a.add_argument("--blocks", nargs="*"); a.add_argument("--list", action="store_true"); a.add_argument("--workers", type=int, default=4); a = a.parse_args(); done = collections.Counter()
    if a.list:
        from multiprocessing import Pool
        Path(a.new).mkdir(parents=True, exist_ok=True); J = [(u, f"{a.new}/{u.rsplit('/', 1)[-1].rsplit('.', 1)[0]}.gz") for u in Path(a.root).read_text().split()]
        with Pool(a.workers) as P:
            for n, r in enumerate(P.imap_unordered(fetch, J), 1):
                done[r] += 1
                if n % 200 == 0 or n == len(J): print(n, "of", len(J), dict(done), flush=True)
        raise SystemExit
    parts = [q for f in sorted(Path(a.gml).iterdir()) if f.suffix in (".gml", ".gz") for q in (read(f) if f.suffix == ".gml" else load(f))]; print(len(parts), "parts in the models")
    for n in a.blocks or [f.stem for f in (Path(a.root) / "32").glob("*.dkb")]:
        b = tuple(map(int, n.split("_"))); out = work(a.root, b, parts, done); write(a.root, a.new, b, out); print(n, dict(done), flush=True)
