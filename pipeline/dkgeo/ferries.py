"""Car ferries of a country, for the game: where they sail, how long it takes and the road that leads to them. From OpenStreetMap (route=ferry). Used by signs.py, which
puts them in its files as "f", in every square of 50 km they touch:  {"n": name, "to": [name at the first end, at the last], "min": minutes, "l": length, "b": width of the ship,
"p": the line it sails, metres, "r": [the road from the first end inland, from the last]}. Where the ship lies, the ramps and the times are worked out in DkFerry.cpp.
A line is taken when cars may use it, it takes at most three hours and both its ends are on roads of our map."""
import json, math, re, osmium
from shapely.geometry import LineString
from . import atlas as A
ROADS = {"motorway", "trunk", "primary", "secondary", "tertiary", "unclassified", "residential", "service", "living_street", "road"}; PLACE = {"city": 6000, "town": 4000, "village": 2500, "hamlet": 1500, "island": 5000}


def minutes(t):
    v = t.get("duration", ""); m = re.fullmatch(r"(?:PT)?(\d+)(?:[:H](\d+))?(?::\d+|M)?", v.strip())
    return 0 if not m else int(m[1]) * 60 + int(m[2]) if m[2] else int(m[1])


def plain(s): return re.sub(r"\s*(\([^)]*\)|\b(Færge\w*|færge\w*|Overfarten)\b)", "", s).strip()


def read(names, blocks=None):
    """All ferries of one or more extracts; blocks: only between places in these blocks of 5 km (as in release/atlas.json)."""
    L, places, near, end = {}, [], {}, {}
    def ways(*k):
        for n in names:
            for o in osmium.FileProcessor(str(A.PBF / f"{n}.osm.pbf")).with_locations().with_filter(osmium.filter.KeyFilter(*k)):
                yield o
    for o in ways("route", "place"):
        t = o.tags
        if o.is_node():
            if t.get("place") in PLACE and "name" in t: places.append((plain(t["name"]), t["place"], *A.TO_UTM.transform(o.lon, o.lat)))
        elif o.is_way() and t.get("route") == "ferry":
            car = t.get("motorcar", t.get("motor_vehicle", "")); q = [(n.ref, *A.TO_UTM.transform(n.lon, n.lat)) for n in o.nodes if n.location.valid()]
            if car in ("no", "private", "") or len(q) < 2 or q[0][0] == q[-1][0]: continue
            L[o.id] = (t.get("name", ""), minutes(t), q)
    if blocks is not None: L = {i: f for i, f in L.items() if all((int(f[2][e][1] // 5000), int(f[2][e][2] // 5000)) in blocks for e in (0, -1))}
    for n, m, q in L.values(): end[q[0][0]] = q[0][1:]; end[q[-1][0]] = q[-1][1:]
    cells = {(int(x // 500) + i, int(y // 500) + j) for x, y in end.values() for i in (-1, 0, 1) for j in (-1, 0, 1)}; seen = set()
    for o in ways("highway"):
        if not o.is_way() or o.id in seen or o.tags["highway"].replace("_link", "") not in ROADS or o.tags.get("access") in ("no", "private"): continue
        n = [k for k in o.nodes if k.location.valid()]
        if not n: continue
        a = A.TO_UTM.transform(n[0].lon, n[0].lat); b = A.TO_UTM.transform(n[-1].lon, n[-1].lat)
        if not {(int(x // 500), int(y // 500)) for x, y in (a, b)} & cells: continue
        seen.add(o.id); q = [(k.ref, *A.TO_UTM.transform(k.lon, k.lat)) for k in n]
        for u, v in zip(q, q[1:]): near.setdefault(u[0], []).append(v); near.setdefault(v[0], []).append(u)
    out = []
    for n, m, q in sorted(L.values(), key=lambda f: (f[0], -len(f[2]))):
        p = [k[1:] for k in q]; ln = LineString(p).length
        if not m and ln < 1000: continue   # a piece of a longer one
        if not m: m = max(4, ln / 480)
        if m > 180 or ln < 150 or any(k[0] not in near for k in (q[0], q[-1])): continue
        if any(min(max(math.dist(p[0], g["p"][0]), math.dist(p[-1], g["p"][-1])), max(math.dist(p[0], g["p"][-1]), math.dist(p[-1], g["p"][0]))) < 500 for g in out): continue   # the same crossing, drawn once each way
        r = [inland(q[0], q[1], near), inland(q[-1], q[-2], near)]; two = [plain(x) for x in re.split(r"\s+[-–]\s+|-(?=[A-ZÆØÅ])", n)]; to = []
        for e in (0, -1):
            c = sorted((math.dist(p[e], k[2:]) / PLACE[k[1]], k[0]) for k in places if math.dist(p[e], k[2:]) < 9000); to.append(c[0][1] if c else "")
        if to[0] == to[1]:   # the far side of a narrow water has no place of its own nearby: the next nearest that is not the same
            c = sorted((math.dist(p[-1], k[2:]) / PLACE[k[1]], k[0]) for k in places if math.dist(p[-1], k[2:]) < 9000 and k[0] != to[0]); to[1] = c[0][1] if c else ""
        if len(two) == 2:   # the name says both; which is which, the map knows
            d = [[min((math.dist(p[e], k[2:]) for k in places if k[0] == w), default=1e9) for e in (0, -1)] for w in two]
            if min(map(min, d)) < 9000: to = two if d[0][0] + min(d[1][1], 1e8) <= min(d[0][1], 1e8) + d[1][0] else two[::-1]
        big = 2 if ln > 7000 else 1 if ln > 2500 else 0; l, b = ((38, 11), (64, 14), (112, 19))[big]
        out.append({"n": n or f"{to[0]} - {to[1]}", "to": to, "min": round(m), "l": l, "b": b, "p": [[round(v, 1) for v in k] for k in LineString(p).simplify(1).coords], "r": r})
    return out


def aqua(names):
    """Indoor water parks: a building that is a leisure=water_park. The name is the resort's, if one is right there."""
    out, res = {}, []
    for n in names:
        for o in osmium.FileProcessor(str(A.PBF / f"{n}.osm.pbf")).with_locations().with_areas().with_filter(osmium.filter.KeyFilter("leisure", "tourism")):
            t = o.tags
            if o.is_node() and t.get("tourism") == "attraction" and "name" in t: res.append((t["name"], A.TO_UTM.transform(o.lon, o.lat)))
            if not o.is_area() or t.get("leisure") != "water_park" or t.get("building", "no") == "no": continue
            q = [A.TO_UTM.transform(k.lon, k.lat) for k in next(iter(o.outer_rings()))][:-1]; ln = LineString(q + q[:1]).simplify(.4).coords[:-1]; i = o.orig_id() if o.from_way() else -o.orig_id()
            if len(ln) > 3: out[i] = (t.get("name", ""), [[round(x, 2), round(y, 2)] for x, y in ln])
    r = []
    for i, (n, q) in sorted(out.items()):
        c = sum(x for x, _ in q) / len(q), sum(y for _, y in q) / len(q); k = min(((math.dist(c, p), w) for w, p in res), default=(1e9, "")); r.append({"n": k[1] if k[0] < 250 else n or "Badeland", "id": i, "p": q})
    return r


def inland(a, sea, near, far=260):
    """The road from a berth: on from each crossing as straight as it goes."""
    P, prev, at, s = [a], sea, a, 0; been = {a[0]}
    while s < far:
        d = math.atan2(at[2] - prev[2], at[1] - prev[1]); c = [(abs(math.remainder(math.atan2(k[2] - at[2], k[1] - at[1]) - d, math.tau)), k) for k in near.get(at[0], ()) if k[0] not in been]
        if not c: break
        prev, at = at, min(c)[1]; been.add(at[0]); s += math.dist(prev[1:], at[1:]); P.append(at)
    return [[round(k[1], 1), round(k[2], 1)] for k in P]


if __name__ == "__main__":
    import sys
    B = {tuple(map(int, k.split("/")[1].split("_"))) for k in json.load(open(__import__("os").environ.get("DK_LIST") or A.ROOT / "release/atlas.json", encoding="utf8"))["blocks"]}
    for f in read(sys.argv[1].split("+"), B): print(f["n"], "|", " -> ".join(f["to"]), "|", f["min"], "min", f["l"], "m, line", len(f["p"]), "roads", [round(LineString(r).length) if len(r) > 1 else 0 for r in f["r"]])
