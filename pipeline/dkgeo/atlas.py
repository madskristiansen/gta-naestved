"""The world map in pieces the game can fetch while one drives.

    python -m dkgeo.atlas <plan> [--workers 3] [--only cells|index]

A plan (pipeline/atlas/<name>.json) names a country file from Geofabrik (data/cache/pbf/<pbf>.osm.pbf) and the roads to follow:
  "refs": ["E20"]                 every motorway and trunk road with one of these numbers
  "routes": [[[lat, lon], ...]]   the quickest way on main roads through these places
  "places": [[lat, lon, km]]      a town and what lies around it
Within "full" metres of them everything is made as in the first map; out to "far" metres, as far as one can see, the ground is
coarser and small things are left out. The unit is the block: 5 x 5 km, one file with tiles, roads, addresses and town names. A
road belongs to the block of its middle, junctions carry their OSM numbers, so that blocks fit together in any order. Blocks are
made in cells of 10 x 10 km with a margin around, several at a time, and only those that are not there yet.
"""
import argparse, gzip, hashlib, heapq, json, math, pickle, queue, shutil, struct, time, zlib
from collections import defaultdict
from multiprocessing import Pool, get_context
import numpy as np, shapely
from scipy import ndimage as ndi
from shapely import STRtree
from shapely.geometry import LineString, Point, box
from . import build as B, fetch, region as RG, roads as R, raster as T
from . import cases as CA
from .region import DATA, ROOT, TILE, Region, TO_LL, TO_UTM

BLOCK, CELL, MARGIN = 5000, 10000, 500
DONE = "2+median"   # what a finished square is marked with (land.py): changed when some of its cells are to be made again, see twin in make()
RULES = 2   # one higher when the ground or the roads are made in another way: then every cell is made again
OUT, PBF, WORK = DATA / "atlas", fetch.CACHE / "pbf", fetch.CACHE / "atlas"
MAIN = {f"{c}{l}" for c in ("motorway", "trunk", "primary", "secondary") for l in ("", "_link")}
TOWN = {"city": 3200, "town": 2600, "village": 1100, "hamlet": 450}   # how far a name is taken to reach, as in sites.py
HOME = (32, 670500, 6119000, 694500, 6131000)   # comes with the game


MOST = 400000   # main roads the game holds at a time
COUNTRY = "dk"   # whose ways of building apply, from the plan


def say(*a): print(time.strftime("%H:%M:%S"), *a, flush=True)


# ------------------------------------------------------------------ the country file
def files(name, kinds, *keys):
    import osmium
    f = osmium.FileProcessor(str(PBF / f"{name}.osm.pbf")).with_locations().with_filter(osmium.filter.EntityFilter(kinds))
    return f.with_filter(osmium.filter.KeyFilter(*keys)) if keys else f


def coords(w): return np.array([(n.lon, n.lat) for n in w.nodes if n.location.valid()])


def scan(name):
    """Once per country: main roads, long bridges, coast, and which nodes are junctions."""
    import osmium
    p = WORK / f"{name}.scan.pkl"
    if p.exists(): return pickle.loads(p.read_bytes())
    main, bridge, coast, use = [], [], [], []
    for w in files(name, osmium.osm.WAY, "highway", "natural", "railway"):
        t = w.tags; h = t.get("highway")
        if t.get("natural") == "coastline": coast.append(coords(w)); continue
        if h not in R.CLASSES and t.get("railway") != "rail": continue
        ids = np.fromiter((n.ref for n in w.nodes), np.int64, len(w.nodes))
        if h in R.CLASSES: use.append(ids)
        br = t.get("bridge") not in (None, "no")
        if h in MAIN or br:
            r = (w.id, dict(t), ids, coords(w))
            if h in MAIN: main.append(r)
            if br: bridge.append(r)
    sail = []   # the room ships have under bridges, from the sea chart
    for o in osmium.FileProcessor(str(PBF / f"{name}.osm.pbf"), osmium.osm.NODE).with_filter(osmium.filter.KeyFilter("seamark:bridge:clearance_height", "seamark:bridge:clearance_height_fixed")):
        t = o.tags; h = R.num(t.get("seamark:bridge:clearance_height") or t.get("seamark:bridge:clearance_height_fixed"))
        if h and h < 120: sail.append((o.location.lon, o.location.lat, h, R.num(t.get("seamark:bridge:clearance_width")) or 200))
    hold = [(dict(w.tags), coords(w)) for w in files(name, osmium.osm.WAY, "bridge:support", "bridge:structure") if len(w.nodes) > 3]   # pylons, piers and the outlines of large bridges
    town = [(o.tags["name"], o.location.lon, o.location.lat, o.tags["place"]) for o in osmium.FileProcessor(str(PBF / f"{name}.osm.pbf"), osmium.osm.NODE).with_filter(osmium.filter.KeyFilter("place")) if o.tags["place"] in TOWN and "name" in o.tags]
    n, c = np.unique(np.concatenate(use or [np.zeros(0, np.int64)]), return_counts=True); d = dict(main=main, bridge=bridge, coast=coast, sail=sail, town=town, hold=hold, shared=n[c > 1])
    WORK.mkdir(parents=True, exist_ok=True); p.write_bytes(pickle.dumps(d, 5)); say(name, len(main), "main roads,", len(bridge), "bridges,", len(coast), "coast lines,", len(d["shared"]), "junctions"); return d


def en(ll): return np.column_stack(TO_UTM.transform(ll[:, 0], ll[:, 1]))


# ------------------------------------------------------------------ which tiles
def quickest(main, via):
    """Way ids of the quickest route through places given as [lat, lon]."""
    out = defaultdict(list); at = {}
    for i, (id, t, n, ll) in enumerate(main):
        if len(n) != len(ll) or len(n) < 2: continue
        k = np.cos(np.radians(ll[0, 1])) * 111320; d = np.hypot(np.diff(ll[:, 0]) * k, np.diff(ll[:, 1]) * 110574)
        v = (R.num(t.get("maxspeed")) or R.CLASSES[t["highway"]][1]) / 3.6; one = t.get("oneway") == "yes" or t["highway"].startswith("motorway") or t.get("junction") == "roundabout"
        for a, b, s in zip(n[:-1].tolist(), n[1:].tolist(), (d / v).tolist()):
            out[a].append((b, s, i))
            if not one: out[b].append((a, s, i))
        for q, c in zip((n[0], n[-1]), (ll[0], ll[-1])): at[int(q)] = c
    both = defaultdict(list); big = set(); seen = set()   # the largest piece that hangs together: town centres have stumps of their own
    for q, L in out.items():
        for m, *_ in L: both[q].append(m); both[m].append(q)
    for q in list(both):
        if q in seen: continue
        S = {q}; st = [q]
        while st:
            for m in both[st.pop()]:
                if m not in S: S.add(m); st.append(m)
        seen |= S; big = max(big, S, key=len)
    at = {q: c for q, c in at.items() if q in big}
    K = np.array(list(at)); C = np.array([at[k] for k in at]); use = set()
    near = lambda p: K[np.argsort(np.hypot((C[:, 0] - p[1]) * math.cos(math.radians(p[0])), C[:, 1] - p[0]))[:12]].tolist()
    for a, b in zip(via, via[1:]):
        goal = set(near(b)); best = {n: 0. for n in near(a)}; prev = {}; H = [(0., n) for n in best]; done = set(); end = None
        while H:
            c, n = heapq.heappop(H)
            if n in done: continue
            done.add(n)
            if n in goal: end = n; break
            for m, s, i in out[n]:
                if c + s < best.get(m, 1e18): best[m] = c + s; prev[m] = (n, i); heapq.heappush(H, (c + s, m))
        if end is None: raise SystemExit(f"no road from {a} to {b}")
        say(f"route {a} - {b}: {best[end] / 60:.0f} minutes")
        while end in prev: end, i = prev[end]; use.add(i)
    return use


def land(id):
    return COUNTRY.get(id) if isinstance(COUNTRY, dict) else COUNTRY


def lands(name, frm):
    """In which country each bridge and tunnel of a plan through many lies: {"hessen": "de", ...} -> {way: "de"}. On a border the first has it."""
    f = WORK / f"{name}.lands.pkl"; sig = json.dumps(frm)
    if not f.exists() or pickle.loads(f.read_bytes())[0] != sig:
        o = {}
        for n, c in frm.items():
            S = scan(n)
            for id, t, *_ in S["main"] + S["bridge"]:
                if t.get("bridge", "no") != "no" or t.get("tunnel", "no") != "no": o.setdefault(id, c)
        f.write_bytes(pickle.dumps((sig, o), 5))
    return pickle.loads(f.read_bytes())[1]


def tiles(plan, main):
    """What a plan needs. Cells it shares with other plans ("also") are made with what those need too, since a cell replaces the one that was there."""
    full, far = choose(plan, main); C = lambda k: (k[0] * TILE // CELL, k[1] * TILE // CELL); mine = {C(k) for k in far}
    for n in plan.get("also", []):
        f = WORK / f"{n}.tiles.pkl"; q = json.loads((ROOT / "pipeline/atlas" / f"{n}.json").read_text("utf-8")); sig = json.dumps(q, sort_keys=True)
        if not f.exists() or pickle.loads(f.read_bytes())[0] != sig: f.write_bytes(pickle.dumps((sig, *tiles(q, scan(q["pbf"])["main"])), 5))
        _, a, b = pickle.loads(f.read_bytes()); a = {k for k in a if C(k) in mine}; b = {k for k in b if C(k) in mine}; say(len({C(k) for k in b}), "cells shared with", n); full |= a; far |= b
    return full, far


def lived(name):
    """The tiles of a country that have a road or a path in them: its land, without having to know its borders."""
    import osmium
    p = WORK / f"{name}.lived.pkl"
    if p.exists(): return pickle.loads(p.read_bytes())
    S, buf = set(), []
    def flush():
        if buf: a = np.unique(np.floor(en(np.concatenate(buf)) / TILE).astype(int), axis=0); S.update(map(tuple, a.tolist())); buf.clear()
    for i, w in enumerate(files(name, osmium.osm.WAY, "highway")):
        if len(g := coords(w)): buf.append(g)
        if i % 50000 == 49999: flush()
    flush(); WORK.mkdir(parents=True, exist_ok=True); p.write_bytes(pickle.dumps(S, 5)); say(name, len(S), "tiles with a road or path"); return S


def around(S, n):
    """A set of tiles and all within n of them."""
    a = np.array(sorted(S)); o = a.min(0) - n - 1; m = np.zeros(a.max(0) - o + n + 2, bool); m[tuple((a - o).T)] = True; return set(map(tuple, (np.argwhere(ndi.binary_dilation(m, np.ones((3, 3), bool), iterations=n)) + o).tolist()))


def choose(plan, main):
    """Tiles in full and tiles to be seen from them."""
    want = {r.replace(" ", "") for r in plan.get("refs", [])}; pick = set()
    for i, (id, t, n, ll) in enumerate(main):
        if t["highway"].split("_")[0] in ("motorway", "trunk") and want & {x.strip().replace(" ", "") for k in ("ref", "int_ref") for x in t.get(k, "").split(";")}: pick.add(i)
    for via in plan.get("routes", []): pick |= quickest(main, via)
    P = [np.array(LineString(en(main[i][3])).segmentize(120).coords) for i in pick if len(main[i][3]) > 1]; near = [(np.concatenate(P), 0)] if P else []
    for la, lo, km in plan.get("places", []): near.append((en(np.array([[lo, la]])), km * 1000))
    sets = []
    for reach in (plan.get("full", 750), plan.get("far", 4500)):
        S = set()
        for pts, more in near:
            r = reach + more; k = int(r // TILE) + 1; q = np.unique(np.floor(pts / 125).astype(int), axis=0) * 125. + 62
            for x, y in q:
                tx, ty = int(x // TILE), int(y // TILE); a = np.arange(-k, k + 1); X, Y = np.meshgrid((tx + a) * TILE, (ty + a) * TILE)
                d = np.hypot(np.maximum(0, np.maximum(X - x, x - X - TILE)), np.maximum(0, np.maximum(Y - y, y - Y - TILE))) < r
                S.update(zip((X[d] // TILE).tolist(), (Y[d] // TILE).tolist()))
        for n in plan.get("areas", []): S |= around(lived(n), max(1, round(reach / TILE)))   # all of a country
        sets.append(S)
    z, *h = HOME; home = lambda k: RG.ZONE == z and h[0] <= k[0] * TILE < h[2] and h[1] <= k[1] * TILE < h[3]
    full, far = ({k for k in s if not home(k)} for s in sets); return full, far


# ------------------------------------------------------------------ long bridges
def dem_at(ll, cache={}):
    x, y = fetch.merc_px(ll[0], ll[1], 14); k = int(x // 512), int(y // 512)
    if k not in cache:
        class Spot: dem_z = 14; latlon_bbox = lambda s, m: (ll[1], ll[0], ll[1], ll[0])
        fetch.fetch_dem(Spot()); p, up = fetch.dem_file(14, *k)
        if p: a = np.asarray(T.Image.open(p).convert("RGB")).astype(np.float32); cache[k] = T._part(a[..., 0] * 256 + a[..., 1] + a[..., 2] / 256 - 32768, up, *k)
        else: cache[k] = np.zeros((512, 512), np.float32)
    return float(cache[k][int(y % 512), int(x % 512)])


def bank(xy):
    """Height of the road where a bridge begins, xy: its points from that end on. Read over the 64 m before it, see raster.mend."""
    o = xy[0] - xy[1]; o = o / max(np.hypot(*o), .01); d = np.arange(0, 65, 2.); P = xy[0] + d[:, None] * o
    return float(T.mend(d, T.ndi.gaussian_filter1d(np.array([dem_at(p) for p in np.column_stack(TO_LL.transform(P[:, 0], P[:, 1]))]), 1, mode="nearest"))[0])


def spans(bridge, sail):
    """Heights along bridges of several ways or more than one cell: {end point: z}, {way: [(metres, z)]}. High enough for the
    ships where the sea chart says how high they may be, otherwise even from bank to bank."""
    ways = {w[0]: w for w in bridge if len(w[2]) == len(w[3]) > 1 and w[1].get("highway") in MAIN}; at = defaultdict(list); known, high = {}, {}; tracks = []; seen = set(); marks = [(Point(*en(np.array([m[:2]]))[0]), m[2], m[3]) for m in sail]
    for id, t, n, ll in ways.values(): at[int(n[0])].append(id); at[int(n[-1])].append(id)
    for id0 in ways:
        if id0 in seen: continue
        chain = [id0]; seen.add(id0); ok = True
        for side in (0, -1):
            cur, node = id0, int(ways[id0][2][side])
            while True:
                nx = [i for i in at[node] if i != cur]
                if len(nx) != 1 or nx[0] in seen: ok &= len(nx) < 2; break
                cur = nx[0]; seen.add(cur); a, b = int(ways[cur][2][0]), int(ways[cur][2][-1]); node = b if a == node else a; chain.insert(0, cur) if side == 0 else chain.append(cur)
        XY = {i: en(ways[i][3]) for i in chain}; Ls = [LineString(XY[i]).length for i in chain]; L = sum(Ls)
        if not ok or L < 600: continue
        if len(chain) == 1: rev = [False]
        else:
            e = [(int(ways[i][2][0]), int(ways[i][2][-1])) for i in chain]; rev = [e[0][0] in e[1]] + [e[k][1] in e[k - 1] for k in range(1, len(e))]
        pt = lambda k, end: ways[chain[k]][3][(-1 if end else 0) if not rev[k] else (0 if end else -1)]
        full = [XY[i] if not r else XY[i][::-1] for i, r in zip(chain, rev)]; za, zb = max(1., bank(full[0])), max(1., bank(full[-1][::-1])); s = np.linspace(0, L, max(2, int(L / 25))); z = za + (zb - za) * s / L; o = np.concatenate([[0], np.cumsum(Ls)])
        if L > 2500:
            c = max(za, zb, 18.); z = np.maximum(z, np.minimum(c, np.minimum(za + .025 * s, zb + .025 * (L - s))))
        line = LineString(np.concatenate(full)); up = 0
        for q, h, w in marks:
            if line.distance(q) < 90: d = np.maximum(0, np.abs(s - line.project(q)) - w / 2); z = np.maximum(z, np.minimum(h + 5 - .02 * d, np.minimum(za + .045 * s, zb + .045 * (L - s)))); up = 1
        if up or L > 2500: z = T.ndi.gaussian_filter1d(z, 4, mode="nearest"); z[0], z[-1] = za, zb
        say(f"  bridge {ways[chain[0]][1].get('name') or ways[chain[0]][1].get('bridge:name', '')} {ways[chain[0]][1].get('ref', '')}: {L:.0f} m, {za:.0f} - {z.max():.0f} - {zb:.0f} m high")
        tracks.append((line, s, z, max(R.width(ways[i][1]) for i in chain), CA.style("pier", min(chain), ways[chain[0]][1], land(min(chain)))))
        for k, i in enumerate(chain):
            q = np.unique(np.concatenate([[o[k]], s[(s > o[k] + 1) & (s < o[k + 1] - 1)], [o[k + 1]]])); zz = np.interp(q, s, z); d = q - o[k]
            if rev[k]: d, zz = (Ls[k] - d)[::-1], zz[::-1]
            high[i] = [(float(a), float(b)) for a, b in zip(d, zz)]
            for c, v in ((XY[i][0], zz[0]), (XY[i][-1], zz[-1])): known[round(c[0], 1), round(c[1], 1)] = float(v)
    return known, high, tracks


def settle(made):
    """Tubes that meet under ground get their floors together: as they were wished, but one floor while they are side by side
    after a fork, the mouths kept, and no steeper than 9 % where the distance allows it. made: [.., line, tips, open, metres, heights, half width, highest floor with ground above it]"""
    at = defaultdict(list); group = list(range(len(made)))
    def top(i):
        while group[i] != i: i = group[i]
        return i
    for i, m in enumerate(made):
        for e in (0, 1):
            if not m[5][e]: at[m[4][e]].append((i, e)); group[top(i)] = top(at[m[4][e]][0][0])
    sets = defaultdict(list)
    for i in range(len(made)): sets[top(i)].append(i)
    for S in sets.values():
        if len(S) < 2: continue
        X = {i: np.linspace(0, made[i][3].length, max(3, int(made[i][3].length / 4) + 1)) for i in S}; o = dict(zip(S, np.cumsum([0] + [len(X[i]) for i in S]))); n = sum(len(x) for x in X.values()); want = np.concatenate([np.interp(X[i], made[i][6], made[i][7]) for i in S])
        row, col, val, rhs = [], [], [], []; r = 0
        def eq(w, b, *t):   # one equation: the sum of factor * height is b
            nonlocal r
            for a, f in t: row.append(r); col.append(a); val.append(f * w)
            rhs.append(b * w); r += 1
        tree = STRtree([made[i][3] for i in S]); tie = []
        for i in S:
            line, w, x, L = made[i][3], made[i][8], X[i], made[i][3].length; m = len(x)
            for k in range(1, m - 1): eq(2, 0, (o[i] + k - 1, 1), (o[i] + k, -2), (o[i] + k + 1, 1))
            for e in (0, 1):
                a = o[i] + (m - 1) * e
                if made[i][5][e]: eq(2 if made[i][11][e] else 300, want[a], (a, 1)); continue
                j, f = at[made[i][4][e]][0]; b = o[j] + (len(X[j]) - 1) * f
                if a != b: eq(300, 0, (a, 1), (b, -1))
                for k in (range(m - 2, 0, -1) if e else range(1, m - 1)):   # away from the fork until nothing is beside it any more
                    if made[i][5][1 - e] and not made[i][11][1 - e] and abs(x[k] - L * e) > L * .7: break
                    c = line.interpolate(x[k]); near = []
                    for j in (S[q] for q in tree.query(c.buffer(w + 12))):
                        if j == i: continue
                        d, v = made[j][3].distance(c), made[j][3].project(c)
                        if d < w + made[j][8] + 1 and .05 < v < made[j][3].length - .05: near.append((d, j, v))
                    if not near:
                        if abs(x[k] - L * e) < 9: continue
                        break
                    for d, j, v in near: u = v / (X[j][1]); q = min(len(X[j]) - 2, int(u)); tie.append((o[i] + k, o[j] + q, u - q))
        for a, b, u in set(tie): eq(250, 0, (a, 1), (b, u - 1), (b + 1, -u))
        for a in range(n): eq(.06, want[a], (a, 1))
        lid = np.concatenate([np.where((X[i] < 12) & made[i][5][0] | (X[i] > made[i][3].length - 12) & made[i][5][1], 1e6, np.interp(X[i], made[i][10], made[i][9]) + .5) for i in S])
        from scipy.sparse import csr_matrix, diags; from scipy.sparse.linalg import spsolve
        A = csr_matrix((val, (row, col)), (r, n)); B_ = np.array(rhs); pair = np.concatenate([o[i] + np.arange(len(X[i]) - 1) for i in S]); step = np.concatenate([np.diff(X[i]) for i in S]); N = A.T @ A; y = spsolve(N.tocsc(), A.T @ B_); over = np.zeros(n); hard = np.zeros(len(pair)); aim = np.zeros(len(pair))
        for _ in range(25):   # what is too steep is pulled at, harder every time
            g = (y[pair + 1] - y[pair]) / step; bad = np.abs(g) > .09
            high = y > lid + .1
            if not (np.abs(g) > .095).any() and not high.any(): break
            over = np.where(high, np.minimum(over * 1.5 + .2, 2), over)
            hard = np.where(bad, np.minimum(hard * 1.6 + 1, 70), hard); aim = np.where(bad, np.sign(g) * .088 * step, aim); k = np.flatnonzero(hard); q = np.arange(len(k)); G = csr_matrix((np.r_[hard[k], -hard[k]], (np.r_[q, q], np.r_[pair[k] + 1, pair[k]])), (len(k), n)); y = spsolve((N + G.T @ G + diags(over ** 2)).tocsc(), A.T @ B_ + G.T @ (hard[k] * aim[k]) + over ** 2 * np.minimum(lid, 1e5))
        for i in S: made[i][6], made[i][7] = X[i], y[o[i]:o[i] + len(X[i])]


def bores(main):
    """Floors of the tunnels on main roads: {way: dict(hz=[(metres, height)], open=(portal at the start, at the end))}. Down
    from the ground at the portals, at most 5.5 %, until there is room for the tube under the ground or the bottom of the sea."""
    ways = {w[0]: w for w in main if len(w[2]) == len(w[3]) > 1 and w[1].get("tunnel") == "yes"}; at = defaultdict(list); out = {}; seen = set(); day = {int(n) for w in main if w[0] not in ways and len(w[2]) for n in w[2]}; todo = []
    for id, t, n, ll in ways.values(): at[int(n[0])].append(id); at[int(n[-1])].append(id)
    for id0 in ways:
        if id0 in seen: continue
        chain = [(id0, False)]; seen.add(id0); tip = [0, 0]
        for side in (0, -1):
            cur, node = id0, int(ways[id0][2][side])
            while True:
                nx = [i for i in at[node] if i != cur and i not in seen]
                if len(nx) != 1 or len(at[node]) != 2: break
                cur = nx[0]; seen.add(cur); a, b = int(ways[cur][2][0]), int(ways[cur][2][-1]); far = b if a == node else a
                if side == 0: chain.insert(0, (cur, b != node)); node = far
                else: chain.append((cur, a != node)); node = far
            tip[side] = node
        C = [en(ways[i][3])[::-1] if r else en(ways[i][3]) for i, r in chain]; line = LineString(np.concatenate(C)); todo.append((id0, chain, C, line, tip, [len(at[n]) < 3 or n in day for n in tip]))   # three tubes and no road in the open: it divides under ground
    down = lambda c: dem_at(TO_LL.transform(c.x, c.y)); deep = {}
    for _, _, _, line, tip, open_ in todo:
        for e in (0, 1):
            if not open_[e] and tip[e] not in deep: g = down(line.interpolate(e * line.length)); deep[tip[e]] = -13. if g < .7 else g - 6.8
    key = lambda c: (round(c[0], 1), round(c[1], 1)); gate = {key(l.coords[-e]): None for _, _, _, l, _, op in todo for e in (0, 1) if op[e]}   # the road outside is led down to the mouth, as raster.condition_roads does in the block
    if gate:
        xy = [en(w[3]) for w in main if w[0] not in ways and len(w[3]) > 1 and w[1].get("bridge") in (None, "no")]; near = STRtree([Point(k) for k in gate]); xy = [c for c in xy if len(near.query(LineString(c), "dwithin", 90))]
        P_ = [np.array([LineString(c).interpolate(v).coords[0][:2] for v in np.linspace(0, LineString(c).length, max(2, int(LineString(c).length) + 1))]) for c in xy]; Z_ = [np.array([dem_at(TO_LL.transform(*q)) for q in c]) for c in P_]; T.approaches(P_, Z_, gate, -1)
        for c, z in zip(P_, Z_):
            z = T.ndi.gaussian_filter1d(z, 7, mode="nearest")
            for e in (0, -1):
                if key(c[e]) in gate: k = key(c[e]); v = float(z[min(3, len(z) - 1) if e == 0 else max(-4, -len(z))]); gate[k] = v if gate[k] is None else min(gate[k], v)
    def mouth(line, e):
        v = gate.get(key(line.coords[-e])); return v if v is not None else min(down(line.interpolate(abs(e * line.length - d))) for d in (0, 1))
    for _ in range(12 if deep else 0):   # as deep as the tube needs, but no steeper than 8 % from the mouths; the ground is brought up over what is left
        for _, _, _, line, tip, open_ in todo:
            for e in (0, 1):
                if not open_[e]: deep[tip[e]] = max(deep[tip[e]], (mouth(line, 1 - e) if open_[1 - e] else deep[tip[1 - e]]) - .08 * line.length)
    made = []
    for id0, chain, C, line, tip, open_ in todo:
        L = line.length
        if L < (60 if all(open_) else 3): continue
        wide = R.width(ways[id0][1]) / 2 + 2
        def p(q):   # the lowest ground over the whole width: where a ramp comes up beside the tube or across it, the roof must not stand in the ramp
            a, b = line.interpolate(max(0, q - 1)), line.interpolate(min(L, q + 1)); c = line.interpolate(q); g = down(c); u = np.array([a.y - b.y, b.x - a.x]) / max(.1, math.hypot(b.x - a.x, b.y - a.y)) * wide
            return g if g < .7 else min([g, *(h for v in (-1, -.5, .5, 1) if (h := down(Point(c.x + u[0] * v, c.y + u[1] * v))) >= .7)])
        za, zb = [mouth(line, e) if open_[e] else deep[tip[e]] for e in (0, 1)]; s = np.linspace(0, L, max(5, int(L / 10))); g = np.array([p(q) for q in s]); k_ = max(.055, abs(zb - za) / L * 1.02)
        room = np.where(g < .7, -13., g - 6.8); room[[0, -1]] = za, zb; want = np.minimum(za + (zb - za) * s / L, T.ndi.minimum_filter1d(room, 5)); z = np.maximum(want, np.maximum(za - k_ * s, zb - k_ * (L - s))); z = T.ndi.gaussian_filter1d(z, 3, mode="nearest"); z[0], z[-1] = za, zb
        made.append([id0, chain, C, line, tip, open_, s, z, wide - 2, room, s])
    tr = STRtree([m[3] for m in made]) if made else None
    for m in made:   # a mouth that lies against the side of another tube follows that one, and the road outside is led down to it (raster.sink)
        c = [Point(m[3].coords[-e]) for e in (0, 1)]; m.append([bool(m[5][e]) and any(made[j] is not m and made[j][3].distance(c[e]) < m[8] + made[j][8] + 1 and 4 < (v := made[j][3].project(c[e])) < made[j][3].length - 4 and m[7][-e] - np.interp(v, made[j][6], made[j][7]) < 4 for j in tr.query(c[e].buffer(m[8] + 12))) for e in (0, 1)])
    settle(made)
    for id0, chain, C, line, tip, open_, s, z, _, _, _, low in made:
        L = line.length; o = 0
        say(f"  tunnel {ways[id0][1].get('name', '')} {ways[id0][1].get('ref', '')}: {L:.0f} m, {z[0]:.0f} - {z.min():.0f} - {z[-1]:.0f} m")
        for k, ((i, r), c) in enumerate(zip(chain, C)):
            l = LineString(c).length; q = np.unique(np.concatenate([[o], s[(s > o + 1) & (s < o + l - 1)], [o + l]])); zz = np.interp(q, s, z); d = q - o; ends = (k == 0 and open_[0], k == len(chain) - 1 and open_[1]); sunk = (k == 0 and low[0], k == len(chain) - 1 and low[1]); o += l
            if r: d, zz, ends, sunk = (l - d)[::-1], zz[::-1], ends[::-1], sunk[::-1]
            out[i] = dict(look=CA.style("lining", min(j for j, _ in chain), ways[id0][1], land(min(j for j, _ in chain))), hz=[(float(a), float(b)) for a, b in zip(d, zz)], open=ends, sunk=sunk)
    return out


def carriers(tracks, hold, roads):
    """What holds the long bridges up, as lines with heights: legs and beams of pylons, cables, piers."""
    out = []; put = lambda k, w, *p: out.append(dict(k=k, g=LineString([(float(x), float(y), float(z)) for x, y, z in p]), h=0, w=round(float(w), 2), s="inferred"))
    kind = lambda t: set(t.get("bridge:structure", "").split(";")); H = [(t, shapely.Polygon(en(c)).buffer(0) if (c[0] == c[-1]).all() else LineString(en(c)).buffer(12, cap_style="flat")) for t, c in hold]; road = STRtree(roads) if roads else None
    for p, (line, s, z, w, look) in enumerate(tracks):   # piers, except under the part that hangs
        zt = lambda q: float(np.interp(q, s, z)); hang = [g.buffer(8) for t, g in H if kind(t) & {"suspension", "cable-stayed"} and g.intersects(line)]; L = line.length; gap = 190 if z.max() > 45 else 80 if L > 1500 else 45; n = max(1, round(L / gap))
        for q in [L * k / n for k in range(1, n)] + [line.project(g.centroid) for t, g in H if t.get("bridge:support") == "pier" and g.distance(line) < 5]:
            c, d = line.interpolate(q), line.interpolate(min(L, q + 1)); u = np.array([d.x - c.x, d.y - c.y]); u /= max(1e-6, np.hypot(*u)); v = np.array([-u[1], u[0]]) * w * .36
            if any(g.contains(c) for g in hang) or any(o is not line and o.length > 1 and o.distance(c) < 8 + w / 2 and not o.buffer(12).contains(line.interpolate(max(0, q - 40))) for o in ([roads[i] for i in road.query(c.buffer(30))] if road else [])): continue
            if zt(q) - dem_at(TO_LL.transform(c.x, c.y)) <= 5: continue
            t_ = 5 if zt(q) > 30 else 2; h = zt(q) - .8; e = v / np.hypot(*v) * t_ * .45
            if look == "wall": put("pier", t_, (c.x - v[0], c.y - v[1], h), (c.x + v[0], c.y + v[1], h)); continue
            for sg in (-1, 1) if look == "twin" else (0,): o = np.array([c.x, c.y]) + v * sg * .8; put("pier", t_ * .9, (*(o - e), h - 1), (*(o + e), h - 1))   # two legs, or one, with a beam across
            put("cable", min(2, t_ * .6), (c.x - v[0] * 1.2, c.y - v[1] * 1.2, h - .9), (c.x + v[0] * 1.2, c.y + v[1] * 1.2, h - .9))
    done = []
    for line, s, z, w, _ in tracks:
        zt = lambda q: float(np.interp(q, s, z)); py = []
        for t, g in H:
            if t.get("bridge:support") != "pylon" or g.distance(line) > 30 or g.length < 8: continue
            near = [k for k in tracks if k[0].distance(g) < 30]
            if near[0][0] is not line: continue   # the other carriageway has made it
            q = line.project(g.centroid); a, b = line.interpolate(max(0, q - 5)), line.interpolate(q + 5); u = np.array([b.x - a.x, b.y - a.y]) / math.hypot(b.x - a.x, b.y - a.y); v = np.array([-u[1], u[0]]); o = np.array([line.interpolate(q).x, line.interpolate(q).y])
            free = g.difference(shapely.union_all([k[0].buffer(k[3] / 2 + 1.2) for k in near])); legs = sorted(((float((np.array(m.centroid.coords[0]) - o) @ v), m) for m in getattr(free, "geoms", [free]) if m.area > 6), key=lambda x: x[0]); legs = [legs[0], legs[-1]] if len(legs) > 1 else legs; top = R.num(t.get("height")) or zt(q) + 90; C = []
            if not legs: e = max(abs((np.array(k[0].interpolate(k[0].project(g.centroid)).coords[0]) - o) @ v) + k[3] / 2 for k in near) + 3; legs = [(-e, Point(o - v * e).buffer(2.5)), (e, Point(o + v * e).buffer(2.5))]
            for _, m in legs: m = np.asarray(m.minimum_rotated_rectangle.exterior.coords); e = [m[1] - m[0], m[2] - m[1]]; k = int(np.hypot(*e[1]) > np.hypot(*e[0])); c = m[:4].mean(0); put("pier", np.hypot(*e[1 - k]), (*(c - e[k] / 2), top), (*(c + e[k] / 2), top)); C.append(c)
            if len(C) == 2:
                for f in (.52, .985): put("cable", 6, (*C[0], zt(q) + (top - zt(q)) * f - 3), (*C[1], zt(q) + (top - zt(q)) * f - 3))
                put("cable", 5, (*C[0], zt(q) - 6), (*C[1], zt(q) - 6))
            py.append((q, top, C, u))
        py.sort(key=lambda x: x[0]); stay = any("cable-stayed" in kind(t) and g.intersects(line) for t, g in H); sus = any("suspension" in kind(t) and g.intersects(line) for t, g in H)
        for (qa, ta, A, _), (qb, tb, B, _) in zip(py, py[1:]):
            S_ = qb - qa
            if not (stay or sus) or len(A) != len(B) or not 100 < S_ < 2500: continue
            for a, b in zip(A, B):
                step = S_ / max(4, round(S_ / 24)); along = lambda f, a=a, b=b: a + (b - a) * f
                if stay:
                    for e, t_, sg in ((a, ta, 1), (b, tb, -1), (a, ta, -1), (b, tb, 1)):
                        for k in range(2, int(S_ * .48 / 20)): f = k * 20 * sg / S_; x = e + (b - a) * f; q = (qa if e is a else qb) + k * 20 * sg; put("cable", .25, (*e, t_ - (t_ - zt(q)) * .45 * (1 - k * 20 / (S_ * .48))), (*x, zt(q)))
                    continue
                low = zt((qa + qb) / 2) + 4; fs = np.linspace(0, 1, round(S_ / step) + 1); curve = [(*along(f), low + ((ta if f < .5 else tb) - 2 - low) * (2 * f - 1) ** 2) for f in fs]
                side = S_ * .33; m = max(3, round(side / 24))
                for e, t_, q0, sg in ((a, ta, qa, -1), (b, tb, qb, 1)):
                    c = [(*(e + (b - a) / S_ * sg * side * f), (t_ - 2) + (zt(q0 + sg * side) - t_ + 2) * f - 4 * f * (1 - f) * side * .05) for f in np.linspace(0, 1, m + 1)]
                    for i, (x, y) in enumerate(zip(c, c[1:])): put("cable", .9, x, y); y[2] - zt(q0 + sg * side * (i + 1) / m) > 3 and put("cable", .14, y, (y[0] + .3, y[1] + .3, zt(q0 + sg * side * (i + 1) / m)))
                for i, (x, y) in enumerate(zip(curve, curve[1:])): put("cable", .9, x, y); i + 2 < len(curve) and put("cable", .14, y, (y[0] + .3, y[1] + .3, zt(qa + S_ * fs[i + 1])))
    return out


# ------------------------------------------------------------------ cutting out the cells
def cell_region(c):
    r = Region(f"cell_{RG.ZONE}_{c[0]}_{c[1]}", c[0] * CELL - MARGIN, c[1] * CELL - MARGIN, (c[0] + 1) * CELL + MARGIN, (c[1] + 1) * CELL + MARGIN); r.dem_z = 15; return r


def cut(name, cells, S):
    """Everything in the country file that touches the cells, one file for each."""
    import osmium
    cells = [c for c in cells if not (cell_region(c).cache / "osm.pkl").exists()]
    if not cells: return
    G = 50; bb = {c: cell_region(c).latlon_bbox(100) for c in cells}; la0 = min(b[0] for b in bb.values()); lo0 = min(b[1] for b in bb.values()); la1 = max(b[2] for b in bb.values()); lo1 = max(b[3] for b in bb.values())
    mask = np.zeros((int((la1 - la0) * G) + 3, int((lo1 - lo0) * G) + 3), bool)
    for s, w, n, e in bb.values(): mask[int((s - la0) * G):int((n - la0) * G) + 1, int((w - lo0) * G):int((e - lo0) * G) + 1] = True
    box_ = np.array([bb[c] for c in cells]); got = [[] for _ in cells]

    def put(el, w, s, e, n):
        if e < lo0 or w > lo1 or n < la0 or s > la1 or (n - s < .02 and e - w < .02 and not (mask[int((s - la0) * G) if s > la0 else 0, int((w - lo0) * G) if w > lo0 else 0] or mask[int((n - la0) * G), int((e - lo0) * G)] or mask[int((s - la0) * G) if s > la0 else 0, int((e - lo0) * G)] or mask[int((n - la0) * G), int((w - lo0) * G) if w > lo0 else 0])): return
        if not mask[max(0, int((s - la0) * G)):int((n - la0) * G) + 1, max(0, int((w - lo0) * G)):int((e - lo0) * G) + 1].any(): return
        for i in np.nonzero((box_[:, 0] <= n) & (box_[:, 2] >= s) & (box_[:, 1] <= e) & (box_[:, 3] >= w))[0]: got[i].append(el)
    rel, need = [], defaultdict(lambda: None)
    for r in osmium.FileProcessor(str(PBF / f"{name}.osm.pbf"), osmium.osm.RELATION).with_filter(osmium.filter.TagFilter(("type", "multipolygon"))):
        m = [(x.ref, x.role) for x in r.members if x.type == "w"]
        if m and len(r.tags) > 1: rel.append((r.id, dict(r.tags), m)); need.update((i, None) for i, _ in m)
    say("  relations", len(rel))
    for o in files(name, osmium.osm.NODE | osmium.osm.WAY).with_filter(osmium.filter.EmptyTagFilter()):
        if o.is_node(): put(dict(type="node", id=o.id, lon=o.lon, lat=o.lat, tags=dict(o.tags)), o.lon, o.lat, o.lon, o.lat); continue
        if "building" in o.tags and (q := o.nodes[0].location).valid():   # most ways are houses, and most houses are elsewhere
            i, j = int((q.lat - la0) * G), int((q.lon - lo0) * G)
            if q.lat < la0 or q.lon < lo0 or i >= mask.shape[0] or j >= mask.shape[1] or not mask[max(0, i - 1):i + 2, max(0, j - 1):j + 2].any(): continue
        g = coords(o)
        if len(g) > 1: put(dict(type="way", id=o.id, tags=dict(o.tags), geometry=g, nodes=[n.ref for n in o.nodes]), *g.min(0).tolist(), *g.max(0).tolist())
    say("  things with tags read")
    for o in files(name, osmium.osm.WAY).with_filter(osmium.filter.IdFilter(list(need))): need[o.id] = coords(o)
    for id, t, m in rel:
        g = [dict(type="way", role=q, geometry=need[i]) for i, q in m if need[i] is not None and len(need[i])]
        if g: a = np.concatenate([x["geometry"] for x in g]); put(dict(type="relation", id=id, tags=t, members=g), *a.min(0).tolist(), *a.max(0).tolist())
    coast = [LineString(en(c)) for c in S["coast"] if len(c) > 1]; tree = STRtree(coast)
    for c, els in zip(cells, got):
        r = cell_region(c); bx = box(r.e0 - 60, r.n0 - 60, r.e1 + 60, r.n1 + 60)
        if coast and not len(tree.query(bx, "intersects")) and at_sea(bx.centroid, coast, tree):
            lon, lat = TO_LL.transform([r.e0 - 60, r.e1 + 60, r.e1 + 60, r.e0 - 60, r.e0 - 60], [r.n0 - 60, r.n0 - 60, r.n1 + 60, r.n1 + 60, r.n0 - 60]); els.append(dict(type="way", id=0, tags=dict(natural="water"), geometry=np.column_stack([lon, lat]), nodes=[]))
        t = r.cache / "osm.part"; t.write_bytes(pickle.dumps(els, 5)); t.replace(r.cache / "osm.pkl")
    say("  cut out", len(cells), "cells,", sum(map(len, got)), "things")


def cut_in(zone, name, cells, coast): RG.ZONE = zone; cut(name, cells, dict(coast=coast))   # in a process of its own


def at_sea(p, coast, tree):
    """Whether the first coast on the way from here to the nearest one is met from its right side."""
    l = coast[tree.nearest(p)]; q = l.interpolate(l.project(p)); c = np.asarray(l.coords); k = int(np.argmin([LineString(c[i:i + 2]).distance(q) for i in range(len(c) - 1)])); m = (c[k] + c[k + 1]) / 2; m += (m - (p.x, p.y)) / max(1, math.hypot(m[0] - p.x, m[1] - p.y))
    ray = LineString([(p.x, p.y), m]); best = None
    for i in tree.query(ray, "intersects"):
        c = np.asarray(coast[i].coords); seg = shapely.linestrings(np.stack([c[:-1], c[1:]], 1))
        for j in np.nonzero(shapely.intersects(seg, ray))[0]:
            x = seg[j].intersection(ray); d = x.distance(p)
            if best is None or d < best[0]: a, b = c[j], c[j + 1]; best = d, (b[0] - a[0]) * (p.y - a[1]) - (b[1] - a[1]) * (p.x - a[0])
    return best is not None and best[1] < 0


# ------------------------------------------------------------------ packing
def planes(a): a = np.ascontiguousarray(a); return np.frombuffer(a.tobytes(), np.uint8).reshape(-1, a.itemsize).T.tobytes()
def zig(d, bits): i = d.astype(f"<i{bits // 8}"); return ((i << 1) ^ (i >> (bits - 1))).astype(f"<u{bits // 8}")
def delta16(a):   # columns of <u2
    a = np.asarray(a, "<u2").astype(np.int64); return planes(zig(np.diff(a, axis=0, prepend=0).T.ravel(), 16))
def delta32(a): return planes(zig(np.diff(np.asarray(a).ravel().astype(np.int64), prepend=0), 32))


def pack(ch, far):
    """A tile as the game reads it, tighter than the .dkt files: neighbours subtracted, low and high bytes apart (HGD, SRD, WAD in DkGeo.cpp)."""
    out = []; step = 2 if far else 1
    for tag, d in ch:
        if tag == b"HGT ":
            n, base, sc = struct.unpack("<Iff", d[:12]); h = np.frombuffer(d[12:], "<u2").reshape(n, n)[::step, ::step] * sc; b = float(h.min()); q = max(.04 if far else .02, float(h.max() - b) / 65000)
            u = np.pad(np.rint((h - b) / q).astype(np.int64), ((1, 0), (1, 0))); e = u[1:, 1:] - u[:-1, 1:] - u[1:, :-1] + u[:-1, :-1]; out.append((b"HGD ", struct.pack("<Iff", len(h), b + base, q) + planes(zig(e.ravel(), 16))))
        elif tag == b"CLS ": n = struct.unpack("<I", d[:4])[0]; c = np.frombuffer(d[4:], np.uint8).reshape(n, n)[::step, ::step]; out.append((tag, struct.pack("<I", len(c)) + c.tobytes()))
        elif tag == b"SRF ":
            p = 4; s = b""; k = 0
            for _ in range(struct.unpack("<I", d[:4])[0]):
                L, nv, nt, ne = struct.unpack("<4I", d[p:p + 16]); p += 16; v = np.frombuffer(d, "<u2", nv * 2, p).reshape(-1, 2); p += nv * 4; t = np.frombuffer(d, "<u4", nt * 3, p); p += nt * 12; e = np.frombuffer(d, "<u2", ne * 4, p).reshape(-1, 4); p += ne * 8
                if far and L not in (R.ASPHALT, R.SERVICE): continue
                s += struct.pack("<4I", L, nv, nt, ne) + delta16(v) + delta32(t) + delta16(e); k += 1
            out.append((b"SRD ", struct.pack("<I", k) + s))
        elif tag == b"WAT ":
            nv, nt = struct.unpack("<2I", d[:8]); v = np.frombuffer(d, "<u2", nv * 2, 8).reshape(-1, 2); z = np.frombuffer(d, "<f4", nv, 8 + nv * 4); t = np.frombuffer(d, "<u4", nt * 3, 8 + nv * 8); b = float(z.min()); out.append((b"WAD ", struct.pack("<2If", nv, nt, b) + delta16(v) + delta16(np.clip(np.rint((z - b) * 100), 0, 65535).reshape(-1, 1)) + delta32(t)))
        elif far and tag == b"MRK ": out.append((tag, struct.pack("<I", 0)))
        elif far and tag in (b"LIN ", b"PRP "): keep = ("pier", "cable", "tunnel", "bridge", "railbridge", "rail", "powerline", "tree", "pylon", "mast", "chimney", "tower", "water_tower"); out.append((tag, json.dumps([o for o in json.loads(d) if o["k"] in keep], ensure_ascii=False, separators=(",", ":")).encode()))
        else: out.append((tag, d))
    raw = b"DKT1" + struct.pack("<I", len(out)) + b"".join(t + struct.pack("<I", len(d)) + d for t, d in out); return struct.pack("<I", len(raw)) + zlib.compress(raw, 9)


def gz(o): return gzip.compress(json.dumps(o, ensure_ascii=False, separators=(",", ":")).encode(), 9, mtime=0)


def cell(job):
    """One cell: all its blocks."""
    zone, c, full, far, extra, keep = job; RG.ZONE = zone; r = cell_region(c); t0 = time.time(); r.known, r.high, r.extra, r.bore, sh = extra
    try:
        fetch.fetch_dem(r); els = fetch.load_osm(r); ids = {n for e in els if e["type"] == "way" and "highway" in e["tags"] for n in e["nodes"]}; a = np.fromiter(ids, np.int64, len(ids)); r.shared = a[np.isin(a, sh, assume_unique=True)].tolist() if len(a) else []
        import contextlib, io; log = io.StringIO()
        with contextlib.redirect_stdout(log): B.prep(r)
        reg = B.WORLD / "regions" / r.name; nav, find = (json.loads(gzip.decompress((reg / f).read_bytes())) for f in ("nav.json.gz", "search.json.gz")); shutil.rmtree(reg)
        d = pickle.load(open(r.cache / "prep.pkl", "rb")); B.G.clear(); start(r, d); blocks = defaultdict(dict)
        for k in sorted(far): blocks[k[0] * TILE // BLOCK, k[1] * TILE // BLOCK][k] = pack(B.chunks(k)[0], k not in full)
        x0, y0 = c[0] * CELL, c[1] * CELL; (WORK / f"cases_{zone}_{c[0]}_{c[1]}.json").write_text(json.dumps(CA.look(els, d, nav, lambda x, y: B.G["grid"].sample(B.G["hgt"], x, y), lambda x, y: x0 <= x < x0 + CELL and y0 <= y < y0 + CELL and (int(x // TILE), int(y // TILE)) in far)), "utf-8")
        towns = [[e["tags"]["name"], *[round(v, 1) for v in TO_UTM.transform(e["lon"], e["lat"])], TOWN[e["tags"]["place"]]] for e in els if e["type"] == "node" and e["tags"].get("place") in TOWN and e["tags"].get("name")]
        size = sum(write(zone, b, tiles, nav, find, towns, far) for b, tiles in blocks.items())
        if not keep: shutil.rmtree(r.cache, ignore_errors=True)
        return c, len(full), len(far), size, time.time() - t0, None
    except (Exception, SystemExit) as e:
        import traceback; return c, 0, 0, 0, time.time() - t0, traceback.format_exc()[-900:]


def start(r, d):
    """What build.init does, for a region that is not in a file."""
    load = Region.load; dump = pickle.load
    try: Region.load = classmethod(lambda cls, n: r); B.init(r.name)
    finally: Region.load = load


def write(zone, b, tiles, nav, find, towns, far):
    x0, y0 = b[0] * BLOCK, b[1] * BLOCK; here = lambda x, y: x0 <= x < x0 + BLOCK and y0 <= y < y0 + BLOCK and (int(x // TILE), int(y // TILE)) in far; E = []; use = {}; N = nav["nodes"]
    for e in nav["edges"]:
        p = LineString(e["p"]).interpolate(.5, normalized=True)
        if here(p.x, p.y): E.append(e); use.update(((e["a"], 0), (e["b"], 0)))
    ids = {n: i for i, n in enumerate(use)}; nv = dict(nodes=[N[n] for n in ids], edges=[{**e, "a": ids[e["a"]], "b": ids[e["b"]]} for e in E])
    A = {k: q for k, v in find["addresses"].items() if (q := [a for a in v if here(a[1], a[2])])}; f = dict(addresses=A, places=[p for p in find["places"] if here(p[2], p[3])], towns=[t for t in towns if here(t[1], t[2])])
    body, tab = b"", {}
    for k, v in tiles.items(): tab[f"{k[0]}_{k[1]}"] = [len(body), len(v)]; body += v
    H = dict(zone=zone, x=b[0], y=b[1], tiles=tab)
    for k, o in (("nav", nv), ("find", f)): v = gz(o); H[k] = [len(body), len(v)]; body += v
    h = gz(H); p = OUT / str(zone) / f"{b[0]}_{b[1]}.dkb"; p.parent.mkdir(parents=True, exist_ok=True); t = p.with_suffix(".part"); t.write_bytes(b"DKB1" + struct.pack("<I", len(h)) + h + body); t.replace(p); return p.stat().st_size


def mainfile(plan, S, far):
    """The main roads of a plan as lines, for finding the way before the blocks are there."""
    z, *h = HOME; join = set(S["shared"][np.isin(S["shared"], np.concatenate([m[2] for m in S["main"]]))].tolist()); ids, N, E = {}, [], []; names = {"": 0}; cl = sorted(MAIN); q = lambda ll: [round(ll[1] * 1e5), round(ll[0] * 1e5)]
    def nid(n, ll):
        if n not in ids: ids[n] = len(N); N.append([n, *q(ll)])
        return ids[n]
    for id, t, n, ll in S["main"]:
        if len(n) < 2 or t.get("tunnel") == "building_passage" or t.get("access") == "no": continue
        xy = en(ll); cut_ = [0] + [i for i in range(1, len(n) - 1) if int(n[i]) in join] + [len(n) - 1]; v = R.num(t.get("maxspeed")) or R.CLASSES[t["highway"]][1]; one = 1 if t.get("oneway") == "yes" or t["highway"].startswith("motorway") or t.get("junction") in ("roundabout", "circular") else -1 if t.get("oneway") == "-1" else 0
        for a, b in zip(cut_, cut_[1:]):
            l = LineString(xy[a:b + 1]); m = l.interpolate(.5, normalized=True)
            if (int(m.x // TILE), int(m.y // TILE)) not in far: continue
            keep = [i for i in range(a, b + 1) if i in (a, b)] if b - a == 1 else simple(xy, a, b); P = [q(ll[i]) for i in keep]; d = [w for u, x in zip(P, P[1:-1]) for w in (x[0] - u[0], x[1] - u[1])]
            E.append([nid(int(n[a]), ll[a]), nid(int(n[b]), ll[b]), cl.index(t["highway"]), int(v), one, names.setdefault(t.get("name") or t.get("ref", ""), len(names)), round(l.length), d])
    seen = [x for x in S["town"] if x[3] != "hamlet"]; XY = en(np.array([x[1:3] for x in seen])); T_ = [[x[0], round(x[2] * 1e5), round(x[1] * 1e5), {"city": 3, "town": 2, "village": 1}.get(x[3], 0)] for x, c in zip(seen, XY) if (int(c[0] // TILE), int(c[1] // TILE)) in far]
    (OUT / "main").mkdir(parents=True, exist_ok=True); (OUT / "main" / f"{plan}.json.gz").write_bytes(gz(dict(nodes=N, edges=E, names=list(names), classes=cl, towns=T_))); say("main roads:", len(E), "pieces,", len(T_), "towns")


def simple(xy, a, b, off=4):
    """Which points of a stretch are needed to stay within 4 m of it."""
    d = xy[b] - xy[a]; n = math.hypot(*d)
    if b - a < 2: return [a, b]
    o = xy[a + 1:b] - xy[a]; e = np.abs(o[:, 0] * d[1] - o[:, 1] * d[0]) / n if n > 1 else np.hypot(*o.T); k = int(e.argmax())
    return [a, b] if e[k] < off else simple(xy, a, a + 1 + k, off)[:-1] + simple(xy, a + 1 + k, b, off)


def joined(N, E, most=2500):
    """Main roads are cut at every side street. Pieces of the same road with nothing but side streets between them become one, up to 2.5 km:
    longer ones might reach from beyond one end of what is loaded around the player to beyond the other, and could not be driven onto."""
    L = []
    for a, b, c, v, one, name, m, d in E:
        P = [N[a][1:]]
        for i in range(0, len(d), 2): P.append([P[-1][0] + d[i], P[-1][1] + d[i + 1]])
        P.append(N[b][1:]); L.append([b, a, c, v, 1, name, m, P[::-1]] if one == -1 else [a, b, c, v, one, name, m, P])
    at = defaultdict(list)
    for i, e in enumerate(L): at[e[0]].append(i); at[e[1]].append(i)
    for n in list(at):
        if len(at[n]) != 2: continue
        i, j = at[n]; x, y = L[i], L[j]
        if i == j or x[2:6] != y[2:6] or x[6] + y[6] > most: continue
        if x[1] != n: i, j, x, y = j, i, y, x
        if x[4]:
            if x[1] != n or y[0] != n: continue
        else:
            if x[1] != n: x = [x[1], x[0], *x[2:7], x[7][::-1]]
            if y[0] != n: y = [y[1], y[0], *y[2:7], y[7][::-1]]
        if x[0] == y[1] or n in (x[0], y[1]): continue   # a ring
        L[i] = [x[0], y[1], *x[2:6], x[6] + y[6], x[7] + y[7][1:]]; L[j] = None; at[n] = []; at[y[1]] = [i if k == j else k for k in at[y[1]]]
    M, O, ids = [], [], {}
    for e in L:
        if e is None: continue
        P = e[7]
        if len(P) > 2: q = np.array(P, float) * [1.11, 1.11 * math.cos(math.radians(P[0][0] / 1e5))]; P = [P[i] for i in simple(q, 0, len(P) - 1, 2)]
        for n in e[:2]:
            if n not in ids: ids[n] = len(M); M.append(N[n])
        O.append([ids[e[0]], ids[e[1]], *e[2:7], [w for u, x in zip(P, P[1:-1]) for w in (x[0] - u[0], x[1] - u[1])]])
    return M, O


def sweep(dirs):
    """Working files of finished cells: Windows keeps them as long as the worker has them open, so they go a little later."""
    for d in list(dirs):
        shutil.rmtree(d, ignore_errors=True)
        if not d.exists(): dirs.remove(d)


def index():
    """What there is: {"zone/x_y": [bytes, sha1]}."""
    F = CA.gather(WORK, OUT / "cases.json"); say("special cases:", ", ".join(f"{k} {v[0]}" for k, v in sorted(F.items(), key=lambda i: -i[1][0]) if CA.CASES[k][0] != "done") or "none open")
    b = {}
    for p in sorted(OUT.glob("*/*.dkb")): d = p.read_bytes(); b[f"{p.parent.name}/{p.stem}"] = [len(d), hashlib.sha1(d).hexdigest()]
    ids, names, N, E, W = {}, {}, [], [], {}; had = set(); cl = sorted(MAIN)   # the plans' main roads in one file
    squares = {p.name[3:-8] for p in (OUT / "main").glob("sq_*.json.gz")}
    for p in sorted((OUT / "main").glob("*.json.gz")):
        d = json.loads(gzip.decompress(p.read_bytes())); m = []
        if not p.name.startswith("sq_") and d["edges"]:   # a road plan from before there were whole countries (land.py): only where no square has been made since
            q = np.array(d["nodes"]); x, y = TO_UTM.transform(q[:, 2] / 1e5, q[:, 1] / 1e5); own = [f"{a}_{b}" in squares for a, b in zip((np.asarray(x) // 100000).astype(int), (np.asarray(y) // 100000).astype(int))]; d["edges"] = [e for e in d["edges"] if not (own[e[0]] and own[e[1]])]
        for n in d["nodes"]:
            if n[0] not in ids: ids[n[0]] = len(N); N.append(n)
            m.append(ids[n[0]])
        for e in d["edges"]:
            k = (m[e[0]], m[e[1]], e[6])
            if k not in had: had.add(k); E.append([m[e[0]], m[e[1]], *e[2:5], names.setdefault(d["names"][e[5]], len(names)), *e[6:]])
        for t in d["towns"]: W[tuple(t)] = t
    k = len(E); N, E = joined(N, E); say("main roads:", k, "pieces joined to", len(E))
    if len(E) > MOST: N, E = joined(N, [e for e in E if not cl[e[2]].startswith("secondary")]); say("without the secondary ones, which would be too many for the game to hold:", len(E))
    g = gz(dict(nodes=N, edges=E, names=list(names), classes=cl, towns=list(W.values()))); (OUT / "main.json.gz").write_bytes(g)
    (OUT / "index.json").write_text(json.dumps(dict(v=1, block=BLOCK, main=[len(g), hashlib.sha1(g).hexdigest()], blocks=b), separators=(",", ":")), "utf-8"); say("index:", len(b), "blocks,", sum(v[0] for v in b.values()) // 1048576, "MB")


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("plan"); ap.add_argument("--workers", type=int, default=3); ap.add_argument("--cells", help="x_y,x_y: only these"); ap.add_argument("--keep", action="store_true"); ap.add_argument("--look", action="store_true", help="say what would be made"); a = ap.parse_args()
    if a.plan == "index": return index()
    plan = json.loads((ROOT / "pipeline/atlas" / f"{a.plan}.json").read_text("utf-8")); RG.ZONE = plan["zone"]; globals().update(COUNTRY=lands(a.plan, plan["from"]) if "from" in plan else plan.get("country")); S = scan(plan["pbf"]); full, far = tiles(plan, S["main"])
    only = {tuple(map(int, s.split("_"))) for s in a.cells.split(",")} if a.cells else None; lost = make(a.plan, plan["name"], plan["pbf"], S, full, far, a.workers, only, a.keep, a.look)
    if a.look: return
    index()
    if lost: raise SystemExit(f"{lost} cells failed")


def make(plan, title, pbf, S, full, far, workers, only=None, keep=False, look=False, have=None):
    """Builds the cells that hold these tiles and have not been made with them before. Says how many failed."""
    by = defaultdict(lambda: (set(), set()))
    for i, s in enumerate((full, far)):
        for k in s: by[k[0] * TILE // CELL, k[1] * TILE // CELL][i].add(k)
    twin = {(int(x // CELL), int(y // CELL)) for _, t, _, ll in S["main"] if R.split(t) for x, y in en(ll)}   # cells with a road of two carriageways: made again since there are medians, the others are as they were
    done = WORK / f"{plan}.done.json"; own = json.loads(done.read_text()) if done.exists() else {}; have = (have or {}) | own; sig = lambda c: hashlib.sha1(repr((RULES, sorted(by[c][0]), sorted(by[c][1]), *(["median"] if c in twin else []))).encode()).hexdigest()[:12]
    todo = [c for c in sorted(by) if (only is None or c in only) and (only or have.get(f"{c[0]}_{c[1]}") != sig(c))]; say(title, len(full), "tiles in full,", len(far) - len(full), "around them,", len(by), "cells,", len(todo), "to do")
    if look: return 0
    mainfile(plan, S, far)
    if not todo: return 0
    known, high, tracks = spans(S["bridge"], S["sail"]); hold = carriers(tracks, S["hold"], [LineString(en(m[3])) for m in S["main"] if len(m[3]) > 1 and m[1].get("bridge") in (None, "no")]); bore = bores(S["main"]); lost = 0; say(len(tracks), "long bridges,", len(hold), "parts that hold them up")
    over = []
    # the next cells are cut out while the workers are busy with these, so that nobody waits for the slowest cell; a small machine has no room for both
    news, busy, ahead = queue.Queue(), 0, workers > 8

    def hear(until):
        nonlocal busy, lost
        while not until():
            try: c, nf, nn, size, t, err = news.get(timeout=1)
            except queue.Empty: continue
            busy -= 1
            if err: lost += 1; say("cell", c, "FAILED", err); continue
            over.extend([] if keep else [RG.SCRATCH / f"cell_{RG.ZONE}_{c[0]}_{c[1]}"]); sweep(over); own[f"{c[0]}_{c[1]}"] = sig(c); done.write_text(json.dumps(own)); say("cell", c, f"{nf}/{nn} tiles, {size / 1048576:.1f} MB, {t:.0f} s")
    with Pool(workers, maxtasksperchild=4) as ex:
        for i in range(0, len(todo), 80):
            part = todo[i:i + 80]; hear(lambda: ahead or not busy); k = get_context("spawn").Process(target=cut_in, args=(RG.ZONE, pbf, part, S["coast"])); k.start(); hear(lambda: not k.is_alive() and busy <= workers * 2 * ahead); k.join()
            if k.exitcode: raise SystemExit(f"cutting out cells failed ({k.exitcode})")
            for c in sorted(part, key=lambda c: -2 * len(by[c][0]) - len(by[c][1])): busy += 1; ex.apply_async(cell, ((RG.ZONE, c, by[c][0], by[c][1], (known, high, [l for l in hold if l["g"].intersects(box(c[0] * CELL - 600, c[1] * CELL - 600, (c[0] + 1) * CELL + 600, (c[1] + 1) * CELL + 600))], bore, S["shared"]), keep),), callback=news.put, error_callback=lambda e, c=c: news.put((c, 0, 0, 0, 0, repr(e))))   # the large ones first
        hear(lambda: not busy)
    sweep(over); return lost


if __name__ == "__main__": main()
