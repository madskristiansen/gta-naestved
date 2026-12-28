"""Airfields and harbours of a region from OpenStreetMap: runways, hangars, piers, parking spots for planes and berths for boats.
Run: .venv/Scripts/python.exe sites.py naestved  ->  data/world/regions/<name>/sites.json.gz. Mapped: runways, hangars, piers, marinas. Inferred: which boat lies where, plane spots."""
import sys, json, gzip, math, pickle, numpy as np
from collections import Counter
from pyproj import Transformer
from shapely.geometry import LineString, Polygon, Point
from shapely.ops import unary_union
from shapely.strtree import STRtree
from shapely import prepare
from dkgeo.raster import Grid
from dkgeo.region import Region
from dkgeo.fetch import load_osm
from dkgeo.build import WORLD
r = Region.load(sys.argv[1]); T = Transformer.from_crs(4326, 25832, always_xy=True); d = pickle.load(open(r.cache / "prep.pkl", "rb")); W = unary_union(d["wat"]); prepare(W); lvl = np.load(r.cache / "lvl.npy")
inside = lambda p: r.e0 + 5 < p[0] < r.e1 - 5 and r.n0 + 5 < p[1] < r.n1 - 5
level = lambda x, y: float(lvl[int((y - r.n0) / 2), int((x - r.e0) / 2)])
air, hang, piers, mar = [], [], [], []
for e in load_osm(r):
    t = e.get("tags") or {}; k = "pier" if t.get("man_made") == "pier" else t.get("aeroway") or ("marina" if t.get("leisure") == "marina" else None)
    if k not in ("pier", "runway", "hangar", "marina", "aerodrome"): continue
    P = [T.transform(q["lon"], q["lat"]) for q in (e.get("geometry") or [e]) if q and "lon" in q]
    if not P or not all(map(inside, P)): continue
    n = t.get("name", "")
    if k == "pier": piers.append((P, float(t.get("width", 0) or 0) or 2.2, t.get("area") == "yes" or P[0] == P[-1] and len(P) > 3))
    elif k == "runway": air.append(dict(a=P[0], b=P[-1], w=float(t.get("width", 0) or 0) or 18, ref=t.get("ref", ""), name=""))
    elif k == "hangar": hang.append(P)
    else: mar.append((k, n, Point(P[0]) if len(P) < 3 else Polygon(P)))
R1 = lambda P: [[round(x, 2), round(y, 2)] for x, y in P]; planes, hs, places = [], [], []
for k, n, g in mar:
    c = g.centroid
    if n: places.append([n, round(c.x, 1), round(c.y, 1)])
    if k == "aerodrome":
        for q in air:
            if g.buffer(60).intersects(Point(q["a"])): q["name"] = n
rw = [LineString([q["a"], q["b"]]) for q in air]
for P in hang:
    q = Polygon(P).minimum_rotated_rectangle; c = np.array(q.exterior.coords)[:4]; m = c.mean(0); u, v = c[1] - c[0], c[2] - c[1]; L = max((u, v), key=lambda s: np.hypot(*s)); S = min((u, v), key=lambda s: np.hypot(*s))
    i = min(range(len(rw)), key=lambda i: rw[i].distance(Point(m))) if rw else -1
    if i < 0: continue
    f = rw[i].interpolate(rw[i].project(Point(m))); to = np.array([f.x, f.y]) - m; face = S / np.hypot(*S); face = face if face @ to > 0 else -face
    hs.append(dict(x=round(float(m[0]), 2), y=round(float(m[1]), 2), yaw=round(math.degrees(math.atan2(face[1], face[0])), 1), l=round(float(np.hypot(*L)), 1), d=round(float(np.hypot(*S)), 1)))
    p = m + face * (np.hypot(*S) / 2 + 8)
    if len(planes) < 4 and all(math.dist(p, z[:2]) > 14.5 for z in planes) and rw[i].distance(Point(p)) > air[i]["w"] / 2 + 7 and all(Polygon(h).distance(Point(p)) > 6 for h in hang): planes.append([round(float(p[0]), 2), round(float(p[1]), 2), hs[-1]["yaw"]])
KIND = {"motor": (6.4, 2.4), "sail": (9.2, 3.0), "dinghy": (4.2, 1.7)}; boats = []; rng = np.random.default_rng(4700); near = [g.buffer(70) for k, n, g in mar if k == "marina"]
solid = [Polygon(P).buffer(.1) if a else LineString(P).buffer(w / 2, cap_style="flat") for P, w, a in piers]; pt = STRtree(solid); taken = []
def berth(x, y, a, kind):
    L, B = KIND[kind]; u = np.array([math.cos(a), math.sin(a)]); v = np.array([-u[1], u[0]]); c = np.array([x, y]); q = Polygon([c + u * L / 2 * i + v * B / 2 * j for i, j in ((1, 1), (1, -1), (-1, -1), (-1, 1))])
    return q if W.contains(q.buffer(.8)) and not len(pt.query(q, "intersects")) and all(q.distance(z) > .5 for z in taken[-60:]) and all(not q.intersects(z) for z in taken) else None
cnt = Counter()
for (P, w, ar), s in zip(piers, solid):
    j = next((j for j, g in enumerate(near) if g.intersects(s)), -1); line = LineString(P); o = w / 2 if not ar else 0
    if not W.buffer(6).intersects(s) or level(*P[0]) > 1.2 and j < 0: continue
    for side in (1, -1):
        t = 2.5
        while t < line.length - 1 and cnt[j] < (32 if j >= 0 else 12):
            kind = str(rng.choice(["motor", "sail", "dinghy"], p=[.42, .38, .2])); a, b = line.interpolate(t - .5), line.interpolate(t + .5); g = math.atan2(b.y - a.y, b.x - a.x); m = line.interpolate(t); L, B = KIND[kind]; out = g + side * math.pi / 2; k = o + L / 2 + .7
            if rng.random() < .8 and berth(m.x + math.cos(out) * k, m.y + math.sin(out) * k, out, kind) is not None:
                x, y = m.x + math.cos(out) * k, m.y + math.sin(out) * k; taken.append(berth(x, y, out, kind)); boats.append([round(x, 2), round(y, 2), round(math.degrees(out), 1), kind, round(level(x, y), 2)]); cnt[j] += 1; t += B + 1.1
            else: t += 1.2
# harbours whose piers left no room along them: boats lie along the pier instead
for (P, w, ar), s in zip(piers, solid):
    j = next((j for j, g in enumerate(near) if g.intersects(s)), -1)
    if cnt[j] >= 3 or j < 0: continue
    line = LineString(P)
    for side in (1, -1):
        for t in np.arange(3.5, line.length - 3, 7.5):
            kind = "motor" if t % 15 > 7 else "dinghy"; a, b = line.interpolate(t - .5), line.interpolate(t + .5); g = math.atan2(b.y - a.y, b.x - a.x); m = line.interpolate(t); k = (0 if ar else w / 2) + KIND[kind][1] / 2 + .4; x, y = m.x - math.sin(g) * k * side, m.y + math.cos(g) * k * side; q = berth(x, y, g, kind)
            if q is not None: taken.append(q); boats.append([round(x, 2), round(y, 2), round(math.degrees(g), 1), kind, round(level(x, y), 2)]); cnt[j] += 1
pr = []
for (P, w, ar), s in zip(piers, solid):
    if not W.buffer(4).intersects(s): continue
    if ar: q = np.array(s.minimum_rotated_rectangle.exterior.coords)[:4]; e = [(q[1] - q[0]), (q[2] - q[1])]; i = int(np.hypot(*e[1]) > np.hypot(*e[0])); L = e[i]; w2 = np.hypot(*e[1 - i]); c = q.mean(0); P, w = [tuple(c - L / 2), tuple(c + L / 2)], min(3., float(w2))
    z = [level(*p) for p in P if W.distance(Point(p)) < 6] or [0.]; pr.append(dict(p=R1(P), w=round(w, 1), z=round(min(z) if min(z) > -1 else 0, 2)))
for q in air: q["a"], q["b"] = R1([q["a"], q["b"]])
# shops: the mapped shop is real; where its door sits on the building and what is inside are inferred
B = [b["p"] for b in d["blds"]]; bt = STRtree(B); roads = []; shops = []
for e in load_osm(r):
    t = e.get("tags") or {}
    if t.get("highway") in ("residential", "tertiary", "secondary", "unclassified", "service", "pedestrian", "living_street", "footway") and e["type"] == "way": L = [T.transform(q["lon"], q["lat"]) for q in e.get("geometry") or [] if q and "lon" in q]; roads += [LineString(L)] if len(L) > 1 else []
rt = STRtree(roads); doors = []
for e in load_osm(r):
    t = e.get("tags") or {}; k = t.get("shop"); n = t.get("name") or t.get("brand")
    if not k or not n or k in ("mall", "vacant", "yes", "farm", "car", "car_repair") : continue
    P = [T.transform(q["lon"], q["lat"]) for q in (e.get("geometry") or [e]) if q and "lon" in q]
    if not P or not all(map(inside, P)): continue
    p = Point(P[0]) if len(P) < 3 else Polygon(P).centroid; i = bt.query(p, "intersects"); i = i[0] if len(i) else bt.nearest(p)
    if B[i].distance(p) > 12: continue
    ring = LineString(B[i].exterior.coords); best = None
    for q in np.arange(1.5, ring.length - 1.5, 2.):
        a, c = ring.interpolate(q - 1.2), ring.interpolate(q + 1.2); u = np.array([c.x - a.x, c.y - a.y]); h = np.hypot(*u)
        if h < 2.3: continue   # a corner
        u /= h; m = ring.interpolate(q); v = np.array([u[1], -u[0]]); v = v if not B[i].contains(Point(m.x + v[0] * .4, m.y + v[1] * .4)) else -v; o = Point(m.x + v[0] * 1.6, m.y + v[1] * 1.6)
        if len(bt.query(o.buffer(1.1), "intersects")) or any(math.dist((m.x, m.y), z) < 4.5 for z in doors): continue
        cost = p.distance(m) + .4 * roads[rt.nearest(o)].distance(o)
        if best is None or cost < best[0]: best = (cost, m.x, m.y, math.degrees(math.atan2(v[1], v[0])))
    if best is None: continue
    doors.append(best[1:3]); shops.append([n, k, round(best[1], 2), round(best[2], 2), round(best[3], 1), round(B[i].area if len(P) < 3 else Polygon(P).area)])
print("shops", len(shops), shops[:2], [s for s in shops if s[0] == "Bilka"])
# tall guyed masts: place from OSM, height from en.wikipedia.org/wiki/List_of_tallest_structures_in_Denmark (Naestved transmitter, 220.1 m); colours, guys and ladder are inferred
TALL = {1273704571: ("Næstvedsenderen", 220.1)}; masts = []; hg = np.load(r.cache / "hgt.npy"); gr = Grid(r)
for e in load_osm(r):
    if e["type"] == "node" and e["id"] in TALL: x, y = T.transform(e["lon"], e["lat"]); masts.append([TALL[e["id"]][0], round(x, 2), round(y, 2), round(float(gr.sample(hg, np.array([x]), np.array([y]))[0]), 2), TALL[e["id"]][1]])
# buildings of their own shape: OSM way -> mesh from craft_build.py, turned with the door towards the nearest named street
OWN = {325152683: "Paddehatten"}; marks = []; roads = [[T.transform(p["lon"], p["lat"]) for p in e["geometry"]] for e in load_osm(r) if e["type"] == "way" and (e.get("tags") or {}).get("name") == "Østre Ringvej" and e.get("geometry")]
for e in load_osm(r):
    if e["type"] == "way" and e["id"] in OWN: P_ = np.array([T.transform(p["lon"], p["lat"]) for p in e["geometry"]])[:-1]; c = (P_.min(0) + P_.max(0)) / 2; q = np.array([p for w in roads for p in w]); d = q[np.argmin(np.hypot(*(q - c).T))] - c; marks.append([OWN[e["id"]], round(c[0], 2), round(c[1], 2), round(float(gr.sample(hg, c[:1], c[1:])[0]), 2), round(float(np.degrees(np.arctan2(-d[1], d[0]))), 1)]); print("size", np.ptp(P_, 0).round(1))
from dkgeo.buildings import OWN as SHAPES
ladders = []   # name, foot, height over sea, Unreal yaw of the climber, height. Holsted church: assumed, on the south face of the tower
if r.e0 <= SHAPES[5994375][1] < r.e1 and r.n0 <= SHAPES[5994375][2] < r.n1:
    _, x_, y_, a_ = SHAPES[5994375]; c_, s_ = np.cos(np.radians(a_)), np.sin(np.radians(a_)); w_ = lambda u, v: (x_ + u * c_ - v * s_, y_ + u * s_ + v * c_); e = next(q for q in load_osm(r) if q["type"] == "relation" and q["id"] == 5994375); g = np.array([T.transform(p["lon"], p["lat"]) for m in e["members"] if m.get("role") == "outer" for p in m["geometry"]])
    ladders.append(["Holsted Kirkes klokket\u00e5rn", *[round(float(v), 2) for v in w_(26.4, -13.0)], round(float(np.percentile(gr.sample(hg, g[:, 0], g[:, 1]), 70)) + .28, 2), round(-(a_ + 90), 1), 16.95])
print("masts", masts, "marks", marks, "ladders", ladders)
# roller coasters: ground plan from OSM; heights are not mapped, so a lift and falling hills are assumed
from shapely.ops import linemerge
rides = []
for q in (lambda g: getattr(g, "geoms", [g]))(linemerge([LineString([T.transform(p["lon"], p["lat"]) for p in e["geometry"]]) for e in load_osm(r) if (e.get("tags") or {}).get("roller_coaster") == "track" and len(e.get("geometry") or []) > 1] or [LineString([(0, 0), (1, 1)])])):
    if q.length < 90: continue
    c = np.array(q.coords)[:, :2]; c = c if q.is_ring or np.hypot(*(c[0] - c[-1])) > 25 else np.vstack([c, c[:1]]); q = LineString(c); s = np.arange(0, q.length, 1.5); X = np.array([q.interpolate(v).coords[0] for v in s]); ker = np.ones(3) / 3; shut = np.hypot(*(c[0] - c[-1])) < 1
    for _ in range(2): Z_ = np.pad(X, ((1, 1), (0, 0)), mode="wrap" if shut else "edge"); X = np.stack([np.convolve(Z_[:, i], ker, "valid") for i in (0, 1)], 1)
    L_ = q.length; top = float(np.clip(L_ * .042, 5.5, 20)); u = s / L_; k = max(3, round(L_ / 55)); h = np.where(u < .06, 1.6, np.where(u < .22, 1.6 + (top - 1.6) * (u - .06) / .16, 1.6 + (top - 1.6) * np.clip(1.05 - .85 * (u - .22) / .78, 0, 1) * (.5 + .5 * np.cos(2 * np.pi * k * (u - .22) / .78)))); h = np.where(u > .95, np.minimum(h, 1.6), h); h = np.convolve(np.pad(h, 4, mode="wrap" if shut else "edge"), np.ones(9) / 9, "valid"); g_ = gr.sample(hg, X[:, 0], X[:, 1]); z = g_.min() + (g_ - g_.min()) + h
    rides.append(dict(shut=int(shut), p=[[round(a, 2), round(b, 2), round(float(d), 2), round(float(f), 2)] for (a, b), d, f in zip(X, z, g_)]))
print("rides", [(len(a["p"]), round(max(p[2] - p[3] for p in a["p"]), 1)) for a in rides])
REACH = dict(city=3200, town=2600, village=1100, suburb=0, hamlet=450)   # how far a place's name is taken to reach, metres (a judgement, OSM has no figure)
towns = [[e["tags"]["name"], *[round(v, 1) for v in T.transform(e["lon"], e["lat"])], REACH[e["tags"]["place"]]] for e in load_osm(r) if e["type"] == "node" and (e.get("tags") or {}).get("place") in REACH and REACH[e["tags"]["place"]] and e["tags"].get("name")]
print("towns", len(towns), [t[0] for t in towns if t[3] > 1000])
# police stations: the sign goes on the wall nearest to the mapped place, patrol cars stand along the nearest parking aisle (both assumed)
police = []; ways = [(e.get("tags") or {}, [T.transform(p["lon"], p["lat"]) for p in e["geometry"] if p]) for e in load_osm(r) if e["type"] == "way" and e.get("geometry")]; blds = [Polygon(P) for t, P in ways if "building" in t and len(P) > 3]; aisles = [LineString(P) for t, P in ways if t.get("highway") == "service" and t.get("service") in ("parking_aisle", None) and len(P) > 1]; seen = set()
for e in load_osm(r):
    t = e.get("tags") or {}
    if t.get("amenity") != "police" or (e["type"], e["id"]) in seen: continue
    seen.add((e["type"], e["id"])); P = [T.transform(q["lon"], q["lat"]) for q in (e.get("geometry") or [e]) if q and "lon" in q]
    if not P or not all(map(inside, P)): continue
    c = Point(np.mean(P, 0)); near_ = [b for b in blds if b.is_valid and b.area > 150 and b.distance(c) < 60]
    if not near_: continue
    b = min(near_, key=lambda b: b.distance(c)); q = np.array(b.exterior.coords); sgn = 1 if b.exterior.is_ccw else -1; W_ = [(LineString([u, v]).distance(c), i) for i, (u, v) in enumerate(zip(q, q[1:])) if math.dist(u, v) > 4]; i = min(W_)[1] if W_ else 0; u, v = q[i], q[i + 1]; n = np.array([v[1] - u[1], u[0] - v[0]]) * sgn / math.dist(u, v); m = (u + v) / 2 + n * .12; cars = []
    al = min(aisles, key=lambda a: a.distance(c)); L_ = al.length
    for k in range(int(max(0, L_ - 6) // 3)):
        a_, b_ = al.interpolate(3 + k * 3), al.interpolate(3.5 + k * 3); w_1 = np.array([b_.x - a_.x, b_.y - a_.y]) * 2
        for side_ in (1, -1):
            o_ = np.array([-w_1[1], w_1[0]]) * side_; s_ = np.array([a_.x, a_.y]) + o_ * 5.2; box_ = Point(s_).buffer(2.9)
            if len(cars) < 2 and all(not box_.intersects(z) for z in blds) and all(z.distance(Point(s_)) > 3.2 for z in aisles) and all(math.dist(s_, z[:2]) > 2.7 for z in cars): cars.append([round(float(s_[0]), 2), round(float(s_[1]), 2), round(math.degrees(math.atan2(-o_[1], -o_[0])), 1)])
    police.append(dict(name=t.get("name", "Politi"), x=round(c.x, 1), y=round(c.y, 1), sign=[round(float(m[0]), 2), round(float(m[1]), 2), round(math.degrees(math.atan2(n[1], n[0])), 1)], cars=cars)); print("police", police[-1], "building", round(b.area), "m2")
out = dict(police=police, ladders=ladders, rides=rides, towns=towns, marks=marks, masts=masts, shops=shops, bounds=[r.e0, r.n0, r.e1, r.n1], runways=air, hangars=hs, planes=planes, piers=pr, boats=boats, places=places)
(WORLD / "regions" / r.name / "sites.json.gz").write_bytes(gzip.compress(json.dumps(out, ensure_ascii=False).encode(), 6))
print("runways", air, "\nhangars", len(hs), "planes", planes, "\npiers", len(pr), "boats", len(boats), Counter(b[3] for b in boats), "per harbour", {(mar_[1] if j >= 0 else "none"): c for j, c in cnt.items() for mar_ in [[m for m in mar if m[0] == "marina"][j]]}, "\nplaces", places, "\nlevels", sorted({b[4] for b in boats})[:3], sorted({b[4] for b in boats})[-3:])
