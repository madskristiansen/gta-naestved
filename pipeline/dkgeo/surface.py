"""Heights and roofs of houses out of a surface model (what a laser saw from above) less the ground, where there are no 3D models of buildings: Denmark.
measure() gives a part like those of roofs.py, so that the rest is the same for both.
python -m dkgeo.surface <folder with blocks> <new folder> <folder that keeps what was fetched> <file with names of blocks, x_y a line> [--workers n]
The login for datafordeler.dk is read from the standard input, name and password on a line each: it is never written anywhere."""
import argparse, collections, io, math, sys, time, urllib.error, urllib.parse, urllib.request, zlib
from pathlib import Path
import numpy as np
import shapely, shapely.affinity
from . import mend as M, roofs as R

RES, WIN, MAR = .8, 1000, 60   # m: a cell, a picture, and how far it reaches over its edges
URL = "https://services.datafordeler.dk/DHMNedboer/dhm_wcs/1.0.0/WCS?service=WCS&version=1.0.0&request=GetCoverage&coverage=dhm_overflade&crs=EPSG:25832&format=GTiff"
EDGE = .6   # m from the wall that are not looked at: gutters, and the surface model is smeared there


def measure(P, S, z, x0, y1, res):
    """One house with outline P. S: surface, rows from the north, x0, y1 the north-west corner, res metres a cell; z: its floor. None when too little of it is seen"""
    a, b, c, d = P.bounds; i0, i1 = int((y1 - d) / res) - 1, int((y1 - b) / res) + 2; j0, j1 = int((a - x0) / res) - 1, int((c - x0) / res) + 2
    if i0 < 1 or j0 < 1 or i1 >= S.shape[0] - 1 or j1 >= S.shape[1] - 1: return None
    s = S[i0:i1, j0:j1]; X = x0 + (np.arange(j0, j1) + .5) * res; Y = y1 - (np.arange(i0, i1) + .5) * res; X, Y = np.meshgrid(X, Y)
    shapely.prepare(P); In = shapely.contains_xy(P, X, Y); Q = P.buffer(-EDGE); core = In & shapely.contains_xy(Q, X, Y) if not Q.is_empty else In
    if core.sum() < 12: return None
    h = s - z; D = shapely.distance(P.boundary, shapely.points(X[core], Y[core])); H = h[core]
    gy, gx = np.gradient(s, res); gx, gy = gx[core], -gy[core]; pitch = np.degrees(np.arctan(np.hypot(gx, gy))); near = pitch < 70   # steeper than that is a wall, a chimney or a tree
    if near.mean() < .5: return None
    slope = near & (pitch > 12); share = float(slope.sum() / near.sum()); p = float(np.median(pitch[slope])) if slope.any() else 0.; t = np.arctan2(-gy, -gx)   # the way the water runs
    ax = math.atan2(float(np.median(np.sin(2 * t[slope]))), float(np.median(np.cos(2 * t[slope])))) / 2 if slope.any() else 0.; off = np.abs(np.cos(t[slope] - ax)) if slope.any() else np.array([1.]); hip = bool((off < .5).mean() > .2)
    top = float(np.percentile(H[near], 97)); rim = D < EDGE + 1.2
    if share > .5:   # down along the water from every point to the wall: the roof at the wall. An outline that lies a little wrong evens out between the two sides
        i, j = (v[slope].astype(float) for v in np.nonzero(core)); c, q = np.cos(t[slope]), -np.sin(t[slope]); n = np.zeros(len(i)); on = np.ones(len(i), bool)
        for _ in range(int(25 / res)):
            i += q * on; j += c * on; u, v = np.rint(i).astype(int), np.rint(j).astype(int); on &= (u >= 0) & (v >= 0) & (u < In.shape[0]) & (v < In.shape[1]); on[on] = In[u[on], v[on]]; n += on
            if not on.any(): break
        eave = float(np.median(H[slope] - np.tan(np.radians(np.minimum(pitch[slope], 62))) * (n + .5) * res))
        if eave < 1.9 and (near & rim).any(): eave = max(eave, min(2.4, float(np.percentile(H[near & rim], 35))))
    else: eave = float(np.median(H[near]))
    return P, z, max(eave, top * .3), top, share, p, ax, hip, "", "", None


def church(h, P, o, S, x0, y1):
    """Nave and tower of a Danish church, each as high as it is"""
    t = h.get("tower"); W = None
    if t: W = shapely.affinity.rotate(shapely.box(t[0] + o[0] - t[2], t[1] + o[1] - t[2], t[0] + o[0] + t[2], t[1] + o[1] + t[2]), t[3], use_radians=True)
    q = measure(P.difference(W.buffer(1)) if W else P, S, h["z"], x0, y1, RES) if P.area > 60 else None
    if not q or q[4] < .5 or not 2 < q[2] < 30: return None
    e = {**h, "src": {**h["src"], "height": "official"}, "eave": round(q[2], 2), "pitch": round(min(66, max(20, q[5])), 1)}
    if W and (w := measure(W.buffer(.5), S, h["z"], x0, y1, RES)):
        top = w[3] - t[2] * 1.1
        if q[2] + 1 < top < 60: e["tower"] = [*t[:4], round(top, 1)]
    return e


def picture(x, y, keep, login, mask):
    """Surface of the square kilometre x, y with its margin. Kept: only what is near houses, in steps of 5 cm"""
    f = Path(keep) / f"{x}_{y}.z"; n = round((WIN + 2 * MAR) / RES)
    if f.exists(): return np.frombuffer(zlib.decompress(f.read_bytes()), np.int16).reshape(n, n).cumsum(1, dtype=np.int16).astype(np.float32) / 20
    from PIL import Image
    u = f"{URL}&bbox={x * WIN - MAR},{y * WIN - MAR},{(x + 1) * WIN + MAR},{(y + 1) * WIN + MAR}&width={n}&height={n}&" + urllib.parse.urlencode(dict(zip(("username", "password"), login)))
    for i in range(5):
        try: d = urllib.request.urlopen(urllib.request.Request(u, headers={"User-Agent": "map-builder/1.0"}), timeout=90).read(); a = np.array(Image.open(io.BytesIO(d)), np.float32); assert a.shape == (n, n); break
        except urllib.error.HTTPError as e:
            if e.code in (401, 403): raise PermissionError(f"the login is refused: {e.code}") from None   # nothing of the address in any message: it holds the password
            time.sleep(4 * 3 ** i)
        except Exception: time.sleep(4 * 3 ** i)
    else: raise OSError(f"no picture of {x}_{y}")
    a = np.where(np.isfinite(a) & (a > -50) & (a < 400) & mask(n), a, 0); q = np.rint(a * 20).astype(np.int16); f.parent.mkdir(parents=True, exist_ok=True); t = f.with_suffix(".part"); t.write_bytes(zlib.compress(np.diff(q, axis=1, prepend=np.int16(0)).astype(np.int16).tobytes(), 6)); t.replace(f); return q.astype(np.float32) / 20


def houses(T, keep, login, done):
    """T: {tile: its houses}. The same with real heights, only tiles where something changed"""
    sq = collections.defaultdict(list); out = {k: list(v) for k, v in T.items()}; hit = set()
    for k, v in T.items():
        for i, h in enumerate(v):
            if len(h.get("ring") or ()) > 2 and h["use"] != "tank" and "mesh" not in h and "own" not in h: P = M.outline(h, np.array(k) * 500); c = P.centroid; sq[int(c.x // WIN), int(c.y // WIN)].append((k, i, P))
    for (x, y), L in sq.items():
        x0, y1 = x * WIN - MAR, (y + 1) * WIN + MAR
        def mask(n):
            m = np.zeros((n, n), bool)
            for _, _, P in L:
                a, b, c, d = P.bounds; m[max(0, int((y1 - d - 5) / RES)):max(0, int((y1 - b + 5) / RES) + 1), max(0, int((a - 5 - x0) / RES)):max(0, int((c + 5 - x0) / RES) + 1)] = True
            return m
        try: S = picture(x, y, keep, login, mask)
        except OSError as e:
            if isinstance(e, PermissionError): raise
            done["no picture"] += 1; continue
        for k, i, P in L:
            h = T[k][i]; o = np.array(k) * 500; done["houses"] += 1
            if h["use"] == "church": e = church(h, P, o, S, x0, y1)
            else:
                q = measure(P, S, h["z"], x0, y1, RES)
                if q and h["use"] == "shed" and P.area < 70 and (q[3] > 5 or q[5] > 50 and q[4] > .5): q = None   # a tree over a shed
                e = R.dress(h, o, [(P.area, q)], P) if q else None
            if e: out[k][i] = e; hit.add(k); done["real"] += 1
    return {k: out[k] for k in hit}


def one(job):
    root, new, keep, n = job; b = tuple(map(int, n.split("_"))); done = collections.Counter()
    try:
        if (Path(new) / "32" / f"{n}.dkb").exists(): done["there"] += 1; return done
        out = houses({k: M.tile(root, k)["B"] for k in M.read(root, b)[2]}, keep, LOGIN, done)
        if out and not done["no picture"]: R.write(root, new, b, out); done["blocks"] += 1
    except PermissionError as e: print(n, e, flush=True); done["refused"] += 1
    except Exception as e: print("failed", n, type(e).__name__, str(e)[:120] if "http" not in str(e) else "", flush=True); done["failed"] += 1
    return done


LOGIN = None
def start(l): global LOGIN; LOGIN = l


if __name__ == "__main__":
    from multiprocessing import Pool
    a = argparse.ArgumentParser(); a.add_argument("root"); a.add_argument("new"); a.add_argument("keep"); a.add_argument("blocks"); a.add_argument("--workers", type=int, default=5); a = a.parse_args(); login = [sys.stdin.readline().rstrip("\r\n") for _ in "np"]; done = collections.Counter(); J = [(a.root, a.new, a.keep, n) for n in Path(a.blocks).read_text().split()]; print(len(J), "blocks", flush=True)
    with Pool(a.workers, start, (login,)) as P:
        for n, r in enumerate(P.imap_unordered(one, J), 1):
            done += r
            if r["refused"]: P.terminate(); raise SystemExit("stopped: the login does not work any more")
            if n % 20 == 0 or n == len(J): print(n, "of", len(J), dict(done), flush=True)
