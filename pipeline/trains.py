"""Trains of a region: real tracks from OpenStreetMap, real departures from the national timetable (Rejseplanen's open GTFS file).
Run: python trains.py sydsj  ->  data/world/regions/<name>/trains.json.gz
Mapped: tracks, stations, crossings, times. Inferred: which platform a train uses, which side of double track, length of the trains."""
import sys, json, gzip, math, pickle, csv, io, zipfile, heapq, datetime as dt, numpy as np
from collections import defaultdict
from shapely.geometry import LineString, Point
from pyproj import Transformer
from dkgeo.raster import Grid
from dkgeo.region import Region
from dkgeo.fetch import load_osm
from dkgeo.build import WORLD
r = Region.load(sys.argv[1]); TR = Transformer.from_crs(4326, 25832, always_xy=True); gr = Grid(r); hg = np.load(r.cache / "hgt.npy", mmap_mode="r"); H = lambda x, y: float(gr.sample(hg, np.array([x]), np.array([y]))[0]); inside = lambda p, m=0: r.e0 + m < p[0] < r.e1 - m and r.n0 + m < p[1] < r.n1 - m
xy = lambda a: tuple(round(v, 2) for v in TR.transform(a["lon"], a["lat"]))

# ---- tracks as a graph of nodes, walked edge by edge so a train cannot turn sharply
ways, cross, stops, roads = [], [], [], defaultdict(list); els = {(e["type"], e["id"]): e for e in load_osm(r)}.values()
for e in els:
    t = e.get("tags") or {}
    if e["type"] == "way" and e.get("geometry") and t.get("railway") == "rail" and t.get("service") != "yard": ways.append((t, [xy(g) for g in e["geometry"] if g], e))
    elif e["type"] == "node" and t.get("railway") == "level_crossing": cross.append(xy(e))
    elif e["type"] == "node" and t.get("railway") == "stop": stops.append((t.get("name", ""), t.get("ref") or t.get("local_ref"), xy(e)))
    elif e["type"] == "way" and e.get("geometry") and "highway" in t and t["highway"] not in ("footway", "path", "steps", "proposed"): roads[t["highway"]].append((t, [xy(g) for g in e["geometry"] if g]))
adj, seg = defaultdict(set), []
for t, P, e in ways:
    for a, b in zip(P[:-1], P[1:]):
        if a != b: adj[a].add(b); adj[b].add(a); seg.append((a, b, t.get("service") is not None))
S = np.array([(*a, *b) for a, b, _ in seg]); side = {(a, b): s for a, b, s in seg} | {(b, a): s for a, b, s in seg}
def left_track(a, b):
    """another track 3-7 m to the right of a->b: then this one is for the other direction"""
    m = np.array([(a[0] + b[0]) / 2, (a[1] + b[1]) / 2]); d = np.array([b[0] - a[0], b[1] - a[1]]); d /= np.hypot(*d); n = np.array([d[1], -d[0]]); A, B = S[:, :2], S[:, 2:]; u = B - A; l = np.maximum(np.hypot(*u.T), 1e-9); par = np.abs((u @ d) / l) > .97; k = np.clip(((m - A) * u).sum(1) / l ** 2, 0, 1); q = A + u * k[:, None] - m; o = q @ n
    return bool((par & (o > 3) & (o < 7) & (np.abs(q @ d) < 2)).any())
LT = {}
def cost(a, b):
    if (a, b) not in LT: LT[(a, b)] = left_track(a, b)
    return math.dist(a, b) * (1.6 if LT[(a, b)] else 1) * (1.5 if side[(a, b)] else 1)
def turn(a, b, c): u, v = (b[0] - a[0], b[1] - a[1]), (c[0] - b[0], c[1] - b[1]); return (u[0] * v[0] + u[1] * v[1]) / (math.hypot(*u) * math.hypot(*v)) > .85
def walk(starts, goals):
    """cheapest way from any node in starts to every goal"""
    D, F, Q, best = {}, {}, [], {}
    for s in starts:
        for b in adj[s]: heapq.heappush(Q, (cost(s, b), (s, b), None))
    while Q:
        d, e, f = heapq.heappop(Q)
        if e in D: continue
        D[e] = d; F[e] = f; a, b = e
        if b in goals and b not in best: best[b] = (d, e)
        for c in adj[b]:
            if c != a and (b, c) not in D and turn(a, b, c): heapq.heappush(Q, (d + cost(b, c), (b, c), e))
    out = {}
    for g, (d, e) in best.items():
        P = [e[1]]
        while e: P.append(e[0]); e = F[e]
        out[g] = (d, P[::-1])
    return out
near = lambda p: min(adj, key=lambda q: math.dist(p, q))
def ahead(P, m):
    """on along the track past the end"""
    P = list(P); l = 0
    while l < m:
        n = [c for c in adj[P[-1]] if c != P[-2] and turn(P[-2], P[-1], c)]
        if not n: break
        n = min(n, key=lambda c: cost(P[-1], c)); l += math.dist(P[-1], n); P.append(n)
    return P

# ---- timetable
Z = zipfile.ZipFile(r.cache.parent.parent / "gtfs/GTFS.zip"); rd = lambda n: csv.DictReader(io.TextIOWrapper(Z.open(n), "utf-8-sig"))
R = {q["route_id"]: q for q in rd("routes.txt")}; ST = {s["stop_id"]: (s["stop_name"], TR.transform(float(s["stop_lon"]), float(s["stop_lat"]))) for s in rd("stops.txt")}; TP = {t["trip_id"]: t for t in rd("trips.txt") if R[t["route_id"]]["route_type"] in ("2", "100", "101", "102", "103", "106")}; ours = {i for i, (n, p) in ST.items() if inside(p, 50) and " St." in n}
C = defaultdict(list); f = io.TextIOWrapper(Z.open("stop_times.txt"), "utf-8-sig"); hd = next(csv.reader([f.readline()])); it, ia, idp, isp, isq = (hd.index(k) for k in ("trip_id", "arrival_time", "departure_time", "stop_id", "stop_sequence"))
for q in csv.reader(f):
    if q[it] in TP: C[q[it]].append((int(q[isq]), q[isp], q[ia], q[idp]))
sec = lambda s: sum(int(v) * k for v, k in zip(s.split(":"), (3600, 60, 1))); T = {}
for k, l in C.items():
    if not any(q[1] in ours for q in l): continue
    l.sort(); i = [j for j, q in enumerate(l) if q[1] in ours]; T[k] = [(q[1], sec(q[2]), sec(q[3])) for q in l[max(0, i[0] - 1):i[-1] + 2]]
print(len(T), "trips stop in the region at", sorted({ST[i][0] for i in ours if any(i == q[0] for l in T.values() for q in l)}))

# ---- ways through the region: from the edge or a platform, by the stations, to the edge or a platform
edge = [n for n in adj if len(adj[n]) == 1 and not inside(n, -30)] or []; edge = edge or [n for n in adj if not inside(n, 5)]; nm = lambda i: ST[i][0].replace(" St.", "")
plat = defaultdict(list)
for n, ref, p in stops: plat[n].append((ref, near(p)))
for i in ours:
    if any(i == q[0] for l in T.values() for q in l) and nm(i) not in plat: plat[nm(i)].append((None, near(ST[i][1])))
print({k: [(a, tuple(map(int, b))) for a, b in v] for k, v in plat.items()}, len(edge), "track ends at the edge")
def gate(o): d = min(math.dist(ST[o][1], e) for e in edge); return [e for e in edge if math.dist(ST[o][1], e) < d + 60]
def route(pat, ban=()):
    """pat: stop ids; first and last may lie outside the region"""
    Q = {e: (0, [e], []) for e in gate(pat[0])} if pat[0] not in ours else {}
    for j, i in enumerate(pat):
        if i not in ours:
            if j == 0: continue
            best = None; G = set(gate(i))
        else: G = {b for a, b in plat[nm(i)] if (nm(i), a) not in ban}
        if j == 0: Q = {g: (0, [g], [g]) for g in G}; continue
        N = {}
        for s, (c, P, mk) in Q.items():
            # keep the direction: go on from the last edge
            for g, (d, W) in walk([s], G).items():
                if len(P) > 1 and not turn(P[-2], P[-1], W[1]): continue
                if g not in N or c + d < N[g][0]: N[g] = (c + d, P + W[1:], mk + ([g] if i in ours else []))
        Q = N
    return min(Q.values(), key=lambda q: q[0]) if Q else None
pats = defaultdict(int)
for l in T.values(): pats[tuple(q[0] for q in l)] += 1
paths, ID = [], {}; main = "Næstved"; used = {}
for pat, n in sorted(pats.items(), key=lambda q: -q[1]):
    group = (pat[0] if pat[0] not in ours else None, pat[-1] if pat[-1] not in ours else None); sp = {a for a, b in plat[main]}; term = None in group
    # trains that turn round at the main station get a platform to themselves, one for each line
    line = ("ends " if term else "through ") + ST[(group[0] or group[1]) if term else pat[0]][0]; have = [a for a, l in used.items() if l == line]; ban = {(main, a) for a in sp if (a not in have if have else a in used)}
    q = route(pat, ban) or route(pat)
    if not q: print("no way for", [ST[i][0] for i in pat], n); continue
    _, P, mk = q; mp = next((a for a, b in plat[main] if b in mk), None)
    if mp and mp not in used: used[mp] = line
    if pat[0] in ours: P = ahead(P[::-1], 140)[::-1]
    if pat[-1] in ours: P = ahead(P, 140)
    c = np.array(P); d = np.r_[0, np.cumsum(np.hypot(*np.diff(c, axis=0).T))]; ln = LineString(c); lx = [ln.project(Point(q)) for q in cross if ln.distance(Point(q)) < 1.5]; k = np.unique(np.concatenate([d, np.arange(0, d[-1], 10)] + [np.array([-13.5, -9, -4.5, 0, 4.5, 9, 13.5]) + x for x in lx]).clip(0, d[-1])); X = np.column_stack([np.interp(k, d, c[:, 0]), np.interp(k, d, c[:, 1])]); at = [float(d[P.index(g)]) for g in mk]
    ID[pat] = len(paths); paths.append(dict(lx=lx, X=X, s=k, at=at, out=(math.dist(ST[pat[0]][1], P[0]) * 1.03 if pat[0] not in ours else None, math.dist(ST[pat[-1]][1], P[-1]) * 1.03 if pat[-1] not in ours else None), stops=[nm(i) for i in pat if i in ours], to=None)); print(n, [ST[i][0] for i in pat], "track", mp, f"{d[-1]:.0f} m", "stops at", [round(a) for a in at])
lin = pickle.load(open(r.cache / "prep.pkl", "rb"))["lin"]; br = [l["g"] for l in lin if l["k"] == "railbridge"]; from shapely.geometry import Point
for p in paths:
    z = np.array([H(*q) for q in p["X"]]); on = np.zeros(len(z), bool)
    for g in br:
        for i in np.flatnonzero((np.abs(p["X"] - np.array(g.centroid.coords[0])[:2]) < g.length).all(1)):
            q = Point(p["X"][i])
            if g.distance(q) < 1.5:
                z[i] = g.interpolate(g.project(q)).z; on[i] = True
    k = 5; w = np.convolve(np.pad(z, k, "edge"), np.hanning(2 * k + 3)[1:-1] / np.hanning(2 * k + 3)[1:-1].sum(), "valid"); p["z"] = np.maximum(w, z - .25) - .26 * np.max([1 - np.clip((np.abs(p["s"] - x) - 4) / 9, 0, 1) for x in p["lx"]] or [np.zeros(len(z))], axis=0) # rails are drawn on the ground: stay close to it

# ---- what runs on which day
cal, exc = {q["service_id"]: q for q in rd("calendar.txt")}, defaultdict(dict)
for q in rd("calendar_dates.txt"): exc[q["date"]][q["service_id"]] = q["exception_type"] == "1"
wd = ("monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"); d0 = dt.datetime.strptime(min(q["start_date"] for q in cal.values()), "%Y%m%d").date(); d1 = dt.datetime.strptime(max(q["end_date"] for q in cal.values()), "%Y%m%d").date(); d0 = max(d0, dt.date.today() - dt.timedelta(14)); runs = defaultdict(list)
def on(s, day):
    k = day.strftime("%Y%m%d"); x = exc.get(k, {}).get(s)
    if x is not None: return x
    q = cal.get(s); return bool(q) and q["start_date"] <= k <= q["end_date"] and q[wd[day.weekday()]] == "1"
def of(day):
    L = []
    for back in (0, 1):
        dd = day - dt.timedelta(back)
        for k, l in T.items():
            pat = tuple(q[0] for q in l)
            if pat not in ID or not on(TP[k]["service_id"], dd): continue
            o = -86400 * back; q = [(a + o, max(b, a) + o) for _, a, b in l]
            if q[-1][1] < 0 or back and q[-1][1] < 60: continue
            L.append(dict(p=ID[pat], q=q, block=TP[k].get("block_id"), a=l[0][0] in ours, z=l[-1][0] in ours, n=TP[k].get("trip_short_name", "").lstrip("0"), to=TP[k]["trip_headsign"].replace(" St.", ""), hold=None, early=None))
    ends = [x for x in L if x["z"]]; go = sorted((x for x in L if x["a"]), key=lambda x: x["q"][0][1]); free = set(range(len(ends)))
    for g in go: # the train that came in is the one that leaves
        s = paths[g["p"]]; c = [i for i in free if paths[ends[i]["p"]]["stops"][-1] == s["stops"][0] and 0 < g["q"][0][1] - ends[i]["q"][-1][0] < 5400 and np.hypot(*(np.array([np.interp(paths[ends[i]["p"]]["at"][-1], paths[ends[i]["p"]]["s"], paths[ends[i]["p"]]["X"][:, k]) for k in (0, 1)]) - np.array([np.interp(s["at"][0], s["s"], s["X"][:, k]) for k in (0, 1)]))) < 3]
        if c: i = max(c, key=lambda i: (ends[i]["block"] == g["block"], ends[i]["q"][-1][0])); free.discard(i); ends[i]["hold"] = g["q"][0][1] - 60; g["early"] = g["q"][0][1] - 60
    out = []
    for x in L:
        p = paths[x["p"]]; q = x["q"]; K = []; at = iter(p["at"])
        for j, (a, b) in enumerate(q):
            if j == 0 and not x["a"]: K += [round(-p["out"][0]), b, b]; continue
            if j == len(q) - 1 and not x["z"]: K += [round(p["s"][-1] + p["out"][1]), a, a]; continue
            s = round(next(at), 1); a = min(a, b - 30)
            if j == 0: a = x["early"] if x["early"] is not None else b - 180
            if j == len(q) - 1: b = max(x["hold"] or a + 180, a + 40)
            K += [s, a, b]
        out.append([x["p"], x["n"], x["to"], K])
    return sorted(out, key=lambda x: x[3][1])
kinds, days, day = [], [], d0; seen = {}
def clash(L):
    """two trains at one platform at the same time"""
    P, n = defaultdict(list), 0
    for x in L:
        p = paths[x[0]]
        for a, nm_ in zip(p["at"], p["stops"]):
            k = next(i for i in range(0, len(x[3]), 3) if abs(x[3][i] - a) < 1); q = tuple(int(np.interp(a, p["s"], p["X"][:, c]) / 4) for c in (0, 1)); P[q].append((x[3][k + 1], x[3][k + 2], x[1], nm_))
    return [(u, v) for l in P.values() for l in [sorted(l)] for u, v in zip(l[:-1], l[1:]) if v[0] < u[1] - 5]
while day <= d1:
    o = of(day); k = json.dumps(o)
    if o or not days or day <= dt.date.today(): 
        if k not in seen: seen[k] = len(kinds); kinds.append(o)
        days.append(seen[k])
    else: break
    day += dt.timedelta(1)
print(d0, "to", day, len(days), "days,", len(kinds), "different;", "trains today", len(kinds[days[(dt.date.today() - d0).days]]))

# ---- level crossings on those tracks
from shapely.geometry import LineString
PL = [LineString(p["X"]) for p in paths]; X = []
for c in cross:
    q = Point(c); on_ = [(i, round(l.project(q), 1)) for i, l in enumerate(PL) if l.distance(q) < 1.5]
    if not on_: continue
    b = min(((LineString(P).distance(q), k, t, P) for k, v in roads.items() for t, P in v if len(P) > 1 and abs(P[0][0] - c[0]) < 3000), key=lambda x: x[0]); L = LineString(b[3]); s = L.project(q); u, v = L.interpolate(max(0, s - 6)), L.interpolate(min(L.length, s + 6)); w = {"primary": 8, "secondary": 7.5, "tertiary": 6.5, "residential": 5.5, "unclassified": 5}.get(b[1], 3.5)
    if any(math.dist(c, (y["x"], y["y"])) < 14 for y in X): # double track: one pair of barriers
        y = next(y for y in X if math.dist(c, (y["x"], y["y"])) < 14); y["on"] += [o for o in on_ if o[0] not in [a[0] for a in y["on"]]]; y["all"].append(c); continue
    X.append(dict(x=c[0], y=c[1], dx=round((v.x - u.x) / max(1e-6, u.distance(v)), 4), dy=round((v.y - u.y) / max(1e-6, u.distance(v)), 4), w=w, name=b[2].get("name", ""), cls=b[1], on=on_, all=[c]))
for y in X:
    a = np.array(y.pop("all")); y["x"], y["y"] = map(lambda v: round(float(v), 2), a.mean(0)); y["half"] = round(float(max(np.hypot(*(a - a.mean(0)).T))) + 4.2, 1); y["z"] = round(H(y["x"], y["y"]), 2); print("crossing", y["name"] or y["cls"], y["x"], y["y"], "half", y["half"], len(y["on"]), "paths")
o = dict(start=d0.isoformat(), days=days, kinds=kinds, paths=[dict(p=[round(float(v), 2) for q in zip(p["X"][:, 0], p["X"][:, 1], p["z"]) for v in q], stops=p["stops"], at=[round(a, 1) for a in p["at"]]) for p in paths], cross=X, attribution="Koereplan: Rejseplanen; spor: OpenStreetMap (ODbL)")
f = WORLD / "regions" / sys.argv[1] / "trains.json.gz"; f.write_bytes(gzip.compress(json.dumps(o, separators=(",", ":"), ensure_ascii=False).encode(), 9)); print(f, f.stat().st_size // 1000, "kB")
k = kinds[days[(dt.date.today() - d0).days]]; ck = clash(k); print("clashes today", len(ck), ck[:12]); h = lambda t: f"{t // 3600:02}:{t % 3600 // 60:02}"; [print(q[1], "to", q[2], [(q[3][i], h(q[3][i + 1]), h(q[3][i + 2])) for i in range(0, len(q[3]), 3)]) for q in k[30:38]]
