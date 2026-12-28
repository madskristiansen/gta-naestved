"""The zoo of a region -> data/world/regions/<name>/zoo.json.gz        Run: .venv/Scripts/python.exe zoo.py sydsj
From OpenStreetMap: outline, meadows, footpaths, buildings. Assumed: which animals live where, fences, small pens. Invented: everything that goes on there."""
import sys, json, gzip, math, numpy as np
from pyproj import Transformer
from shapely.geometry import Polygon, Point, LineString
from shapely.ops import unary_union
from dkgeo.region import Region
from dkgeo.fetch import load_osm
from dkgeo.build import WORLD
r = Region.load(sys.argv[1]); T = Transformer.from_crs(4326, 25832, always_xy=True); O = {(e["type"], e["id"]): e for e in load_osm(r)}; R = np.random.default_rng(4)
geo = lambda i: np.array([T.transform(p["lon"], p["lat"]) for p in O["way", i]["geometry"] if p])
Z = Polygon(geo(227295861)); X0 = np.array([672994., 6122720.]); near = Z.buffer(12)
B = {i: Polygon(geo(i)) for (t, i), e in O.items() if t == "way" and (e.get("tags") or {}).get("building") and len(e["geometry"]) > 3 and near.contains(Point(*geo(i).mean(0)))}; houses = unary_union([b.buffer(0) for b in B.values()])
paths = unary_union([LineString(geo(i)) for (t, i), e in O.items() if t == "way" and (e.get("tags") or {}).get("highway") in ("footway", "service") and near.intersects(LineString(geo(i)))])
def pen(name, P, who, high, n=26):
    """fence line and a net of places the animals can walk between in a straight line"""
    P = P.buffer(0); full = P; P = P.difference(paths.buffer(1.6)); P = max(getattr(P, "geoms", [P]), key=lambda g: g.area).simplify(.4); inn = P.buffer(-1.7).difference(houses.buffer(1.5)); inn = max(getattr(inn, "geoms", [inn]), key=lambda g: g.area); x0, y0, x1, y1 = inn.bounds; W = []
    while len(W) < n:
        q = np.array([R.uniform(x0, x1), R.uniform(y0, y1)])
        if inn.contains(Point(q)) and all(np.hypot(*(q - w)) > min(5, math.sqrt(inn.area / n) * .6) for w in W): W.append(q)
        elif R.random() < .002: n -= 1
    L = [[j for j in range(len(W)) if j != i and inn.buffer(.05).covers(LineString([W[i], W[j]]))] for i in range(len(W))]; print(f"{name}: {P.area:.0f} m2, {len(W)} places, links {min(map(len, L))}-{max(map(len, L))}")
    return dict(name=name, ring=[[round(float(v), 2) for v in p] for p in P.exterior.coords[:-1]], high=high, who=who, at=[[round(float(v), 2) for v in p] for p in W], to=L)
C = lambda x, y, rr, k=10: Polygon([X0 + (x + rr * math.cos(a), y + rr * math.sin(a)) for a in np.linspace(0, 2 * math.pi, k + 1)[:-1]])
pens = [pen("Tigre", Polygon(geo(720135321)), ["tiger"] * 3, 3.2), pen("Kænguruer", Polygon(geo(720135322)), ["kangaroo"] * 6, 1.8), pen("Geder, grise og æsler", Polygon(geo(720135323)), ["goat", "goat2", "goat", "goat2", "goat", "donkey", "donkey", "pig", "pig", "pig"], 1.2), pen("Kameler, alpakaer, emuer og nanduer", Polygon(geo(720135324)), ["camel", "camel", "camel", "alpaca", "alpaca2", "alpaca", "alpaca2", "emu", "emu", "emu", "rhea", "rhea", "rhea"], 1.6, 40), pen("Los", C(144, 117, 9), ["lynx"] * 2, 2.8, 10), pen("Aber", C(139, 153, 8), ["monkey"] * 5, 2.6, 10)]
walk = [(173, 138), (165, 160), (164, 173), (164, 184), (158, 196), (157, 207), (176, 205), (180, 230), (183, 252), (191, 254), (242, 250), (247, 243), (239, 178), (230, 173), (223, 163), (216, 158), (195, 148)]
spot = dict(gate=(199, 149.6, 25), inspector=(191, 141, 60), cubs=(164.5, 128, -10), skunk=(157, 97, -15), monkey=(184, 149, -70), camel=(157, 147, 10)); out = {}
for k, (x, y, a) in spot.items():
    p = X0 + (x, y); print(k, "house", round(houses.distance(Point(p)), 1), "path", round(paths.distance(Point(p)), 1), "pens", [q["name"] for q in pens if Polygon(q["ring"]).distance(Point(p)) < 2]); out[k] = [round(float(p[0]), 2), round(float(p[1]), 2), a]
w = LineString([X0 + q for q in walk + walk[:1]]); print("walk", round(w.length), "m, to houses", round(w.distance(houses), 1), "to pens", [round(w.distance(Polygon(q["ring"])), 1) for q in pens])
WALL = ["wood", "wood", "plaster", "wood"]; style = {str(i): [WALL[i % 4], "eternit" if b.area > 60 else "felt", None] for i, b in B.items()}; hide = [i for i, b in B.items() if b.distance(w) < .4 and b.area < 60]
if 975061437 in B: hide.append(975061437)
clear = [[*map(float, X0 + q), 3.] for q in walk] + [[v[0], v[1], 7.] for v in out.values()] + [[round(float(p.x), 1), round(float(p.y), 1), 2.5] for p in (w.interpolate(s) for s in np.arange(0, w.length, 3))] + [[*map(float, Polygon(q["ring"]).centroid.coords[0]), 10.] for q in pens[-2:]]
d = dict(name="Zoopark", mid=[round(float(v), 1) for v in Z.centroid.coords[0]], pens=pens, walk=[[round(float(v), 2) for v in X0 + q] for q in walk], spots=out, style=style, hide=hide, clear=clear); p = WORLD / "regions" / r.name / "zoo.json.gz"; p.write_bytes(gzip.compress(json.dumps(d, ensure_ascii=False).encode(), 6)); print(len(B), "houses, hidden", hide, p.stat().st_size, "bytes")
