"""Real heights and roofs from official 3D models of buildings (CityGML, level of detail 2) put into blocks that are made already.
python -m dkgeo.roofs <folder with blocks> <new folder> <folder with .gml or packed models> [--blocks x_y ...]
python -m dkgeo.roofs --list <file with one address a line> <folder for the packed models> [--workers n] [--zone 33: what the models are measured in]
python -m dkgeo.roofs --land <folder with blocks> <new folder> <folder with packed models> [--workers n]: every block the models touch; only those that change are written
The models give the height of every wall and the slope of every roof; the outline stays the one of OpenStreetMap, so that houses go on fitting their streets.
A tower on a low building becomes two houses, each with its own height."""
import argparse, collections, gzip, io, json, math, struct, zipfile, zlib
from pathlib import Path
from xml.etree.ElementTree import iterparse
import numpy as np
import shapely
from shapely import STRtree
from shapely.geometry import Polygon
from . import mend as M
from .buildings import roof_rects

TILE = 500
BLOCK = 5000
SPLIT = 5.5   # m between the heights of two parts: more than that and they are two houses


SHAPE = {"3012", "3031", "3038", "3041", "3042", "3043", "3045", "3046", "3047", "3048"}   # town hall, palace, castle, church, synagogue, chapel, house of God, mosque, temple, monastery: kept with every face


def read(f):
    """[(outline, ground, eave, top, share of sloped roof, its pitch, direction the largest slope faces, hipped, kind of house, kind of roof, faces or None)] of every part of every building.
    faces: [is it roof, [ring of x, y, height over ground]], for houses in SHAPE, for towers, domes and what is higher than 45 m"""
    out = []; T = lambda x: x.tag.rsplit("}", 1)[-1]
    for _, e in iterparse(f):
        if T(e) != "Building": continue
        S = [x for x in e.iter() if T(x) == "BuildingPart"] or [e]; fn = next((x.text or "" for x in e if T(x) == "function"), "").rsplit("_", 1)[-1]
        for p in S:
            if q := part(p, fn): out.append(q)
        e.clear()
    return out


def part(e, fn):
    g, r, W, kind = [], [], [], ""; T = lambda x: x.tag.rsplit("}", 1)[-1]
    for x in e.iter():
        n = T(x)
        if n == "roofType": kind = x.text or ""
        elif n in ("GroundSurface", "RoofSurface", "WallSurface"):
            for y in x.iter():
                if T(y) == "Polygon" and (R := [np.array(p.text.split(), float).reshape(-1, 3) for p in y.iter() if T(p) == "posList" and p.text]): (g if n[0] == "G" else r if n[0] == "R" else W).append(R)
    if not g or not r: return None
    z = min(q[0][:, 2].min() for q in g); F = []
    for q, *_ in r:
        c = q - q[0]; v = np.cross(c[:-1], c[1:]).sum(0) / 2; a = float(np.linalg.norm(v))
        if a > 1: F.append((a, math.degrees(math.acos(min(1, abs(v[2]) / a))), math.atan2(v[1] * np.sign(v[2] or 1), v[0] * np.sign(v[2] or 1)), float(q[:, 2].min()) - z, float(q[:, 2].max()) - z))
    if not F: return None
    F = np.array(F); s = (F[:, 1] > 9) & (F[:, 1] < 75); w = F[:, 0]; share = float(w[s].sum() / w.sum()); big = F[s][w[s].argmax()] if s.any() else None; P = shapely.union_all([Polygon(q[0][:, :2], [h[:, :2] for h in q[1:] if len(h) > 3]).buffer(0) for q in g if len(q[0]) > 3])
    if P.area < 4: return None
    eave = float(np.average(F[s][:, 3], weights=w[s])) if share > .5 else float(np.average((F[:, 3] + F[:, 4]) / 2, weights=w)); top = float(F[:, 4].max()); faces = None
    if fn in SHAPE or kind in ("3600", "3700", "4000") or top > 45: faces = [[k, [h - (0, 0, z) for h in q]] for k, A in ((0, W), (1, r)) for q in A]
    return P, z, eave, top, share, float(np.average(F[s][:, 1], weights=w[s])) if s.any() else 0., float(big[2]) if s.any() else 0., kind in ("3200", "3300", "3500"), fn, kind, faces


def keep(parts):
    """The little that is needed of a model, packed: about a hundredth of the CityGML. Faces in whole centimetres from the corner of the outline"""
    def faces(q): o = np.array([*np.floor(q[0].bounds[:2]), 0]); return q[10] and [[k, [np.round((h[:-1] - o) * 100).astype(int).ravel().tolist() for h in R]] for k, R in q[10]]
    return gzip.compress(json.dumps([[shapely.to_wkb(shapely.set_precision(q[0], .01), hex=True), *[round(float(v), 2) for v in q[1:7]], int(q[7]), q[8], q[9], faces(q)] for q in parts], separators=(",", ":")).encode(), 6)


def load(f):
    out = []
    for q in json.loads(gzip.decompress(Path(f).read_bytes())):
        P = shapely.from_wkb(q[0]); q = [*q, "", "", None][:11]; o = np.array([*np.floor(P.bounds[:2]), 0])   # the first packs had no faces
        out.append((P, *q[1:7], bool(q[7]), q[8], q[9], q[10] and [[k, [np.array(h).reshape(-1, 3) / 100 + o for h in R]] for k, R in q[10]]))
    return out


def turn(parts, zone):
    """Parts measured in another zone of UTM, in ours (32)"""
    if zone == 32: return parts
    from pyproj import Transformer
    T = Transformer.from_crs(25800 + zone, 25832, always_xy=True); out = []
    for q in parts:
        c = q[0].centroid; x, y = T.transform([c.x, c.x + 50], [c.y, c.y]); d = math.atan2(y[1] - y[0], x[1] - x[0])
        out.append((shapely.transform(q[0], lambda a: np.column_stack(T.transform(a[:, 0], a[:, 1]))), *q[1:6], q[6] + d, *q[7:10], q[10] and [[k, [np.column_stack((*T.transform(h[:, 0], h[:, 1]), h[:, 2])) for h in R]] for k, R in q[10]]))
    return out


def bounds(f):
    try: P = load(f); return Path(f).name, [round(float(v)) for v in shapely.total_bounds([q[0] for q in P])] if P else None
    except Exception as e: print("cannot read", f, repr(e)[:80], flush=True); return Path(f).name, None


def index(d, pool):
    """Which blocks each packed model touches: {block: [file]}. What is known from last time is kept in index.json beside the models"""
    d = Path(d); c = d / "index.json"; I = json.loads(c.read_text()) if c.exists() else {}; F = [f for f in sorted(d.glob("*.gz")) if f.name not in I]; I.update(pool.imap_unordered(bounds, map(str, F), 50)); c.write_text(json.dumps(I)); out = collections.defaultdict(list)
    for n, q in I.items():
        if q:
            for x in range(q[0] // BLOCK, q[2] // BLOCK + 1):
                for y in range(q[1] // BLOCK, q[3] // BLOCK + 1): out[x, y].append(str(d / n))
    return out


def one(job):
    root, new, b, F = job; done = collections.Counter()
    try:
        out = work(root, b, [q for f in F for q in load(f)], done)
        if out: write(root, new, b, out); done["blocks"] += 1
    except Exception as e: print("failed", b, repr(e)[:160], flush=True); done["failed"] += 1
    return done


def fetch(job):
    """One file of a list: fetched, read, packed, thrown away"""
    import tempfile, time, urllib.request
    url, dst, zone = job; dst = Path(dst)
    if dst.exists(): return 0
    for n in range(4):
        try:
            with tempfile.NamedTemporaryFile(dir="/dev/shm" if Path("/dev/shm").exists() else None, suffix=".gml", delete=False) as t:
                with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "map-builder/1.0"}), timeout=90) as r:
                    while b := r.read(1 << 20): t.write(b)
            try:
                if zipfile.is_zipfile(t.name):
                    with zipfile.ZipFile(t.name) as Z: q = [v for i in Z.infolist() if i.filename.lower().endswith((".gml", ".xml")) and i.file_size < 2 << 30 for v in read(io.BytesIO(Z.read(i)))]
                else: q = read(t.name)
                d = keep(turn(q, zone))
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


def shape(h, o, L):
    """A church or a castle as it really is: every face of its models, in triangles, with windows where a wall has room for them. Heights from the floor of the house.
    mesh: [corners, triangles of the walls, triangles of the roofs, windows [x, y, height, direction of the wall, width, height]]"""
    V, I, N, W = [], ([], []), {}, []; z0 = min(q[1] for q in L)
    def at(p):
        k = tuple(int(round(v * 100)) for v in p)
        if k not in N: N[k] = len(V); V.append([v / 100 for v in k])
        return N[k]
    for q in L:
        for roof, R in q[10]:
            R = [np.asarray(h) - (o[0], o[1], z0 - q[1]) for h in R if len(h) > 2]
            if not R: continue
            c = R[0]; c0 = c - c[0]; n = np.cross(c0, np.roll(c0, -1, 0)).sum(0); l = np.linalg.norm(n)
            if l < .1: continue
            n /= l; ax = int(np.abs(n).argmax()); U = [i for i in range(3) if i != ax]; A = np.concatenate(R); t = M.earcut.triangulate_float64(A[:, U].copy(), np.cumsum([len(h) for h in R]).astype(np.uint32)).reshape(-1, 3)
            for i, j, k in t:
                if np.dot(np.cross(A[j] - A[i], A[k] - A[i]), n) < 0: j, k = k, j
                i, j, k = at(A[i]), at(A[j]), at(A[k])
                if len({i, j, k}) == 3: I[roof].extend((i, j, k))
            if roof or abs(n[2]) > .05: continue
            d = np.array([-n[1], n[0]]); u = c[:, :2] @ d; lo, hi, top, low = u.min(), u.max(), c[:, 2].max(), c[:, 2].min(); w = hi - lo; k = max(1, int(w / 5)) if w > 2.6 else 0
            if not k or top - low < 3: continue
            G = Polygon(np.column_stack((u, c[:, 2]))).buffer(0); b = min(1.5, w / k * .32); tall = top - low; rows = [(low + tall * .28, min(tall * .46, 11))] if tall < 26 else [(low + 7 + 11 * r, 6.) for r in range(int((tall - 9) / 11))]
            for y, H in rows:
                for m in range(k):
                    x = lo + (m + .5) * w / k
                    if G.contains(shapely.box(x - b / 2 - .35, y - .3, x + b / 2 + .35, y + H + .4)): p = d * x + n[:2] * float(c[0, :2] @ n[:2]); W.append([round(float(p[0]), 2), round(float(p[1]), 2), round(float(y), 2), round(math.atan2(d[1], d[0]), 3), round(float(b), 2), round(float(H), 2)])
    return {**h, "src": {**h["src"], "height": "official"}, "mesh": [[round(v, 2) for p in V for v in p], *I, W]} if I[1] else h


def work(root, b, parts, done):
    T = STRtree([q[0] for q in parts]); out = {}
    for k in M.read(root, b)[2]:
        t = M.tile(root, k); o = np.array(k) * TILE; N = []; hit = False
        for h in t["B"]:
            if h.get("ring") and len(h["ring"]) > 2 and h["use"] not in ("shed", "tank", "barn", "hall"):
                P = M.outline(h, o); L = [parts[i] for i in T.query(P, predicate="intersects") if parts[i][10] and parts[i][8] in SHAPE and parts[i][0].intersection(P).area > .5 * parts[i][0].area]
                if L and sum(q[0].area for q in L) > .5 * P.area and (e := shape(h, o, L)) is not h: N.append(e); hit = True; done["shape"] += 1; continue
            r = h.get("ring")
            if not r or len(r) < 3 or h.get("tower") or h["use"] in ("church", "tank"): N.append(h); continue
            P = M.outline(h, o); done["houses"] += 1; L = [(parts[i][0].intersection(P).area, parts[i]) for i in T.query(P, predicate="intersects")]; L = [x for x in L if x[0] > 2]
            if not L or sum(x[0] for x in L) < .5 * P.area: N.append(h); continue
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
    if S := [(M.outline(h, np.array(k) * TILE).buffer(.5), np.array(k) * TILE) for k, N in out.items() for h in N if "mesh" in h]:   # towers and annexes drawn as houses of their own in OpenStreetMap, perhaps in the next tile, are in the shape already
        Q = STRtree([A for A, _ in S]); G = lambda h, o: "mesh" not in h and len(h.get("ring") or ()) > 2 and any(S[i][0].intersection(P).area > .7 * P.area or P.area < 30 and h["eave"] > 12 for P in [M.outline(h, o)] for i in Q.query(P.buffer(1), predicate="intersects"))
        for k in M.read(root, b)[2]:
            o = np.array(k) * TILE
            if not len(Q.query(shapely.box(*o - 5, *o + TILE + 5), predicate="intersects")): continue
            N = out.get(k) or M.tile(root, k)["B"]; V = [h for h in N if not G(h, o)]
            if len(V) < len(N): out[k] = V; done["inside"] += len(N) - len(V)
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
    a = argparse.ArgumentParser(); a.add_argument("root"); a.add_argument("new"); a.add_argument("gml", nargs="?"); a.add_argument("--blocks", nargs="*"); a.add_argument("--list", action="store_true"); a.add_argument("--land", action="store_true"); a.add_argument("--zone", type=int, default=32); a.add_argument("--workers", type=int, default=4); a = a.parse_args(); done = collections.Counter()
    if a.list:
        from multiprocessing import Pool
        Path(a.new).mkdir(parents=True, exist_ok=True); J = [(u, f"{a.new}/{u.rsplit('/', 1)[-1].rsplit('.', 1)[0]}.gz", a.zone) for u in Path(a.root).read_text().split()]
        with Pool(a.workers) as P:
            for n, r in enumerate(P.imap_unordered(fetch, J), 1):
                done[r] += 1
                if n % 200 == 0 or n == len(J): print(n, "of", len(J), dict(done), flush=True)
        raise SystemExit
    if a.land:
        from multiprocessing import Pool
        with Pool(a.workers) as P:
            J = [(a.root, a.new, b, F) for b, F in sorted(index(a.gml, P).items()) if (Path(a.root) / "32" / f"{b[0]}_{b[1]}.dkb").exists()]; print(len(J), "blocks", flush=True)
            for n, r in enumerate(P.imap_unordered(one, J), 1):
                done += r
                if n % 50 == 0 or n == len(J): print(n, "of", len(J), dict(done), flush=True)
        raise SystemExit
    parts = [q for f in sorted(Path(a.gml).iterdir()) if f.suffix in (".gml", ".gz") for q in (read(f) if f.suffix == ".gml" else load(f))]; print(len(parts), "parts in the models")
    for n in a.blocks or [f.stem for f in (Path(a.root) / "32").glob("*.dkb")]:
        b = tuple(map(int, n.split("_"))); out = work(a.root, b, parts, done); write(a.root, a.new, b, out); print(n, dict(done), flush=True)
